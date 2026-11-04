#include <stddef.h>
#include <math.h>
#include "hll.h"

void hll_agregar(hyperloglog *hll, long long valor) {
    uint64_t hash = (uint64_t)valor + UINT64_C(0x9e3779b97f4a7c15);
    hash = (hash ^ (hash >> 30)) * UINT64_C(0xbf58476d1ce4e5b9);
    hash = (hash ^ (hash >> 27)) * UINT64_C(0x94d049bb133111eb);
    hash ^= hash >> 31;

    size_t indice = hash >> (64-HLL_BITS);
    uint64_t resto = (hash << HLL_BITS) | (UINT64_C(1) << (HLL_BITS-1));
    uint8_t rango = (uint8_t)(__builtin_clzll(resto) + 1);
    if (rango > hll->registros[indice]) hll->registros[indice] = rango;
}

double hll_estimar(const hyperloglog *hll) {
    double suma = 0;
    size_t vacios = 0;
    for (size_t i = 0; i < HLL_REGISTROS; i++) {
        suma += 1.0 / (UINT64_C(1) << hll->registros[i]);
        if (!hll->registros[i]) vacios++;
    }

    double m = HLL_REGISTROS;
    double alfa = 0.7213 / (1 + 1.079/m);
    double estimado = alfa * m * m / suma;
    if (estimado <= 2.5*m && vacios) estimado = m * log(m/vacios);
    return estimado;
}
