#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>
#include "../structs/node.h"
#include "keyValueStore.h"

struct PutReply {
    bool ok = false;
    uint64_t version = 0;
    std::vector<Node> replicas;
    std::string error;
};

struct GetReply {
    bool found = false;
    std::string value;
    uint64_t version = 0;
};

class StorageRpc {
public:
    virtual ~StorageRpc() = default;

    virtual std::optional<PutReply> put(const Node& target, const std::string& key,
                                        const std::string& value) = 0;
    virtual std::optional<GetReply> get(const Node& target, const std::string& key) = 0;
    virtual bool replicate(const Node& target, const std::vector<KeyValueStore::Item>& items) = 0;
    virtual bool transfer(const Node& target, const std::vector<KeyValueStore::Item>& items) = 0;
};
