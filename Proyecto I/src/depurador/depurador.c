#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <unistd.h>
#include <dirent.h>
#include "depurador.h"
#include "tools/pair/pair.h"
#include "tools/min_heap/min_heap.h"
#include "tools/isort/isort.h"
#define RUTA_MAX 256
#define BUFFER_OBJETIVO (1024ULL * 1024ULL)
#define MAX_ENTRADAS 128
#define MARGEN_PLAN 8192

typedef struct {
    FILE *archivo;
    pair_ll *buffer;
    size_t posicion;
    size_t cargados;
} lector_merge;

typedef struct {
    size_t k;
    size_t puntos_buffer;
} plan_merge;

typedef struct {
    lector_merge *lectores;
    FILE *destino;
    pair_ll *memoria;
    min_heap heap;
    size_t cantidad;
} recursos_merge;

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
    if ((!*n)) return;
    size_t j = 1;
    for (size_t i = 1; i < *n; i++) {
        if (buffer[i].first != buffer[j - 1].first ||
            buffer[i].second != buffer[j - 1].second) {
            buffer[j++] = buffer[i];
        }
    }
    *n = j;
}

static FILE *abrir_binario(const char *ruta, const char *modo) {
    FILE *f = fopen(ruta, modo);
    if (f == NULL) return NULL;
    if (setvbuf(f, NULL, _IONBF, 0) ) {
        fclose(f);
        return NULL;
    }
    return f;
}

static int ruta_temporal(char *ruta, size_t tam, const char *directorio, size_t ronda, size_t numero) {
    int n = snprintf(ruta, tam, "%s/r%zu_%zu.bin", directorio, ronda, numero);
    return n < 0 || (size_t)n >= tam ? -1 : 0;
}

static int guardar_lote(const char *ruta, const pair_ll *buffer, size_t n) {
    FILE *f = abrir_binario(ruta, "wb");
    if (f == NULL) return -1;
    int estado = fwrite(buffer, sizeof(*buffer), n, f) == n ? 0 : -1;
    if (fclose(f) ) estado = -1;
    if (estado ) remove(ruta);
    return estado;
}

static int generar_lotes(FILE *entrada, const char *directorio, size_t capacidad, size_t *cantidad, int binario) {
    pair_ll *buffer = malloc(capacidad * sizeof(*buffer));
    if (buffer == NULL) return -1;
    *cantidad = 0;
    int estado = 0;
    for (;;) {
        size_t n;
        int lectura = 0;
        if (binario) {
            size_t bytes = fread(buffer, 1, capacidad * sizeof(*buffer), entrada);
            n = bytes / sizeof(*buffer);
            lectura = ferror(entrada) || bytes % sizeof(*buffer) ? -1 : 0;
        } else lectura = leer_lote(entrada, buffer, capacidad, &n);
        if (lectura) {
            estado = -1;
            break;
        }
        if (!n) break;
        sort(buffer, n);
        if (!binario) compactar_unicos(buffer, &n);
        char ruta[RUTA_MAX];
        if (ruta_temporal(ruta, sizeof(ruta), directorio, 0, *cantidad) || guardar_lote(ruta, buffer, n) ) {
            estado = -1;
            break;
        }
        (*cantidad)++;
    }
    free(buffer);
    return estado;
}

static int planificar_mezcla(size_t presupuesto, size_t cantidad, plan_merge *plan) { 
    size_t limite = cantidad < MAX_ENTRADAS ? cantidad : MAX_ENTRADAS;
    if (limite < 2) return -1;

    size_t puntos = BUFFER_OBJETIVO / sizeof(pair_ll);
    if (!puntos) puntos = 1;
    const size_t por_entrada = sizeof(lector_merge) + sizeof(nodo_merge) + RUTA_MAX + sizeof(const char *);

    for (;;) {
        size_t bytes = puntos * sizeof(pair_ll);
        if (presupuesto > MARGEN_PLAN &&
            bytes <= presupuesto - MARGEN_PLAN) {
            size_t libre = presupuesto - MARGEN_PLAN - bytes;
            size_t k = libre / (bytes + por_entrada);
            if (k > limite) k = limite;
            if (k >= 2) {
                plan->k = k;
                plan->puntos_buffer = puntos;
                return 0;
            }
        }
        if (puntos == 1) return -1;
        puntos /= 2;
    }
}

static int limpiar_merge(recursos_merge *r, const char *salida, int estado) {
    int salida_abierta = r->destino != NULL;
    if (r->destino != NULL && fclose(r->destino)) estado = -1;
    if (r->lectores != NULL) {
        for (size_t i = 0; i < r->cantidad; i++) 
            if (r->lectores[i].archivo != NULL && fclose(r->lectores[i].archivo)) estado = -1;
    }
    free(r->lectores);
    free(r->memoria);
    free(r->heap.datos);
    if (estado  && salida_abierta) remove(salida);
    return estado;
}

