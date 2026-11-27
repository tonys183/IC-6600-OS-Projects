#include "keyValueStore.h"

using namespace std;

void KeyValueStore::setOwnership(uint64_t selfId, optional<uint64_t> predecessorId) {
    lock_guard<mutex> lock(mutex_);
    selfId_ = selfId;
    predecessorId_ = predecessorId;
}

KeyValueStore::Role KeyValueStore::roleOfLocked(uint64_t id) const {
    if (!predecessorId_) return Role::PRIMARY;
    return ring_.inRange(id, *predecessorId_, selfId_) ? Role::PRIMARY : Role::REPLICA;
}

bool KeyValueStore::owns(uint64_t id) const {
    lock_guard<mutex> lock(mutex_);
    return roleOfLocked(id) == Role::PRIMARY;
}

KeyValueStore::Role KeyValueStore::roleOf(uint64_t id) const {
    lock_guard<mutex> lock(mutex_);
    return roleOfLocked(id);
}

uint64_t KeyValueStore::putPrimary(const string& key, uint64_t id, const string& value) {
    lock_guard<mutex> lock(mutex_);
    auto it = data_.find(key);
    uint64_t version = (it == data_.end()) ? 1 : it->second.version + 1;
    data_[key] = Entry{value, id, version};
    return version;
}

bool KeyValueStore::putVersioned(const Item& item) {
    lock_guard<mutex> lock(mutex_);
    auto it = data_.find(item.key);
    if (it != data_.end() && it->second.version >= item.version) return false;
    data_[item.key] = Entry{item.value, item.id, item.version};
    return true;
}

optional<string> KeyValueStore::get(const string& key) const {
    lock_guard<mutex> lock(mutex_);
    auto it = data_.find(key);
    if (it == data_.end()) return nullopt;
    return it->second.value;
}

optional<KeyValueStore::Item> KeyValueStore::getItem(const string& key) const {
    lock_guard<mutex> lock(mutex_);
    auto it = data_.find(key);
    if (it == data_.end()) return nullopt;
    return toItem(it->first, it->second);
}

bool KeyValueStore::eraseReplica(const Item& expected) {
    lock_guard<mutex> lock(mutex_);
    auto it = data_.find(expected.key);
    if (it == data_.end() || it->second.version != expected.version ||
        it->second.value != expected.value || roleOfLocked(expected.id) != Role::REPLICA) return false;
    data_.erase(it);
    return true;
}

bool KeyValueStore::erase(const string& key) {
    lock_guard<mutex> lock(mutex_);
    return data_.erase(key) > 0;
}

vector<KeyValueStore::Item> KeyValueStore::itemsIn(uint64_t from, uint64_t to) const {
    lock_guard<mutex> lock(mutex_);
    vector<Item> out;
    for (const auto& kv : data_) {
        if (ring_.inRange(kv.second.id, from, to)) out.push_back(toItem(kv.first, kv.second));
    }
    return out;
}

vector<KeyValueStore::Item> KeyValueStore::takeIn(uint64_t from, uint64_t to) {
    lock_guard<mutex> lock(mutex_);
    vector<Item> out;
    for (auto it = data_.begin(); it != data_.end();) {
        if (ring_.inRange(it->second.id, from, to)) {
            out.push_back(toItem(it->first, it->second));
            it = data_.erase(it);
        } else {
            ++it;
        }
    }
    return out;
}

vector<KeyValueStore::Item> KeyValueStore::items(Role role) const {
    lock_guard<mutex> lock(mutex_);
    vector<Item> out;
    for (const auto& kv : data_) {
        if (roleOfLocked(kv.second.id) == role) out.push_back(toItem(kv.first, kv.second));
    }
    return out;
}

vector<KeyValueStore::Item> KeyValueStore::allItems() const {
    lock_guard<mutex> lock(mutex_);
    vector<Item> out;
    out.reserve(data_.size());
    for (const auto& kv : data_) out.push_back(toItem(kv.first, kv.second));
    return out;
}

size_t KeyValueStore::count(Role role) const {
    lock_guard<mutex> lock(mutex_);
    size_t n = 0;
    for (const auto& kv : data_) {
        if (roleOfLocked(kv.second.id) == role) n++;
    }
    return n;
}

size_t KeyValueStore::size() const {
    lock_guard<mutex> lock(mutex_);
    return data_.size();
}
