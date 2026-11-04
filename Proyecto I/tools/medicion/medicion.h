#ifndef MEDICION_H
#define MEDICION_H

#ifdef MEDIR_ETAPAS
#include <stdio.h>
#include <time.h>

static inline double medir_inicio(void) {
    struct timespec tiempo;
    clock_gettime(CLOCK_MONOTONIC, &tiempo);
    return tiempo.tv_sec + tiempo.tv_nsec / 1000000000.0;
}

static inline void medir_fin(const char *etapa, double inicio) {
    fprintf(stderr, "%s: %.6f segundos\n", etapa, medir_inicio()-inicio);
}
#else
static inline double medir_inicio(void) {
    return 0;
}

static inline void medir_fin(const char *etapa, double inicio) {
    (void)etapa;
    (void)inicio;
}
#endif

#endif
