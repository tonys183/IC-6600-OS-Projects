#pragma once
#include <cstdint>
#include <mutex>
#include <optional>
#include <utility>
#include "../structs/node.h"

enum class Neighbor {
    SUCCESSOR,
    PREDECESSOR
};

class RingState {
public:
    struct Snapshot {
        Node self;
        Node successor;
        std::optional<Node> predecessor;
        uint64_t version;
    };

    explicit RingState(Node self): self_(std::move(self)), successor_(self_) {}

    Snapshot snapshot() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return {self_, successor_, predecessor_, version_};
    }

    void setSuccessor(const Node& successor) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (successor_ != successor) {
            successor_ = successor;
            version_++;
        }
    }

    bool updateNeighborWithVersion(uint64_t expectedVersion, const Node& node, Neighbor neighbor) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (version_ != expectedVersion) return false;

        const bool isSuccessor = neighbor == Neighbor::SUCCESSOR;
        bool changed = isSuccessor ? successor_ != node: !predecessor_ || *predecessor_ != node;
        if (changed) {
            if (isSuccessor) successor_ = node;
            else predecessor_ = node;
            version_++;
        }
        return true;
    }

    bool clearPredecessor(const Node& expected) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!predecessor_ || *predecessor_ != expected) return false;
        predecessor_.reset();
        version_++;
        return true;
    }

private:
    const Node self_;
    Node successor_;
    std::optional<Node> predecessor_;
    uint64_t version_ = 0;
    mutable std::mutex mutex_;
};
