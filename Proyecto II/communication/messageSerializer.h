#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include "../structs/message.h"

class MessageSerializer {
public:

    static std::string serialize(const Message& message);
    static Message deserialize(const std::string& data);

private:
    static constexpr std::uint32_t maxFrameSize = 1024 * 1024;
    static std::string_view nextField(std::string_view& input);
    
    template<typename Number>
    static Number readNumber(std::string_view& input);

    static void checkType(int type);
    static void checkIp(const std::string& ip);
};