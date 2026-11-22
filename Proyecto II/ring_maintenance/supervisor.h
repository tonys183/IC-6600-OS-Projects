#pragma once
#include <functional>
#include <optional>
#include <vector>
#include "ringState.h"

namespace dht {
    class RpcClient;
}

struct SupervisorCommunication {
    std::function<bool(const Node& node)> ping;
};

struct SupervisorRouting {
    std::function<std::vector<Node>()> knownNodes;
};

enum class SupervisorResult {
    HEALTHY,
    SUSPECTED,
    SUCCESSOR_REPLACED,
    PREDECESSOR_REMOVED,
    NO_LIVE_SUCCESSOR,
    STATE_CHANGED
};

class Supervisor {
public:
    explicit Supervisor(RingState& state, int failureThreshold, SupervisorCommunication communication, SupervisorRouting routing);
    explicit Supervisor(RingState& state, int failureThreshold, dht::RpcClient& rpcClient, SupervisorRouting routing);
    SupervisorResult checkNeighbor(Neighbor neighbor);

private:
    struct FailureTracker {
        std::optional<Node> node;
        int failures = 0;
    };

    SupervisorResult replaceSuccessor(const RingState::Snapshot& stateBefore);
    RingState& state_;
    int failureThreshold_;
    SupervisorCommunication communication_;
    SupervisorRouting routing_;
    FailureTracker successorTracker_;
    FailureTracker predecessorTracker_;
};
