#ifndef DEPURADOR_H
#define DEPURADOR_H
#include <stddef.h>

int ordenar_externo(const char *entrada, const char *salida, size_t ram_mb, size_t *capacidad, size_t *auxiliar);
int ordenar_binario(const char *entrada, const char *salida, size_t presupuesto);

#endif
