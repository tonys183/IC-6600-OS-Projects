#define _POSIX_C_SOURCE 200809L
#define NANOSEC 1000000000L
#include "puente.h"
#include <stdio.h>
#include <time.h>
#include <unistd.h>

static void esperar(double segundos) {
    struct timespec tiempo;
    tiempo.tv_sec = (time_t)segundos;
    tiempo.tv_nsec = (long)((segundos - tiempo.tv_sec) * NANOSEC);
    nanosleep(&tiempo, NULL);
}

char vehiculos_en_sentido_contrario(Puente *puente, Direccion direccion) {
    pthread_mutex_lock(&puente->lock);
    char contravia = puente->vehiculos_dentro > 0 && puente->direccion_actual != direccion;
    pthread_mutex_unlock(&puente->lock);

    return contravia;
}

int vehiculos_en_puente(Puente *puente){
    pthread_mutex_lock(&puente->lock);
    int dentro = puente->vehiculos_dentro;
    pthread_mutex_unlock(&puente->lock);

    return dentro;
}

int vehiculos_cruzados(Puente *puente){
    pthread_mutex_lock(&puente->lock);
    int cruzados = puente->vehiculos_cruzados;
    pthread_mutex_unlock(&puente->lock);

    return cruzados;
}


static int entrar_puente(Puente *puente, Direccion direccion) {
    pthread_mutex_lock(&puente->lock);

    while (puente->activo 
          && puente->vehiculos_dentro > 0 
          && puente->direccion_actual != direccion) 
          pthread_cond_wait(&puente->puede_entrar, &puente->lock);
    
    if (!puente->activo) {
        pthread_mutex_unlock(&puente->lock);
        return 0;
    }

    if (!puente->vehiculos_dentro) puente->direccion_actual = direccion;
    puente->vehiculos_dentro++;

    if (direccion == ESTE && puente->cantidad_cola_este > 0) puente->cantidad_cola_este--;
    else if (direccion == OESTE && puente->cantidad_cola_oeste > 0) puente->cantidad_cola_oeste--;
    pthread_mutex_unlock(&puente->lock);
    return 1;
}

static void salir_puente(Puente *puente) {
    pthread_mutex_lock(&puente->lock);
    puente->vehiculos_dentro--;
    if (!puente->vehiculos_dentro) {
        puente->direccion_actual = SIN_DIRECCION;
        pthread_cond_broadcast(&puente->puede_entrar);
    }
    pthread_mutex_unlock(&puente->lock);
}

int inicializar_puente(Puente *puente, int longitud) {
    puente->longitud = longitud;
    puente->direccion_actual = SIN_DIRECCION;
    puente->vehiculos_dentro = 0;
    puente->activo = 1;
    for (int i=0; i<longitud; i++) {
        sem_init(&puente->tramos[i], 0, 1);
        puente->tramo_vehiculo_id[i] = -1;
        puente->tramo_es_ambulancia[i] = 0;
    }
    puente->cantidad_cola_este = 0;
    puente->cantidad_cola_oeste = 0;
    pthread_mutex_init(&puente->lock, NULL);
    pthread_cond_init(&puente->puede_entrar, NULL);
    puente->vehiculos_cruzados = 0;
    return 0;
}

void cruzar_puente(
    Puente *puente,
    int id,
    Direccion direccion,
    double velocidad_kmh,
    int ambulancia
) {
    int posicion;
    int siguiente;
    int paso;
    double tiempo_tramo = 3.6 / velocidad_kmh;

    if (!entrar_puente(puente, direccion)) return;
    char *direccion_str = (direccion == OESTE) ? "OESTE" : "ESTE";
    char *ambulancia_str = ambulancia ? "Ambulancia" : "Carro";
    printf("%s %d entrando al puente (%s).\n", ambulancia_str, id, direccion_str);
    
    if (direccion == OESTE) {
        posicion = 0;
        paso = 1;
    } else {
        posicion = puente->longitud - 1;
        paso = -1;
    }

    sem_wait(&puente->tramos[posicion]);
    puente->tramo_vehiculo_id[posicion] = id;
    puente->tramo_es_ambulancia[posicion] = ambulancia;

    while (puente->activo) {
        esperar(tiempo_tramo);
        if (!puente->activo) break;
        siguiente = posicion + paso;

        if (siguiente < 0 || siguiente >= puente->longitud) {
            puente->tramo_vehiculo_id[posicion] = -1;
            sem_post(&puente->tramos[posicion]);
            break;
        }

        sem_wait(&puente->tramos[siguiente]);
        if (!puente->activo) { sem_post(&puente->tramos[siguiente]); break;}

        puente->tramo_vehiculo_id[siguiente] = id;
        puente->tramo_es_ambulancia[siguiente] = ambulancia;
        puente->tramo_vehiculo_id[posicion] = -1;
        sem_post(&puente->tramos[posicion]);
        posicion = siguiente;
    }

    if (!puente->activo && posicion >= 0 && posicion < puente->longitud) {
        puente->tramo_vehiculo_id[posicion] = -1;
        sem_post(&puente->tramos[posicion]);
    }

    if (puente->activo) {
        printf("%s %d saliendo del puente (%s).\n", ambulancia_str, id, direccion_str);
        puente->vehiculos_cruzados++;
    }
    salir_puente(puente);
}

void destruir_puente(Puente *puente) {
    puente->activo = 0;
    pthread_mutex_lock(&puente->lock);
    pthread_cond_broadcast(&puente->puede_entrar);
    pthread_mutex_unlock(&puente->lock);
    for (int i=0; i<puente->longitud; sem_destroy(&puente->tramos[i++]));
    pthread_mutex_destroy(&puente->lock);
    pthread_cond_destroy(&puente->puede_entrar);
}
