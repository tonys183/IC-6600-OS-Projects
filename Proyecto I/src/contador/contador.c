#define _POSIX_C_SOURCE 200809L
#define _FILE_OFFSET_BITS 64
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <math.h>
#include <sys/types.h>
#include <unistd.h>
#include <errno.h>
#include "contador.h"
#include "tools/pair/pair.h"
#include "src/particionador/particionador.h"
#include "src/depurador/depurador.h"
#include "tools/bb/bb.h"
#include "tools/bitset/bitset.h"
#include "tools/medicion/medicion.h"
#define UMBRAL_BASE 32
#define PAREJAS_POR_PUNTO 32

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
    columna_memoria *columnas_a;
    columna_memoria *columnas_b;
    long long *coordenadas;
    uint64_t *bits_a;
    uint64_t *bits_b;
} recursos_conteo;

typedef struct {
    pair_ll ultimo;
    uint64_t cantidad;
    big_t total;
} conteo_light;

static size_t costo_conteo(void) {
    return 2 * sizeof(pair_ll) + sizeof(columna_memoria) + sizeof(long long) + sizeof(uint64_t);
}

size_t capacidad_conteo(size_t presupuesto) {
    size_t capacidad = presupuesto / costo_conteo();
    return capacidad - capacidad % 2;
}

static long double costo_umbral(const estadisticas_columnas *estadisticas, uint64_t ligeras,
                                 uint64_t puntos_ligeros, big_t parejas, size_t capacidad, long double alturas) {
    size_t niveles = 0;
    for (big_t cantidad = parejas; cantidad > 1; cantidad >>= 1) niveles++;
    long double pesadas = estadisticas->columnas - ligeras;
    long double puntos_pesados = estadisticas->puntos - puntos_ligeros;
    long double costo_heavy = pesadas > 1 ? (pesadas-1) * puntos_pesados : 0;

    if (pesadas > 1) {
        long double promedio = puntos_pesados / pesadas;
        size_t por_bloque = (size_t)(capacidad / promedio);
        if (por_bloque > pesadas) por_bloque = (size_t)pesadas;
        long double palabras = ceill(alturas/64);
        if (por_bloque >= 2 && palabras < promedio && palabras*por_bloque <= capacidad/2) {
            long double busqueda = log2l(alturas) + 1;
            long double mezcla = 1 + alturas/promedio;
            if (mezcla < busqueda) busqueda = mezcla;
            long double bloques = ceill(pesadas/por_bloque);
            long double construccion = puntos_pesados * (log2l(por_bloque) + bloques*busqueda);
            long double costo_bits = pesadas * (pesadas-1) / 2 * palabras + construccion;
            if (costo_bits < costo_heavy) costo_heavy = costo_bits;
        }
    }
    long double costo_mixto = pesadas * puntos_ligeros + ligeras * puntos_pesados;
    return costo_heavy + costo_mixto + (long double)parejas * (niveles+2);
}

static size_t elegir_umbral(const estadisticas_columnas *estadisticas, size_t capacidad) {
    size_t base = capacidad < UMBRAL_BASE ? capacidad : UMBRAL_BASE;
    if (!estadisticas->columnas) return base;

    long double alturas = hll_estimar(&estadisticas->alturas);
    if (alturas < estadisticas->max_columna) alturas = estadisticas->max_columna;
    if (alturas > estadisticas->puntos) alturas = estadisticas->puntos;
    size_t mejor = 1;
    long double menor_costo = costo_umbral(estadisticas, 0, 0, 0, capacidad, alturas);
    big_t limite_parejas = (big_t)estadisticas->puntos * PAREJAS_POR_PUNTO;
    big_t parejas = 0;
    uint64_t ligeras = 0;
    uint64_t puntos_ligeros = 0;
    for (size_t i = 0; i < GRUPOS_COLUMNAS; i++) {
        const grupo_columnas *grupo = estadisticas->grupos+i;
        if (!grupo->cantidad) continue;
        ligeras += grupo->cantidad;
        puntos_ligeros += grupo->puntos;
        parejas += grupo->parejas;
        if (parejas > limite_parejas) break;

        size_t umbral = grupo->maxima;
        long double costo = costo_umbral(estadisticas, ligeras, puntos_ligeros, parejas, capacidad, alturas);
        if (costo < menor_costo || (costo == menor_costo && umbral == base)) {
            menor_costo = costo;
            mejor = umbral;
        }
    }
    return mejor;
}

