#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <stdint.h>
#include <time.h>
#include "simula_fifo.h"
#include "../struct/direccion.h"
#include "../struct/puente.h"
#include "../struct/carro.h"
#include "../config/config.h"
#include "../gen/generador.h"
#include "../gui/simulacion_gui.h"

#define CARROS_PRED 50
#define TOTAL_CARROS (CARROS_PRED * 2)
#define MICROSEGUNDOS 1000000

typedef struct {
    Direccion direccion;
    Params *params;
    int id_inicial;
} InfoGenerador;

static Puente puente;
static int turno_actual_este = 0;
static int siguiente_turno_este = 0;
static int turno_actual_oeste = 0;
static int siguiente_turno_oeste = 0;
static int turno_ambulancia = 0;
static int siguiente_turno_ambulancia = 0;
static int direccion = SIN_DIRECCION;
static int vehiculos_dentro = 0;
static int ambulancias_esperando = 0;

static int turno_actual_global = 0;
static int siguiente_turno = 0;
static char atendido_global[TOTAL_CARROS] = {0};
static volatile int sim_activa = 1;

static pthread_mutex_t candado = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t condicion_fifo = PTHREAD_COND_INITIALIZER;

static int esperar_turno(int turno_global, int turno_origen, int direccion_carro, int ambulancia) {
    pthread_mutex_lock(&candado);

    if (ambulancia) {
        while (sim_activa &&
            (turno_global != turno_ambulancia || (vehiculos_dentro > 0 && direccion != direccion_carro))) 
              pthread_cond_wait(&condicion_fifo, &candado);
        if (!sim_activa) { pthread_mutex_unlock(&candado); return 0; }
        turno_ambulancia++;
        ambulancias_esperando--;

    } else {
        int *turno_actual_origen = direccion_carro == 1 ? &turno_actual_este : &turno_actual_oeste;
        while (sim_activa && (ambulancias_esperando > 0 || (vehiculos_dentro > 0 && direccion != direccion_carro) 
              || (!vehiculos_dentro ? turno_global != turno_actual_global : turno_origen != *turno_actual_origen))) 
              pthread_cond_wait(&condicion_fifo, &candado);

        if (!sim_activa) { pthread_mutex_unlock(&candado); return 0; }

        (*turno_actual_origen)++;
        atendido_global[turno_global] = 1;
        while (turno_actual_global < siguiente_turno && atendido_global[turno_actual_global]) turno_actual_global++;
    }

    if (!vehiculos_dentro) direccion = direccion_carro;
    vehiculos_dentro++;

    pthread_cond_broadcast(&condicion_fifo);
    pthread_mutex_unlock(&candado);
    return 1;
}

static void progresar(void) {
    pthread_mutex_lock(&candado);
    vehiculos_dentro--;
    if (!vehiculos_dentro) direccion = 0;
    pthread_cond_broadcast(&condicion_fifo);
    pthread_mutex_unlock(&candado);
}

static void *carro(void *arg) {
    Carro *carro = (Carro *)arg;
    int ambulancia = carro->tipo == AMBULANCIA;
    int es_este = carro->origen == ESTE;
    int *cola = es_este ? &puente.cantidad_cola_este : &puente.cantidad_cola_oeste;

    pthread_mutex_lock(&puente.lock); (*cola)++; pthread_mutex_unlock(&puente.lock);
    if (!esperar_turno(carro->turno_fifo_global, carro->turno_fifo_origen, es_este ? ESTE : OESTE, ambulancia)) {
        pthread_mutex_lock(&puente.lock); if (*cola > 0) (*cola)--; pthread_mutex_unlock(&puente.lock);
        free(carro);
        return NULL;
    }

    cruzar_puente(&puente, carro->id, carro->origen, carro->velocidad, ambulancia);
    progresar();

    free(carro);
    return NULL;
}

static void *generador(void *arg) {
    InfoGenerador *info = (InfoGenerador *)arg;
    srand((unsigned int)time(NULL) ^ (unsigned int)(uintptr_t)pthread_self() ^ (unsigned int)info->id_inicial);
    pthread_t hilos_carro[CARROS_PRED];

    for (int i=0; i<CARROS_PRED; i++) {
        Carro *carro_arg = malloc(sizeof(*carro_arg));
        *carro_arg = genVehiculo((2*i) + info->id_inicial, puente.longitud, info->direccion, info->params);
        
        usleep(carro_arg->tiempo_llegada * MICROSEGUNDOS);
        if (!sim_activa) { free(carro_arg); break; }

        pthread_mutex_lock(&candado);
        if (carro_arg->tipo == AMBULANCIA) {
            carro_arg->turno_fifo_global = siguiente_turno_ambulancia++;
            ambulancias_esperando++;
        } else {
            carro_arg->turno_fifo_global = siguiente_turno++;
            carro_arg->turno_fifo_origen = carro_arg->origen == ESTE
                                           ? siguiente_turno_este++
                                           : siguiente_turno_oeste++;
        }
        pthread_mutex_unlock(&candado);
        pthread_create(&hilos_carro[i], NULL, carro, carro_arg);
    }

    for (int i=0; i<CARROS_PRED; i++) pthread_join(hilos_carro[i], NULL);
    return NULL;
}

void ejecutar_fifo(Config *config) {
    pthread_t hilo_este, hilo_oeste;
    InfoGenerador gen_este = {ESTE, &config->este, 0};
    InfoGenerador gen_oeste = {OESTE, &config->oeste, 1};

    turno_actual_este = 0;
    siguiente_turno_este = 0;
    turno_actual_oeste = 0;
    siguiente_turno_oeste = 0;
    turno_ambulancia = 0;
    siguiente_turno_ambulancia = 0;
    direccion = SIN_DIRECCION;
    vehiculos_dentro = 0;
    ambulancias_esperando = 0;
    turno_actual_global = 0;
    siguiente_turno = 0;
    memset(atendido_global, 0, sizeof(atendido_global));
    sim_activa = 1;

    inicializar_puente(&puente, config->longitud_puente);
    pthread_create(&hilo_este, NULL, generador, &gen_este);
    pthread_create(&hilo_oeste, NULL, generador, &gen_oeste);

    iniciar_gui(&puente, config, MODO_FIFO, NULL, 0);
    puente.activo = 0;
    pthread_mutex_lock(&candado);
    sim_activa = 0;
    pthread_cond_broadcast(&condicion_fifo);
    pthread_mutex_unlock(&candado);

    pthread_mutex_lock(&puente.lock);
    pthread_cond_broadcast(&puente.puede_entrar);
    pthread_mutex_unlock(&puente.lock);

    pthread_cancel(hilo_este);
    pthread_cancel(hilo_oeste);

    pthread_join(hilo_este, NULL);
    pthread_join(hilo_oeste, NULL);

    destruir_puente(&puente);
}
