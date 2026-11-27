#pragma once
#include <functional>
#include <optional>
#include "ringState.h"

struct FingerFixerRouting {
    std::function<std::optional<Node>(uint64_t id)> findSuccessor;
    std::function<void(int index, const Node& node)> updateFinger;
};

enum class FixFingerResult {
    QUERY_FAILED,
    STATE_CHANGED,
    UPDATED
};

class FingerFixer {
public:
    explicit FingerFixer(RingState& state, int bits, FingerFixerRouting routing);
    FixFingerResult fixFinger();

private:
    RingState& state_;
    int bits_;
    int nextFinger_ = 0;
    FingerFixerRouting routing_;
};
