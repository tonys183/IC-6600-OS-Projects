#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include "depurador.h"
#include "structs/pair.h"
#include "tools/min_heap.h"
#define RUTA_MAX 128

static int cmp_pair_ll(const void *a, const void *b) {
    const pair_ll *p = a;
    const pair_ll *q = b;

    if (p->first != q->first) return (p->first > q->first) - (p->first < q->first);
    return (p->second > q->second) - (p->second < q->second);
}

static int parsear_punto(const char *linea, pair_ll *p) {
    char *fin;
    errno = 0;
    long long x = strtoll(linea, &fin, 10);

    if (fin == linea || errno == ERANGE) return 0;
    if (!isspace((unsigned char)*fin)) return 0;

    const char *inicio_y = fin;
    errno = 0;
    long long y = strtoll(inicio_y, &fin, 10);

    if (fin == inicio_y || errno == ERANGE) return 0;
    while (isspace((unsigned char)*fin)) fin++;
    if (*fin != '\0') return 0;
       
    p->first = x;
    p->second = y;
    return 1;
}

static int leer_lote(FILE *archivo, pair_ll *buffer, size_t capacidad, size_t *n) {
    char linea[256];
    *n = 0;

    while (*n < capacidad) {
        if (fgets(linea, sizeof(linea), archivo) == NULL) return ferror(archivo) ? -1 : 0;

        if (strchr(linea, '\n') == NULL) {
            int c = fgetc(archivo);
            if (c != EOF) {
                while (c != '\n' && c != EOF) c = fgetc(archivo);
                if (ferror(archivo)) return -1;
                continue;
            }
            if (ferror(archivo)) return -1;
        }

        pair_ll punto;
        if (!parsear_punto(linea, &punto)) continue;
        buffer[*n] = punto;
        (*n)++;
    }
    return 0;
}

static void compactar_unicos(pair_ll *buffer, size_t *n) {
    if (*n == 0) return;
    size_t j = 1;
    for (size_t i = 1; i < *n; i++) {
        if (buffer[i].first != buffer[j - 1].first ||
            buffer[i].second != buffer[j - 1].second) {
            buffer[j++] = buffer[i];
        }
    }

    *n = j;
}

int save_to_file(const char *filename, const pair_ll *buffer, size_t n) {
    FILE *file = fopen(filename, "w");
    if (file == NULL) return -1;

    int estado = 0;
    for (size_t i = 0; i < n; i++) {
        if (fprintf(file, "%lld %lld\n", buffer[i].first, buffer[i].second) < 0) {
            estado = -1;
            break;
        }
    }

    if (fclose(file) != 0) estado = -1;
    if (estado != 0) remove(filename);
    return estado;
}

static int limpiar(FILE **archivos, size_t cantidad, FILE *destino, min_heap *heap, const char *salida, int estado) {
    int salida_abierta = destino != NULL;
    if (destino != NULL && fclose(destino) != 0) estado = -1;
    if (archivos != NULL) for (size_t i = 0; i < cantidad; i++) if (archivos[i] != NULL && fclose(archivos[i]) != 0) estado = -1;
            
    free(archivos);
    free(heap->datos);

    if (estado != 0 && salida_abierta) remove(salida);
    return estado;
}

int fusionar_grupo(const char *const temporales[], size_t cantidad, const char *salida) {
    FILE **archivos = calloc(cantidad, sizeof(*archivos));
    FILE *destino = NULL;

    min_heap heap = {
        .datos = malloc(cantidad * sizeof(nodo_merge)),
        .cantidad = 0,
        .capacidad = cantidad
    };

    if (archivos == NULL || heap.datos == NULL) return limpiar(archivos, cantidad, destino, &heap, salida, -1);
    
    for (size_t i = 0; i < cantidad; i++) {
        archivos[i] = fopen(temporales[i], "r");
        if (archivos[i] == NULL) return limpiar(archivos, cantidad, destino, &heap, salida, -1);
        
        nodo_merge nodo = {.archivo_id = i};
        int leidos = fscanf(archivos[i], "%lld %lld", &nodo.punto.first, &nodo.punto.second);

        if (ferror(archivos[i])) return limpiar(archivos, cantidad, destino, &heap, salida, -1);
        if (leidos == 2) min_heap_insert(&heap, nodo);
    }

    destino = fopen(salida, "w");
    if (destino == NULL) return limpiar(archivos, cantidad, destino, &heap, salida, -1);

    pair_ll ultimo = {0};
    int hay_ultimo = 0;

    while (heap.cantidad > 0) {
        nodo_merge nodo = min_heap_pop_min(&heap);
        pair_ll punto = nodo.punto;

        if (!hay_ultimo || punto.first != ultimo.first || punto.second != ultimo.second) {
            if (fprintf(destino, "%lld %lld\n", punto.first, punto.second) < 0) return limpiar(archivos, cantidad, destino, &heap, salida, -1);
            ultimo = punto;
            hay_ultimo = 1;
        }

        FILE *origen = archivos[nodo.archivo_id];
        int leidos = fscanf(origen, "%lld %lld", &nodo.punto.first, &nodo.punto.second);

        if (ferror(origen)) return limpiar(archivos, cantidad, destino, &heap, salida, -1);
        if (leidos == 2) min_heap_insert(&heap, nodo);
    }

    return limpiar(archivos, cantidad, destino, &heap, salida, 0);
}

