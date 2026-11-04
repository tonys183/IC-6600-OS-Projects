#ifndef HLL_H
#define HLL_H
#include <stdint.h>

#define HLL_BITS 11
#define HLL_REGISTROS (1U << HLL_BITS)

typedef struct {
    uint8_t registros[HLL_REGISTROS];
} hyperloglog;

void hll_agregar(hyperloglog *hll, long long valor);
double hll_estimar(const hyperloglog *hll);

#endif