static int cerrar_archivo(FILE *archivo, int estado) {
    if (archivo != NULL && fclose(archivo)) return -1;
    return estado;
}

static int limpiar_conteo(recursos_conteo *r, int estado) {
    free(r->buffer_a);
    free(r->buffer_b);
    free(r->columnas_a);
    free(r->columnas_b);
    free(r->coordenadas);
    free(r->bits_a);
    free(r->bits_b);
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
    r->columnas_a = malloc((capacidad / 2) * sizeof(*r->columnas_a));
    r->columnas_b = malloc((capacidad / 2) * sizeof(*r->columnas_b));
    r->coordenadas = malloc(capacidad * sizeof(*r->coordenadas));
    r->bits_a = malloc((capacidad / 2) * sizeof(*r->bits_a));
    r->bits_b = malloc((capacidad / 2) * sizeof(*r->bits_b));
    return r->buffer_a != NULL && r->buffer_b != NULL && (capacidad < 2 || (r->columnas_a != NULL && r->columnas_b != NULL)) ? 0 : -1;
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

static size_t indexar_columnas(const pair_ll *puntos, size_t n, columna_memoria *columnas, size_t umbral, size_t *pesadas) {
    size_t cantidad = 0;
    *pesadas = 0;
    for (size_t inicio = 0; inicio < n; ) {
        size_t fin = fin_columna(puntos, n, inicio);
        columnas[cantidad] = (columna_memoria){inicio, fin-inicio};

        if (fin-inicio > umbral) {
            columna_memoria temporal = columnas[*pesadas];
            columnas[*pesadas] = columnas[cantidad];
            columnas[cantidad] = temporal;
            (*pesadas)++;
        }
        cantidad++;
        inicio = fin;
    }
    return cantidad;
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
    if (na <= nb/niveles){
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

static big_t contar_interno(const pair_ll *puntos, const columna_memoria *columnas, size_t n, size_t pesadas, const bits_bloque *bits) {
    big_t total = 0;
    for (size_t i = 0; i < pesadas; i++) {
        for (size_t j = i+1; j < n; j++) {
            uint64_t k;
            if (bits->datos != NULL && j < bits->columnas) k = comunes_bits(bits, i, bits, j);
            else k = comunes_memoria(puntos+columnas[i].inicio, columnas[i].cantidad, puntos+columnas[j].inicio, columnas[j].cantidad);
            total += rectangulos(k);
        }
    }
    return total;
}

static big_t contar_cruce(const pair_ll *a, const columna_memoria *columnas_a, size_t na,
                          const pair_ll *b, const columna_memoria *columnas_b, size_t nb,
                          const bits_bloque *bits_a, const bits_bloque *bits_b) {
    big_t total = 0;
    for (size_t i = 0; i < na; i++) {
        for (size_t j = 0; j < nb; j++) {
            uint64_t k;
            if (bits_a->datos != NULL && bits_b->datos != NULL && i < bits_a->columnas && j < bits_b->columnas) k = comunes_bits(bits_a, i, bits_b, j);
            else k = comunes_memoria(a+columnas_a[i].inicio, columnas_a[i].cantidad, b+columnas_b[j].inicio, columnas_b[j].cantidad);
            total += rectangulos(k);
        }
    }
    return total;
}

static int comunes_grandes(lector_columna *a, lector_columna *b, const registro_bloque *ca, 
                           const registro_bloque *cb, uint64_t *comunes) {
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
            (*comunes)++; i++;
            if (i < n) estado = siguiente_punto(lector, &punto);
        }
    }
    return estado < 0 ? -1 : 0;
}

static int contar_mixto(lector_columna *lector, const registro_bloque *grande,
                        const pair_ll *puntos, const columna_memoria *columnas,
                        size_t n, big_t *total) {
    *total = 0;
    for (size_t i = 0; i < n; i++) {
        uint64_t k;
        if (comunes_mixto(lector, grande, puntos+columnas[i].inicio, columnas[i].cantidad, &k)) return -1;
        *total += rectangulos(k);
    }
    return 0;
}

static int leer_registro(FILE *indice, registro_bloque *bloque) {
    size_t leidos = fread(bloque, 1, sizeof(*bloque), indice);
    if (leidos == sizeof(*bloque)) return 1;
    if (!leidos && !ferror(indice)) return 0;
    return -1;
}

static int cargar_bloque(FILE *datos, const registro_bloque *bloque, pair_ll *buffer,
                         columna_memoria *columnas, size_t *cantidad_columnas, size_t umbral, size_t *pesadas) {
    if (fseeko(datos, (off_t)bloque->offset_bytes, SEEK_SET)) return -1;
    size_t n = (size_t)bloque->cantidad_puntos;
    if (fread(buffer, sizeof(*buffer), n, datos) != n) return -1;
    *cantidad_columnas = indexar_columnas(buffer, n, columnas, umbral, pesadas);
    return 0;
}

static int guardar_parejas(FILE *archivo, const pair_ll *puntos, const columna_memoria *columnas,
                           size_t inicio, size_t n, pair_ll *buffer, size_t capacidad) {
    size_t usados = 0;
    for (size_t c = inicio; c < n; c++) {
        const pair_ll *columna = puntos + columnas[c].inicio;
        size_t cantidad = columnas[c].cantidad;
        for (size_t i = 0; i < cantidad; i++) {
            for (size_t j = i+1; j < cantidad; j++) {
                buffer[usados++] = (pair_ll){columna[i].second, columna[j].second};
                if (usados == capacidad) {
                    if (fwrite(buffer, sizeof(*buffer), usados, archivo) != usados) return -1;
                    usados = 0;
                }
            }
        }
    }
    if (usados && fwrite(buffer, sizeof(*buffer), usados, archivo) != usados) return -1;
    return 0;
}

static int recorrer_bloques(recursos_conteo *r, size_t capacidad, size_t umbral,
                            FILE *parejas, int *hay_light, big_t *total) {
    lector_columna la = { .archivo = r->datos_a, .buffer = r->buffer_a, .capacidad = capacidad };
    lector_columna lb = { .archivo = r->datos_b, .buffer = r->buffer_b, .capacidad = capacidad };
    recursos_bits recursos = {r->coordenadas, r->bits_a, r->bits_b};
    registro_bloque a, b;
    size_t columnas_a = 0, columnas_b = 0;
    size_t pesadas_a = 0, pesadas_b = 0;
    uint64_t numero_a = 0;
    int ea;
    *total = 0;
    *hay_light = 0;

    while ((ea = leer_registro(r->indice_a, &a)) == 1) {
        uint64_t actual_a = numero_a++;
        int grande_a = a.cantidad_puntos > capacidad;
        size_t alturas = 0;
        bits_bloque bits_a = {0};
        if (!grande_a) {
            if (cargar_bloque(r->datos_a, &a, r->buffer_a, r->columnas_a, &columnas_a, umbral, &pesadas_a)) return -1;

            bits_a = preparar_bits_a(&recursos, r->buffer_a, r->columnas_a, pesadas_a, capacidad, &alturas);
            *total += contar_interno(r->buffer_a, r->columnas_a, columnas_a, pesadas_a, &bits_a);

            if (guardar_parejas(parejas, r->buffer_a, r->columnas_a, pesadas_a, columnas_a, r->buffer_b, capacidad)) return -1;
            if (columnas_a > pesadas_a) *hay_light = 1;
            if (!pesadas_a) continue;
        }

        if (fseeko(r->indice_b, 0, SEEK_SET)) return -1;
        uint64_t numero_b = 0;
        int eb;
        while ((eb = leer_registro(r->indice_b, &b)) == 1) {
            uint64_t actual_b = numero_b++;
            if (actual_a == actual_b || a.max_y < b.min_y || b.max_y < a.min_y) continue;
            if (actual_b < actual_a && b.min_columna > umbral) continue;

            int grande_b = b.cantidad_puntos > capacidad;
            if (!grande_b && cargar_bloque(r->datos_b, &b, r->buffer_b, r->columnas_b, &columnas_b, umbral, &pesadas_b)) return -1;

            size_t inicio_b = actual_b < actual_a ? pesadas_b : 0;
            if (!grande_a && !grande_b) {
                bits_bloque bits_b = {0};
                if (actual_b > actual_a) bits_b = preparar_bits_b(&recursos, r->buffer_b, r->columnas_b, pesadas_b, capacidad, alturas, &bits_a);
                *total += contar_cruce(r->buffer_a, r->columnas_a, pesadas_a, 
                                       r->buffer_b, r->columnas_b + inicio_b, columnas_b-inicio_b, 
                                       &bits_a, &bits_b);

            } else if (grande_a && grande_b) {
                uint64_t k;
                if (comunes_grandes(&la, &lb, &a, &b, &k)) return -1;
                *total += rectangulos(k);

            } else {
                big_t parcial;
                int estado;
                if (grande_a) estado = contar_mixto(&la, &a, r->buffer_b, r->columnas_b + inicio_b, columnas_b-inicio_b, &parcial);
                else estado = contar_mixto(&lb, &b, r->buffer_a, r->columnas_a, pesadas_a, &parcial);
                if (estado) return -1;
                *total += parcial;
            }
        }
        if (eb < 0) return -1;
    }
    return ea < 0 ? -1 : 0;
}

static int recibir_parejas(const pair_ll *puntos, size_t cantidad, void *contexto) {
    conteo_light *conteo = contexto;
    for (size_t i = 0; i < cantidad; i++) {
        const pair_ll *actual = puntos+i;
        if (conteo->cantidad && (actual->first != conteo->ultimo.first || actual->second != conteo->ultimo.second)) {
            conteo->total += rectangulos(conteo->cantidad);
            conteo->cantidad = 0;
        }
        conteo->ultimo = *actual;
        conteo->cantidad++;
    }
    return 0;
}

static int contar_light(const char *entrada, size_t presupuesto, big_t *total) {
    conteo_light conteo = {0};
    if (ordenar_consumir(entrada, presupuesto, 1, recibir_parejas, &conteo)) return -1;
    *total += conteo.total + rectangulos(conteo.cantidad);
    return 0;
}

static int limpiar_light(const char *directorio, const char *parejas, int estado) {
    if (remove(parejas) && errno != ENOENT) estado = -1;
    if (rmdir(directorio)) estado = -1;
    return estado;
}

int contar_bloques(const char *ruta_datos, const char *ruta_indice, size_t capacidad,
                    const estadisticas_columnas *estadisticas, big_t *total) {
    *total = 0;
    size_t costo = costo_conteo();
    if (!capacidad || capacidad > SIZE_MAX / costo) return -1;

    char directorio[] = "temp/contador_XXXXXX";
    if (mkdtemp(directorio) == NULL) return -1;
    
    char parejas[256];
    snprintf(parejas, sizeof(parejas), "%s/parejas.bin", directorio);

    size_t umbral = elegir_umbral(estadisticas, capacidad);
#ifdef MEDIR_ETAPAS
    uint64_t ligeras = 0;
    for (size_t i = 0; i < GRUPOS_COLUMNAS; i++)
        if (estadisticas->grupos[i].maxima <= umbral) ligeras += estadisticas->grupos[i].cantidad;
    fprintf(stderr, "Umbral: %zu\n", umbral);
    fprintf(stderr, "Columnas light: %llu | heavy: %llu\n",
            (unsigned long long)ligeras, (unsigned long long)(estadisticas->columnas-ligeras));
#endif
    double inicio = medir_inicio();
    recursos_conteo recursos = {0};
    FILE *archivo = fopen(parejas, "wb");
    int estado = -1;
    int hay_light = 0;
    if (archivo != NULL && !abrir_recursos(&recursos, ruta_datos, ruta_indice, capacidad)) {
        estado = recorrer_bloques(&recursos, capacidad, umbral, archivo, &hay_light, total);
    }

#ifdef MEDIR_ETAPAS
    if (!estado && archivo != NULL) {
        off_t bytes = ftello(archivo);
        if (bytes >= 0) fprintf(stderr, "Parejas light generadas: %llu\n",
                                (unsigned long long)((uint64_t)bytes / sizeof(pair_ll)));
    }
#endif
    estado = cerrar_archivo(archivo, estado);
    estado = limpiar_conteo(&recursos, estado);
    medir_fin("Recorrido heavy y generacion de parejas light", inicio);
    inicio = medir_inicio();
    if (!estado && hay_light) estado = contar_light(parejas, capacidad * costo, total);
    medir_fin("Ordenamiento y conteo light", inicio);
    return limpiar_light(directorio, parejas, estado);
}
