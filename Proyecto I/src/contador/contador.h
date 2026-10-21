#ifndef CONTADOR_H
#define CONTADOR_H
#include <stddef.h>
typedef unsigned __int128 big_t;

int contar_bloques(const char *ruta_datos, const char *ruta_indice, size_t capacidad, big_t *total);

#endif
