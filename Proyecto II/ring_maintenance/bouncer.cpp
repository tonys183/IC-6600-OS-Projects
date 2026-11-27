#include "bouncer.h"
#include <utility>

using namespace std;

Bouncer::Bouncer(RingState& state, BouncerCommunication communication): state_(state), communication_(move(communication)) {}

JoinResult Bouncer::join(const string& ip, uint16_t port) {
    auto stateBefore = state_.snapshot();
    if (stateBefore.successor != stateBefore.self || stateBefore.predecessor) return JoinResult::ALREADY_IN_RING;

    // TODO: conectar findSuccessor y notify con routing/communication
    auto successor = communication_.findSuccessor(ip, port, stateBefore.self.id);
    if (!successor) return JoinResult::QUERY_FAILED;
    if (successor->id == stateBefore.self.id) return JoinResult::ID_CONFLICT;

    if (!state_.updateNeighborWithVersion(stateBefore.version, *successor, Neighbor::SUCCESSOR)) return JoinResult::STATE_CHANGED;

    // TODO: inicializar los dedos con el nodo de entrada
    if (!communication_.notify(*successor, stateBefore.self)) return JoinResult::NOTIFY_FAILED;

    // TODO: solicitar claves que son del nodo nuevo
    return JoinResult::JOINED;
}
