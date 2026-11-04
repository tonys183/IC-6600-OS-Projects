#ifndef CONTEO_HASH_H
#define CONTEO_HASH_H
#include <stddef.h>

typedef int (*conteo_alternativo)(const char *entrada, size_t presupuesto, unsigned __int128 *total);

int contar_parejas_hash(const char *entrada, size_t presupuesto, conteo_alternativo alternativa,
                        unsigned __int128 *total);

#endif
