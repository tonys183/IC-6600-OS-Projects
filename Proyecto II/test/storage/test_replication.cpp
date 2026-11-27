// Pruebas de storage/replicationManager sobre la red simulada.
#include "../check.h"
#include "../routing/simNetwork.h"

#include <iostream>
#include <random>
#include <string>
#include <thread>

using namespace std;
using Role = KeyValueStore::Role;

static const int M = 32;

static unique_ptr<SimNetwork> buildNetwork(size_t n, int k = 3, size_t r = 4) {
    auto net = make_unique<SimNetwork>(M, r, k);
    for (size_t i = 0; i < n; i++) net->addByPort(static_cast<uint16_t>(5000 + i));
    net->convergeAll();
    return net;
}

static string keyName(int i) { return "clave-" + to_string(i); }
static string valueOf(int i) { return "valor " + to_string(i); }

static void putKeys(SimNetwork& net, int count, mt19937_64& rng) {
    auto ids = net.aliveIds();
    for (int i = 0; i < count; i++) {
        PutOutcome r = net.peer(ids[rng() % ids.size()]).replication.put(keyName(i), valueOf(i));
        CHECK(r.ok);
    }
}

// Nodos vivos que tienen la clave.
static vector<uint64_t> holdersOf(SimNetwork& net, const string& key) {
    vector<uint64_t> out;
    for (uint64_t id : net.aliveIds()) {
        if (net.peer(id).store.get(key)) out.push_back(id);
    }
    return out;
}

// El responsable vivo y sus k sucesores vivos, en orden.
static vector<uint64_t> expectedHolders(SimNetwork& net, const string& key, int k) {
    auto ids = net.aliveIds();
    uint64_t owner = net.trueSuccessor(net.hash().id(key));
    auto it = lower_bound(ids.begin(), ids.end(), owner);
    vector<uint64_t> out;
    for (int c = 0; c <= k && c < static_cast<int>(ids.size()); c++) {
        if (it == ids.end()) it = ids.begin();
        out.push_back(*it++);
    }
    sort(out.begin(), out.end());
    return out;
}

static int recoverable(SimNetwork& net, int count, mt19937_64& rng) {
    auto ids = net.aliveIds();
    int ok = 0;
    for (int i = 0; i < count; i++) {
        GetOutcome g = net.peer(ids[rng() % ids.size()]).replication.get(keyName(i));
        if (g.found && g.value == valueOf(i)) ok++;
    }
    return ok;
}

// --------------------------------------------------------------- pruebas

TEST(replicacion_nodo_solo_put_get_local) {
    SimNetwork net(M, 3, 3);
    auto& p = net.addByPort(5000);
    PutOutcome put = p.replication.put("hola", "mundo con espacios");
    CHECK(put.ok);
    CHECK_EQ(put.owner->id, p.table.self().id);
    CHECK(put.replicas.empty());
    GetOutcome get = p.replication.get("hola");
    CHECK(get.found);
    CHECK(get.value == "mundo con espacios");
    CHECK_EQ(get.hops, 0u);
    GetOutcome missing = p.replication.get("no-existe");
    CHECK(!missing.found);
    CHECK(missing.error == "nonexistent key");
    CHECK_THROWS(ReplicationManager(net.hash(), p.store, p.table, p.router, net, -1));
}

TEST(replicacion_put_queda_en_responsable_y_k_sucesores) {
    mt19937_64 rng(1);
    const int k = 3;
    auto net = buildNetwork(16, k);
    auto ids = net->aliveIds();
    for (int i = 0; i < 200; i++) {
        PutOutcome r = net->peer(ids[rng() % ids.size()]).replication.put(keyName(i), valueOf(i));
        CHECK(r.ok);
        CHECK_EQ(r.owner->id, net->trueSuccessor(net->hash().id(keyName(i))));
        CHECK_EQ(r.replicas.size(), size_t{k});
    }
    for (int i = 0; i < 200; i++) {
        auto holders = holdersOf(*net, keyName(i));
        CHECK(holders == expectedHolders(*net, keyName(i), k));
        uint64_t owner = net->trueSuccessor(net->hash().id(keyName(i)));
        CHECK(net->peer(owner).store.roleOf(net->hash().id(keyName(i))) == Role::PRIMARY);
    }
    CHECK_EQ(recoverable(*net, 200, rng), 200);
    // Cada nodo es primario de su tramo y replica de los k anteriores.
    size_t primaries = 0, replicas = 0;
    for (uint64_t id : ids) {
        auto info = net->peer(id).replication.replicaInfo();
        primaries += info.primaryKeys;
        replicas += info.replicaKeys;
        CHECK_EQ(info.holders.size(), size_t{k});
    }
    CHECK_EQ(primaries, size_t{200});
    CHECK_EQ(replicas, size_t{200 * k});
}

