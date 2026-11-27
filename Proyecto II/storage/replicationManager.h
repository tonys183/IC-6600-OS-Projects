#pragma once
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <vector>
#include "../routing/chordRouter.h"
#include "../routing/fingerTable.h"
#include "../routing/hash.h"
#include "../structs/node.h"
#include "keyValueStore.h"
#include "storageRpc.h"

struct PutOutcome {
    bool ok = false;
    std::optional<Node> owner;
    std::vector<Node> replicas;
    uint32_t hops = 0;
    uint32_t messages = 0;
    std::string error;
};

struct GetOutcome {
    bool found = false;
    std::string value;
    std::optional<Node> givenBy;
    bool fromReplica = false;
    uint32_t hops = 0;
    uint32_t messages = 0;
    std::string error;
};

struct ReplicaInfo {
    std::size_t primaryKeys = 0;
    std::size_t replicaKeys = 0;
    int k = 0;
    std::vector<Node> holders;
};

class ReplicationManager {
public:

    ReplicationManager(Hash hash, KeyValueStore& store, FingerTable& table,
                       ChordRouter& router, StorageRpc& rpc, int k,
                       int fullSyncEvery = 10);

    PutOutcome put(const std::string& key, const std::string& value);
    GetOutcome get(const std::string& key);

    PutReply handlePut(const std::string& key, const std::string& value);
    GetReply handleGet(const std::string& key) const;
    void handleReplicate(const std::vector<KeyValueStore::Item>& items);
    void handleTransfer(const std::vector<KeyValueStore::Item>& items);

    void onPredecessorChanged(const std::optional<Node>& newPredecessor);
    void maintain();

    bool leave();

    ReplicaInfo replicaInfo() const;
    int k() const { return k_; }

private:
    std::vector<Node> replicaTargets() const;
    std::vector<Node> replicateTo(const std::vector<Node>& targets,
                                  const std::vector<KeyValueStore::Item>& items);
    void pushPrimaries(bool force);

    Hash hash_;
    KeyValueStore& store_;
    FingerTable& table_;
    ChordRouter& router_;
    StorageRpc& rpc_;
    int k_;
    int fullSyncEvery_;

    std::mutex ringEventMutex_;

    mutable std::mutex stateMutex_;
    std::optional<Node> lastPredecessor_;
    std::vector<Node> holders_;
    int cycle_ = 0;
};
