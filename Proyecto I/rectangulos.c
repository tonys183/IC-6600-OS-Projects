#include <stdio.h>
#include <stdlib.h>
#include "src/orquestador/orquestador.h"

static void imprimir(big_t total) {
    char texto[40];
    size_t i = sizeof(texto) - 1;
    texto[i] = '\0';
    do {
        texto[--i] = (char)('0' + total % 10);
        total /= 10;
    } while (total);
    printf("Rectangulos: %s\n", texto + i);
}

int main(int argc, char *argv[]) {
    (void)argc;
    big_t total = orquestar(argv[1], "temp/puntos_ordenados.txt", (size_t)atoi(argv[2]));
    imprimir(total);
    return 0;
}
