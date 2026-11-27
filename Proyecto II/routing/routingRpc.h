// Lo que routing necesita de la red, como interfaz abstracta.
//
// ChordRouter no conoce sockets ni formatos de mensaje: llama a estos
// metodos y la implementacion real (sobre communication/RpcClient) arma
// los mensajes FIND_SUCCESSOR / SUCCESSOR_REPLY y PING / PONG. En las
// pruebas se usa una red simulada en memoria con la misma interfaz.
//
// Contrato del mensaje FIND_SUCCESSOR (para quien implemente el handler y
// la serializacion del payload):
//   peticion:  id buscado + lista de ids excluidos (puede ir vacia)
//   respuesta: done (0/1) + nodo (id, ip, puerto)
// El nodo que recibe la peticion responde con ChordRouter::localStep.
#pragma once
#include <cstdint>
#include <optional>
#include <vector>
#include "../structs/node.h"

// Un paso de la busqueda iterativa, tal como lo responde un nodo.
struct FindStep {
    bool done;  // true: `node` es el responsable (sucesor de id)
                // false: `node` es el siguiente nodo al que preguntar
    Node node;
};

class RoutingRpc {
public:
    virtual ~RoutingRpc() = default;

    // Pide a `target` un paso de busqueda para `id`, sin considerar los
    // nodos en `excluded`. nullopt si `target` no respondio (tras los
    // reintentos y el tiempo de espera que maneje la implementacion).
    virtual std::optional<FindStep> findSuccessorStep(const Node& target, uint64_t id,
                                                      const std::vector<uint64_t>& excluded) = 0;

    // true si `target` respondio PONG.
    virtual bool ping(const Node& target) = 0;
};
