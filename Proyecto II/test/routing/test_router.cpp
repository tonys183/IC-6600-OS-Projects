// Pruebas de routing/chordRouter sobre una red simulada.
#include "../check.h"
#include "simNetwork.h"

#include <cmath>
#include <iostream>
#include <random>
#include <thread>

using namespace std;

static const int M = 32;

// Red de n nodos en puertos consecutivos, con tablas convergidas.
static unique_ptr<SimNetwork> buildNetwork(size_t n, size_t r = 3) {
    auto net = make_unique<SimNetwork>(M, r);
    for (size_t i = 0; i < n; i++) net->addByPort(static_cast<uint16_t>(5000 + i));
    net->convergeAll();
    return net;
}

static uint64_t randomKey(mt19937_64& rng) {
    return rng() & ((uint64_t{1} << M) - 1);
}

// Mata una fraccion de los nodos al azar (de forma reproducible).
static void killFraction(SimNetwork& net, double fraction, mt19937_64& rng) {
    auto ids = net.aliveIds();
    shuffle(ids.begin(), ids.end(), rng);
    size_t toKill = static_cast<size_t>(ids.size() * fraction);
    for (size_t i = 0; i < toKill; i++) net.kill(ids[i]);
}

// --------------------------------------------------------------- pruebas

TEST(router_nodo_solo_responde_por_todo) {
    SimNetwork net(M, 3);
    auto& p = net.addByPort(5000);
    mt19937_64 rng(1);
    for (int i = 0; i < 20; i++) {
        LookupResult r = p.router.findSuccessor(randomKey(rng));
        CHECK(r.ok);
        CHECK_EQ(r.node->id, p.table.self().id);
        CHECK_EQ(r.hops, 0u);
        CHECK_EQ(r.messages, 0u);
    }
}

TEST(router_localStep_figura1) {
    // m = 4, nodos 0,1,3,5,8,10,12,14 (figura 1 del enunciado).
    SimNetwork net(4, 3);
    for (uint64_t id : {0, 1, 3, 5, 8, 10, 12, 14}) {
        net.add(Node(id, "127.0.0.1", static_cast<uint16_t>(6000 + id)));
    }
    net.convergeAll();
    auto& n0 = net.peer(0);
    FindStep s = n0.router.localStep(11);
    CHECK(!s.done);
    CHECK_EQ(s.node.id, uint64_t{8});
    s = net.peer(8).router.localStep(11);
    CHECK(!s.done);
    CHECK_EQ(s.node.id, uint64_t{10});
    s = net.peer(10).router.localStep(11);
    CHECK(s.done);
    CHECK_EQ(s.node.id, uint64_t{12});
    LookupResult r = n0.router.findSuccessor(11);
    CHECK(r.ok);
    CHECK_EQ(r.node->id, uint64_t{12});
    CHECK_EQ(r.hops, 2u); // 0 -> 8 -> 10, y 10 responde "12"
}

// Experimento 1 en miniatura: saltos promedio frente a log2(N).
TEST(router_busqueda_correcta_y_logaritmica) {
    mt19937_64 rng(2026);
    for (size_t n : {8u, 16u, 32u, 64u, 128u}) {
        auto net = buildNetwork(n);
        auto ids = net->aliveIds();
        long hops = 0;
        const int lookups = 500;
        for (int q = 0; q < lookups; q++) {
            uint64_t key = randomKey(rng);
            auto& from = net->peer(ids[rng() % ids.size()]);
            LookupResult r = from.router.findSuccessor(key);
            CHECK(r.ok);
            CHECK_EQ(r.node->id, net->trueSuccessor(key));
            CHECK_EQ(r.messages, r.hops); // sin fallos: un mensaje por salto
            CHECK(r.unreachable.empty());
            hops += r.hops;
        }
        double avg = double(hops) / lookups;
        cout << "    N=" << n << " saltos promedio=" << avg
             << " log2(N)=" << log2(double(n)) << "\n";
        CHECK(avg <= log2(double(n)));
    }
}

// Caida simultanea del 30 % sin reparar ninguna tabla. Con verify = true
// la busqueda rodea los nodos caidos y siempre llega al responsable vivo.
TEST(router_tolera_caida_del_30_por_ciento) {
    mt19937_64 rng(7);
    auto net = buildNetwork(128);
    killFraction(*net, 0.30, rng);
    auto alive = net->aliveIds();
    CHECK_EQ(alive.size(), size_t{90});

    int okVerified = 0, okPlain = 0;
    long messages = 0;
    const int lookups = 500;
    for (int q = 0; q < lookups; q++) {
        uint64_t key = randomKey(rng);
        auto& from = net->peer(alive[rng() % alive.size()]);
        uint64_t expected = net->trueSuccessor(key);

        LookupResult plain = from.router.findSuccessor(key);
        if (plain.ok && plain.node->id == expected) okPlain++;

        LookupResult r = from.router.findSuccessor(key, LookupOptions{{}, true});
        CHECK(r.ok);
        if (r.ok && r.node->id == expected) okVerified++;
        messages += r.messages;
    }
    cout << "    sin verify: " << okPlain << "/" << lookups
         << "  con verify: " << okVerified << "/" << lookups
         << "  mensajes promedio=" << double(messages) / lookups << "\n";
    CHECK_EQ(okVerified, lookups);
}

