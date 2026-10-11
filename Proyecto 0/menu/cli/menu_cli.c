#include <stdio.h>
#include "menu_cli.h"
#include "../../simula/simula_fifo.h"
#include "../../simula/simula_semaforo.h"
#include "../../simula/simula_oficial.h"

void menu_cli(Config *config) {
    int opcion = 0;
    do {
        printf("SIMULADOR DE TRANSITO - PUENTE ESTRECHO\n");

        printf("Simulaciones:\n");
        printf("1. Modo FIFO\n");
        printf("2. Semaforos\n");
        printf("3. Oficiales de transito\n");
        printf("0. Salir\n");
        printf("Opcion: ");

        if (scanf("%d", &opcion) != 1) break;
        printf("\n");

        switch (opcion) {
            case 4:
                break;
            case 1:
                printf("--- Simulacion en Modo FIFO ---\n");
                ejecutar_fifo(config);
                break;
            case 2:
                printf("--- Simulacion con Semaforos ---\n");
                ejecutar_semaforo(config);
                break;
            case 3:
                printf("--- Simulación con Oficiales de transito ---\n");
                ejecutar_oficial(config);
                break;
            default:
                break;
        }
    } while(opcion != 4);
}
