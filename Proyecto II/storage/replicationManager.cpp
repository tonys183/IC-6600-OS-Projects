#include "replicationManager.h"
#include <algorithm>
#include <stdexcept>
#include <utility>

using namespace std;
using Item = KeyValueStore::Item;
using Role = KeyValueStore::Role;

ReplicationManager::ReplicationManager(Hash hash, KeyValueStore& store, FingerTable& table,
                                       ChordRouter& router, StorageRpc& rpc, int k,
                                       int fullSyncEvery)
    : hash_(hash), store_(store), table_(table), router_(router), rpc_(rpc),
      k_(k), fullSyncEvery_(fullSyncEvery) {
    if (k_ < 0) throw invalid_argument("k must be >= 0");
    store_.setOwnership(table_.self().id, nullopt); // nodo solo: todo es nuestro
}

// Los k primeros sucesores conocidos (la lista ya excluye a self).
vector<Node> ReplicationManager::replicaTargets() const {
    vector<Node> targets = table_.successors();
    // erase y no resize: Node no tiene constructor por omision.
    if (targets.size() > static_cast<size_t>(k_)) targets.erase(targets.begin() + k_, targets.end());
    return targets;
}

vector<Node> ReplicationManager::replicateTo(const vector<Node>& targets, const vector<Item>& items) {
    vector<Node> acked;
    for (const Node& t : targets) {
        if (items.empty() || rpc_.replicate(t, items)) acked.push_back(t);
    }
    return acked;
}

// ------------------------------------------------------ operaciones

// Si el responsable no responde, se excluye y se busca de nuevo: el
// siguiente vivo es su sucesor, que tiene replica y pasara a ser el dueno.
PutOutcome ReplicationManager::put(const string& key, const string& value) {
    PutOutcome out;
    const uint64_t id = hash_.id(key);
    LookupOptions options{{}, true};
    for (int attempt = 0; attempt <= k_ + 1; attempt++) {
        LookupResult r = router_.findSuccessor(id, options);
        out.hops += r.hops;
        out.messages += r.messages;
        if (!r.ok) {
            out.error = "lookup failed: " + r.error;
            return out;
        }
        const Node owner = *r.node;
        optional<PutReply> reply;
        if (owner.id == table_.self().id) {
            reply = handlePut(key, value);
        } else {
            out.messages++;
            reply = rpc_.put(owner, key, value);
        }
        if (!reply) {
            options.exclude.push_back(owner.id);
            continue;
        }
        if (!reply->ok) {
            out.error = reply->error;
            return out;
        }
        out.ok = true;
        out.owner = owner;
        out.replicas = reply->replicas;
        return out;
    }
    out.error = "no node accepted the key";
    return out;
}

// Si el responsable no responde, se excluye y se pregunta al siguiente vivo
// (su sucesor, que tiene replica).
//
// Si el responsable responde "no existe", se pregunta una vez mas a su
// sucesor antes de darlo por inexistente: cubre el responsable que perdio
// sus datos (reinicio con el mismo id) o el que acaba de entrar y aun no
// recibe el TRANSFER. Si el sucesor lo tiene, se le devuelve el par al
// responsable (reparacion en la lectura).
GetOutcome ReplicationManager::get(const string& key) {
    GetOutcome out;
    const Node self = table_.self();
    const uint64_t id = hash_.id(key);
    LookupOptions options{{}, true};
    optional<Node> emptyOwner; // responsable que dijo "no existe"
    optional<Node> nextTarget; // a quien preguntar sin buscar de nuevo

    for (int attempt = 0; attempt <= k_ + 2; attempt++) {
        Node holder = self;
        if (nextTarget) {
            holder = *nextTarget;
            nextTarget.reset();
        } else {
            LookupResult r = router_.findSuccessor(id, options);
            out.hops += r.hops;
            out.messages += r.messages;
            if (!r.ok) {
                out.error = "lookup failed: " + r.error;
                return out;
            }
            holder = *r.node;
        }

        optional<GetReply> reply;
        if (holder.id == self.id) {
            reply = handleGet(key);
        } else {
            out.messages++;
            reply = rpc_.get(holder, key);
        }
        if (!reply) {
            options.exclude.push_back(holder.id);
            continue;
        }

        if (!reply->found) {
            if (emptyOwner) {
                out.givenBy = *emptyOwner;
                out.error = "nonexistent key";
                return out;
            }
            emptyOwner = holder;
            if (holder.id == self.id) {
                // Excluirse a uno mismo no cambia la busqueda: se usa la lista.
                Node succ = table_.successor();
                if (succ.id == self.id) {
                    out.givenBy = self;
                    out.error = "nonexistent key";
                    return out;
                }
                nextTarget = succ;
            } else {
                options.exclude.push_back(holder.id);
            }
            continue;
        }

        if (emptyOwner) {
            Item repaired{key, id, reply->value, reply->version};
            if (emptyOwner->id == self.id) {
                store_.putVersioned(repaired);
            } else {
                out.messages++;
                rpc_.transfer(*emptyOwner, {repaired});
            }
        }
        out.found = true;
        out.value = reply->value;
        out.givenBy = holder;
        out.fromReplica = attempt > 0;
        return out;
    }
    out.error = "no replica responded";
    return out;
}

