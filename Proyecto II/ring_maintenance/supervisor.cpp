#include "supervisor.h"
#include "../communication/RpcClient.h"
#include <algorithm>
#include <utility>

using namespace std;

Supervisor::Supervisor(RingState& state, int failureThreshold, SupervisorCommunication communication, SupervisorRouting routing): 
            state_(state), failureThreshold_(failureThreshold),
            communication_(move(communication)), routing_(move(routing)) {}

Supervisor::Supervisor(RingState& state, int failureThreshold, dht::RpcClient& rpcClient, SupervisorRouting routing): 
            Supervisor(state, failureThreshold, SupervisorCommunication{[&rpcClient](const Node& node) { return rpcClient.ping(node); }}, move(routing)) {}

SupervisorResult Supervisor::checkNeighbor(Neighbor neighbor) {
    auto stateBefore = state_.snapshot();
    const bool isSuccessor = neighbor == Neighbor::SUCCESSOR;
    auto target = isSuccessor ? optional<Node>{stateBefore.successor} : stateBefore.predecessor;
    auto& tracker = isSuccessor ? successorTracker_ : predecessorTracker_;

    if (!target || *target == stateBefore.self) {
        tracker = {};
        return SupervisorResult::HEALTHY;
    }
    if (!tracker.node || *tracker.node != *target) tracker = {*target, 0};

    bool isAlive = communication_.ping(*target);
    if (state_.snapshot().version != stateBefore.version) return SupervisorResult::STATE_CHANGED;
    if (isAlive) {
        tracker.failures = 0;
        return SupervisorResult::HEALTHY;
    }

    if (tracker.failures < failureThreshold_) tracker.failures++;
    if (tracker.failures < failureThreshold_) return SupervisorResult::SUSPECTED;
    if (isSuccessor) {
        auto result = replaceSuccessor(stateBefore);
        if (result == SupervisorResult::SUCCESSOR_REPLACED) tracker = {};
        return result;
    }

    if (!state_.clearPredecessor(*target)) return SupervisorResult::STATE_CHANGED;
    tracker = {};
    
    // TODO: coordinar con storage las claves y replicas
    return SupervisorResult::PREDECESSOR_REMOVED;
}

SupervisorResult Supervisor::replaceSuccessor(const RingState::Snapshot& stateBefore) {
    // TODO: conectar knownNodes con routing
    auto candidates = routing_.knownNodes();
    if (stateBefore.predecessor) candidates.push_back(*stateBefore.predecessor);
    sort(candidates.begin(), candidates.end(), [&](const Node& a, const Node& b) {
        return a.id - stateBefore.self.id < b.id - stateBefore.self.id;
    });
    candidates.erase(unique(candidates.begin(), candidates.end()), candidates.end());

    for (const auto& candidate : candidates) {
        if (candidate.id == stateBefore.self.id || candidate.id == stateBefore.successor.id) continue;
        if (!communication_.ping(candidate)) continue;
        if (!state_.updateNeighborWithVersion(stateBefore.version, candidate, Neighbor::SUCCESSOR)) return SupervisorResult::STATE_CHANGED;

        // TODO: coordinar con storage las replicas
        return SupervisorResult::SUCCESSOR_REPLACED;
    }

    if (state_.snapshot().version != stateBefore.version) return SupervisorResult::STATE_CHANGED;
    return SupervisorResult::NO_LIVE_SUCCESSOR;
}
