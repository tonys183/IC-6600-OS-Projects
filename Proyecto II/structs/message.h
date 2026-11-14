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
    ERROR
};

class Message {
public:
    uint64_t messageId;
    Node sender;
    MessageType messageType;
    std::string payload; // datos específicos de cada dato de mensaje (JSON clave=valor)
    uint32_t hops; // cada get ocupa los saltos usados, sección 3.7

    Message(uint64_t messageId, Node sender, MessageType type,
            std::string payload = "", uint32_t hops = 0):
            messageId(messageId), sender(std::move(sender)), messageType(type),
            hops(hops), payload(std::move(payload)) {}
};