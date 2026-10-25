#include <string.h>
#include "bitset.h"
#include "tools/bb/bb.h"
#include "tools/min_heap/min_heap.h"

static size_t compactar_y(recursos_bits *r, const pair_ll *puntos, const columna_memoria *columnas, size_t pesadas) {
    size_t *posiciones = (size_t *)r->bits_a;
    min_heap heap = { 
        .datos = (nodo_merge *)r->bits_b, 
        .cantidad=0, .capacidad=pesadas 
    };

    for (size_t i = 0; i < pesadas; i++) {
        posiciones[i] = 1;
        nodo_merge nodo = { 
            .punto = {puntos[columnas[i].inicio].second, 0}, 
            .archivo_id=i 
        };
        min_heap_insert(&heap, nodo);
    }

    size_t cantidad = 0;
    while (heap.cantidad) {
        nodo_merge nodo = min_heap_pop_min(&heap);
        long long y = nodo.punto.first;
        if (!cantidad || r->coordenadas[cantidad-1] != y) r->coordenadas[cantidad++] = y;
        
        size_t i = nodo.archivo_id;
        if (posiciones[i] < columnas[i].cantidad) {
            nodo.punto.first = puntos[columnas[i].inicio + posiciones[i]++].second;
            min_heap_insert(&heap, nodo);
        }
    }
    return cantidad;
}

static void llenar_bits(uint64_t *bits, const pair_ll *puntos, size_t n, const long long *coordenadas, size_t alturas) {
    size_t niveles = 0;
    for (size_t cantidad = alturas; cantidad > 0; cantidad >>= 1) niveles++;
    if (n <= alturas / niveles) {
        for (size_t i = 0; i < n; i++) {
            size_t indice = search_ll(coordenadas, alturas, puntos[i].second);
            if (indice < alturas) bits[indice>>6] |= UINT64_C(1) << (indice&63);
        }
        return;
    }

    size_t i = 0, j = 0;
    while (i < n && j < alturas) {
        if (puntos[i].second < coordenadas[j]) i++;
        else if (coordenadas[j] < puntos[i].second) j++;
        else {
            bits[j>>6] |= UINT64_C(1) << (j&63);
            i++;
            j++;
        }
    }
}

static void construir_bits(bits_bloque *bits, const pair_ll *puntos, const columna_memoria *columnas, const long long *coordenadas, size_t alturas) {
    memset(bits->datos, 0, bits->columnas * bits->palabras * sizeof(*bits->datos));
    for (size_t i = 0; i < bits->columnas; i++) 
        llenar_bits(bits->datos + i*bits->palabras, puntos+columnas[i].inicio, 
                    columnas[i].cantidad, coordenadas, alturas);
}

bits_bloque preparar_bits_a(recursos_bits *r, const pair_ll *puntos, const columna_memoria *columnas, 
                                   size_t pesadas, size_t capacidad, size_t *alturas) {
    bits_bloque bits = {0};
    *alturas = 0;
    if (pesadas < 2 || r->coordenadas == NULL || r->bits_a == NULL || r->bits_b == NULL) return bits;

    size_t bytes = (capacidad/2) * sizeof(uint64_t);
    if (pesadas > bytes / sizeof(nodo_merge) || pesadas > bytes / sizeof(size_t)) return bits;

    size_t cantidad = compactar_y(r, puntos, columnas, pesadas);
    size_t palabras = (cantidad+63) / 64;
    if (!palabras || pesadas > (capacidad/2) / palabras) return bits;

    size_t minima = columnas[0].cantidad;
    for (size_t i = 1; i < pesadas; i++) if (columnas[i].cantidad < minima) minima = columnas[i].cantidad;
    if (palabras >= minima) return bits;

    bits = (bits_bloque){r->bits_a, palabras, pesadas};
    construir_bits(&bits, puntos, columnas, r->coordenadas, cantidad);
    *alturas = cantidad;
    return bits;
}

bits_bloque preparar_bits_b(recursos_bits *r, const pair_ll *puntos, const columna_memoria *columnas, 
                                   size_t pesadas, size_t capacidad, size_t alturas, const bits_bloque *a) {
    bits_bloque bits = {0};
    if (a->datos == NULL || !pesadas || pesadas > (capacidad / 2) / a->palabras) return bits;
    bits = (bits_bloque){r->bits_b, a->palabras, pesadas};
    construir_bits(&bits, puntos, columnas, r->coordenadas, alturas);
    return bits;
}

uint64_t comunes_bits(const bits_bloque *a, size_t i, const bits_bloque *b, size_t j) {
    const uint64_t *bits_a = a->datos + i*a->palabras;
    const uint64_t *bits_b = b->datos + j*b->palabras;
    uint64_t cantidad = 0;
    for (size_t k = 0; k < a->palabras; k++) cantidad += __builtin_popcountll(bits_a[k] & bits_b[k]);
    return cantidad;
}

