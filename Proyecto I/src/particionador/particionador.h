#ifndef PARTICIONADOR_H
#define PARTICIONADOR_H
#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint64_t offset_bytes;
    uint64_t cantidad_puntos;
    long long min_y;
    long long max_y;
} registro_bloque;

int particionar_columnas(const char *entrada, const char *ruta_datos, const char *ruta_indice, size_t capacidad);
#endif
