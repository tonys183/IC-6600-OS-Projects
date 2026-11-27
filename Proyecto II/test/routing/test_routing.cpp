// Pruebas de routing/: RingMath, Hash y FingerTable.
#include "../check.h"
#include "../../routing/fingerTable.h"
#include "../../routing/hash.h"
#include "../../routing/ringMath.h"

#include <algorithm>
#include <cmath>
#include <deque>
#include <random>
#include <set>
#include <string>
#include <vector>

using namespace std;

// ------------------------------------------------------------ utilidades

static Node nodeAt(uint64_t id) {
    return Node(id, "127.0.0.1", static_cast<uint16_t>(5000 + id % 60000));
}

// Responsable de `key` con vista completa del anillo: el primer nodo con
// id >= key, dando la vuelta. Solo para comparar en las pruebas.
static uint64_t bruteSuccessor(uint64_t key, const vector<uint64_t>& sortedIds) {
    auto it = lower_bound(sortedIds.begin(), sortedIds.end(), key);
    return it == sortedIds.end() ? sortedIds.front() : *it;
}

// Llena la tabla de `self` con los valores correctos (lo que fix_fingers y
// stabilize deberian lograr al converger).
static void fillIdeal(FingerTable& table, const RingMath& ring, const vector<uint64_t>& ids) {
    for (int i = 0; i < ring.bits(); i++) {
        table.setFinger(i, nodeAt(bruteSuccessor(table.start(i), ids)));
    }
    vector<Node> succ;
    auto it = upper_bound(ids.begin(), ids.end(), table.self().id);
    for (size_t n = 0; n < table.successorListCapacity(); n++) {
        if (it == ids.end()) it = ids.begin();
        succ.push_back(nodeAt(*it++));
    }
    table.setSuccessors(succ);
}

// ------------------------------------------------------------- RingMath

TEST(ringMath_valida_m) {
    CHECK_THROWS(RingMath(0));
    CHECK_THROWS(RingMath(64));
    CHECK_EQ(RingMath(8).ringSize(), uint64_t{256});
    CHECK_EQ(RingMath(32).ringSize(), uint64_t{1} << 32);
}

TEST(ringMath_suma_y_distancia_modulares) {
    RingMath r(4);
    CHECK_EQ(r.add(14, 5), uint64_t{3});
    CHECK_EQ(r.distance(14, 3), uint64_t{5});
    CHECK_EQ(r.distance(3, 14), uint64_t{11});
    CHECK_EQ(r.distance(7, 7), uint64_t{0});
}

TEST(ringMath_fingerStart) {
    RingMath r(4);
    CHECK_EQ(r.fingerStart(0, 0), uint64_t{1});
    CHECK_EQ(r.fingerStart(0, 3), uint64_t{8});
    CHECK_EQ(r.fingerStart(12, 2), uint64_t{0}); // 12 + 4 = 16 = 0
    CHECK_THROWS(r.fingerStart(0, 4));
    CHECK_THROWS(r.fingerStart(0, -1));
}

TEST(ringMath_intervalos_casos_borde) {
    RingMath r(4);
    // ]3, 8]
    CHECK(!r.inRange(3, 3, 8));
    CHECK(r.inRange(4, 3, 8));
    CHECK(r.inRange(8, 3, 8));
    CHECK(!r.inRange(9, 3, 8));
    // ]12, 2] da la vuelta por el 0
    CHECK(r.inRange(15, 12, 2));
    CHECK(r.inRange(0, 12, 2));
    CHECK(r.inRange(2, 12, 2));
    CHECK(!r.inRange(12, 12, 2));
    CHECK(!r.inRange(5, 12, 2));
    // a == b: anillo completo / todo menos a
    CHECK(r.inRange(5, 5, 5));
    CHECK(r.inRange(9, 5, 5));
    CHECK(!r.isStrictlyBetween(5, 5, 5));
    CHECK(r.isStrictlyBetween(9, 5, 5));
    // ]3, 8[
    CHECK(!r.isStrictlyBetween(8, 3, 8));
    CHECK(r.isStrictlyBetween(7, 3, 8));
}

