#ifndef BITSET_H
#define BITSET_H
#include <stddef.h>
#include <stdint.h>
#include "tools/pair/pair.h"

typedef struct {
    size_t inicio;
    size_t cantidad;
} columna_memoria;

typedef struct {
    uint64_t *datos;
    size_t palabras;
    size_t columnas;
} bits_bloque;

typedef struct {
    long long *coordenadas;
    uint64_t *bits_a;
    uint64_t *bits_b;
} recursos_bits;

bits_bloque preparar_bits_a(recursos_bits *r, const pair_ll *puntos, const columna_memoria *columnas, 
                                   size_t pesadas, size_t capacidad, size_t *alturas);
bits_bloque preparar_bits_b(recursos_bits *r, const pair_ll *puntos, const columna_memoria *columnas, 
                                   size_t pesadas, size_t capacidad, size_t alturas, const bits_bloque *a);
uint64_t comunes_bits(const bits_bloque *a, size_t i, const bits_bloque *b, size_t j);

#endif
