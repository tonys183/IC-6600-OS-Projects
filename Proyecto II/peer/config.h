#pragma once
#include <chrono>
#include <memory>
#include <string>

class ChordNode;

struct Settings {
    // red
    int m = 8; // bits del espacio de ids, >= 8 según enunciado.
    int k = 3;// replicas en los k sucesores, según enunciado 3.
    //int successorListSize = 4;  Posible mejora para la caída del 30 % de los nodos simultáneos

    // hilos del proceso
    std::chrono::milliseconds stabilizeInterval{500}; // Stabilizer
    std::chrono::milliseconds fixFingersInterval{300}; // FingerFixer (un dedo por ciclo)
    std::chrono::milliseconds pingInterval{1000}; // Supervisor
    int failureThreshold = 3; // pings fallidos seguidos antes de dar un nodo por caido
                              // opcional, se puede quitar

    // comunicacion
    std::chrono::milliseconds rpcTimeout{1000}; // espera por respuesta
    int rpcRetries = 3; // reintentos antes de rendirse
};

class Config {
public:
    const Settings settings;
    Config(Settings s): settings(std::move(s)) {}
    
    const Settings& settings() const {
        return settings;
    }

    // unique_ptr: ptr inteligente, hace delete él solo cuando ya no se necesita
    // también para los hilos y cierra el socket solo
    std::unique_ptr<ChordNode> buildNode(std::string ip, uint16_t port) const;
};