static int siguiente_merge(lector_merge *lector, size_t capacidad, pair_ll *punto) {
    if (lector->posicion == lector->cargados) {
        size_t bytes = fread(lector->buffer, 1, capacidad * sizeof(pair_ll), lector->archivo);
        if (ferror(lector->archivo) || bytes % sizeof(pair_ll) ) return -1;
        if (!bytes) return 0;
        lector->cargados = bytes / sizeof(pair_ll);
        lector->posicion = 0;
    }
    *punto = lector->buffer[lector->posicion++];
    return 1;
}

static int volcar_salida(FILE *destino, const pair_ll *buffer, size_t n, consumidor_puntos consumir, void *contexto) {
    if (consumir != NULL) return consumir(buffer, n, contexto);
    return fwrite(buffer, sizeof(*buffer), n, destino) == n ? 0 : -1;
}

static int ejecutar_merge(recursos_merge *r, size_t capacidad, int unicos, consumidor_puntos consumir, void *contexto) {
    for (size_t i = 0; i < r->cantidad; i++) {
        nodo_merge nodo = {.archivo_id = i};
        int estado = siguiente_merge(&r->lectores[i], capacidad, &nodo.punto);
        if (estado < 0) return -1;
        if (estado == 1) min_heap_insert(&r->heap, nodo);
    }

    pair_ll *salida = r->memoria + r->cantidad * capacidad;
    size_t usados = 0;
    pair_ll ultimo = {0};
    int hay_ultimo = 0;
    while (r->heap.cantidad > 0) {
        nodo_merge nodo = r->heap.datos[0];
        pair_ll punto = nodo.punto;
        if (!unicos || !hay_ultimo || cmp_pair_ll(&punto, &ultimo)) {
            salida[usados++] = punto;
            ultimo = punto;
            hay_ultimo = 1;

            if (usados == capacidad) {
                if (volcar_salida(r->destino, salida, usados, consumir, contexto)) return -1;
                usados = 0;
            }
        }
        int estado = siguiente_merge(&r->lectores[nodo.archivo_id], capacidad, &nodo.punto);
        if (estado < 0) return -1;
        if (estado == 1) min_heap_replace_min(&r->heap, nodo);
        else min_heap_pop_min(&r->heap);
    }
    return !usados ? 0 : volcar_salida(r->destino, salida, usados, consumir, contexto);
}

static int fusionar_grupo(const char *const entradas[], size_t cantidad, const char *salida, size_t capacidad,
                          int unicos, consumidor_puntos consumir, void *contexto) {
    recursos_merge r = {0};
    r.cantidad = cantidad;
    r.lectores = calloc(cantidad, sizeof(*r.lectores));
    r.memoria = malloc((cantidad + 1) * capacidad * sizeof(pair_ll));
    r.heap.datos = malloc(cantidad * sizeof(nodo_merge));
    r.heap.capacidad = cantidad;

    if (r.lectores == NULL || r.memoria == NULL || r.heap.datos == NULL) return limpiar_merge(&r, salida, -1);
    for (size_t i = 0; i < cantidad; i++) {
        r.lectores[i].buffer = r.memoria + i * capacidad;
        r.lectores[i].archivo = abrir_binario(entradas[i], "rb");
        if (r.lectores[i].archivo == NULL) return limpiar_merge(&r, salida, -1);
    }
    if (consumir == NULL) {
        r.destino = abrir_binario(salida, "wb");
        if (r.destino == NULL) return limpiar_merge(&r, salida, -1);
    }
    int estado = ejecutar_merge(&r, capacidad, unicos, consumir, contexto);
    return limpiar_merge(&r, salida, estado);
}

static int limpiar_ronda(char (*rutas)[RUTA_MAX], const char **entradas, int estado) {
    free(rutas);
    free(entradas);
    return estado;
}

static int fusionar_ronda(const char *directorio, size_t ronda, size_t cantidad, const plan_merge *plan,
                          size_t *generados, int unicos, consumidor_puntos consumir, void *contexto) {
    char (*rutas)[RUTA_MAX] = malloc(plan->k * sizeof(*rutas));
    const char **entradas = malloc(plan->k * sizeof(*entradas));
    if (rutas == NULL || entradas == NULL) return limpiar_ronda(rutas, entradas, -1);

    *generados = 0;
    for (size_t inicio = 0; inicio < cantidad; ) {
        size_t grupo = cantidad - inicio;
        if (grupo > plan->k) grupo = plan->k;
        for (size_t j = 0; j < grupo; j++) {
            if (ruta_temporal(rutas[j], RUTA_MAX, directorio, ronda, inicio + j)) return limpiar_ronda(rutas, entradas, -1);
            entradas[j] = rutas[j];
        }

        char destino[RUTA_MAX];
        if (ruta_temporal(destino, sizeof(destino), directorio, ronda + 1, *generados)) return limpiar_ronda(rutas, entradas, -1);

        int estado;
        if (grupo == 1 && consumir == NULL) estado = rename(entradas[0], destino);
        else {
            estado = fusionar_grupo(entradas, grupo, destino, plan->puntos_buffer, unicos, consumir, contexto);
            if (!estado) for (size_t j = 0; j < grupo; j++) if (remove(entradas[j])) estado = -1;
        }

        if (estado) return limpiar_ronda(rutas, entradas, -1);
        (*generados)++;
        inicio += grupo;
    }
    return limpiar_ronda(rutas, entradas, 0);
}


