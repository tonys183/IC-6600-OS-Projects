// Pruebas de storage/: KeyValueStore.
#include "../check.h"
#include "../../storage/keyValueStore.h"

#include <algorithm>
#include <string>
#include <thread>
#include <vector>

using namespace std;
using Role = KeyValueStore::Role;

static KeyValueStore::Item item(const string& key, uint64_t id, const string& value, uint64_t version) {
    return KeyValueStore::Item{key, id, value, version};
}

TEST(store_nodo_solo_es_primario_de_todo) {
    KeyValueStore s{RingMath(8)};
    s.putPrimary("a", 10, "x");
    s.putPrimary("b", 200, "y");
    CHECK(s.owns(0));
    CHECK(s.owns(255));
    CHECK_EQ(s.count(Role::PRIMARY), size_t{2});
    CHECK_EQ(s.count(Role::REPLICA), size_t{0});
    CHECK(*s.get("a") == "x");
    CHECK(!s.get("zzz"));
}

TEST(store_rol_derivado_del_predecesor) {
    KeyValueStore s{RingMath(8)};
    s.putPrimary("k10", 10, "v");
    s.putPrimary("k50", 50, "v");
    s.putPrimary("k250", 250, "v");
    // Soy 60 con predecesor 40: primario de ]40, 60].
    s.setOwnership(60, 40);
    CHECK(s.roleOf(50) == Role::PRIMARY);
    CHECK(s.roleOf(10) == Role::REPLICA);
    CHECK(s.roleOf(250) == Role::REPLICA);
    CHECK_EQ(s.count(Role::PRIMARY), size_t{1});
    CHECK_EQ(s.count(Role::REPLICA), size_t{2});
    // Muere el predecesor 40 y el nuevo es 5: asumo ]5, 60] sin mover nada.
    s.setOwnership(60, 5);
    CHECK(s.roleOf(10) == Role::PRIMARY);
    CHECK_EQ(s.count(Role::PRIMARY), size_t{2});
    // Tramo que da la vuelta: soy 20 con predecesor 240 => ]240, 20].
    s.setOwnership(20, 240);
    CHECK(s.roleOf(250) == Role::PRIMARY);
    CHECK(s.roleOf(10) == Role::PRIMARY);
    CHECK(s.roleOf(50) == Role::REPLICA);
    auto primaries = s.items(Role::PRIMARY);
    CHECK_EQ(primaries.size(), size_t{2});
    // Sin predecesor vuelve a ser responsable de todo.
    s.setOwnership(20, nullopt);
    CHECK_EQ(s.count(Role::PRIMARY), size_t{3});
}

TEST(store_versiones_del_primario) {
    KeyValueStore s{RingMath(8)};
    CHECK_EQ(s.putPrimary("a", 1, "v1"), uint64_t{1});
    CHECK_EQ(s.putPrimary("a", 1, "v2"), uint64_t{2});
    CHECK_EQ(s.getItem("a")->version, uint64_t{2});
    CHECK(*s.get("a") == "v2");
}

TEST(store_replica_solo_acepta_versiones_nuevas) {
    KeyValueStore s{RingMath(8)};
    CHECK(s.putVersioned(item("a", 1, "v3", 3)));
    CHECK(!s.putVersioned(item("a", 1, "v2", 2))); // atrasada
    CHECK(!s.putVersioned(item("a", 1, "otra", 3))); // repetida
    CHECK(*s.get("a") == "v3");
    CHECK(s.putVersioned(item("a", 1, "v4", 4)));
    CHECK(*s.get("a") == "v4");
    // Un primario que hereda la clave sigue la secuencia de versiones.
    CHECK_EQ(s.putPrimary("a", 1, "v5"), uint64_t{5});
}

TEST(store_itemsIn_y_takeIn) {
    KeyValueStore s{RingMath(8)};
    for (uint64_t id : {5, 30, 31, 100, 250}) s.putPrimary("k" + to_string(id), id, "v");
    // ]30, 100] => 31 y 100
    auto in = s.itemsIn(30, 100);
    CHECK_EQ(in.size(), size_t{2});
    CHECK_EQ(s.size(), size_t{5});
    // ]200, 10] da la vuelta => 250 y 5, y se extraen
    auto taken = s.takeIn(200, 10);
    CHECK_EQ(taken.size(), size_t{2});
    CHECK_EQ(s.size(), size_t{3});
    CHECK(!s.get("k5"));
    CHECK(!s.get("k250"));
    vector<uint64_t> ids;
    for (auto& it : taken) ids.push_back(it.id);
    sort(ids.begin(), ids.end());
    CHECK_EQ(ids[0], uint64_t{5});
    CHECK_EQ(ids[1], uint64_t{250});
}

TEST(store_erase_y_allItems) {
    KeyValueStore s{RingMath(8)};
    s.putPrimary("a", 1, "x");
    s.putPrimary("b", 2, "y");
    CHECK(s.erase("a"));
    CHECK(!s.erase("a"));
    CHECK_EQ(s.allItems().size(), size_t{1});
}

// Varios hilos escribiendo y leyendo a la vez (correr tambien con
// sanitizers para detectar carreras o memoria invalida).
TEST(store_concurrente) {
    KeyValueStore s{RingMath(16)};
    vector<thread> threads;
    for (int t = 0; t < 8; t++) {
        threads.emplace_back([&s, t] {
            for (int i = 0; i < 500; i++) {
                string key = "k" + to_string(t) + "_" + to_string(i);
                s.putPrimary(key, static_cast<uint64_t>(t * 1000 + i), "v");
                s.get(key);
                s.count(Role::PRIMARY);
                if (i % 50 == 0) s.setOwnership(100, static_cast<uint64_t>(i));
            }
        });
    }
    for (auto& th : threads) th.join();
    CHECK_EQ(s.size(), size_t{4000});
}

int main() { return runAllTests(); }