// --------------------------------------------------------- handlers

// Se acepta aunque este nodo aun no se crea responsable (p. ej. entro un
// predecesor que todavia no nos notifico): cuando se entere, se lo
// transferira en onPredecessorChanged.
PutReply ReplicationManager::handlePut(const string& key, const string& value) {
    PutReply reply;
    const uint64_t id = hash_.id(key);
    reply.version = store_.putPrimary(key, id, value);
    reply.replicas = replicateTo(replicaTargets(), {Item{key, id, value, reply.version}});
    reply.ok = true;
    return reply;
}

GetReply ReplicationManager::handleGet(const string& key) const {
    GetReply reply;
    auto item = store_.getItem(key);
    if (!item) return reply;
    reply.found = true;
    reply.value = item->value;
    reply.version = item->version;
    return reply;
}

void ReplicationManager::handleReplicate(const vector<Item>& items) {
    for (const Item& it : items) store_.putVersioned(it);
}

// Las claves cedidas que ya nos tocan (p. ej. el predecesor hizo leave y
// ya lo sabemos) se replican de inmediato; las demas quedan como replicas
// y se re-replican cuando cambie el predecesor.
void ReplicationManager::handleTransfer(const vector<Item>& items) {
    vector<Item> owned;
    for (const Item& it : items) {
        if (store_.putVersioned(it) && store_.owns(it.id)) owned.push_back(it);
    }
    if (!owned.empty()) replicateTo(replicaTargets(), owned);
}

// ----------------------------------------------------------- eventos

void ReplicationManager::onPredecessorChanged(const optional<Node>& newPredecessor) {
    lock_guard<mutex> events(ringEventMutex_);
    const Node self = table_.self();

    if (!newPredecessor || newPredecessor->id == self.id) {
        // Sin predecesor solo se asume todo el anillo si de verdad estamos
        // solos. Si el predecesor cayo, se espera a conocer el nuevo
        // (stabilize/NOTIFY) para no reclamar claves ajenas.
        if (table_.successor().id == self.id) {
            {
                lock_guard<mutex> state(stateMutex_);
                lastPredecessor_.reset();
                holders_.clear();
            }
            store_.setOwnership(self.id, nullopt);
        }
        return;
    }

    optional<Node> previous;
    {
        lock_guard<mutex> state(stateMutex_);
        previous = lastPredecessor_;
        if (previous && previous->id == newPredecessor->id) return;
        lastPredecessor_ = newPredecessor;
    }

    const RingMath ring(hash_.bits());
    const uint64_t pred = newPredecessor->id;
    // Claves que eran nuestras y ahora son del nuevo predecesor.
    vector<Item> moved;
    if (!previous) {
        moved = store_.itemsIn(self.id, pred); // eramos duenos de todo: ]self, pred]
    } else if (ring.isStrictlyBetween(pred, previous->id, self.id)) {
        moved = store_.itemsIn(previous->id, pred); // entro un nodo: ]anterior, pred]
    }
    store_.setOwnership(self.id, pred);

    if (!moved.empty()) {
        // Copia, no se borra: aqui siguen como replica (somos su sucesor).
        rpc_.transfer(*newPredecessor, moved);
    }
    // Si el tramo crecio (murio el predecesor) hay primarias nuevas que
    // re-replicar; si se achico, los sucesores ya tienen lo que queda.
    // Forzar el envio cubre ambos casos.
    pushPrimaries(true);
}

void ReplicationManager::maintain() {
    lock_guard<mutex> events(ringEventMutex_);
    bool force = false;
    {
        lock_guard<mutex> state(stateMutex_);
        cycle_++;
        force = fullSyncEvery_ > 0 && cycle_ % fullSyncEvery_ == 0;
    }
    pushPrimaries(force);
}

// Requiere ringEventMutex_ tomado.
void ReplicationManager::pushPrimaries(bool force) {
    const vector<Node> targets = replicaTargets();
    vector<Node> previous;
    {
        lock_guard<mutex> state(stateMutex_);
        previous = holders_;
    }
    vector<Item> primaries; // se pide solo si hace falta enviar
    bool loaded = false;
    vector<Node> holders;
    for (const Node& t : targets) {
        bool had = any_of(previous.begin(), previous.end(),
                          [&](const Node& p) { return p.id == t.id; });
        if (had && !force) {
            holders.push_back(t);
            continue;
        }
        if (!loaded) {
            primaries = store_.items(Role::PRIMARY);
            loaded = true;
        }
        if (primaries.empty() || rpc_.replicate(t, primaries)) holders.push_back(t);
    }
    lock_guard<mutex> state(stateMutex_);
    holders_ = move(holders);
}

bool ReplicationManager::leave() {
    vector<Item> primaries = store_.items(Role::PRIMARY);
    if (primaries.empty()) return true;
    for (const Node& s : table_.successors()) {
        if (rpc_.transfer(s, primaries)) return true;
    }
    return false;
}

ReplicaInfo ReplicationManager::replicaInfo() const {
    ReplicaInfo info;
    info.primaryKeys = store_.count(Role::PRIMARY);
    info.replicaKeys = store_.count(Role::REPLICA);
    info.k = k_;
    lock_guard<mutex> state(stateMutex_);
    info.holders = holders_;
    return info;
}
