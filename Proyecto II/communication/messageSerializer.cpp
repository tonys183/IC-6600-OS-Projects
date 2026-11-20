#include "messageSerializer.h"
#include "socketError.h"
#include <arpa/inet.h>
#include <charconv>
std::string_view MessageSerializer::nextField(std::string_view& input) {
    const auto end = input.find('\n');
    if (end == std::string_view::npos) {
        throw SocketError(Kind::OTHER, "Incomplete message header");
    }
    const auto field = input.substr(0, end);
    input.remove_prefix(end + 1);
    return field;
}

template<typename Number>
Number MessageSerializer::readNumber(std::string_view& input) {
    const auto field = nextField(input);
    Number value{};
    const char* end = field.data() + field.size();
    const auto result = std::from_chars(field.data(), end, value);
    if (result.ec != std::errc{} || result.ptr != end) {
        throw SocketError(Kind::OTHER, "Invalid numeric field in message");
    }
    return value;
}

void MessageSerializer::checkType(int type) {
    if (type < static_cast<int>(MessageType::JOIN) ||
        type > static_cast<int>(MessageType::ERROR)) {
        throw SocketError(Kind::OTHER, "Unknown message type");
    }
}

void MessageSerializer::checkIp(const std::string& ip) {
    in_addr address{};
    if (ip.find('\0') != std::string::npos || ::inet_pton(AF_INET, ip.c_str(), &address) != 1) {
        throw SocketError(Kind::OTHER, "Invalid sender IPv4 address");
    }
}

std::string MessageSerializer::serialize(const Message& message) {
    const int type = static_cast<int>(message.messageType);
    checkType(type);
    checkIp(message.sender.ip);
    std::string header = std::to_string(message.messageId) + "\n"
                       + std::to_string(message.sender.id) + "\n"
                       + message.sender.ip + "\n"
                       + std::to_string(message.sender.port) + "\n"
                       + std::to_string(type) + "\n"
                       + std::to_string(message.hops) + "\n";
    if (message.payload.size() > maxFrameSize - header.size()) {
        throw SocketError(Kind::OTHER, "Frame exceeds the 1 MiB limit");
    }
    header.append(message.payload);
    return header;
}

Message MessageSerializer::deserialize(const std::string& frame) {
    std::string_view input(frame);
    const auto id = readNumber<std::uint64_t>(input);
    const auto senderId = readNumber<std::uint64_t>(input);
    const std::string ip(nextField(input));
    checkIp(ip);
    const auto port = readNumber<std::uint16_t>(input);
    const auto type = readNumber<int>(input);
    checkType(type);
    const auto hops = readNumber<std::uint32_t>(input);
    return Message(id, Node(senderId, ip, port), static_cast<MessageType>(type),
                   std::string(input), hops);
}
