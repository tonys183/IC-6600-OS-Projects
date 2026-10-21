#include <stdio.h>
#include <stdint.h>
#include "particionador.h"
#include "tools/pair/pair.h"

static int cerrar_archivos(FILE *origen, FILE *datos, FILE *indice, int estado) {
    if (origen != NULL && fclose(origen)) estado = -1;
    if (datos != NULL && fclose(datos)) estado = -1;
    if (indice != NULL && fclose(indice)) estado = -1;
    return estado;
}

static int guardar_bloque(FILE *indice, const registro_bloque *bloque) {
    if (!bloque->cantidad_puntos) return 0;
    return fwrite(bloque, sizeof(*bloque), 1, indice) == 1 ? 0 : -1;
}

static int incorporar_columna(FILE *indice, registro_bloque *pendiente, const registro_bloque *columna, size_t capacidad) {
    if (columna->cantidad_puntos > capacidad) {
        if (guardar_bloque(indice, pendiente) ) return -1;
        pendiente->cantidad_puntos = 0;
        return guardar_bloque(indice, columna);
    }

    if (columna->cantidad_puntos > capacidad - pendiente->cantidad_puntos) {
        if (guardar_bloque(indice, pendiente) ) return -1;
        pendiente->cantidad_puntos = 0;
    }

    if (!pendiente->cantidad_puntos) *pendiente = *columna;
    else {
        pendiente->cantidad_puntos += columna->cantidad_puntos;
        if (columna->min_y < pendiente->min_y) pendiente->min_y = columna->min_y;
        if (columna->max_y > pendiente->max_y) pendiente->max_y = columna->max_y;
    }
    return 0;
}

static int escribir_particiones(FILE *entrada, FILE *datos, FILE *indice, size_t capacidad) {
    uint64_t total_puntos = 0;
    registro_bloque pendiente = {0};
    pair_ll actual;
    int leidos = fscanf(entrada, "%lld %lld", &actual.first, &actual.second);

    while (leidos == 2) {
        long long x = actual.first;
        registro_bloque columna = {
            .offset_bytes = total_puntos * sizeof(pair_ll),
            .cantidad_puntos = 0,
            .min_y = actual.second,
            .max_y = actual.second
        };

        do {
            if (fwrite(&actual, sizeof(actual), 1, datos) != 1) return -1;
            columna.cantidad_puntos++;
            columna.max_y = actual.second;
            total_puntos++;
            leidos = fscanf(entrada, "%lld %lld", &actual.first, &actual.second);
        } while (leidos == 2 && actual.first == x);

        if (incorporar_columna(indice, &pendiente, &columna, capacidad) ) return -1;
    }

    if (ferror(entrada) || leidos != EOF) return -1;
    return guardar_bloque(indice, &pendiente);
}

int particionar_columnas(const char *entrada, const char *ruta_datos, const char *ruta_indice, size_t capacidad) {
    if (!capacidad) return -1;
    FILE *origen = fopen(entrada, "r");
    if (origen == NULL) return -1;

    FILE *datos = fopen(ruta_datos, "wb");
    if (datos == NULL) return cerrar_archivos(origen, NULL, NULL, -1);
    FILE *indice = fopen(ruta_indice, "wb");
    if (indice == NULL) {
        cerrar_archivos(origen, datos, NULL, -1);
        remove(ruta_datos);
        return -1;
    }

    int estado = escribir_particiones(origen, datos, indice, capacidad);
    estado = cerrar_archivos(origen, datos, indice, estado);
    if (estado ) {
        remove(ruta_datos);
        remove(ruta_indice);
    }
    return estado;
}
