#include "RpcClient.h"
#include "socket.h"

#include <stdexcept>
#include <utility>

namespace dht {

RpcClient::RpcClient(Node self, std::chrono::milliseconds timeout, int retries)
    : self_(std::move(self)), timeout_(timeout), retries_(retries) {
    if (timeout_.count() <= 0 || retries_ < 0) {
        throw std::invalid_argument("Timeout must be positive and retry count must be non-negative");
    }
}

bool RpcClient::ping(const Node& destination) {

    const Message request(nextId_.fetch_add(1), self_, MessageType::PING);

    for (int remaining = retries_; remaining >= 0; --remaining) {
        try {
            auto connection = Socket::connectTo(destination.ip, destination.port, timeout_);
            connection.sendMessage(request, timeout_);
            const Message reply = connection.receiveMessage(timeout_);

            return reply.messageType == MessageType::PONG
                && reply.messageId == request.messageId
                && reply.sender == destination;
        } catch (const SocketError&) {
            // La conexión de este intento se cierra al salir del bloque.
            // El próximo intento abrirá otra.
        }
    }
    return false;
}

}
