// Busqueda del responsable de un id. Enunciado, secciones 3.3 y 3.4.
//
// Busqueda ITERATIVA: el nodo que pregunta va saltando el mismo. En cada
// paso le pide a un nodo "lo que sepas de id" y este responde con
// localStep: o el responsable (done), o el nodo mas cercano a id que conoce
// (siguiente salto). Cada salto reduce al menos a la mitad la distancia
// restante, de ahi los O(log N) saltos.
//
// Se eligio iterativa en lugar de recursiva porque:
//   - El que pregunta controla tiempos de espera y reintentos, y puede
//     rodear nodos caidos sin depender de que los intermedios lo hagan.
//   - No hay cadenas de RPC sincronas que mantengan conexiones abiertas en
//     todo el camino (riesgo de bloqueo si los servidores tienen pocos hilos).
//   - Contar saltos y mensajes para los experimentos es directo.
//
// Tolerancia a fallos: se lleva el camino recorrido. Si un nodo no
// responde, se agrega a una lista de excluidos y se vuelve a preguntar al
// nodo anterior del camino, que entonces sugiere una alternativa (otro dedo
// u otro sucesor). Si el que no responde es el propio responsable, con
// verify = true se detecta con un ping y se obtiene el siguiente vivo.
//
// No guarda estado propio: es seguro usarlo desde varios hilos mientras la
// FingerTable y el RoutingRpc lo sean.
#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>
#include "../structs/node.h"
#include "fingerTable.h"
#include "ringMath.h"
#include "routingRpc.h"

struct LookupOptions {
    // Nodos que no deben usarse (p. ej. un responsable que ya fallo).
    std::vector<uint64_t> exclude;
    // Confirmar con ping que el responsable encontrado esta vivo.
    bool verify = false;
};

struct LookupResult {
    bool ok = false;
    std::optional<Node> node;      // responsable, si ok
    uint32_t hops = 0;             // nodos remotos que respondieron un paso
    uint32_t messages = 0;         // RPC intentados (incluye fallidos y pings)
    std::vector<Node> unreachable; // nodos que no respondieron en el camino
    std::string error;
};

class ChordRouter {
public:
    ChordRouter(RingMath ring, FingerTable& table, RoutingRpc& rpc);

    // Respuesta local a FIND_SUCCESSOR (lo que ejecuta el handler):
    //   si id en ]self, sucesor]  -> done, sucesor
    //   si no                     -> siguiente = dedo mas cercano antes de id
    FindStep localStep(uint64_t id, const std::vector<uint64_t>& excluded = {}) const;

    // Responsable de id, empezando por este nodo.
    LookupResult findSuccessor(uint64_t id, const LookupOptions& options = {}) const;

    // Igual, pero el primer paso se le pide a `start` (usado en el join,
    // cuando la tabla propia aun esta vacia).
    LookupResult findSuccessorFrom(const Node& start, uint64_t id,
                                   const LookupOptions& options = {}) const;

    // Pasos 1 y 2 del join (seccion 3.4): resuelve succ(self) a traves de
    // `bootstrap`, lo fija como sucesor e inicializa los dedos. Falla si el
    // bootstrap no responde o si ya existe otro nodo con el mismo id.
    // Avisar al sucesor (NOTIFY) y la transferencia de claves quedan para
    // ring_maintenance y storage.
    LookupResult joinVia(const Node& bootstrap) const;

    // fix_fingers de una entrada: recalcula dedo[i] = succ(start(i)).
    // Pensado para que el hilo FingerFixer lo llame con i = 1, 2, ..., m-1
    // de forma ciclica. El dedo 0 es el sucesor y lo mantiene stabilize a
    // traves de la lista de sucesores, asi que i = 0 no hace nada.
    // Devuelve si la entrada quedo con un nodo valido.
    bool refreshFinger(int i) const;

    // Limite de pasos de una busqueda (incluye reintentos tras fallos).
    int maxSteps() const { return 4 * ring_.bits() + 8; }

private:
    LookupResult lookup(std::vector<Node> path, uint64_t id, const LookupOptions& options) const;

    RingMath ring_;
    FingerTable& table_;
    RoutingRpc& rpc_;
};