TEST(replicacion_sobrescribir_actualiza_replicas) {
    auto net = buildNetwork(8);
    auto ids = net->aliveIds();
    CHECK(net->peer(ids[0]).replication.put("k", "v1").ok);
    CHECK(net->peer(ids[5]).replication.put("k", "v2").ok);
    for (uint64_t id : holdersOf(*net, "k")) {
        auto item = net->peer(id).store.getItem("k");
        CHECK(item->value == "v2");
        CHECK_EQ(item->version, uint64_t{2});
    }
    CHECK(net->peer(ids[3]).replication.get("k").value == "v2");
}

// Spec 3.5: "una consulta siga respondiendo despues de que el responsable
// original desaparezca". Sin ninguna reparacion todavia.
TEST(replicacion_get_responde_si_cae_el_responsable) {
    mt19937_64 rng(2);
    auto net = buildNetwork(16);
    putKeys(*net, 100, rng);
    uint64_t owner = net->trueSuccessor(net->hash().id(keyName(7)));
    net->kill(owner);
    auto ids = net->aliveIds();
    GetOutcome g = net->peer(ids[0]).replication.get(keyName(7));
    CHECK(g.found);
    CHECK(g.value == valueOf(7));
    CHECK(g.givenBy->id != owner);
    CHECK_EQ(recoverable(*net, 100, rng), 100);
}

// Experimento 3 en miniatura: caida simultanea del 30 % con k = 1 y k = 3.
// Despues de reparar, cada clave sobreviviente vuelve a tener k + 1 copias.
TEST(replicacion_caida_30_por_ciento_k1_vs_k3) {
    const int keys = 500;
    for (int k : {1, 3}) {
        mt19937_64 rng(2026);
        auto net = buildNetwork(64, k);
        putKeys(*net, keys, rng);
        auto ids = net->aliveIds();
        shuffle(ids.begin(), ids.end(), rng);
        for (size_t i = 0; i < ids.size() * 3 / 10; i++) net->kill(ids[i]);

        int before = recoverable(*net, keys, rng);
        net->repair();
        int after = recoverable(*net, keys, rng);
        int fullyReplicated = 0;
        size_t stored = 0;
        for (int i = 0; i < keys; i++) {
            auto holders = holdersOf(*net, keyName(i));
            if (holders.empty()) continue;
            if (holders == expectedHolders(*net, keyName(i), k)) fullyReplicated++;
        }
        for (uint64_t id : net->aliveIds()) stored += net->peer(id).store.size();
        cout << "    k=" << k << ": recuperables tras la caida " << before << "/" << keys
             << ", tras reparar " << after << "/" << keys
             << ", con k+1 copias " << fullyReplicated << "/" << after
             << ", pares guardados " << stored << "\n";
        CHECK_EQ(before, after); // reparar no pierde nada recuperable
        CHECK_EQ(fullyReplicated, after);
        if (k == 3) CHECK_EQ(after, keys);
    }
}

// Entra un nodo: su sucesor le transfiere las claves de su tramo y el
// reparto de copias queda como si hubiera estado desde el principio.
TEST(replicacion_join_transfiere_claves) {
    mt19937_64 rng(3);
    const int k = 3;
    auto net = buildNetwork(16, k);
    putKeys(*net, 300, rng);
    auto ids = net->aliveIds();

    auto& joiner = net->addByPort(7000);
    CHECK(joiner.router.joinVia(net->peer(ids[0]).table.self()).ok);
    net->repair(); // stabilize/NOTIFY: el sucesor ve un predecesor nuevo

    size_t expectedPrimaries = 0;
    for (int i = 0; i < 300; i++) {
        uint64_t id = net->hash().id(keyName(i));
        if (net->trueSuccessor(id) == joiner.table.self().id) expectedPrimaries++;
        CHECK(holdersOf(*net, keyName(i)) == expectedHolders(*net, keyName(i), k) ||
              holdersOf(*net, keyName(i)).size() == size_t{k + 2});
    }
    CHECK(expectedPrimaries > 0);
    CHECK_EQ(joiner.store.count(Role::PRIMARY), expectedPrimaries);
    CHECK_EQ(recoverable(*net, 300, rng), 300);
}

