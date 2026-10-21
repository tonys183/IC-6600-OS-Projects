#define _POSIX_C_SOURCE 200809L
#define _FILE_OFFSET_BITS 64
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <sys/types.h>
#include "contador.h"
#include "tools/pair/pair.h"
#include "src/particionador/particionador.h"
#include "tools/bb/bb.h"

typedef struct {
    FILE *archivo;
    pair_ll *buffer;
    size_t capacidad;
    size_t posicion;
    size_t cargados;
    uint64_t pendientes;
} lector_columna;

typedef struct {
    FILE *datos_a;
    FILE *datos_b;
    FILE *indice_a;
    FILE *indice_b;
    pair_ll *buffer_a;
    pair_ll *buffer_b;
} recursos_conteo;

static int cerrar_archivo(FILE *archivo, int estado) {
    if (archivo != NULL && fclose(archivo)) return -1;
    return estado;
}

static int limpiar_conteo(recursos_conteo *r, int estado) {
    free(r->buffer_a);
    free(r->buffer_b);
    estado = cerrar_archivo(r->datos_a, estado);
    estado = cerrar_archivo(r->datos_b, estado);
    estado = cerrar_archivo(r->indice_a, estado);
    estado = cerrar_archivo(r->indice_b, estado);
    return estado;
}

static FILE *abrir_lectura(const char *ruta) {
    FILE *archivo = fopen(ruta, "rb");
    if (archivo == NULL) return NULL;
    if (setvbuf(archivo, NULL, _IONBF, 0)) {
        fclose(archivo);
        return NULL;
    }
    return archivo;
}

static int abrir_recursos(recursos_conteo *r, const char *datos, const char *indice, size_t capacidad) {
    r->datos_a = abrir_lectura(datos);
    r->datos_b = abrir_lectura(datos);
    r->indice_a = fopen(indice, "rb");
    r->indice_b = fopen(indice, "rb");
    if (r->datos_a == NULL || r->datos_b == NULL || r->indice_a == NULL || r->indice_b == NULL) return -1;
    
    r->buffer_a = malloc(capacidad * sizeof(*r->buffer_a));
    r->buffer_b = malloc(capacidad * sizeof(*r->buffer_b));
    return r->buffer_a != NULL && r->buffer_b != NULL ? 0 : -1;
}

static int iniciar_lector(lector_columna *lector, const registro_bloque *bloque) {
    if (fseeko(lector->archivo, (off_t)bloque->offset_bytes, SEEK_SET)) return -1;
    lector->posicion = 0;
    lector->cargados = 0;
    lector->pendientes = bloque->cantidad_puntos;
    return 0;
}

static int siguiente_punto(lector_columna *lector, pair_ll *punto) {
    if (lector->posicion == lector->cargados) {
        if (!lector->pendientes) return 0;

        size_t cantidad = lector->capacidad;
        if (lector->pendientes < cantidad) cantidad = (size_t)lector->pendientes;
        if (fread(lector->buffer, sizeof(*lector->buffer), cantidad, lector->archivo) != cantidad) return -1;

        lector->pendientes -= cantidad;
        lector->cargados = cantidad;
        lector->posicion = 0;
    }
    *punto = lector->buffer[lector->posicion++];
    return 1;
}

static big_t rectangulos(uint64_t k) {
    return k < 2 ? 0 : (big_t)k * (big_t)(k - 1) / 2;
}

static size_t fin_columna(const pair_ll *puntos, size_t n, size_t inicio) {
    size_t fin = inicio + 1;
    while (fin < n && puntos[fin].first == puntos[inicio].first) fin++;
    return fin;
}

static uint64_t comunes_memoria(const pair_ll *a, size_t na, const pair_ll *b, size_t nb) {
    if (na < 2 || nb < 2) return 0;
    if (a[na-1].second < b[0].second || b[nb-1].second < a[0].second) return 0;
    if (na > nb) {
        const pair_ll *temporal = a;
        a = b;
        b = temporal;
        size_t cantidad = na;
        na = nb;
        nb = cantidad;
    }

    size_t niveles = 0;
    for (size_t n = nb; n > 0; n >>= 1) niveles++;
    uint64_t k = 0;
    if (na <= nb / niveles){
        for (size_t i = 0; i < na; i++) if (search(b, (long long)nb, a[i].second) != -1) k++;
        return k;
    }
    size_t i = 0, j = 0;
    while (i < na && j < nb) {
        if (a[i].second < b[j].second) i++;
        else if (b[j].second < a[i].second) j++;
        else { k++; i++; j++; }
    }
    return k;
}

static big_t contar_interno(const pair_ll *puntos, size_t n) {
    big_t total = 0;
    for (size_t i = 0; i < n; ) {
        size_t fin_i = fin_columna(puntos, n, i);
        size_t ni = fin_i-i;
        if (ni >= 2) {
            for (size_t j = fin_i; j < n; ) {
                size_t fin_j = fin_columna(puntos, n, j);
                total += rectangulos(comunes_memoria(puntos + i, ni, puntos+j, fin_j-j));
                j = fin_j;
            }
        }
        i = fin_i;
    }
    return total;
}

static big_t contar_cruce(const pair_ll *a, size_t na, const pair_ll *b, size_t nb) {
    big_t total = 0;
    for (size_t i = 0; i < na; ) {
        size_t fin_i = fin_columna(a, na, i);
        size_t ni = fin_i - i;
        if (ni >= 2) {
            for (size_t j = 0; j < nb; ) {
                size_t fin_j = fin_columna(b, nb, j);
                total += rectangulos(comunes_memoria(a+i, ni, b+j, fin_j-j));
                j = fin_j;
            }
        }
        i = fin_i;
    }
    return total;
}

