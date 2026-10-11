#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <pthread.h>
#include <stdint.h>
#include <time.h>
#include "simula_oficial.h"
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
static int vehiculos_esperando_este = 0;
static int vehiculos_esperando_oeste = 0;
static int ambulancias_esperando_este = 0;
static int ambulancias_esperando_oeste = 0;



static int admitidos_este = 0;
static int admitidos_oeste = 0;

static volatile Direccion direccion = SIN_DIRECCION; 
static volatile int cupo = 0;
static volatile int sim_activa = 1;

static pthread_mutex_t candado = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t condicion_fifo = PTHREAD_COND_INITIALIZER;
static pthread_cond_t condicion_oficial = PTHREAD_COND_INITIALIZER;

static int esperar_turno(int turno_global, int turno_origen, int direccion_carro, int ambulancia) {
    (void)turno_global;
    pthread_mutex_lock(&candado);

    if (ambulancia) {
        int *ambulancias_esperando = (direccion_carro == ESTE) ? &ambulancias_esperando_este : &ambulancias_esperando_oeste;
        while (sim_activa && (direccion != direccion_carro 
              || vehiculos_en_sentido_contrario(&puente, direccion_carro)))
              pthread_cond_wait(&condicion_fifo, &candado);
        
        if (!sim_activa) { pthread_mutex_unlock(&candado); return 0; }
        (*ambulancias_esperando)--;
    } else {
        int *turno_actual_origen = (direccion_carro == ESTE) ? &turno_actual_este : &turno_actual_oeste;
        int *vehiculos_esperando = (direccion_carro == ESTE) ? &vehiculos_esperando_este : &vehiculos_esperando_oeste;
        while (sim_activa && ((ambulancias_esperando_este + ambulancias_esperando_oeste) > 0 
              || direccion != direccion_carro 
              || vehiculos_en_sentido_contrario(&puente, direccion_carro) 
              || turno_origen != *turno_actual_origen
              || cupo <= 0)) 
              pthread_cond_wait(&condicion_fifo, &candado);

        if (!sim_activa) { pthread_mutex_unlock(&candado); return 0; }
        (*turno_actual_origen)++;
        (*vehiculos_esperando)--;
    }
    
    if (!ambulancia && cupo > 0) --cupo;
    (direccion_carro == ESTE) ? ++admitidos_este : ++admitidos_oeste;
    pthread_cond_signal(&condicion_oficial);
    pthread_cond_broadcast(&condicion_fifo);
    pthread_mutex_unlock(&candado);
    return 1;
}

static void *carro(void *arg) {
    Carro *carro = (Carro *)arg;
    int ambulancia = carro->tipo == AMBULANCIA;
    int es_este = carro->origen == ESTE;
    int *cola = es_este ? &puente.cantidad_cola_este : &puente.cantidad_cola_oeste;

    if (!esperar_turno(carro->turno_fifo_global, carro->turno_fifo_origen, es_este ? ESTE : OESTE, ambulancia)) {
        pthread_mutex_lock(&puente.lock); if (*cola > 0) (*cola)--; pthread_mutex_unlock(&puente.lock);
        free(carro);
        return NULL;
    }

    cruzar_puente(&puente, carro->id, carro->origen, carro->velocidad, ambulancia);

    pthread_mutex_lock(&candado);
    (es_este) ? --admitidos_este : --admitidos_oeste;
    pthread_cond_broadcast(&condicion_fifo);
    pthread_cond_signal(&condicion_oficial);
    printf("Vehiculo %d ha cruzado el puente. Cruce: %d\n", carro->id, vehiculos_cruzados(&puente));
    pthread_mutex_unlock(&candado);

    free(carro);
    return NULL;
}

