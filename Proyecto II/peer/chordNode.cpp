#include "chordNode.h"
#include <utility>

using namespace std;

ChordNode::ChordNode(Node self, Hash hash, unique_ptr<KeyValueStore> store):
self_(move(self)), hash_(hash), store_(move(store)) {}

void ChordNode::start() {
    if (status_.load() != NodeStatus::OFFLINE) return;
    status_.store(NodeStatus::STARTING);
    // abrir el socket, registrar handlers, lanzar hilos.
    status_.store(NodeStatus::ACTIVE);
}

void ChordNode::stop() {
    if (status_.load() == NodeStatus::OFFLINE) return;
    status_.store(NodeStatus::LEAVING);
    // parar hilos y cerrar el socket.
    status_.store(NodeStatus::OFFLINE);
}

PutResult ChordNode::put(string& key, string& value) {
    PutResult result;
    if (status_.load() != NodeStatus::ACTIVE) {
        result.error = "unavailable node";
        return result;
    }
    uint64_t id = hash_.id(key);
    // H3 en adelante: owner = router.findSuccessor(id); si no soy yo, PUT por red.
    store_->put(key, id, value, KeyValueStore::Role::PRIMARY);
    result.ok = true;
    result.owner = self_;
    return result;
}

GetResult ChordNode::get(string& key) {
    GetResult result;
    if (status_.load() != NodeStatus::ACTIVE) {
        result.error = "unavailable node";
        return result;
    }
    auto value = store_->get(key);
    if (!value) {
        result.error = "nonexistent key";
        return result;
    }
    result.found = true;
    result.value = *value;
    result.givenBy = self_;
    return result;
}

// pendiente: resto de métodos

StatusInfo ChordNode::statusInfo() {
    return StatusInfo{
        self_,
        status_.load(),
        self_,
        nullopt,
        store_->count(KeyValueStore::Role::PRIMARY),
        store_->count(KeyValueStore::Role::REPLICA)
    };
}