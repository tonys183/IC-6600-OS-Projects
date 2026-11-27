// Red Chord simulada en memoria para probar routing y storage sin sockets.
//
// Cada nodo tiene su FingerTable, ChordRouter, KeyValueStore y
// ReplicationManager de verdad; lo unico simulado es el transporte:
// SimNetwork implementa RoutingRpc y StorageRpc llamando directamente a
// los metodos del nodo destino. Un nodo "muerto" simplemente no responde
// (como un timeout).
#pragma once
#include "../../routing/chordRouter.h"
#include "../../routing/fingerTable.h"
#include "../../routing/hash.h"
#include "../../routing/ringMath.h"
#include "../../routing/routingRpc.h"
#include "../../storage/keyValueStore.h"
#include "../../storage/replicationManager.h"
#include "../../storage/storageRpc.h"

#include <algorithm>
#include <atomic>
#include <map>
#include <memory>
#include <stdexcept>
#include <vector>

class SimNetwork : public RoutingRpc, public StorageRpc {
public:
    struct Peer {
        Peer(RingMath ring, Hash hash, Node self, std::size_t r, int k, SimNetwork& net)
            : table(ring, std::move(self), r), router(ring, table, net), store(ring),
              replication(hash, store, table, router, net, k) {}
        FingerTable table;
        ChordRouter router;
        KeyValueStore store;
        ReplicationManager replication;
        std::atomic<bool> alive{true};
    };

    SimNetwork(int m, std::size_t successorListSize, int k = 3)
        : ring_(m), hash_(m), r_(successorListSize), k_(k) {}

    const Hash& hash() const { return hash_; }

    const RingMath& ring() const { return ring_; }

    // Agrega un nodo con id = hash(ip:puerto), como en el sistema real.
    Peer& addByPort(uint16_t port) {
        return add(Node(hash_.nodeId("127.0.0.1", port), "127.0.0.1", port));
    }

    Peer& add(const Node& node) {
        if (peers_.count(node.id)) throw std::runtime_error("duplicate id in simulation");
        auto& slot = peers_[node.id];
        slot = std::make_unique<Peer>(ring_, hash_, node, r_, k_, *this);
        return *slot;
    }

    Peer& peer(uint64_t id) { return *peers_.at(id); }
    void kill(uint64_t id) { peers_.at(id)->alive = false; }

    std::vector<uint64_t> aliveIds() const {
        std::vector<uint64_t> ids;
        for (const auto& kv : peers_) {
            if (kv.second->alive) ids.push_back(kv.first); // map: ya ordenados
        }
        return ids;
    }

    // Responsable real de `key` entre los nodos vivos (vista global, solo
    // para verificar).
    uint64_t trueSuccessor(uint64_t key) const {
        auto ids = aliveIds();
        auto it = std::lower_bound(ids.begin(), ids.end(), key);
        return it == ids.end() ? ids.front() : *it;
    }

    // Deja todas las tablas como quedarian tras converger stabilize y
    // fix_fingers con los nodos vivos actuales.
    void convergeAll() {
        auto ids = aliveIds();
        for (uint64_t id : ids) {
            FingerTable& t = peer(id).table;
            for (int i = 0; i < ring_.bits(); i++) {
                t.setFinger(i, peer(trueSuccessor(t.start(i))).table.self());
            }
            std::vector<Node> succ;
            auto it = std::upper_bound(ids.begin(), ids.end(), id);
            for (std::size_t n = 0; n < r_ && n + 1 < ids.size(); n++) {
                if (it == ids.end()) it = ids.begin();
                succ.push_back(peer(*it++).table.self());
            }
            t.setSuccessors(succ);
            auto pos = std::lower_bound(ids.begin(), ids.end(), id);
            uint64_t pred = pos == ids.begin() ? ids.back() : *(pos - 1);
            t.setPredecessor(peer(pred).table.self());
        }
        // Lo que haria ring_maintenance al ver el predecesor nuevo.
        for (uint64_t id : ids) {
            Peer& p = peer(id);
            p.replication.onPredecessorChanged(p.table.predecessor());
        }
    }

    // stabilize + fix_fingers convergidos y una ronda de maintain().
    void repair() {
        convergeAll();
        for (uint64_t id : aliveIds()) peer(id).replication.maintain();
    }

    // --- RoutingRpc ---
    std::optional<FindStep> findSuccessorStep(const Node& target, uint64_t id,
                                              const std::vector<uint64_t>& excluded) override {
        rpcCalls++;
        auto it = peers_.find(target.id);
        if (it == peers_.end() || !it->second->alive) return std::nullopt;
        return it->second->router.localStep(id, excluded);
    }

    bool ping(const Node& target) override {
        rpcCalls++;
        auto it = peers_.find(target.id);
        return it != peers_.end() && it->second->alive;
    }

    // --- StorageRpc ---
    std::optional<PutReply> put(const Node& target, const std::string& key,
                                const std::string& value) override {
        Peer* p = reachable(target);
        if (!p) return std::nullopt;
        return p->replication.handlePut(key, value);
    }

    std::optional<GetReply> get(const Node& target, const std::string& key) override {
        Peer* p = reachable(target);
        if (!p) return std::nullopt;
        return p->replication.handleGet(key);
    }

    bool replicate(const Node& target, const std::vector<KeyValueStore::Item>& items) override {
        Peer* p = reachable(target);
        if (!p) return false;
        p->replication.handleReplicate(items);
        return true;
    }

    bool transfer(const Node& target, const std::vector<KeyValueStore::Item>& items) override {
        Peer* p = reachable(target);
        if (!p) return false;
        p->replication.handleTransfer(items);
        return true;
    }

    std::atomic<uint64_t> rpcCalls{0};

private:
    Peer* reachable(const Node& target) {
        rpcCalls++;
        auto it = peers_.find(target.id);
        if (it == peers_.end() || !it->second->alive) return nullptr;
        return it->second.get();
    }

    RingMath ring_;
    Hash hash_;
    std::size_t r_;
    int k_;
    std::map<uint64_t, std::unique_ptr<Peer>> peers_;
};