// Compara contra una definicion directa, caminando el anillo paso a paso,
// para todas las combinaciones de un anillo de 16 posiciones.
TEST(ringMath_intervalos_exhaustivo) {
    RingMath r(4);
    for (uint64_t a = 0; a < 16; a++) {
        for (uint64_t b = 0; b < 16; b++) {
            set<uint64_t> open, half;
            uint64_t x = (a + 1) % 16;
            for (int steps = 0; steps < 16; steps++) {
                if (a != b && x == b) { half.insert(x); break; }
                open.insert(x);
                half.insert(x);
                if (a == b && x == a) { open.erase(x); break; }
                x = (x + 1) % 16;
            }
            for (uint64_t q = 0; q < 16; q++) {
                CHECK(r.inRange(q, a, b) == (half.count(q) > 0));
                CHECK(r.isStrictlyBetween(q, a, b) == (open.count(q) > 0));
            }
        }
    }
}

// ----------------------------------------------------------------- Hash

TEST(hash_determinista_y_dentro_del_anillo) {
    for (int m : {4, 8, 16, 32, 63}) {
        Hash h(m);
        uint64_t limit = uint64_t{1} << m;
        for (int i = 0; i < 200; i++) {
            string key = "clave" + to_string(i);
            CHECK(h.id(key) < limit);
            CHECK_EQ(h.id(key), Hash(m).id(key));
        }
    }
    Hash h(8);
    CHECK_EQ(h.nodeId("127.0.0.1", 5000), h.id("127.0.0.1:5000"));
    CHECK_THROWS(Hash(64));
}

// Con m = 32 y 128 nodos en puertos consecutivos no deberia haber choques;
// con m = 8 son casi seguros (por eso se recomienda m >= 24).
TEST(hash_sin_choques_con_m32) {
    Hash h(32);
    set<uint64_t> ids;
    for (int port = 5000; port < 5128; port++) ids.insert(h.nodeId("127.0.0.1", port));
    CHECK_EQ(ids.size(), size_t{128});
}

// Nodos en puertos consecutivos de una misma IP deben repartirse por todo
// el anillo, no amontonarse. Se divide el anillo en 8 tramos iguales: con
// 128 nodos se esperan ~16 por tramo. Igual con claves parecidas.
TEST(hash_reparte_uniforme_textos_parecidos) {
    Hash h(32);
    auto buckets = [&](auto makeText) {
        vector<int> count(8, 0);
        for (int i = 0; i < 128; i++) count[h.id(makeText(i)) >> 29]++;
        return count;
    };
    auto nodes = buckets([](int i) { return "127.0.0.1:" + to_string(5000 + i); });
    auto keys = buckets([](int i) { return "clave" + to_string(i); });
    for (int b = 0; b < 8; b++) {
        CHECK(nodes[b] >= 6 && nodes[b] <= 28);
        CHECK(keys[b] >= 6 && keys[b] <= 28);
    }
}

// ---------------------------------------------------------- FingerTable

// Figura 1 del enunciado: m = 4, nodos 0,1,3,5,8,10,12,14.
static const vector<uint64_t> figura1 = {0, 1, 3, 5, 8, 10, 12, 14};

TEST(fingerTable_figura1_dedos_del_nodo0) {
    RingMath ring(4);
    FingerTable t(ring, nodeAt(0), 3);
    fillIdeal(t, ring, figura1);
    CHECK_EQ(t.start(0), uint64_t{1});
    CHECK_EQ(t.start(3), uint64_t{8});
    CHECK_EQ(t.finger(0)->id, uint64_t{1});
    CHECK_EQ(t.finger(1)->id, uint64_t{3});
    CHECK_EQ(t.finger(2)->id, uint64_t{5});
    CHECK_EQ(t.finger(3)->id, uint64_t{8});
    CHECK_EQ(t.validFingerCount(), size_t{4});
    CHECK_EQ(t.successor().id, uint64_t{1});
    // La clave 11 vive en 12; el dedo que mas se acerca sin pasarse es 8.
    CHECK_EQ(bruteSuccessor(11, figura1), uint64_t{12});
    CHECK_EQ(t.closestPrecedingNode(11).id, uint64_t{8});
    // Si la clave cae en ]0, sucesor], no hay dedo previo: devuelve self.
    CHECK_EQ(t.closestPrecedingNode(1).id, uint64_t{0});
}

TEST(fingerTable_nodo_solo) {
    FingerTable t(RingMath(8), nodeAt(42), 3);
    CHECK_EQ(t.successor().id, uint64_t{42});
    CHECK(!t.predecessor());
    CHECK_EQ(t.validFingerCount(), size_t{0});
    CHECK_EQ(t.closestPrecedingNode(7).id, uint64_t{42});
    CHECK_EQ(t.snapshot().size(), size_t{8});
    CHECK_THROWS(t.finger(8));
    CHECK_THROWS(FingerTable(RingMath(8), nodeAt(1), 0));
}

