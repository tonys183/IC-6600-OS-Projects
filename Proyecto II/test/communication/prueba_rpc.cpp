#include "communication/RpcClient.h"
#include "communication/messageDispatcher.h"
#include "communication/socket.h"

#include <chrono>
#include <exception>
#include <iostream>
#include <string>

using namespace std::chrono_literals;

int main(int argc, char* argv[]) {
    if (argc != 2) {
        std::cerr << "Usage: prueba_rpc servidor|cliente\n";
        return 2;
    }

    const std::string modo = argv[1];
    const Node nodoA(10, "127.0.0.1", 5001);
    const Node nodoB(20, "127.0.0.1", 5002);

    try {
        if (modo == "servidor") {
            MessageDispatcher dispatcher;
            dispatcher.registerHandler(MessageType::PING, [nodoB](const Message& ping) {
                return Message(ping.messageId, nodoB, MessageType::PONG);
            });

            auto listener = Socket::listenOn(nodoB.port);
            std::cout << "B escucha en " << nodoB.address() << std::endl;
            for (;;) {
                auto conexion = listener.acceptConnection(1s);
                if (!conexion) continue;
                auto solicitud = conexion->receiveMessage(2s);
                auto respuesta = dispatcher.dispatch(solicitud);
                conexion->sendMessage(respuesta, 2s);
                std::cout << "B recibio PING y envio PONG. ID: " << respuesta.messageId << '\n';
                return 0;
            }
        }

        if (modo == "cliente") {
            dht::RpcClient cliente(nodoA, 1s, 1);
            if (cliente.ping(nodoB)) {
                std::cout << "A recibio un PONG valido de B\n";
                return 0;
            }
            std::cerr << "Node A did not receive a valid PONG from node B\n";
            return 1;
        }

        std::cerr << "Unknown mode. Use servidor or cliente.\n";
        return 2;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
