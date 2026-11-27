#include "stabilizer.h"
#include <utility>
using namespace std;

Stabilizer::Stabilizer(RingState& state, StabilizerCommunication communication): state_(state), communication_(move(communication)) {}

bool Stabilizer::inRange(uint64_t id, uint64_t from, uint64_t to) {
    if (from == to) return id != from;
    if (from < to) return from < id && id < to;
    return id > from || id < to;
}

StabilizeResult Stabilizer::stabilize() {
    auto stateBefore = state_.snapshot();
    const bool selfSuccessor = stateBefore.successor == stateBefore.self;
    if (selfSuccessor && !stateBefore.predecessor) return StabilizeResult::ALONE;

    PredecessorReply reply = selfSuccessor ? PredecessorReply{true, stateBefore.predecessor}: communication_.getPredecessor(stateBefore.successor);
    if (!reply.ok) return StabilizeResult::QUERY_FAILED;

    Node destination = stateBefore.successor;
    if (reply.predecessor && inRange(reply.predecessor->id, stateBefore.self.id, stateBefore.successor.id)) {
        destination = *reply.predecessor;
    }
    if (!state_.updateNeighborWithVersion(stateBefore.version, destination, Neighbor::SUCCESSOR)) return StabilizeResult::STATE_CHANGED;

    if (!communication_.notify(destination, stateBefore.self)) return StabilizeResult::NOTIFY_FAILED;
    return StabilizeResult::STABILIZED;
}

bool Stabilizer::notify(const Node& candidate) {
    while (1) {
        auto stateBefore = state_.snapshot();
        if (candidate.id == stateBefore.self.id) return false;
        if (stateBefore.predecessor && !inRange(candidate.id, stateBefore.predecessor->id, stateBefore.self.id)) return false;
        if (state_.updateNeighborWithVersion(stateBefore.version, candidate, Neighbor::PREDECESSOR)) break;
    }

    // TODO: falta coordinar transferencia y replicas afuera del mutex
    return true;
}
