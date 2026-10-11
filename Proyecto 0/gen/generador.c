#include <math.h>
#include <stdlib.h>
#include "generador.h"
#include <math.h>
#include <stdlib.h>
#include <pthread.h>
#include "generador.h"

static pthread_mutex_t candado_random = PTHREAD_MUTEX_INITIALIZER;

static double genUniforme(void) {
    pthread_mutex_lock(&candado_random);
    int valor = rand();
    pthread_mutex_unlock(&candado_random);
    return (valor + 1.0) / (RAND_MAX + 2.0);
}

double genExponencial(double media) {
    double u = genUniforme(); 
    return -media * log(1 - u); 
}

double genVelocidad(const Params *params) {
    double r = genUniforme();
    return params->velocidad_min + r * (params->velocidad_max - params->velocidad_min);
}

TipoVehiculo genTipoVehiculo(const Params *params) {
    double r = genUniforme();
    return (r < params->probabilidad_ambulancia) ?  AMBULANCIA : CARRO;
}

Carro genVehiculo(
    int id,
    double longitud_puente,
    Direccion origen,
    const Params *params
) {
    Carro vehiculo;

    vehiculo.id = id;
    vehiculo.origen = origen;
    vehiculo.tipo = genTipoVehiculo(params);
    vehiculo.velocidad = genVelocidad(params);
    vehiculo.tiempo_llegada = genExponencial(params->media_llegada);
    vehiculo.tiempo_cruce = longitud_puente/vehiculo.velocidad;

    return vehiculo;
}
