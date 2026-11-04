#define _POSIX_C_SOURCE 200809L
#define _FILE_OFFSET_BITS 64
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <sys/stat.h>
#include <unistd.h>
#include <errno.h>
#include "conteo_hash.h"
#include "tools/pair/pair.h"

#define BUFFER_HASH (64ULL * 1024ULL)
#define MARGEN_HASH (64ULL * 1024ULL)
#define PARTICIONES_HASH 128
#define NIVELES_HASH 8

typedef struct {
    pair_ll pareja;
    uint64_t cantidad;
} entrada_hash;

typedef struct {
    FILE *archivo;
    size_t usados;
} salida_hash;

static uint64_t mezclar(uint64_t valor) {
    valor = (valor ^ (valor >> 30)) * UINT64_C(0xbf58476d1ce4e5b9);
    valor = (valor ^ (valor >> 27)) * UINT64_C(0x94d049bb133111eb);
    return valor ^ (valor >> 31);
}

static uint64_t hash_pareja(pair_ll pareja) {
    uint64_t primero = mezclar((uint64_t)pareja.first + UINT64_C(0x9e3779b97f4a7c15));
    return mezclar(primero ^ (uint64_t)pareja.second ^ UINT64_C(0xd1b54a32d192ed03));
}

static FILE *abrir_archivo(const char *ruta, const char *modo) {
    FILE *archivo = fopen(ruta, modo);
    if (archivo == NULL) return NULL;
    if (setvbuf(archivo, NULL, _IONBF, 0)) {
        fclose(archivo);
        return NULL;
    }
    return archivo;
}

static size_t capacidad_tabla(size_t presupuesto) {
    if (presupuesto <= BUFFER_HASH + MARGEN_HASH) return 0;
    size_t entradas = (presupuesto-BUFFER_HASH-MARGEN_HASH) / sizeof(entrada_hash);
    size_t capacidad = 1;
    while (capacidad <= entradas/2) capacidad *= 2;
    return capacidad >= 4 && capacidad <= entradas ? capacidad : 0;
}

static int contar_memoria(const char *entrada, size_t capacidad, unsigned __int128 *total) {
    entrada_hash *tabla = calloc(capacidad, sizeof(*tabla));
    pair_ll *buffer = malloc(BUFFER_HASH);
    FILE *archivo = abrir_archivo(entrada, "rb");
    if (tabla == NULL || buffer == NULL || archivo == NULL) {
        free(tabla);
        free(buffer);
        if (archivo != NULL) fclose(archivo);
        return -1;
    }

    size_t ocupados = 0;
    size_t limite = capacidad-capacidad/4;
    size_t mascara = capacidad-1;
    unsigned __int128 parcial = 0;
    int estado = 0;
    for (;;) {
        size_t bytes = fread(buffer, 1, BUFFER_HASH, archivo);
        if (ferror(archivo) || bytes % sizeof(*buffer)) { estado = -1; break; }
        size_t cantidad = bytes / sizeof(*buffer);
        if (!cantidad) break;

        for (size_t i = 0; i < cantidad; i++) {
            pair_ll pareja = buffer[i];
            size_t posicion = mezclar(hash_pareja(pareja) + UINT64_C(0x94d049bb133111eb)) & mascara;
            while (tabla[posicion].cantidad &&
                   (tabla[posicion].pareja.first != pareja.first || tabla[posicion].pareja.second != pareja.second))
                posicion = (posicion+1) & mascara;

            if (!tabla[posicion].cantidad) {
                if (ocupados == limite) { estado = 1; break; }
                tabla[posicion].pareja = pareja;
                ocupados++;
            }
            parcial += tabla[posicion].cantidad++;
        }
        if (estado) break;
    }
    if (fclose(archivo)) estado = -1;
    free(tabla);
    free(buffer);
    if (!estado) *total += parcial;
    return estado;
}

static int ruta_particion(char *ruta, size_t tam, const char *directorio, size_t numero) {
    int n = snprintf(ruta, tam, "%s/%zu.bin", directorio, numero);
    return n < 0 || (size_t)n >= tam ? -1 : 0;
}

static int limpiar_particiones(const char *directorio, size_t cantidad, int estado) {
    char ruta[256];
    for (size_t i = 0; i < cantidad; i++) {
        if (ruta_particion(ruta, sizeof(ruta), directorio, i)) estado = -1;
        else if (remove(ruta) && errno != ENOENT) estado = -1;
    }
    if (rmdir(directorio)) estado = -1;
    return estado;
}