static void *ciclo_oficial(void *arg) {
    Config *config = (Config *)arg;

    pthread_mutex_lock(&candado);
    while (sim_activa) {
        while (sim_activa 
            && !vehiculos_esperando_este
            && !vehiculos_esperando_oeste
            && !ambulancias_esperando_este
            && !ambulancias_esperando_oeste) 
            pthread_cond_wait(&condicion_oficial, &candado);

        if (!sim_activa) break;

        if (ambulancias_esperando_este > 0 || (vehiculos_esperando_este > 0 && !ambulancias_esperando_oeste)) {
            while (sim_activa && vehiculos_en_sentido_contrario(&puente, ESTE)) pthread_cond_wait(&condicion_oficial, &candado);
            if (!sim_activa) break;

            direccion = ESTE;
            cupo = config->este.k_oficial;
            pthread_cond_broadcast(&condicion_fifo);

            while (sim_activa && (ambulancias_esperando_este > 0 || (cupo > 0 
                  && (vehiculos_esperando_este > 0 || ambulancias_esperando_este > 0 || (!vehiculos_esperando_oeste && !ambulancias_esperando_oeste)) 
                  && !ambulancias_esperando_oeste)))
                  pthread_cond_wait(&condicion_oficial, &candado);
            
            if (!sim_activa) break;

            if (vehiculos_esperando_oeste > 0 || ambulancias_esperando_oeste > 0) {
                while (sim_activa && (vehiculos_en_puente(&puente) > 0 || admitidos_este > 0)) pthread_cond_wait(&condicion_oficial, &candado);
            }
        }

        if (!sim_activa) break;

        if (ambulancias_esperando_oeste > 0 || (vehiculos_esperando_oeste > 0 && ambulancias_esperando_este == 0)) {
            while (sim_activa && vehiculos_en_sentido_contrario(&puente, OESTE)) pthread_cond_wait(&condicion_oficial, &candado);
            if (!sim_activa) break;

            direccion = OESTE;
            cupo = config->oeste.k_oficial;
            pthread_cond_broadcast(&condicion_fifo);

            while (sim_activa && (ambulancias_esperando_oeste > 0 || (cupo > 0 
                  && (vehiculos_esperando_oeste > 0 || ambulancias_esperando_oeste > 0 || (!vehiculos_esperando_este && !ambulancias_esperando_este)) 
                  && ambulancias_esperando_este == 0)))
                  pthread_cond_wait(&condicion_oficial, &candado);

            if (!sim_activa) break;

            if (vehiculos_esperando_este > 0 || ambulancias_esperando_este > 0) {
                while (sim_activa && (vehiculos_en_puente(&puente) > 0 || admitidos_oeste > 0)) pthread_cond_wait(&condicion_oficial, &candado);
            }
        }
    }

    pthread_mutex_unlock(&candado);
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
        pthread_mutex_lock(&puente.lock);
        if (carro_arg->origen == ESTE) puente.cantidad_cola_este++;
        else puente.cantidad_cola_oeste++;
        pthread_mutex_unlock(&puente.lock);

        if (carro_arg->tipo == AMBULANCIA) {
            carro_arg->turno_fifo_global = 0;
            (carro_arg->origen == ESTE) ? ++ambulancias_esperando_este : ++ambulancias_esperando_oeste;
        } else {
            carro_arg->turno_fifo_global = 0;
            carro_arg->turno_fifo_origen = (carro_arg->origen == ESTE)
                ? siguiente_turno_este++
                : siguiente_turno_oeste++;

            (carro_arg->origen == ESTE) ? ++vehiculos_esperando_este : ++vehiculos_esperando_oeste;
        }

        pthread_cond_broadcast(&condicion_fifo);
        pthread_cond_signal(&condicion_oficial);
        pthread_mutex_unlock(&candado);
        
        pthread_create(&hilos_carro[i], NULL, carro, carro_arg);
    }

    for (int i=0; i<CARROS_PRED; i++) pthread_join(hilos_carro[i], NULL);
    return NULL;
}

void ejecutar_oficial(Config *config) {
    pthread_t hilo_este, hilo_oeste, hilo_oficial;
    InfoGenerador gen_este = {ESTE, &config->este, 0};
    InfoGenerador gen_oeste = {OESTE, &config->oeste, 1};

    turno_actual_este = 0;
    admitidos_este = 0;
    admitidos_oeste = 0;
    siguiente_turno_este = 0;
    turno_actual_oeste = 0;
    siguiente_turno_oeste = 0;
    vehiculos_esperando_este = 0;
    vehiculos_esperando_oeste = 0;
    ambulancias_esperando_este = 0;
    ambulancias_esperando_oeste = 0;
    direccion = SIN_DIRECCION;
    cupo = 0;
    sim_activa = 1;

    inicializar_puente(&puente, config->longitud_puente);
    pthread_create(&hilo_oficial, NULL, ciclo_oficial, config);
    pthread_create(&hilo_este, NULL, generador, &gen_este);
    pthread_create(&hilo_oeste, NULL, generador, &gen_oeste);

    iniciar_gui(&puente, config, MODO_OFICIALES, &direccion, &cupo);
    puente.activo = 0;
    pthread_mutex_lock(&candado);
    sim_activa = 0;
    pthread_cond_broadcast(&condicion_fifo);
    pthread_cond_broadcast(&condicion_oficial);
    pthread_mutex_unlock(&candado);

    pthread_mutex_lock(&puente.lock);
    pthread_cond_broadcast(&puente.puede_entrar);
    pthread_mutex_unlock(&puente.lock);

    pthread_cancel(hilo_este);
    pthread_cancel(hilo_oeste);
    pthread_cancel(hilo_oficial);

    pthread_join(hilo_este, NULL);
    pthread_join(hilo_oeste, NULL);
    pthread_join(hilo_oficial, NULL);
    
    destruir_puente(&puente);
}