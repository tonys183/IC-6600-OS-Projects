#pragma once
#include <functional>
#include <optional>
#include "ringState.h"

struct PredecessorReply {
    bool ok = false;
    std::optional<Node> predecessor;
};

struct StabilizerCommunication {
    std::function<PredecessorReply(const Node&)> getPredecessor;
    std::function<bool(const Node& destination, const Node& sender)> notify;
};

enum class StabilizeResult {
    ALONE,
    QUERY_FAILED,
    STATE_CHANGED,
    NOTIFY_FAILED,
    STABILIZED
};

class Stabilizer {
public:
    explicit Stabilizer(RingState& state, StabilizerCommunication communication);
    StabilizeResult stabilize();
    bool notify(const Node& candidate);

private:
    static bool inRange(uint64_t id, uint64_t from, uint64_t to);
    RingState& state_;
    StabilizerCommunication communication_;
};
