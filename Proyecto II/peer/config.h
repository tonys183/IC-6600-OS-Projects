#pragma once
#include <chrono>
#include <memory>
#include <string>

class ChordNode;

struct Settings {

    int m = 8;
    int k = 3;

    std::chrono::milliseconds stabilizeInterval{500};
    std::chrono::milliseconds fixFingersInterval{300};
    std::chrono::milliseconds pingInterval{1000};
    int failureThreshold = 3;

    std::chrono::milliseconds rpcTimeout{1000};
    int rpcRetries = 3;
};

class Config {
public:
    const Settings settings_;
    Config(Settings s): settings_(std::move(s)) {}

    const Settings& settings() const {
        return settings_;
    }

    std::unique_ptr<ChordNode> buildNode(std::string ip, uint16_t port);
};
