#pragma once
#include <cstdint>
#include <optional>
#include <vector>
#include "../structs/node.h"

struct FindStep {
    bool done;

    Node node;
};

class RoutingRpc {
public:
    virtual ~RoutingRpc() = default;

    virtual std::optional<FindStep> findSuccessorStep(const Node& target, uint64_t id,
                                                      const std::vector<uint64_t>& excluded) = 0;

    virtual bool ping(const Node& target) = 0;
};
