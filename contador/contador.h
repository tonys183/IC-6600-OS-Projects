#ifndef CONTADOR_H
#define CONTADOR_H
#define ll long long
typedef unsigned __int128 conteo_t;
#include "structs/pair.h"

conteo_t contar_cruce(const pair_ll *a, ll a_size, const pair_ll *b, ll b_size);
conteo_t contar_interno(const pair_ll *points, ll n);

#endif
