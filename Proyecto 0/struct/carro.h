#ifndef CARRO_H
#define CARRO_H

#include "direccion.h"

typedef enum {
    CARRO,
    AMBULANCIA
} TipoVehiculo;

typedef struct {
    int id;
    Direccion origen;
    TipoVehiculo tipo;
    double velocidad;
    double tiempo_llegada;
    double tiempo_cruce;
    int turno_fifo_global;
    int turno_fifo_origen;
} Carro;

#endif
