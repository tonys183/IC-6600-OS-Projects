#pragma once

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include "../structs/message.h"
#include "../structs/kind.h"
#include "socketError.h"

class Socket {
public:
    using Timeout = std::chrono::milliseconds;
    
    static Socket listenOn(std::uint16_t port);
    static Socket connectTo(const std::string& ip, std::uint16_t port, Timeout timeout);

    std::optional<Socket> acceptConnection(Timeout timeout) const;

    // Lanzan SocketError / SocketTimeout (red) o ProtocolError (datos invalidos).
    void sendMessage(const Message& message, Timeout timeout);
    Message receiveMessage(Timeout timeout);

    bool isOpen() const;
    void close();

    ~Socket();
    Socket(const Socket&) = delete;
    Socket& operator=(const Socket&) = delete;
    Socket(Socket&& other) noexcept;
    Socket& operator=(Socket&& other) noexcept;

private:
    using Clock = std::chrono::steady_clock;
    using Deadline = Clock::time_point;
    static constexpr std::uint32_t maxFrameSize = 1024 * 1024;

    explicit Socket(int fd);
    int fd_;

    bool waitReady(short events, Deadline deadline) const;
    void sendAll(const char* data, std::size_t size, Deadline deadline);
    void receiveAll(char* data, std::size_t size, Deadline deadline);
    void sendFrame(const std::string& data, Timeout timeout);
    std::string receiveFrame(Timeout timeout);

    static int createFd();
    static Deadline deadlineFor(Timeout timeout);
    static bool retryable(int error);
    static void fail(const char* operation, int error);

    static std::string_view nextField(std::string_view& input);
    template<typename Number>
    static Number readNumber(std::string_view& input);

    

};