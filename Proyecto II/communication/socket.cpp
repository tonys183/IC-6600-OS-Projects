#include "messageSerializer.h"
#include "socket.h"

#include <arpa/inet.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <charconv>
#include <string_view>
#include <climits>
#include <system_error>
#include <utility>

void Socket::fail(const char* operation, int error) {
    const std::string detail = std::error_code(error, std::generic_category()).message();
    if (error == ETIMEDOUT) {
        throw SocketError(Kind::TIMEOUT, std::string(operation) + ": " + detail);
    }
    if (error == EPIPE || error == ECONNRESET || error == ENOTCONN || error == EBADF) {
        throw SocketError(Kind::CLOSED, std::string(operation) + ": " + detail);
    }
    throw SocketError(Kind::OTHER, std::string(operation) + ": " + detail);
}

Socket::Deadline Socket::deadlineFor(Socket::Timeout timeout) {
    const auto now = Clock::now();
    const auto maximum = std::chrono::duration_cast<Socket::Timeout>(Deadline::max() - now);
    if (timeout.count() <= 0 || timeout > maximum) {
        throw SocketError(Kind::OTHER, "Invalid timeout");
    }
    return now + timeout;
}

// El mismo plazo cubre todas las esperas de una operación.
bool Socket::waitReady(short events, Deadline deadline) const {
    if (fd_ < 0) {
        throw SocketError(Kind::CLOSED, "Socket is closed");
    }
    for (;;) {
        const auto remaining = std::chrono::ceil<Socket::Timeout>(deadline - Clock::now());
        if (remaining.count() <= 0) {
            return false;
        }
        const int ms = static_cast<int>(std::min<Socket::Timeout::rep>(remaining.count(), INT_MAX));
        pollfd entry{fd_, events, 0};
        const int result = ::poll(&entry, 1, ms);
        if (result > 0) {
            if (entry.revents & POLLNVAL) {
                throw SocketError(Kind::CLOSED, "Invalid socket descriptor");
            }
            // Ante cierre o error, la siguiente operación obtiene el detalle.
            return true;
        }
        if (result < 0 && errno != EINTR) {
            fail("poll", errno);
        }
    }
}

int Socket::createFd() {
    int fd = ::socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    if (fd < 0) {
        fail("socket", errno);
    }
    return fd;
}

bool Socket::retryable(int error) {
    return error == EINTR || error == EAGAIN || error == EWOULDBLOCK;
}

void Socket::sendAll(const char* data, std::size_t size, Deadline deadline) {
    while (size > 0) {
        if (!waitReady(POLLOUT, deadline)) {
            throw SocketError(Kind::TIMEOUT, "Operation timed out");
        }
        const ssize_t sent = ::send(fd_, data, size, MSG_NOSIGNAL);
        if (sent < 0) {
            if (retryable(errno)) continue;
            fail("send", errno);
        }
        if (sent == 0) throw SocketError(Kind::OTHER, "Send operation made no progress");
        data += sent;
        size -= static_cast<std::size_t>(sent);
    }
}

void Socket::receiveAll(char* data, std::size_t size, Deadline deadline) {
    while (size > 0) {
        if (!waitReady(POLLIN, deadline)) {
            throw SocketError(Kind::TIMEOUT, "Operation timed out");
        }
        const ssize_t received = ::recv(fd_, data, size, 0);
        if (received < 0) {
            if (retryable(errno)) continue;
            fail("recv", errno);
        }
        if (received == 0) throw SocketError(Kind::CLOSED, "The remote node closed the connection");
        data += received;
        size -= static_cast<std::size_t>(received);
    }
}

Socket::Socket(int fd) : fd_(fd) {}

Socket::~Socket() {
    close();
}

bool Socket::isOpen() const {
    return fd_ >= 0;
}

void Socket::close() {
    if (isOpen()) {
        ::close(std::exchange(fd_, -1));
    }
}

