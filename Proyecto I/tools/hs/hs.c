#include "hs.h"

static void swap(void *a, void *b, size_t size) {
    unsigned char *x = a;
    unsigned char *y = b;

    for (size_t i = 0; i < size; i++) {
        unsigned char tmp = x[i];
        x[i] = y[i];
        y[i] = tmp;
    }
}

static void heapify(unsigned char *base, size_t n, size_t raiz, size_t size, Comparator cmp) {
    while (raiz < n >> 1) {
        size_t hijo = 2*raiz+1;
        size_t derecho = hijo+1;
        if (derecho < n && cmp(base+derecho*size, base+hijo*size) > 0) hijo = derecho;
        if (cmp(base+raiz*size, base+hijo*size) >= 0) break;
        swap(base+raiz*size, base+hijo*size, size);
        raiz = hijo;
    }
}

void heap_sort(void *arr, size_t n, size_t size, Comparator cmp) {
    if (n <= 1 || !size) return;
    unsigned char *base = arr;
    for (size_t i = n/2; i > 0; i--) heapify(base, n, i-1, size, cmp);

    for (size_t fin = n-1; fin > 0; fin--) {
        swap(base, base+fin*size, size);
        heapify(base, fin, 0, size, cmp);
    }
}
