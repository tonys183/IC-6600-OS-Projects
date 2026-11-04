#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include "src/depurador/depurador.h"
#include "src/contador/contador.h"
#include "src/particionador/particionador.h"
#include "orquestador.h"
#include "tools/medicion/medicion.h"

static int preparar_bloques(const char *entrada, const char *datos, 
                            const char *indice, size_t ram_mb, size_t *capacidad_buffer,
                            estadisticas_columnas *estadisticas) {
    if (!ram_mb || ram_mb > SIZE_MAX / (1024ULL * 1024ULL)) return -1;
    size_t ram_bytes = ram_mb * 1024ULL * 1024ULL;
    size_t presupuesto = ram_bytes - ram_bytes/4;
    size_t fijo = sizeof(particionador) + sizeof(estadisticas_columnas);
    if (presupuesto <= fijo) return -1;
    presupuesto -= fijo;
    *capacidad_buffer = capacidad_conteo(presupuesto);
    if (!(*capacidad_buffer)) return -1;

    particionador p;
    if (abrir_particionador(&p, datos, indice, *capacidad_buffer)) return -1;
    int estado = ordenar_consumir(entrada, presupuesto, 0, recibir_puntos, &p);
    estado = cerrar_particionador(&p, estado);
    if (!estado) *estadisticas = p.estadisticas;
    return estado;
}

static void eliminar_temporales(const char *datos, const char *indice) {
    if (remove(datos) ) perror("No se pudo eliminar el archivo de puntos");
    if (remove(indice) ) perror("No se pudo eliminar el indice de bloques");
}

big_t orquestar(const char *entrada, size_t ram_mb) {
    const char *datos = "temp/puntos.bin";
    const char *indice = "temp/bloques.bin";
    size_t capacidad_buffer = 0;
    estadisticas_columnas estadisticas = {0};
    double inicio = medir_inicio();
    int estado = preparar_bloques(entrada, datos, indice, ram_mb, &capacidad_buffer, &estadisticas);
    medir_fin("Preparacion de puntos (ordenar y particionar)", inicio);
    if (estado ) {
        fprintf(stderr, "Error al preparar los bloques (%d)\n", estado);
        exit(EXIT_FAILURE);
    }

    big_t total = 0;
    estado = contar_bloques(datos, indice, capacidad_buffer, &estadisticas, &total);
    eliminar_temporales(datos, indice);
    if (estado ) {
        fprintf(stderr, "Error al contar los rectangulos\n");
        exit(EXIT_FAILURE);
    }
    return total;
}
