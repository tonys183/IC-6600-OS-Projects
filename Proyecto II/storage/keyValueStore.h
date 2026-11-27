// Almacen local de pares clave-valor de este nodo. Enunciado, seccion 3.5.
//
// El rol de cada par (primario o replica) no se guarda: se deduce de la
// posicion de su id en el anillo. Este nodo es primario de las claves en
// ]predecesor, self]; todo lo demas que guarda son replicas. Asi, cuando el
// predecesor cambia (entra un nodo o muere uno), los roles quedan correctos
// en cuanto se llama a setOwnership, sin recorrer ni reescribir el almacen.
//
// Cada par lleva una version. El responsable la incrementa en cada escritura
// y las replicas solo aceptan versiones mas nuevas, para que una replica o
// transferencia atrasada no pise un valor reciente.
#pragma once
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>
#include "../routing/ringMath.h"

class KeyValueStore {
public:
    enum class Role { PRIMARY, REPLICA };

    struct Item {
        std::string key;
        uint64_t id;      // hash(key)
        std::string value;
        uint64_t version; // >= 1
    };

    explicit KeyValueStore(RingMath ring) : ring_(ring) {}

    // Tramo del que este nodo es responsable: ]predecessorId, selfId].
    // Sin predecesor (anillo de un nodo, o predecesor aun desconocido) el
    // nodo es responsable de todo el anillo, que es el estado inicial.
    void setOwnership(uint64_t selfId, std::optional<uint64_t> predecessorId);
    bool owns(uint64_t id) const;
    Role roleOf(uint64_t id) const;

    // Escritura del responsable (PUT): asigna version = anterior + 1 y la
    // devuelve, para propagarla a las replicas.
    uint64_t putPrimary(const std::string& key, uint64_t id, const std::string& value);

    // Escritura que llega de otro nodo (REPLICATE, TRANSFER). Solo se aplica
    // si item.version es mayor que la guardada. Devuelve si se aplico.
    bool putVersioned(const Item& item);

    std::optional<std::string> get(const std::string& key) const;
    std::optional<Item> getItem(const std::string& key) const;
    bool erase(const std::string& key);

    // Pares con id en ]from, to] (copia / extraccion para TRANSFER).
    std::vector<Item> itemsIn(uint64_t from, uint64_t to) const;
    std::vector<Item> takeIn(uint64_t from, uint64_t to);

    std::vector<Item> items(Role role) const;
    std::vector<Item> allItems() const;
    std::size_t count(Role role) const;
    std::size_t size() const;

private:
    struct Entry {
        std::string value;
        uint64_t id;
        uint64_t version;
    };

    static Item toItem(const std::string& key, const Entry& entry) {
        return Item{key, entry.id, entry.value, entry.version};
    }

    // Requiere mutex_ tomado.
    Role roleOfLocked(uint64_t id) const;

    RingMath ring_;
    mutable std::mutex mutex_;
    std::unordered_map<std::string, Entry> data_;
    uint64_t selfId_ = 0;
    std::optional<uint64_t> predecessorId_; // vacio => responsable de todo
};
