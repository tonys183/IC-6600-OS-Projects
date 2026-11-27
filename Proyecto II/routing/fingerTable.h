// Estado de enrutamiento de un nodo: tabla de dedos, lista de sucesores y
// predecesor. Enunciado, secciones 3.2 a 3.4.
//
//   dedo[i] = succ((n + 2^i) mod 2^m), i en [0, m-1]
//
// (el enunciado numera k = 1..m; aqui el indice empieza en 0, y dedo[0] es
// el sucesor inmediato).
//
// La lista de sucesores guarda los r primeros nodos que siguen a este en el
// anillo. Sirve para dos cosas: cuando el sucesor cae se adopta el siguiente
// vivo sin esperar a fix_fingers, y la replicacion usa los k primeros.
//
// Esta clase solo guarda y consulta; quien la llena son los hilos de
// ring_maintenance (stabilize, fix_fingers, ping) y el join. Es segura para
// usarse desde varios hilos: los lectores comparten el candado y toda
// consulta devuelve copias.
#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>
#include <shared_mutex>
#include <vector>
#include "../structs/node.h"
#include "ringMath.h"

class FingerTable {
public:
    struct Entry {
        int index;                 // i en [0, m-1]
        uint64_t start;            // (n + 2^i) mod 2^m
        std::optional<Node> node;  // vacio si aun no se conoce o se invalido
    };

    // successorListSize (r) debe ser >= 1; para replicar en k sucesores
    // conviene r >= k.
    FingerTable(RingMath ring, Node self, std::size_t successorListSize);

    const Node& self() const { return self_; }
    int size() const { return ring_.bits(); }
    std::size_t successorListCapacity() const { return successorListSize_; }

    // --- dedos ---
    uint64_t start(int i) const;
    std::optional<Node> finger(int i) const;
    void setFinger(int i, const Node& node);
    void clearFinger(int i);
    std::size_t validFingerCount() const;
    std::vector<Entry> snapshot() const;

    // --- sucesores ---
    // Primer sucesor conocido; el propio nodo si no conoce ninguno (anillo
    // de un solo nodo).
    Node successor() const;
    std::vector<Node> successors() const;
    // Fija el sucesor inmediato y conserva el resto de la lista detras.
    void setSuccessor(const Node& node);
    // Reemplaza la lista completa: quita duplicados y al propio nodo, y la
    // recorta a r. stabilize la arma como [sucesor] + lista del sucesor.
    void setSuccessors(const std::vector<Node>& nodes);

    // --- predecesor ---
    std::optional<Node> predecessor() const;
    void setPredecessor(const std::optional<Node>& node);

    // Olvida un nodo caido en todas partes: dedos, sucesores y predecesor.
    // Devuelve si aparecia en algun lado.
    bool removeNode(const Node& node);

    // El nodo conocido que mas se acerca a `id` sin alcanzarlo ni pasarlo,
    // es decir, con id en ]self, id[ y lo mas lejos posible de self.
    // Considera dedos y sucesores, salvo los ids en `excluded` (nodos que
    // no respondieron durante la busqueda en curso). Devuelve self si no hay
    // ninguno, lo que significa que el responsable es nuestro sucesor.
    Node closestPrecedingNode(uint64_t id, const std::vector<uint64_t>& excluded = {}) const;

    // El nodo conocido mas cercano despues de self (sucesores y dedos),
    // salvo los excluidos. Sin exclusiones coincide con successor(). Si el
    // sucesor y toda la lista cayeron, recurre a los dedos. Devuelve self si
    // no conoce a nadie.
    Node nearestSuccessor(const std::vector<uint64_t>& excluded = {}) const;

private:
    void checkIndex(int i) const;
    // Requieren mutex_ tomado en escritura.
    void normalizeSuccessorsLocked(const std::vector<Node>& nodes);
    void syncFirstFingerLocked();

    RingMath ring_;
    Node self_;
    std::size_t successorListSize_;

    mutable std::shared_mutex mutex_;
    std::vector<std::optional<Node>> fingers_; // m entradas
    std::vector<Node> successors_;             // a lo sumo r, sin self ni repetidos
    std::optional<Node> predecessor_;
};
