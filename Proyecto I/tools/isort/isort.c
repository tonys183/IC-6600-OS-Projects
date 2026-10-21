#include "isort.h"
#include "tools/hs/hs.h"

static void swap(void *a, void *b, size_t size) {
    if (a == b) return;
    unsigned char *x = a;
    unsigned char *y = b;

    for (size_t i=0; i<size; i++) {
        unsigned char tmp = x[i];
        x[i] = y[i];
        y[i] = tmp;
    }
}

static void insercion(unsigned char *base, size_t n, size_t size, Comparator cmp) {
    for (size_t i=1; i<n; i++) {
        size_t j = i;
        while (j > 0 && cmp(base+(j-1)*size, base+j*size) > 0) {
            swap(base+(j-1)*size, base+j*size, size);
            j--;
        }
    }
}

static void mediana(unsigned char *base, size_t n, size_t size, Comparator cmp) {
    unsigned char *primero = base;
    unsigned char *medio = base+(n/2)*size;
    unsigned char *ultimo = base+(n-1)*size;

    if (cmp(primero, medio) > 0) swap(primero, medio, size);
    if (cmp(primero, ultimo) > 0) swap(primero, ultimo, size);
    if (cmp(medio, ultimo) > 0) swap(medio, ultimo, size);
    swap(medio, ultimo, size);
}

static size_t particionar(unsigned char *base, size_t n, size_t size, Comparator cmp) {
    mediana(base, n, size, cmp);
    unsigned char *pivote = base+(n-1)*size;
    size_t izquierda = 0;

    for (size_t actual = 0; actual < n-1; actual++) {
        if (cmp(base+actual*size, pivote) < 0) {
            swap(base+actual*size, base+izquierda*size, size);
            izquierda++;
        }
    }

    swap(base + izquierda * size, pivote, size);
    return izquierda;
}
static void introsort(unsigned char *base, size_t n, size_t size, Comparator cmp, size_t profundidad) {
    while (n > 16) {
        if (!profundidad) { heap_sort(base, n, size, cmp); return; }
        profundidad--;
        
        size_t pivote = particionar(base, n, size, cmp);
        size_t menores = pivote;
        size_t fin = pivote+1;
        size_t mayores = n-fin;

        if (menores < mayores) {
            introsort(base, menores, size, cmp, profundidad);
            base += fin*size;
            n = mayores;
        } else {
            introsort(base+fin*size, mayores, size, cmp, profundidad);
            n = menores;
        }
    }
    insercion(base, n, size, cmp);
}

void sort(void *arr, size_t n, size_t size, Comparator cmp) {
    if (n <= 1 || !size) return;

    size_t profundidad = 0;
    for (size_t cantidad = n; cantidad > 1; cantidad >>= 1) profundidad++;
    introsort(arr, n, size, cmp, 2 * profundidad);
}
