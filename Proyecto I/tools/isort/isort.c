#include "isort.h"
#include "tools/hs/hs.h"

static int comparar(const void *a, const void *b) {
    const pair_ll *p = a;
    const pair_ll *q = b;

    if (p->first != q->first) return (p->first > q->first) - (p->first < q->first);
    return (p->second > q->second) - (p->second < q->second);
}

static void swap(pair_ll *a, pair_ll *b) {
    if (a == b) return;
    pair_ll tmp = *a;
    *a = *b;
    *b = tmp;
}

static void insercion(pair_ll *base, size_t n) {
    for (size_t i=1; i<n; i++) {
        pair_ll punto = base[i];
        size_t j = i;
        while (j > 0 && comparar(&base[j-1], &punto) > 0) {
            base[j] = base[j-1];
            j--;
        }
        base[j] = punto;
    }
}

static pair_ll mediana(pair_ll *base, size_t n) {
    pair_ll *primero = base;
    pair_ll *medio = base+n/2;
    pair_ll *ultimo = base+n-1;

    if (comparar(primero, medio) > 0) swap(primero, medio);
    if (comparar(primero, ultimo) > 0) swap(primero, ultimo);
    if (comparar(medio, ultimo) > 0) swap(medio, ultimo);
    return *medio;
}

static void particionar(pair_ll *base, size_t n, size_t *menores, size_t *fin) {
    pair_ll pivote = mediana(base, n);
    size_t izquierda = 0;
    size_t actual = 0;
    size_t derecha = n;

    while (actual < derecha) {
        int orden = comparar(&base[actual], &pivote);
        if (orden < 0) {
            swap(base+actual, base+izquierda);
            izquierda++;
            actual++;
        } else if (orden > 0) {
            derecha--;
            swap(base+actual, base+derecha);
        } else actual++;
    }

    *menores = izquierda;
    *fin = derecha;
}

static void introsort(pair_ll *base, size_t n, size_t profundidad) {
    while (n > 16) {
        if (!profundidad) { heap_sort(base, n, sizeof(*base), comparar); return; }
        profundidad--;

        size_t menores, fin;
        particionar(base, n, &menores, &fin);
        size_t mayores = n-fin;

        if (menores < mayores) {
            introsort(base, menores, profundidad);
            base += fin;
            n = mayores;
        } else {
            introsort(base+fin, mayores, profundidad);
            n = menores;
        }
    }
    insercion(base, n);
}

void sort(pair_ll *arr, size_t n) {
    if (n <= 1) return;

    size_t profundidad = 0;
    for (size_t cantidad = n; cantidad > 1; cantidad >>= 1) profundidad++;
    introsort(arr, n, 2 * profundidad);
}
