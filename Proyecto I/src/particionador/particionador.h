#ifndef PARTICIONADOR_H
#define PARTICIONADOR_H
#include <stddef.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include "tools/pair/pair.h"
#include "tools/hll/hll.h"

typedef struct {
    uint64_t offset_bytes;
    uint64_t cantidad_puntos;
    long long min_y;
    long long max_y;
    uint64_t min_columna;
    uint64_t max_columna;
} registro_bloque;

#define UMBRAL_DETALLADO 128
#define GRUPOS_COLUMNAS (UMBRAL_DETALLADO - 1 + sizeof(size_t) * CHAR_BIT)

typedef struct {
    uint64_t cantidad;
    unsigned __int128 parejas;
    uint64_t puntos;
    size_t maxima;
} grupo_columnas;

typedef struct {
    uint64_t columnas;
    uint64_t puntos;
    uint64_t max_columna;
    hyperloglog alturas;
    grupo_columnas grupos[GRUPOS_COLUMNAS];
} estadisticas_columnas;

typedef struct {
    FILE *datos;
    FILE *indice;
    const char *ruta_datos;
    const char *ruta_indice;
    size_t capacidad;
    uint64_t total_puntos;
    registro_bloque pendiente;
    registro_bloque columna;
    pair_ll primero;
    estadisticas_columnas estadisticas;
} particionador;

int abrir_particionador(particionador *p, const char *datos, const char *indice, size_t capacidad);
int recibir_puntos(const pair_ll *puntos, size_t cantidad, void *contexto);
int cerrar_particionador(particionador *p, int estado);

#endif
