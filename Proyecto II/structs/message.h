#pragma once
#include <string>
#include <cstdint>
#include "node.h"

enum class MessageType {
    JOIN,
    LEAVE,
    FIND_SUCCESSOR,
    SUCCESSOR_REPLY,
    GET_PREDECESSOR,
    PREDECESSOR_REPLY,
    NOTIFY,
    PING,
    PONG,
    PUT,
    GET,
    REPLICATE,
    TRANSFER,
    ACK,
    VALUE,
    RECONCILE,
    ERROR
};

class Message {
public:
    uint64_t messageId;
    Node sender;
    MessageType messageType;
    std::string payload;
    uint32_t hops;

    Message(uint64_t messageId, Node sender, MessageType type,
            std::string payload = "", uint32_t hops = 0):
            messageId(messageId), sender(std::move(sender)), messageType(type),
            payload(std::move(payload)), hops(hops) {}
};
