#ifndef CONTADOR_H
#define CONTADOR_H
#include <stddef.h>
#include "src/particionador/particionador.h"
typedef unsigned __int128 big_t;

size_t capacidad_conteo(size_t presupuesto);
int contar_bloques(const char *ruta_datos, const char *ruta_indice, size_t capacidad,
                    const estadisticas_columnas *estadisticas, big_t *total);

#endif
