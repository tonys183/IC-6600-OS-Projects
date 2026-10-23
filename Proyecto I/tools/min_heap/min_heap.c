#include <stddef.h>
#include "tools/pair/pair.h"
#include "min_heap.h"

static int menor(nodo_merge a, nodo_merge b) {
    if (a.punto.first != b.punto.first) return a.punto.first < b.punto.first;
    return a.punto.second < b.punto.second;
}

void min_heap_insert(min_heap *heap, nodo_merge elemento) {
    size_t i = heap->cantidad++;

    while (i > 0) {
        size_t padre = (i-1)>>1;
        if (!menor(elemento, heap->datos[padre])) break;
        heap->datos[i] = heap->datos[padre];
        i = padre;
    }

    heap->datos[i] = elemento;
}

void min_heap_replace_min(min_heap *heap, nodo_merge elemento) {
    size_t i = 0;

    while (i < heap->cantidad >> 1) {
        size_t izquierdo = 2*i+1;
        size_t derecho = izquierdo+1;
        size_t hijo_menor = izquierdo;

        if (derecho < heap->cantidad && menor(heap->datos[derecho], heap->datos[izquierdo])) hijo_menor = derecho;
        if (!menor(heap->datos[hijo_menor], elemento)) break;

        heap->datos[i] = heap->datos[hijo_menor];
        i = hijo_menor;
    }

    heap->datos[i] = elemento;
}

nodo_merge min_heap_pop_min(min_heap *heap) {
    nodo_merge minimo = heap->datos[0];
    heap->cantidad--;
    if (heap->cantidad) min_heap_replace_min(heap, heap->datos[heap->cantidad]);
    return minimo;
}