TEST(fingerTable_lista_de_sucesores) {
    FingerTable t(RingMath(8), nodeAt(10), 3);
    // Quita al propio nodo y los repetidos, y recorta a r = 3.
    t.setSuccessors({nodeAt(20), nodeAt(20), nodeAt(10), nodeAt(30), nodeAt(40), nodeAt(50)});
    auto s = t.successors();
    CHECK_EQ(s.size(), size_t{3});
    CHECK_EQ(s[0].id, uint64_t{20});
    CHECK_EQ(s[2].id, uint64_t{40});
    CHECK_EQ(t.finger(0)->id, uint64_t{20}); // dedo 0 = sucesor
    // Llega un nodo nuevo entre 10 y 20: pasa al frente, el ultimo sale.
    t.setSuccessor(nodeAt(15));
    s = t.successors();
    CHECK_EQ(s.size(), size_t{3});
    CHECK_EQ(s[0].id, uint64_t{15});
    CHECK_EQ(s[2].id, uint64_t{30});
    CHECK_EQ(t.finger(0)->id, uint64_t{15});
}

TEST(fingerTable_removeNode_adopta_siguiente_sucesor) {
    RingMath ring(4);
    FingerTable t(ring, nodeAt(0), 3);
    fillIdeal(t, ring, figura1);
    t.setPredecessor(nodeAt(14));
    CHECK(t.removeNode(nodeAt(1)));
    CHECK_EQ(t.successor().id, uint64_t{3});
    CHECK_EQ(t.finger(0)->id, uint64_t{3});
    CHECK_EQ(t.successors().size(), size_t{2});
    CHECK(t.removeNode(nodeAt(8)));
    CHECK(!t.finger(3));
    CHECK_EQ(t.validFingerCount(), size_t{3});
    CHECK(t.removeNode(nodeAt(14)));
    CHECK(!t.predecessor());
    CHECK(!t.removeNode(nodeAt(9))); // no estaba
}

TEST(fingerTable_predecesor_propio_es_vacio) {
    FingerTable t(RingMath(8), nodeAt(10), 3);
    t.setPredecessor(nodeAt(10));
    CHECK(!t.predecessor());
    t.setPredecessor(nodeAt(5));
    CHECK_EQ(t.predecessor()->id, uint64_t{5});
    t.setPredecessor(nullopt);
    CHECK(!t.predecessor());
}

// Busqueda iterativa simulada sobre tablas ideales: debe llegar siempre al
// responsable correcto, y en promedio en ~ (1/2) log2 N saltos (Chord, 2001).
// Adelanto de lo que hara ChordRouter en la fase 2.
TEST(fingerTable_busqueda_iterativa_correcta_y_logaritmica) {
    const int m = 16;
    RingMath ring(m);
    mt19937_64 rng(2026);
    for (size_t n : {8u, 16u, 32u, 64u, 128u}) {
        set<uint64_t> idSet;
        while (idSet.size() < n) idSet.insert(rng() & (ring.ringSize() - 1));
        vector<uint64_t> ids(idSet.begin(), idSet.end());

        deque<FingerTable> tables; // FingerTable no se mueve (tiene mutex)
        for (uint64_t id : ids) {
            tables.emplace_back(ring, nodeAt(id), 3);
            fillIdeal(tables.back(), ring, ids);
        }
        auto tableOf = [&](uint64_t id) -> FingerTable& {
            return tables[lower_bound(ids.begin(), ids.end(), id) - ids.begin()];
        };

        long totalHops = 0;
        int maxHops = 0;
        const int lookups = 500;
        for (int q = 0; q < lookups; q++) {
            uint64_t key = rng() & (ring.ringSize() - 1);
            uint64_t current = ids[rng() % n];
            int hops = 0;
            for (;;) {
                FingerTable& t = tableOf(current);
                uint64_t succ = t.successor().id;
                if (ring.inRange(key, current, succ)) { current = succ; break; }
                uint64_t next = t.closestPrecedingNode(key).id;
                if (next == current) { current = succ; break; }
                current = next;
                hops++;
                if (hops > m) break;
            }
            CHECK_EQ(current, bruteSuccessor(key, ids));
            totalHops += hops;
            maxHops = max(maxHops, hops);
        }
        double avg = double(totalHops) / lookups;
        cout << "    N=" << n << " saltos promedio=" << avg
             << " max=" << maxHops << " log2(N)=" << log2(double(n)) << "\n";
        CHECK(avg <= log2(double(n)));
        CHECK(maxHops <= m);
    }
}

int main() { return runAllTests(); }
