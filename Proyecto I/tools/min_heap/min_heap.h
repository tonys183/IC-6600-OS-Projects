#ifndef MIN_HEAP_H
#define MIN_HEAP_H
#include "tools/pair/pair.h"

typedef struct {
    pair_ll punto;
    size_t archivo_id;
} nodo_merge;

typedef struct {
    nodo_merge *datos;
    size_t cantidad;
    size_t capacidad; 
} min_heap;

void min_heap_insert(min_heap *heap, nodo_merge elemento);
void min_heap_replace_min(min_heap *heap, nodo_merge elemento);
nodo_merge min_heap_pop_min(min_heap *heap);

#endif
