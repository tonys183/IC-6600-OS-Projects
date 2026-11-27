// put/get distribuidos y replicacion activa en los k sucesores.
// Enunciado, seccion 3.5.
//
// Interpretacion de k: cada par vive en su responsable (primario) y se
// replica en los k sucesores de este, o sea k + 1 copias en total. Con
// k = 3 una clave sobrevive a la caida simultanea de 3 nodos consecutivos.
//
// Quien hace que:
//   - El responsable de una clave es el unico que la escribe (PUT) y el
//     que empuja las replicas (REPLICATE) a sus k sucesores.
//   - Cuando el predecesor cambia, onPredecessorChanged decide:
//       * entro un nodo en ]pred anterior, self]: se le transfieren
//         (TRANSFER) las claves de su tramo; aqui quedan como replicas.
//       * murio el predecesor (el nuevo esta mas atras): sus claves, que
//         ya teniamos como replicas, pasan a ser nuestras (el rol se
//         deriva del predecesor, ver KeyValueStore) y se re-replican.
//   - maintain(), llamado periodicamente, empuja las claves primarias a
//     los sucesores que aun no las tienen (por ejemplo, si cambio la lista
//     de sucesores), y cada cierto numero de ciclos a todos. Asi el
//     sistema vuelve a k replicas por clave sin intervencion manual.
//   - leave() cede las claves primarias al sucesor antes de salir.
//
// ring_maintenance debe llamar a onPredecessorChanged cuando NOTIFY o el
// supervisor cambien el predecesor, y a maintain() desde un hilo periodico.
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
    std::vector<Node> replicas; // donde quedaron las replicas
    uint32_t hops = 0;          // saltos de la busqueda del responsable
    uint32_t messages = 0;      // RPC de busqueda + PUT
    std::string error;
};

struct GetOutcome {
    bool found = false;
    std::string value;
    std::optional<Node> givenBy;
    bool fromReplica = false;   // el responsable original no respondio
    uint32_t hops = 0;
    uint32_t messages = 0;
    std::string error;
};

struct ReplicaInfo {
    std::size_t primaryKeys = 0;
    std::size_t replicaKeys = 0;
    int k = 0;
    std::vector<Node> holders;  // sucesores que confirmaron nuestras replicas
};

class ReplicationManager {
public:
    // fullSyncEvery: cada cuantas llamadas a maintain() se reenvian las
    // primarias a todos los sucesores aunque ya las tengan (por si alguno
    // reinicio y las perdio). 0 = nunca.
    ReplicationManager(Hash hash, KeyValueStore& store, FingerTable& table,
                       ChordRouter& router, StorageRpc& rpc, int k,
                       int fullSyncEvery = 10);

    // --- operaciones de consola ---
    PutOutcome put(const std::string& key, const std::string& value);
    GetOutcome get(const std::string& key);

    // --- handlers de mensajes entrantes ---
    PutReply handlePut(const std::string& key, const std::string& value);
    GetReply handleGet(const std::string& key) const;
    void handleReplicate(const std::vector<KeyValueStore::Item>& items);
    void handleTransfer(const std::vector<KeyValueStore::Item>& items);

    // --- eventos del anillo ---
    void onPredecessorChanged(const std::optional<Node>& newPredecessor);
    void maintain();
    // Cede las primarias al primer sucesor que las acepte. false si habia
    // claves y ningun sucesor respondio.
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

    // Serializa onPredecessorChanged y maintain entre si (se mantiene
    // durante sus RPC; los handlers no lo toman, asi que no hay ciclos).
    std::mutex ringEventMutex_;
    // Protege el estado de abajo; nunca se mantiene durante un RPC.
    mutable std::mutex stateMutex_;
    std::optional<Node> lastPredecessor_; // ultimo predecesor conocido
    std::vector<Node> holders_;           // a quienes ya se empujaron las primarias
    int cycle_ = 0;
};
