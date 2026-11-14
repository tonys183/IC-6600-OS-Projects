#pragma once
#include "../structs/node.h"
#include "../structs/nodeStatus.h"

// representa al nodo que corre en este proceso
// registra los handlers en el dispatcher, inicializa el mapa
// hace start, stop y leave
// OFFLINE -> STARTING -> ACTIVE, ACTIVE -> LEAVING -> OFFLINE y leave es para simular una caída abrupta, puede servir para los experiments
// ejecuta los comandos de la 3.7 y devuelve el resultado