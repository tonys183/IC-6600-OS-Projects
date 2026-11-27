#pragma once
#include <functional>
#include <optional>
#include <string>
#include "ringState.h"

struct BouncerCommunication {
    std::function<std::optional<Node>(const std::string& ip, uint16_t port, uint64_t id)> findSuccessor;
    std::function<bool(const Node& destination, const Node& sender)> notify;
};

enum class JoinResult {
    ALREADY_IN_RING,
    QUERY_FAILED,
    ID_CONFLICT,
    STATE_CHANGED,
    NOTIFY_FAILED,
    JOINED
};

class Bouncer {
public:
    explicit Bouncer(RingState& state, BouncerCommunication communication);
    JoinResult join(const std::string& ip, uint16_t port);

private:
    RingState& state_;
    BouncerCommunication communication_;
};
