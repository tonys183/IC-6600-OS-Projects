#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>
#include "../structs/node.h"
#include "fingerTable.h"
#include "ringMath.h"
#include "routingRpc.h"

struct LookupOptions {

    std::vector<uint64_t> exclude;

    bool verify = false;
};

struct LookupResult {
    bool ok = false;
    std::optional<Node> node;
    uint32_t hops = 0;
    uint32_t messages = 0;
    std::vector<Node> unreachable;
    std::string error;
};

class ChordRouter {
public:
    ChordRouter(RingMath ring, FingerTable& table, RoutingRpc& rpc);

    FindStep localStep(uint64_t id, const std::vector<uint64_t>& excluded = {}) const;

    LookupResult findSuccessor(uint64_t id, const LookupOptions& options = {}) const;

    LookupResult findSuccessorFrom(const Node& start, uint64_t id,
                                   const LookupOptions& options = {}) const;

    LookupResult joinVia(const Node& bootstrap) const;

    bool refreshFinger(int i) const;

    int maxSteps() const { return 4 * ring_.bits() + 8; }

private:
    LookupResult lookup(std::vector<Node> path, uint64_t id, const LookupOptions& options) const;

    RingMath ring_;
    FingerTable& table_;
    RoutingRpc& rpc_;
};
