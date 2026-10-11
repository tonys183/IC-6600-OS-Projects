#ifndef SIMULACION_GUI_H
#define SIMULACION_GUI_H

#include "../struct/puente.h"
#include "../config/config.h"
#include "../struct/direccion.h"

#define MODO_FIFO 1
#define MODO_SEMAFORO 2
#define MODO_OFICIALES 3

void iniciar_gui(Puente *puente, Config *config, int modo_simulacion, volatile Direccion *estado_direccion, volatile int *cupo_oficial);

#endif
