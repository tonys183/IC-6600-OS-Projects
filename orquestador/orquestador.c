#define _POSIX_C_SOURCE 200809L
#define _FILE_OFFSET_BITS 64
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <sys/types.h>
#include "structs/pair.h"
#include "depurador/depurador.h"
#include "contador/contador.h"
#include "orquestador.h"

typedef struct {
    uint64_t offset_bytes;
    uint64_t cantidad_puntos;
} registro_bloque;

static int cerrar_archivos(FILE *a, FILE *b, FILE *c, int estado) {
    if (a != NULL && fclose(a) != 0) estado = -1;
    if (b != NULL && fclose(b) != 0) estado = -1;
    if (c != NULL && fclose(c) != 0) estado = -1;
    return estado;
}

static int guardar_bloque(FILE *indice, uint64_t inicio, uint64_t cantidad) {
    registro_bloque bloque = {
        .offset_bytes = inicio * sizeof(pair_ll),
        .cantidad_puntos = cantidad
    };

    return fwrite(&bloque, sizeof(bloque), 1, indice) == 1 ? 0 : -1;
}

static int escribir_particiones(FILE *entrada, FILE *datos, FILE *indice, size_t capacidad) {
    uint64_t total_puntos = 0;
    uint64_t inicio_bloque = 0;
    uint64_t puntos_bloque = 0;

    pair_ll actual;
    int leidos = fscanf(entrada, "%lld %lld", &actual.first, &actual.second);

    while (leidos == 2) {
        long long x_columna = actual.first;
        uint64_t inicio_columna = total_puntos;
        uint64_t puntos_columna = 0;

        do {
            puntos_columna++;

            if (puntos_columna > capacidad) {
                fprintf(stderr,
                        "La columna x=%lld supera la capacidad del bloque\n",
                        x_columna);
                return -2;
            }

            if (fwrite(&actual, sizeof(actual), 1, datos) != 1) return -1;

            total_puntos++;
            leidos = fscanf(entrada, "%lld %lld", &actual.first, &actual.second);

        } while (leidos == 2 && actual.first == x_columna);

        if (puntos_columna > capacidad - puntos_bloque) {
            if (guardar_bloque(indice, inicio_bloque, puntos_bloque)) return -1;
            inicio_bloque = inicio_columna;
            puntos_bloque = 0;
        }

        puntos_bloque += puntos_columna;
    }

    if (ferror(entrada) || leidos != EOF) return -1;
    if (puntos_bloque > 0) return guardar_bloque(indice, inicio_bloque, puntos_bloque);
    return 0;
}

static int particionar_columnas(const char *entrada, const char *ruta_datos, const char *ruta_indice, size_t capacidad) {
    FILE *origen = fopen(entrada, "r");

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
    if (estado) { remove(ruta_datos); remove(ruta_indice); }

    return estado;
}

static int preparar_bloques(const char *entrada, const char *ordenado, const char *datos, const char *indice, size_t ram_mb, size_t *capacidad_bloque) {
    size_t capacidad = 0;
    size_t auxiliar = 0;

    if (ordenar_externo(entrada, ordenado, ram_mb, &capacidad, &auxiliar) != EXIT_SUCCESS) return -1;

    *capacidad_bloque = capacidad / 2;

    if (*capacidad_bloque == 0) return -1;

    return particionar_columnas(
        ordenado, datos, indice, *capacidad_bloque
    );
}

static int cargar_bloque(FILE *datos,
                        const registro_bloque *bloque,
                        pair_ll *buffer) {
    if (fseeko(datos, (off_t)bloque->offset_bytes, SEEK_SET) != 0) {
        return -1;
    }

    size_t n = (size_t)bloque->cantidad_puntos;

    return fread(buffer, sizeof(*buffer), n, datos) == n
           ? 0 : -1;
}

static int recorrer_bloques(FILE *datos,
                           FILE *indice_a,
                           FILE *indice_b,
                           pair_ll *a,
                           pair_ll *b,
                           big_t *total) {
    registro_bloque bloque_a;
    registro_bloque bloque_b;

    *total = 0;

    while (fread(&bloque_a, sizeof(bloque_a), 1, indice_a) == 1) {
        if (cargar_bloque(datos, &bloque_a, a) != 0) {
            return -1;
        }

        *total += contar_interno(
            a, bloque_a.cantidad_puntos
        );

        off_t siguiente = ftello(indice_a);

        if (siguiente == (off_t)-1 ||
            fseeko(indice_b, siguiente, SEEK_SET) != 0) {
            return -1;
        }

        while (fread(&bloque_b, sizeof(bloque_b), 1, indice_b) == 1) {
            if (cargar_bloque(datos, &bloque_b, b) != 0) {
                return -1;
            }

            *total += contar_cruce(
                a, bloque_a.cantidad_puntos,
                b, bloque_b.cantidad_puntos
            );
        }

        if (ferror(indice_b)) return -1;
    }

    return ferror(indice_a) ? -1 : 0;
}

static int limpiar_conteo(FILE *datos,
                         FILE *indice_a,
                         FILE *indice_b,
                         pair_ll *a,
                         pair_ll *b,
                         int estado) {
    free(a);
    free(b);

    return cerrar_archivos(datos, indice_a, indice_b, estado);
}

static int contar_bloques(const char *ruta_datos,
                         const char *ruta_indice,
                         size_t capacidad,
                         big_t *total) {
    FILE *datos = fopen(ruta_datos, "rb");
    FILE *indice_a = fopen(ruta_indice, "rb");
    FILE *indice_b = fopen(ruta_indice, "rb");

    pair_ll *a = malloc(capacidad * sizeof(*a));
    pair_ll *b = malloc(capacidad * sizeof(*b));

    if (datos == NULL || indice_a == NULL || indice_b == NULL ||
        a == NULL || b == NULL) {
        return limpiar_conteo(
            datos, indice_a, indice_b, a, b, -1
        );
    }

    int estado = recorrer_bloques(
        datos, indice_a, indice_b, a, b, total
    );

    return limpiar_conteo(
        datos, indice_a, indice_b, a, b, estado
    );
}

big_t orquestar(const char *entrada, const char *salida,
               size_t ram_mb) {
    const char *datos = "temp/puntos.bin";
    const char *indice = "temp/bloques.bin";

    size_t capacidad_bloque = 0;

    int estado = preparar_bloques(
        entrada, salida, datos, indice,
        ram_mb, &capacidad_bloque
    );

    if (estado != 0) {
        fprintf(stderr, "Error al preparar los bloques (%d)\n", estado);
        exit(EXIT_FAILURE);
    }

    big_t total = 0;

    estado = contar_bloques(
        datos, indice, capacidad_bloque, &total
    );

    if (estado != 0) {
        fprintf(stderr, "Error al contar los bloques\n");
        exit(EXIT_FAILURE);
    }

    if (remove(datos) != 0) {
        perror("No se pudo eliminar el binario temporal");
    }

    if (remove(indice) != 0) {
        perror("No se pudo eliminar el indice temporal");
    }

    return total;
}
