#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>
#include "../structs/node.h"

namespace dht {

class RpcClient {
public:
    RpcClient(Node self, std::chrono::milliseconds timeout, int retries);
    bool ping(const Node& destination);

private:
    Node self_;
    std::chrono::milliseconds timeout_;
    int retries_;
    std::atomic<std::uint64_t> nextId_{1};
};

}