Socket::Socket(Socket&& other) noexcept : fd_(std::exchange(other.fd_, -1)) {}

Socket& Socket::operator=(Socket&& other) noexcept {
    if (this != &other) {
        close();
        fd_ = std::exchange(other.fd_, -1);
    }
    return *this;
}

Socket Socket::listenOn(std::uint16_t port) {
    Socket listener(createFd());
    const int reuse = 1;
    if (::setsockopt(listener.fd_, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) < 0) {
        fail("setsockopt", errno);
    }
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    if (::bind(listener.fd_, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) < 0) {
        fail("bind", errno);
    }
    if (::listen(listener.fd_, SOMAXCONN) < 0) {
        fail("listen", errno);
    }
    return listener;
}

Socket Socket::connectTo(const std::string& ip, std::uint16_t port, Timeout timeout) {
    const auto deadline = deadlineFor(timeout);
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    if (::inet_pton(AF_INET, ip.c_str(), &address.sin_addr) != 1) {
        throw SocketError(Kind::OTHER, "Invalid IPv4 address: " + ip);
    }
    Socket connection(createFd());
    if (::connect(connection.fd_, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) < 0) {
        if (errno != EINPROGRESS && errno != EINTR) fail("connect", errno);
        if (!connection.waitReady(POLLOUT, deadline)) {
            throw SocketError(Kind::TIMEOUT, "Operation timed out");
        }
        int error = 0;
        socklen_t size = sizeof(error);
        if (::getsockopt(connection.fd_, SOL_SOCKET, SO_ERROR, &error, &size) < 0) {
            fail("getsockopt", errno);
        }
        if (error != 0) fail("connect", error);
    }
    return connection;
}

std::optional<Socket> Socket::acceptConnection(Timeout timeout) const {
    const auto deadline = deadlineFor(timeout);
    for (;;) {
        if (!waitReady(POLLIN, deadline)) {
            return std::nullopt;
        }
        const int fd = ::accept4(fd_, nullptr, nullptr, SOCK_NONBLOCK | SOCK_CLOEXEC);
        if (fd >= 0) return Socket(fd);
        if (!retryable(errno) && errno != ECONNABORTED) fail("accept", errno);
    }
}

void Socket::sendFrame(const std::string& data, Timeout timeout) {
    if (data.size() > maxFrameSize) throw SocketError(Kind::OTHER, "Frame exceeds the 1 MiB limit");
    const auto deadline = deadlineFor(timeout);
    const auto length = htonl(static_cast<std::uint32_t>(data.size()));
    try {
        sendAll(reinterpret_cast<const char*>(&length), sizeof(length), deadline);
        sendAll(data.data(), data.size(), deadline);
    } catch (...) {
        close(); // Una trama parcial deja la conexión desincronizada.
        throw;
    }
}

std::string Socket::receiveFrame(Timeout timeout) {
    const auto deadline = deadlineFor(timeout);
    std::uint32_t header = 0;
    try {
        receiveAll(reinterpret_cast<char*>(&header), sizeof(header), deadline);
        const auto length = ntohl(header);
        if (length > maxFrameSize) throw SocketError(Kind::OTHER, "Frame exceeds the 1 MiB limit");
        std::string data(length, '\0');
        receiveAll(data.data(), data.size(), deadline);
        return data;
    } catch (...) {
        close();
        throw;
    }
}

std::string_view Socket::nextField(std::string_view& input) {
    const auto end = input.find('\n');
    if (end == std::string_view::npos) {
        throw SocketError(Kind::OTHER, "Incomplete message header");
    }
    const auto field = input.substr(0, end);
    input.remove_prefix(end + 1);
    return field;
}

void Socket::sendMessage(const Message& message, Timeout timeout) {
    sendFrame(MessageSerializer::serialize(message), timeout);
}

Message Socket::receiveMessage(Timeout timeout) {
    return MessageSerializer::deserialize(receiveFrame(timeout));
}
