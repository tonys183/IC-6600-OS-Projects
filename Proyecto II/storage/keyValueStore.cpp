#include "keyValueStore.h"
#include <mutex>

using namespace std;

void KeyValueStore::put(string& key, uint64_t id,
                        string& value, Role role) {
    lock_guard<mutex> lock(mutex_);
    data_[key] = Entry{value, id, role};
}

optional<string> KeyValueStore::get(string& key) {
    lock_guard<mutex> lock(mutex_);
    auto it = data_.find(key);
    if (it == data_.end()) return nullopt;
    return it->second.value;
}

bool KeyValueStore::erase(string& key) {
    lock_guard<mutex> lock(mutex_);
    return data_.erase(key) > 0;
}

vector<KeyValueStore::Item> KeyValueStore::itemsIn(uint64_t from, uint64_t to) {
    lock_guard<mutex> lock(mutex_);
    vector<Item> out;
    for (auto& kv : data_) {
        Entry& entry = kv.second;
        Item item = {kv.first, entry.id, entry.value, entry.role};
        if (ring_.inRange(entry.id, from, to)) out.push_back(item);
    }
    return out;
}

vector<KeyValueStore::Item> KeyValueStore::takeIn(uint64_t from, uint64_t to) {
    lock_guard<mutex> lock(mutex_);
    vector<Item> out;
    for (auto it = data_.begin(); it != data_.end();) {
        Entry& entry = it->second;
        if (ring_.inRange(entry.id, from, to)) {
            Item item = {it->first, entry.id, entry.value, entry.role};
            out.push_back(item);
            it = data_.erase(it); // devuelve el siguiente iterador
        } else {
            it++;
        }
    }
    return out;
}

void KeyValueStore::promote(uint64_t from, uint64_t to) {
    lock_guard<mutex> lock(mutex_);
    for (auto& kv : data_) {
        Entry& entry = kv.second;
        if (entry.role == Role::REPLICA && ring_.inRange(entry.id, from, to)) {
            entry.role = Role::PRIMARY;
        }
    }
}

size_t KeyValueStore::count(Role role) {
    lock_guard<mutex> lock(mutex_);
    size_t n = 0;
    for (auto& kv : data_) {
        if (kv.second.role == role) n++;
    }
    return n;
}