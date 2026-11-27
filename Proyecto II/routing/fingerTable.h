#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>
#include <shared_mutex>
#include <vector>
#include "../structs/node.h"
#include "ringMath.h"

class FingerTable {
public:
    struct Entry {
        int index;
        uint64_t start;
        std::optional<Node> node;
    };

    FingerTable(RingMath ring, Node self, std::size_t successorListSize);

    const Node& self() const { return self_; }
    int size() const { return ring_.bits(); }
    std::size_t successorListCapacity() const { return successorListSize_; }

    uint64_t start(int i) const;
    std::optional<Node> finger(int i) const;
    void setFinger(int i, const Node& node);
    void clearFinger(int i);
    std::size_t validFingerCount() const;
    std::vector<Entry> snapshot() const;

    Node successor() const;
    std::vector<Node> successors() const;

    void setSuccessor(const Node& node);

    void setSuccessors(const std::vector<Node>& nodes);

    std::optional<Node> predecessor() const;
    void setPredecessor(const std::optional<Node>& node);

    bool removeNode(const Node& node);

    Node closestPrecedingNode(uint64_t id, const std::vector<uint64_t>& excluded = {}) const;

    Node nearestSuccessor(const std::vector<uint64_t>& excluded = {}) const;

private:
    void checkIndex(int i) const;

    void normalizeSuccessorsLocked(const std::vector<Node>& nodes);
    void syncFirstFingerLocked();

    RingMath ring_;
    Node self_;
    std::size_t successorListSize_;

    mutable std::shared_mutex mutex_;
    std::vector<std::optional<Node>> fingers_;
    std::vector<Node> successors_;
    std::optional<Node> predecessor_;
};