static int comunes_grandes(lector_columna *a, lector_columna *b, const registro_bloque *ca, const registro_bloque *cb, uint64_t *comunes) {
    *comunes = 0;
    if (iniciar_lector(a, ca) || iniciar_lector(b, cb)) return -1;
    pair_ll pa, pb;
    int ea = siguiente_punto(a, &pa);
    int eb = siguiente_punto(b, &pb);
    while (ea == 1 && eb == 1) {
        if (pa.second < pb.second) ea = siguiente_punto(a, &pa);
        else if (pb.second < pa.second) eb = siguiente_punto(b, &pb);
        else {
            (*comunes)++;
            ea = siguiente_punto(a, &pa);
            eb = siguiente_punto(b, &pb);
        }
    }
    return ea < 0 || eb < 0 ? -1 : 0;
}

static int comunes_mixto(lector_columna *lector, const registro_bloque *grande, const pair_ll *pequena, size_t n, uint64_t *comunes) {
    *comunes = 0;
    if (n < 2 || pequena[n-1].second < grande->min_y || grande->max_y < pequena[0].second) return 0;
    if (iniciar_lector(lector, grande)) return -1;

    pair_ll punto;
    size_t i = 0;
    int estado = siguiente_punto(lector, &punto);
    while (i < n && estado == 1) {
        if (pequena[i].second < punto.second) i++;
        else if (punto.second < pequena[i].second) estado = siguiente_punto(lector, &punto);
        else {
            (*comunes)++;
            i++;
            if (i < n) estado = siguiente_punto(lector, &punto);
        }
    }
    return estado < 0 ? -1 : 0;
}

static int contar_mixto(lector_columna *lector, const registro_bloque *grande, const pair_ll *puntos, size_t n, big_t *total) {
    *total = 0;
    for (size_t i = 0; i < n; ) {
        size_t fin = fin_columna(puntos, n, i);
        uint64_t k;
        if (comunes_mixto(lector, grande, puntos+i, fin-i, &k)) return -1;
        *total += rectangulos(k);
        i = fin;
    }
    return 0;
}

static int leer_registro(FILE *indice, registro_bloque *bloque) {
    size_t leidos = fread(bloque, 1, sizeof(*bloque), indice);
    if (leidos == sizeof(*bloque)) return 1;
    if (!leidos && !ferror(indice)) return 0;
    return -1;
}

static int cargar_bloque(FILE *datos, const registro_bloque *bloque,  pair_ll *buffer) {
    if (fseeko(datos, (off_t)bloque->offset_bytes, SEEK_SET)) return -1;
    size_t n = (size_t)bloque->cantidad_puntos;
    return fread(buffer, sizeof(*buffer), n, datos) == n ? 0 : -1;
}

static int recorrer_bloques(recursos_conteo *r, size_t capacidad, big_t *total) {
    lector_columna la = { .archivo = r->datos_a, .buffer = r->buffer_a, .capacidad = capacidad };
    lector_columna lb = { .archivo = r->datos_b, .buffer = r->buffer_b, .capacidad = capacidad };
    registro_bloque a, b;

    int ea;
    *total = 0;
    while ((ea = leer_registro(r->indice_a, &a)) == 1) {
        int grande_a = a.cantidad_puntos > capacidad;
        if (!grande_a) {
            if (cargar_bloque(r->datos_a, &a, r->buffer_a)) return -1;
            *total += contar_interno(r->buffer_a, (size_t)a.cantidad_puntos);
        }

        off_t siguiente = ftello(r->indice_a);
        if (siguiente == (off_t)-1 || fseeko(r->indice_b, siguiente, SEEK_SET)) return -1;

        int eb;
        while ((eb = leer_registro(r->indice_b, &b)) == 1) {
            if (a.cantidad_puntos < 2 || b.cantidad_puntos < 2 || a.max_y < b.min_y || b.max_y < a.min_y) continue;

            int grande_b = b.cantidad_puntos > capacidad;
            if (!grande_b && cargar_bloque(r->datos_b, &b, r->buffer_b)) return -1;
            if (!grande_a && !grande_b) *total += contar_cruce(r->buffer_a, (size_t)a.cantidad_puntos, r->buffer_b, (size_t)b.cantidad_puntos);
           
            else if (grande_a && grande_b) {
                uint64_t k;
                if (comunes_grandes(&la, &lb, &a, &b, &k)) return -1;
                *total += rectangulos(k);

            } else {
                big_t parcial;
                int estado;
                if (grande_a) estado = contar_mixto(&la, &a, r->buffer_b, (size_t)b.cantidad_puntos, &parcial);
                else estado = contar_mixto(&lb, &b, r->buffer_a, (size_t)a.cantidad_puntos, &parcial);

                if (estado) return -1;
                *total += parcial;
            }
        }
        if (eb < 0) return -1;
    }
    return ea < 0 ? -1 : 0;
}

int contar_bloques(const char *ruta_datos, const char *ruta_indice, size_t capacidad, big_t *total) {
    *total = 0;
    if (!capacidad|| capacidad > SIZE_MAX / sizeof(pair_ll) / 2) return -1;
    recursos_conteo recursos = {0};
    if (abrir_recursos(&recursos, ruta_datos, ruta_indice, capacidad)) return limpiar_conteo(&recursos, -1);
    int estado = recorrer_bloques(&recursos, capacidad, total);
    return limpiar_conteo(&recursos, estado);
}
