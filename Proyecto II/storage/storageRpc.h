// Lo que storage necesita de la red, como interfaz abstracta (igual que
// routing/routingRpc.h). La implementacion real arma los mensajes sobre
// communication/RpcClient; las pruebas usan una red simulada.
//
// Contrato de mensajes (para quien implemente handlers y payloads):
//   PUT       peticion: clave, valor
//             respuesta ACK: version + nodos que confirmaron la replica
//             (id, ip, puerto de cada uno)  |  ERROR: texto
//   GET       peticion: clave
//             respuesta VALUE: valor, version  |  ERROR "not found"
//   REPLICATE peticion: lista de pares (clave, id, valor, version)
//             respuesta ACK
//   TRANSFER  peticion: lista de pares (clave, id, valor, version)
//             respuesta ACK
// Las claves no traen saltos de linea (vienen de la consola), pero los
// valores podrian: conviene codificar cada campo con su longitud.
// En el receptor, cada mensaje se atiende con el handle* correspondiente
// de ReplicationManager.
#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>
#include "../structs/node.h"
#include "keyValueStore.h"

struct PutReply {
    bool ok = false;
    uint64_t version = 0;
    std::vector<Node> replicas; // nodos que confirmaron la replica
    std::string error;
};

struct GetReply {
    bool found = false;
    std::string value;
    uint64_t version = 0;
};

class StorageRpc {
public:
    virtual ~StorageRpc() = default;

    // nullopt / false: el destino no respondio (tras reintentos y timeout).
    virtual std::optional<PutReply> put(const Node& target, const std::string& key,
                                        const std::string& value) = 0;
    virtual std::optional<GetReply> get(const Node& target, const std::string& key) = 0;
    virtual bool replicate(const Node& target, const std::vector<KeyValueStore::Item>& items) = 0;
    virtual bool transfer(const Node& target, const std::vector<KeyValueStore::Item>& items) = 0;
};
