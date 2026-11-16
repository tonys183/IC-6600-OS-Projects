#pragma once
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include "../routing/hash.h"
#include "../storage/keyValueStore.h"
#include "../structs/node.h"
#include "../structs/nodeStatus.h"

// representa al nodo que corre en este proceso
// registra los handlers en el dispatcher, inicializa el mapa
// hace start, stop y leave
// OFFLINE -> STARTING -> ACTIVE, ACTIVE -> LEAVING -> OFFLINE y leave es para simular una caída abrupta, puede servir para los experiments
// ejecuta los comandos de la 3.7 y devuelve el resultado

struct PutResult {
    bool ok = false;
    std::optional<Node> owner;
    uint32_t hops = 0;
    std::string error;
};

struct GetResult {
    bool found = false;
    std::string value;
    std::optional<Node> givenBy;
    uint32_t hops = 0;
    std::string error;
};

struct StatusInfo {
    Node self;
    NodeStatus state;
    Node successor;
    std::optional<Node> predecessor; // vacio si anillo de un nodo
    std::size_t primaryKeys;
    std::size_t replicaKeys;
};

class ChordNode {
public:
    ChordNode(Node self, Hash hash, std::unique_ptr<KeyValueStore> store);

    void start();
    void stop();

    PutResult put(std::string& key, std::string& value);
    GetResult get(std::string& key);
    StatusInfo statusInfo();

    Node& self() { return self_; }
    NodeStatus state() { return status_.load(); }

private:
    Node self_;
    Hash hash_;
    std::unique_ptr<KeyValueStore> store_;
    // atomic evita usar un mutex, seguro leer y escribir con hilos
    std::atomic<NodeStatus> status_{NodeStatus::OFFLINE};
};