// leave: el nodo cede sus primarias y se va; nada se pierde y se vuelve a
// k + 1 copias.
TEST(replicacion_leave_cede_claves) {
    mt19937_64 rng(4);
    const int k = 1; // con k = 1 perder el primario sin ceder seria grave
    auto net = buildNetwork(16, k);
    putKeys(*net, 300, rng);
    auto ids = net->aliveIds();
    auto& leaving = net->peer(ids[4]);
    size_t owned = leaving.store.count(Role::PRIMARY);
    CHECK(owned > 0);
    CHECK(leaving.replication.leave());
    net->kill(ids[4]);
    // Ademas cae su sucesor, que tenia la unica replica: lo cedido sigue
    // en el sucesor (como replica) y debe sobrevivir.
    net->repair();
    CHECK_EQ(recoverable(*net, 300, rng), 300);
    for (int i = 0; i < 300; i++) {
        CHECK(holdersOf(*net, keyName(i)) == expectedHolders(*net, keyName(i), k));
    }
}

TEST(replicacion_replica_atrasada_no_pisa) {
    auto net = buildNetwork(4);
    auto ids = net->aliveIds();
    auto& p = net->peer(ids[1]);
    p.replication.handleReplicate({KeyValueStore::Item{"x", 1, "nuevo", 5}});
    p.replication.handleReplicate({KeyValueStore::Item{"x", 1, "viejo", 4}});
    p.replication.handleTransfer({KeyValueStore::Item{"x", 1, "viejo", 3}});
    CHECK(*p.store.get("x") == "nuevo");
}

// Un nodo pierde todo su almacen sin que nadie note la caida (reinicio
// rapido con el mismo id).
//   - Las replicas que guardaba para otros se reponen en la sincronizacion
//     completa de maintain (cada fullSyncEvery ciclos).
//   - Sus propias primarias solo existen como replicas en sus sucesores:
//     get las encuentra ahi y se las devuelve (reparacion en la lectura).
TEST(replicacion_nodo_que_pierde_datos_se_repara) {
    mt19937_64 rng(5);
    const int k = 2;
    auto net = buildNetwork(12, k);
    putKeys(*net, 100, rng);
    auto ids = net->aliveIds();
    auto& victim = net->peer(ids[6]);
    size_t victimPrimaries = victim.store.count(Role::PRIMARY);
    CHECK(victimPrimaries > 0);
    for (auto& it : victim.store.allItems()) victim.store.erase(it.key);

    for (int round = 0; round < 10; round++) {
        for (uint64_t id : ids) net->peer(id).replication.maintain();
    }
    CHECK(victim.store.count(Role::REPLICA) > 0);
    CHECK_EQ(victim.store.count(Role::PRIMARY), size_t{0});

    CHECK_EQ(recoverable(*net, 100, rng), 100);
    CHECK_EQ(victim.store.count(Role::PRIMARY), victimPrimaries);
    for (int i = 0; i < 100; i++) {
        CHECK(holdersOf(*net, keyName(i)) == expectedHolders(*net, keyName(i), k));
    }
}

TEST(replicacion_get_de_clave_inexistente_es_error_explicito) {
    auto net = buildNetwork(8);
    auto ids = net->aliveIds();
    for (uint64_t from : ids) {
        GetOutcome g = net->peer(from).replication.get("nunca-guardada");
        CHECK(!g.found);
        CHECK(g.error == "nonexistent key");
        CHECK_EQ(g.givenBy->id, net->trueSuccessor(net->hash().id("nunca-guardada")));
    }
}

// put/get desde varios hilos a la vez (correr con tsan).
TEST(replicacion_concurrente) {
    auto net = buildNetwork(16);
    auto ids = net->aliveIds();
    atomic<int> bad{0};
    vector<thread> threads;
    for (int t = 0; t < 6; t++) {
        threads.emplace_back([&, t] {
            mt19937_64 rng(50 + t);
            for (int i = 0; i < 100; i++) {
                string key = "t" + to_string(t) + "-" + to_string(i);
                auto& from = net->peer(ids[rng() % ids.size()]);
                if (!from.replication.put(key, "v").ok) bad++;
                GetOutcome g = net->peer(ids[rng() % ids.size()]).replication.get(key);
                if (!g.found || g.value != "v") bad++;
                if (i % 25 == 0) from.replication.maintain();
            }
        });
    }
    for (auto& th : threads) th.join();
    CHECK_EQ(bad.load(), 0);
}

int main() { return runAllTests(); }
