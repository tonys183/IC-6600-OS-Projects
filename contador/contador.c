#include "contador.h"
#include "structs/pair.h"
#include "tools/bb.h"
typedef unsigned __int128 conteo_t;

static conteo_t rectangulos(ll k) {
    if (k < 2) return 0;
    return (conteo_t)k * (conteo_t)(k-1) / 2;
}

static ll fin_columna(const pair_ll *points, ll n, ll inicio) {
    ll fin = inicio + 1;
    while (fin < n && points[fin].first == points[inicio].first) fin++;
    return fin;
}

ll comunes(const pair_ll *a, ll a_size, const pair_ll *b, ll b_size) {
    if (a_size == 0 || b_size == 0) return 0;
    if (a[a_size-1].second < b[0].second || b[b_size-1].second < a[0].second) return 0;
    if (a_size > b_size) return comunes(b, b_size, a, a_size);

    ll k = 0;
    for (ll i = 0; i < a_size; i++) if (search(b, b_size, a[i].second) != -1) k++;
    return k;
}

conteo_t contar_interno(const pair_ll *points, ll n) {
    conteo_t total = 0;

    for (ll a = 0; a < n; ) {
        ll fin_a = fin_columna(points, n, a);
        ll a_size = fin_a - a;

        if (a_size >= 2) {
            for (ll b = fin_a; b < n; ) {
                ll fin_b = fin_columna(points, n, b);
                ll b_size = fin_b - b;

                if (b_size >= 2) {
                    ll k = comunes(points+a, a_size, points+b, b_size);
                    total += rectangulos(k);
                }
                b = fin_b;
            }
        }
        a = fin_a;
    }

    return total;
}

conteo_t contar_cruce(const pair_ll *a, ll a_size, const pair_ll *b, ll b_size) {
    conteo_t total = 0;

    for (ll i = 0; i < a_size; ) {
        ll fin_i = fin_columna(a, a_size, i);
        ll tam_i = fin_i-i;

        if (tam_i >= 2) {
            for (ll j = 0; j < b_size; ) {
                ll fin_j = fin_columna(b, b_size, j);
                ll tam_j = fin_j-j;

                if (tam_j >= 2) {
                    ll k = comunes(a+i, tam_i, b+j, tam_j);
                    total += rectangulos(k);
                }
                j = fin_j;
            }
        }
        i = fin_i;
    }
    return total;
}
