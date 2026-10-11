#ifndef PUENTE_H
#define PUENTE_H
#include <pthread.h>
#include <semaphore.h>
#include "direccion.h"
#define MAX_TRAMOS 1000

typedef struct {
    sem_t tramos[MAX_TRAMOS];
    int longitud;

    pthread_mutex_t lock;
    pthread_cond_t puede_entrar;

    Direccion direccion_actual;
    int vehiculos_dentro;

    int tramo_vehiculo_id[MAX_TRAMOS];
    int tramo_es_ambulancia[MAX_TRAMOS];
    int cantidad_cola_este;
    int cantidad_cola_oeste;
    int vehiculos_cruzados;
    volatile int activo;
} Puente;

int inicializar_puente(Puente *puente, int longitud);

void cruzar_puente(
    Puente *puente,
    int id,
    Direccion direccion,
    double velocidad_kmh,
    int ambulancia
);

void destruir_puente(Puente *puente);

int vehiculos_en_puente(Puente *puente);
int vehiculos_cruzados(Puente *puente);
char vehiculos_en_sentido_contrario(Puente *puente, Direccion direccion);

#endif