static int consumir_archivo(const char *entrada, size_t presupuesto, consumidor_puntos consumir, void *contexto) {
    size_t bytes = presupuesto < BUFFER_OBJETIVO ? presupuesto : BUFFER_OBJETIVO;
    size_t capacidad = bytes / sizeof(pair_ll);
    if (!capacidad) return -1;
    pair_ll *buffer = malloc(capacidad * sizeof(*buffer));
    if (buffer == NULL) return -1;
    FILE *archivo = abrir_binario(entrada, "rb");
    if (archivo == NULL) { free(buffer); return -1; }

    int estado = 0;
    for (;;) {
        size_t leidos = fread(buffer, 1, capacidad * sizeof(*buffer), archivo);
        if (ferror(archivo) || leidos % sizeof(*buffer)) { estado = -1; break; }
        if (!leidos) break;
        estado = consumir(buffer, leidos / sizeof(*buffer), contexto);
        if (estado) break;
    }
    if (fclose(archivo)) estado = -1;
    free(buffer);
    return estado;
}

static int fusionar_rondas(const char *directorio, size_t cantidad, size_t presupuesto, const char *salida,
                           int unicos, consumidor_puntos consumir, void *contexto) {
    if (!cantidad) {
        if (consumir != NULL) return 0;
        FILE *f = fopen(salida, "wb");
        return f == NULL ? -1 : (!fclose(f) ? 0 : -1);
    }
    size_t ronda = 0;
    while (cantidad > 1) {
        plan_merge plan;
        if (planificar_mezcla(presupuesto, cantidad, &plan)) return -1;
        size_t generados;
        int final = consumir != NULL && cantidad <= plan.k;
        if (fusionar_ronda(directorio, ronda, cantidad, &plan, &generados, unicos,
                           final ? consumir : NULL, contexto)) return -1;
        if (final) return 0;
        cantidad = generados;
        ronda++;
    }

    char ultimo[RUTA_MAX];
    if (ruta_temporal(ultimo, sizeof(ultimo), directorio, ronda, 0)) return -1;
    if (consumir != NULL) return consumir_archivo(ultimo, presupuesto, consumir, contexto);
    return rename(ultimo, salida) == 0 ? 0 : -1;
}

static int limpiar_temporales(const char *directorio, int estado) {
    DIR *dir = opendir(directorio);
    if (dir == NULL) return -1;
    struct dirent *entrada;
    while ((entrada = readdir(dir)) != NULL) {
        if (!strcmp(entrada->d_name, ".") || !strcmp(entrada->d_name, "..")) continue;
        char ruta[512];
        int n = snprintf(ruta, sizeof(ruta), "%s/%s", directorio, entrada->d_name);
        if (n < 0 || (size_t)n >= sizeof(ruta) || remove(ruta) ) estado = -1;
    }
    if (closedir(dir) ) estado = -1;
    if (rmdir(directorio) ) estado = -1;
    return estado;
}

static int ordenar_archivo(const char *entrada, const char *salida, size_t presupuesto,
                           int binario, consumidor_puntos consumir, void *contexto) {
    size_t capacidad = presupuesto / sizeof(pair_ll);
    if (!capacidad) return -1;

    FILE *archivo = fopen(entrada, binario ? "rb" : "r");
    if (archivo == NULL) return -1;

    char directorio[] = "temp/depurador_XXXXXX";
    if (mkdtemp(directorio) == NULL) { fclose(archivo); return -1; }

    size_t cantidad;
    int estado = generar_lotes(archivo, directorio, capacidad, &cantidad, binario);
    if (fclose(archivo) ) estado = -1;
    if (!estado) estado = fusionar_rondas(directorio, cantidad, presupuesto, salida, !binario, consumir, contexto);
    estado = limpiar_temporales(directorio, estado);
    return estado;
}

int ordenar_binario(const char *entrada, const char *salida, size_t presupuesto) {
    return ordenar_archivo(entrada, salida, presupuesto, 1, NULL, NULL);
}

int ordenar_consumir(const char *entrada, size_t presupuesto, int binario, consumidor_puntos consumir, void *contexto) {
    return ordenar_archivo(entrada, NULL, presupuesto, binario, consumir, contexto);
}

int ordenar_externo(const char *entrada, const char *salida, size_t ram_mb, size_t *capacidad, size_t *auxiliar) {
    *capacidad = 0;
    *auxiliar = 0;
    if (!ram_mb || ram_mb > SIZE_MAX / (1024ULL * 1024ULL)) return EXIT_FAILURE;

    size_t ram_bytes = ram_mb * 1024ULL * 1024ULL;
    *auxiliar = ram_bytes / 4;
    size_t presupuesto = ram_bytes - *auxiliar;
    *capacidad = presupuesto / sizeof(pair_ll);
    return ordenar_archivo(entrada, salida, presupuesto, 0, NULL, NULL) ? EXIT_FAILURE : EXIT_SUCCESS;
}
