#ifndef CONFIG_H
#define CONFIG_H

typedef struct {
    double media_llegada;
    double velocidad_promedio;
    int k_oficial;
    double semaforo_verde;
    double velocidad_min;
    double velocidad_max;
    double probabilidad_ambulancia;
} Params;

typedef struct {
    double longitud_puente;
    Params oeste;
    Params este;
} Config;

int leerConfig(const char *path, Config *config);

#endif