// fix_fingers tras la caida: una pasada de refreshFinger por nodo vivo deja
// todos los dedos apuntando al sucesor vivo correcto.
TEST(router_refreshFinger_repara_dedos) {
    mt19937_64 rng(11);
    auto net = buildNetwork(64);
    killFraction(*net, 0.30, rng);
    auto alive = net->aliveIds();

    size_t staleBefore = 0;
    for (uint64_t id : alive) {
        for (const auto& e : net->peer(id).table.snapshot()) {
            if (e.index > 0 && e.node && e.node->id != net->trueSuccessor(e.start)) staleBefore++;
        }
    }
    CHECK(staleBefore > 0);

    for (uint64_t id : alive) {
        for (int i = 1; i < M; i++) CHECK(net->peer(id).router.refreshFinger(i));
    }
    size_t staleAfter = 0;
    for (uint64_t id : alive) {
        for (const auto& e : net->peer(id).table.snapshot()) {
            if (e.index > 0 && (!e.node || e.node->id != net->trueSuccessor(e.start))) staleAfter++;
        }
    }
    cout << "    entradas invalidas: antes=" << staleBefore << " despues=" << staleAfter << "\n";
    CHECK_EQ(staleAfter, size_t{0});
    CHECK_THROWS(net->peer(alive[0]).router.refreshFinger(M));
}

TEST(router_exclude_salta_al_siguiente_vivo) {
    auto net = buildNetwork(16);
    auto ids = net->aliveIds();
    uint64_t owner = ids[5];
    auto& from = net->peer(ids[0]);
    LookupResult r = from.router.findSuccessor(owner, LookupOptions{{owner}, false});
    CHECK(r.ok);
    CHECK_EQ(r.node->id, ids[6]);
}

TEST(router_joinVia_inicializa_sucesor_y_dedos) {
    auto net = buildNetwork(32);
    auto oldIds = net->aliveIds();
    auto& bootstrap = net->peer(oldIds[0]);
    auto& joiner = net->addByPort(7000); // aun nadie lo conoce

    LookupResult r = joiner.router.joinVia(bootstrap.table.self());
    CHECK(r.ok);
    uint64_t self = joiner.table.self().id;
    // Su sucesor es el primer nodo viejo despues de el.
    auto it = upper_bound(oldIds.begin(), oldIds.end(), self);
    uint64_t expectedSucc = it == oldIds.end() ? oldIds.front() : *it;
    CHECK_EQ(joiner.table.successor().id, expectedSucc);
    CHECK_EQ(joiner.table.validFingerCount(), size_t{M});
    // Cada dedo es el sucesor (entre los nodos que el resto conoce) de su inicio.
    for (const auto& e : joiner.table.snapshot()) {
        auto f = lower_bound(oldIds.begin(), oldIds.end(), e.start);
        uint64_t expected = f == oldIds.end() ? oldIds.front() : *f;
        CHECK_EQ(e.node->id, expected);
    }
}

TEST(router_joinVia_detecta_errores) {
    auto net = buildNetwork(8);
    auto ids = net->aliveIds();
    // Otro nodo con el mismo id pero distinta direccion.
    Node clash(ids[3], "127.0.0.1", 9999);
    SimNetwork other(M, 3);
    auto& dup = other.add(clash);
    // Se une a la red `net` usando `net` como transporte.
    ChordRouter viaNet(net->ring(), dup.table, *net);
    LookupResult r = viaNet.joinVia(net->peer(ids[0]).table.self());
    CHECK(!r.ok);
    CHECK(r.error.find("collision") != string::npos);
    // Bootstrap caido.
    net->kill(ids[0]);
    auto& late = net->addByPort(7100);
    r = late.router.joinVia(net->peer(ids[0]).table.self());
    CHECK(!r.ok);
}

// Busquedas desde varios hilos a la vez (correr con tsan).
TEST(router_busquedas_concurrentes) {
    auto net = buildNetwork(32);
    auto ids = net->aliveIds();
    atomic<int> wrong{0};
    vector<thread> threads;
    for (int t = 0; t < 8; t++) {
        threads.emplace_back([&, t] {
            mt19937_64 rng(100 + t);
            for (int q = 0; q < 200; q++) {
                uint64_t key = randomKey(rng);
                auto& from = net->peer(ids[rng() % ids.size()]);
                LookupResult r = from.router.findSuccessor(key);
                if (!r.ok || r.node->id != net->trueSuccessor(key)) wrong++;
                if (q % 20 == 0) from.router.refreshFinger(1 + q % (M - 1));
            }
        });
    }
    for (auto& th : threads) th.join();
    CHECK_EQ(wrong.load(), 0);
}

int main() { return runAllTests(); }
