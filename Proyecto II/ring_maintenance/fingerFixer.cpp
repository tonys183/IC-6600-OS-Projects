#include "fingerFixer.h"
#include <utility>

using namespace std;

FingerFixer::FingerFixer(RingState& state, int bits, FingerFixerRouting routing): state_(state), bits_(bits), routing_(move(routing)) {}

FixFingerResult FingerFixer::fixFinger() {
    auto stateBefore = state_.snapshot();
    int index = nextFinger_;
    nextFinger_ = (nextFinger_ + 1) % bits_;

    uint64_t start = stateBefore.self.id + (uint64_t{1} << index);
    if (bits_ < 64) start &= (uint64_t{1} << bits_) - 1;

    // TODO: conectar findSuccessor con el router
    auto successor = routing_.findSuccessor(start);
    if (!successor) return FixFingerResult::QUERY_FAILED;
    if (state_.snapshot().version != stateBefore.version) return FixFingerResult::STATE_CHANGED;

    // TODO: conectar updateFinger con la tabla de dedos
    routing_.updateFinger(index, *successor);
    return FixFingerResult::UPDATED;
}
