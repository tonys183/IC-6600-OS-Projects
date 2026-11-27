#pragma once
#include <string>
#include <cstdint>

class Node {
public:
    uint64_t id;
    std::string ip;
    uint16_t port;

    Node(uint64_t id, std::string ip, uint16_t port):
    id(id), ip(std::move(ip)), port(port) {}

    bool operator==(const Node& other) const {
        return id == other.id && ip == other.ip && port == other.port;
    }

    bool operator!=(const Node& other) const {
        return !(*this == other);
    }

    std::string address() const {
        return ip + ":" + std::to_string(port);
    }
};
