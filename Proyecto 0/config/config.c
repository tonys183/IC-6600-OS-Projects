#include <stdio.h>
#include "config.h"

int leerConfig(const char *path, Config *config) {
    FILE *archivo = fopen(path, "r");
    if (archivo == NULL) return 0;

    fscanf(archivo, "%*[^=]=%lf",  &config->longitud_puente);

    fscanf(archivo, "%*[^=]=%lf", &config->oeste.media_llegada);
    fscanf(archivo, "%*[^=]=%lf", &config->oeste.velocidad_promedio);
    fscanf(archivo, "%*[^=]=%d",  &config->oeste.k_oficial);
    fscanf(archivo, "%*[^=]=%lf", &config->oeste.semaforo_verde);
    fscanf(archivo, "%*[^=]=%lf", &config->oeste.velocidad_min);
    fscanf(archivo, "%*[^=]=%lf", &config->oeste.velocidad_max);
    fscanf(archivo, "%*[^=]=%lf", &config->oeste.probabilidad_ambulancia);

    fscanf(archivo, "%*[^=]=%lf", &config->este.media_llegada);
    fscanf(archivo, "%*[^=]=%lf", &config->este.velocidad_promedio);
    fscanf(archivo, "%*[^=]=%d",  &config->este.k_oficial);
    fscanf(archivo, "%*[^=]=%lf", &config->este.semaforo_verde);
    fscanf(archivo, "%*[^=]=%lf", &config->este.velocidad_min);
    fscanf(archivo, "%*[^=]=%lf", &config->este.velocidad_max);
    fscanf(archivo, "%*[^=]=%lf", &config->este.probabilidad_ambulancia);

    fclose(archivo);
    return 1;
}
