#ifndef ORQUESTADOR_H
#define ORQUESTADOR_H
#include <stddef.h>
#include "src/contador/contador.h"

big_t orquestar(const char *entrada, const char *salida, size_t ram_mb);

#endif
