#include <stdio.h>
#include <stdlib.h>
#include "src/depurador/depurador.h"
#include "src/contador/contador.h"
#include "src/particionador/particionador.h"
#include "orquestador.h"

static int preparar_bloques(const char *entrada, const char *ordenado,
                            const char *datos, const char *indice,
                            size_t ram_mb, size_t *capacidad_buffer) {
    size_t capacidad = 0;
    size_t auxiliar = 0;
    if (ordenar_externo(entrada, ordenado, ram_mb, &capacidad, &auxiliar) != EXIT_SUCCESS) return -1;
   
    *capacidad_buffer = capacidad_conteo(ram_mb * 1024ULL * 1024ULL - auxiliar);
    if (!(*capacidad_buffer)) return -1;
    return particionar_columnas(ordenado, datos, indice, *capacidad_buffer);
}

static void eliminar_temporales(const char *datos, const char *indice) {
    if (remove(datos) ) perror("No se pudo eliminar el archivo de puntos");
    if (remove(indice) ) perror("No se pudo eliminar el indice de bloques");
}

big_t orquestar(const char *entrada, const char *salida, size_t ram_mb) {
    const char *datos = "temp/puntos.bin";
    const char *indice = "temp/bloques.bin";
    size_t capacidad_buffer = 0;
    int estado = preparar_bloques(entrada, salida, datos, indice, ram_mb, &capacidad_buffer);
    if (estado ) {
        fprintf(stderr, "Error al preparar los bloques (%d)\n", estado);
        exit(EXIT_FAILURE);
    }
    big_t total = 0;
    estado = contar_bloques(datos, indice, capacidad_buffer, &total);
    eliminar_temporales(datos, indice);
    if (estado ) {
        fprintf(stderr, "Error al contar los rectangulos\n");
        exit(EXIT_FAILURE);
    }
    return total;
}