static int repartir(const char *entrada, const char *directorio, size_t cantidad,
                     size_t presupuesto, size_t nivel) {
    size_t bytes = (presupuesto-MARGEN_HASH) / (cantidad+1);
    if (bytes > BUFFER_HASH) bytes = BUFFER_HASH;
    size_t capacidad = bytes / sizeof(pair_ll);
    if (!capacidad) return -1;

    salida_hash *salidas = calloc(cantidad, sizeof(*salidas));
    pair_ll *memoria = malloc((cantidad+1) * capacidad * sizeof(*memoria));
    FILE *archivo = abrir_archivo(entrada, "rb");
    int estado = salidas == NULL || memoria == NULL || archivo == NULL ? -1 : 0;
    char ruta[256];
    for (size_t i = 0; !estado && i < cantidad; i++) {
        if (ruta_particion(ruta, sizeof(ruta), directorio, i)) { estado = -1; break; }
        salidas[i].archivo = abrir_archivo(ruta, "wb");
        if (salidas[i].archivo == NULL) estado = -1;
    }

    while (!estado) {
        size_t leidos = fread(memoria, 1, capacidad * sizeof(*memoria), archivo);
        if (ferror(archivo) || leidos % sizeof(*memoria)) { estado = -1; break; }
        if (!leidos) break;
        for (size_t i = 0; i < leidos/sizeof(*memoria); i++) {
            pair_ll pareja = memoria[i];
            size_t indice = (hash_pareja(pareja) >> (nivel*7)) & (cantidad-1);
            salida_hash *salida = salidas+indice;
            pair_ll *buffer = memoria + (indice+1)*capacidad;
            buffer[salida->usados++] = pareja;
            if (salida->usados == capacidad) {
                if (fwrite(buffer, sizeof(*buffer), capacidad, salida->archivo) != capacidad) {
                    estado = -1;
                    break;
                }
                salida->usados = 0;
            }
        }
    }

    if (archivo != NULL && fclose(archivo)) estado = -1;
    if (salidas != NULL) {
        for (size_t i = 0; i < cantidad; i++) {
            if (salidas[i].archivo == NULL) continue;
            if (!estado && salidas[i].usados) {
                pair_ll *buffer = memoria + (i+1)*capacidad;
                if (fwrite(buffer, sizeof(*buffer), salidas[i].usados, salidas[i].archivo) != salidas[i].usados)
                    estado = -1;
            }
            if (fclose(salidas[i].archivo)) estado = -1;
        }
    }
    free(salidas);
    free(memoria);
    return estado;
}

static int contar_particion(const char *entrada, size_t presupuesto, size_t capacidad,
                            size_t nivel, conteo_alternativo alternativa, unsigned __int128 *total) {
    unsigned __int128 parcial = 0;
    int estado = contar_memoria(entrada, capacidad, &parcial);
    if (estado < 0) return -1;
    if (!estado) {
        *total += parcial;
        return remove(entrada) ? -1 : 0;
    }
    if (nivel == NIVELES_HASH) {
        estado = alternativa(entrada, presupuesto, total);
        if (!estado && remove(entrada)) estado = -1;
        return estado;
    }

    struct stat datos;
    if (stat(entrada, &datos)) return -1;
    uint64_t parejas = (uint64_t)datos.st_size / sizeof(pair_ll);
    size_t limite = capacidad-capacidad/4;
    uint64_t necesarias = parejas/limite + (parejas%limite != 0);
    size_t cantidad = 2;
    while (cantidad < necesarias && cantidad < PARTICIONES_HASH) cantidad *= 2;

    char directorio[] = "temp/light_XXXXXX";
    if (mkdtemp(directorio) == NULL) return -1;
    estado = repartir(entrada, directorio, cantidad, presupuesto, nivel);
    if (!estado && remove(entrada)) estado = -1;
    char ruta[256];
    for (size_t i = 0; !estado && i < cantidad; i++) {
        if (ruta_particion(ruta, sizeof(ruta), directorio, i)) { estado = -1; break; }
        estado = contar_particion(ruta, presupuesto, capacidad, nivel+1, alternativa, total);
    }
    return limpiar_particiones(directorio, cantidad, estado);
}

int contar_parejas_hash(const char *entrada, size_t presupuesto, conteo_alternativo alternativa,
                        unsigned __int128 *total) {
    size_t capacidad = capacidad_tabla(presupuesto);
    if (!capacidad) return alternativa(entrada, presupuesto, total);
    unsigned __int128 parcial = 0;
    int estado = contar_particion(entrada, presupuesto, capacidad, 0, alternativa, &parcial);
    if (!estado) *total += parcial;
    return estado;
}
