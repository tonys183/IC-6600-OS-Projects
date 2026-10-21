#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "src/depurador/depurador.h"

int main(int argc, char *argv[]) {
    (void)argc;
    size_t capacidad = 0;
    size_t auxiliar = 0;
    struct timespec inicio, fin;

    clock_gettime(CLOCK_MONOTONIC, &inicio);
    int estado = ordenar_externo(argv[1], "temp/prueba_ordenada.txt", (size_t)atoi(argv[2]), &capacidad, &auxiliar);
    clock_gettime(CLOCK_MONOTONIC, &fin);

    double segundos = (double)(fin.tv_sec - inicio.tv_sec) + (double)(fin.tv_nsec - inicio.tv_nsec) / 1000000000.0;
    printf("Tiempo de ordenamiento: %.6f segundos\n", segundos);
    return estado;
}