static int fusionar_rondas(size_t cantidad, size_t k, const char *salida) {
    size_t ronda = 0;

    if (!cantidad) {
        FILE *f = fopen(salida, "w");
        if (f == NULL) return -1;
        return fclose(f) == 0 ? 0 : -1;
    }

    char (*rutas)[RUTA_MAX] = malloc(k * sizeof(*rutas));
    const char **entradas = malloc(k * sizeof(*entradas));

    if (rutas == NULL || entradas == NULL) {
        free(rutas);
        free(entradas);
        return -1;
    }

    int estado = 0;
    while (cantidad > 1 && estado == 0) {
        size_t generados = 0;

        for (size_t inicio = 0; inicio < cantidad; ) {
            size_t grupo = cantidad - inicio;
            if (grupo > k) grupo = k;

            for (size_t j = 0; j < grupo; j++) {
                snprintf(rutas[j], RUTA_MAX, "temp/r%zu_%zu", ronda, inicio + j);
                entradas[j] = rutas[j];
            }

            char destino[RUTA_MAX];
            snprintf(destino, sizeof(destino), "temp/r%zu_%zu", ronda + 1, generados);

            if (grupo == 1) estado = rename(entradas[0], destino);
            else {
                estado = fusionar_grupo(entradas, grupo, destino);
                if (estado == 0) for (size_t j = 0; j < grupo; j++) if (remove(entradas[j]) != 0) estado = -1;
            }

            if (estado != 0) break;
            generados++;
            inicio += grupo;
        }

        if (estado == 0) {
            cantidad = generados;
            ronda++;
        }
    }

    if (!estado) {
        char ultimo[RUTA_MAX];
        snprintf(ultimo, sizeof(ultimo), "temp/r%zu_0", ronda);
        estado = rename(ultimo, salida);
    }

    free(rutas);
    free(entradas);
    return !estado ? 0 : -1;
}

int ordenar_externo(const char *entrada, const char *salida, size_t ram_mb, size_t *capacidad, size_t *auxiliar) {
    FILE *archivo = fopen(entrada, "r");
    if (archivo == NULL) return EXIT_FAILURE;

    size_t ram_bytes = ram_mb * 1024ULL * 1024ULL;
    *auxiliar = ram_bytes / 4;
    size_t buffer_bytes = ram_bytes - ram_bytes / 4;
    *capacidad = buffer_bytes / sizeof(pair_ll);

    if (*capacidad == 0) {
        fclose(archivo);
        return EXIT_FAILURE;
    }

    pair_ll *buffer = malloc((*capacidad) * sizeof(*buffer));

    if (buffer == NULL) {
        fclose(archivo);
        return EXIT_FAILURE;
    }

    int estado = EXIT_SUCCESS;
    size_t cantidad = 0;

    for (;;) {
        size_t n;

        if (leer_lote(archivo, buffer, *capacidad, &n) != 0) {
            estado = EXIT_FAILURE;
            break;
        }

        if (n == 0) break;

        sort(buffer, n, sizeof(*buffer), cmp_pair_ll);
        compactar_unicos(buffer, &n);

        char temporal[RUTA_MAX];
        snprintf(temporal, sizeof(temporal), "temp/r0_%zu", cantidad);

        if (save_to_file(temporal, buffer, n)) {
            estado = EXIT_FAILURE;
            break;
        }
        cantidad++;
    }

    free(buffer);
    if (fclose(archivo) != 0) estado = EXIT_FAILURE;
    if (estado != EXIT_SUCCESS) return estado;

    size_t res = 1024ULL * 1024ULL + *auxiliar;
    size_t disponible = ram_bytes > res ? ram_bytes - res : 0;
    size_t costo_por_archivo =
        1024ULL * 1024ULL +
        sizeof(nodo_merge) +
        sizeof(FILE *) +
        RUTA_MAX +
        sizeof(const char *);

    size_t k = disponible / costo_por_archivo;
    k = k < 2 ? 2 : k;
    printf("K: %zu\n", k);
    if (fusionar_rondas(cantidad, k, salida) != 0) return EXIT_FAILURE;
    return EXIT_SUCCESS;
}
