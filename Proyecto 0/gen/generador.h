#ifndef GENERADOR_H
#define GENERADOR_H
#include "../config/config.h"
#include "../struct/carro.h"

double genExponencial(double media);

double genVelocidad(const Params *params);

TipoVehiculo genTipoVehiculo(const Params *params);

Carro genVehiculo(
    int id,
    double longitud_puente,
    Direccion origen,
    const Params *params
);

#endif
