#pragma once
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>
#include "../routing/ringMath.h"

class KeyValueStore {
public:
    enum class Role { PRIMARY, REPLICA };

    struct Item {
        std::string key;
        uint64_t id;
        std::string value;
        uint64_t version;
    };

    explicit KeyValueStore(RingMath ring) : ring_(ring) {}

    void setOwnership(uint64_t selfId, std::optional<uint64_t> predecessorId);
    bool owns(uint64_t id) const;
    Role roleOf(uint64_t id) const;

    uint64_t putPrimary(const std::string& key, uint64_t id, const std::string& value);

    bool putVersioned(const Item& item);

    std::optional<std::string> get(const std::string& key) const;
    std::optional<Item> getItem(const std::string& key) const;
    bool eraseReplica(const Item& expected);
    bool erase(const std::string& key);

    std::vector<Item> itemsIn(uint64_t from, uint64_t to) const;
    std::vector<Item> takeIn(uint64_t from, uint64_t to);

    std::vector<Item> items(Role role) const;
    std::vector<Item> allItems() const;
    std::size_t count(Role role) const;
    std::size_t size() const;

private:
    struct Entry {
        std::string value;
        uint64_t id;
        uint64_t version;
    };

    static Item toItem(const std::string& key, const Entry& entry) {
        return Item{key, entry.id, entry.value, entry.version};
    }

    Role roleOfLocked(uint64_t id) const;

    RingMath ring_;
    mutable std::mutex mutex_;
    std::unordered_map<std::string, Entry> data_;
    uint64_t selfId_ = 0;
    std::optional<uint64_t> predecessorId_;
};
