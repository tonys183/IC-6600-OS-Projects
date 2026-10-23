#ifndef DEPURADOR_H
#define DEPURADOR_H
#include <stddef.h>
#include "tools/pair/pair.h"

typedef int (*consumidor_puntos)(const pair_ll *puntos, size_t cantidad, void *contexto);

int ordenar_externo(const char *entrada, const char *salida, size_t ram_mb, size_t *capacidad, size_t *auxiliar);
int ordenar_binario(const char *entrada, const char *salida, size_t presupuesto);
int ordenar_consumir(const char *entrada, size_t presupuesto, int binario, consumidor_puntos consumir, void *contexto);

#endif
