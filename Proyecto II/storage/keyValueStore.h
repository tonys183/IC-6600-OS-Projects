// Almacen local de pares clave-valor de este nodo
#pragma once
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>
#include "ringMath.h"

class KeyValueStore {
public:
    enum class Role { PRIMARY, REPLICA };

    struct Item {
        std::string key;
        uint64_t id;
        std::string value;
        Role role;
    };

    KeyValueStore(RingMath ring) : ring_(ring) {}

    void put(std::string& key, uint64_t id,
             std::string& value, Role role);

    std::optional<std::string> get(std::string& key);
    bool erase(std::string& key);
    std::vector<Item> itemsIn(uint64_t from, uint64_t to);
    std::vector<Item> takeIn(uint64_t from, uint64_t to);
    void promote(uint64_t from, uint64_t to);
    std::size_t count(Role role);

private:
    struct Entry {
        std::string value;
        uint64_t id;
        Role role;
    };

    RingMath ring_;
    mutable std::mutex mutex_;
    std::unordered_map<std::string, Entry> data_;
};