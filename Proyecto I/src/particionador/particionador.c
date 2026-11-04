#include <stdio.h>
#include <stdint.h>
#include "particionador.h"

static int guardar_bloque(FILE *indice, const registro_bloque *bloque) {
    if (!bloque->cantidad_puntos) return 0;
    return fwrite(bloque, sizeof(*bloque), 1, indice) == 1 ? 0 : -1;
}

static int incorporar_columna(FILE *indice, registro_bloque *pendiente, const registro_bloque *columna, size_t capacidad) {
    if (columna->cantidad_puntos > capacidad) {
        if (guardar_bloque(indice, pendiente)) return -1;
        pendiente->cantidad_puntos = 0;
        return guardar_bloque(indice, columna);
    }

    if (columna->cantidad_puntos > capacidad - pendiente->cantidad_puntos) {
        if (guardar_bloque(indice, pendiente)) return -1;
        pendiente->cantidad_puntos = 0;
    }

    if (!pendiente->cantidad_puntos) *pendiente = *columna;
    else {
        pendiente->cantidad_puntos += columna->cantidad_puntos;
        if (columna->min_y < pendiente->min_y) pendiente->min_y = columna->min_y;
        if (columna->max_y > pendiente->max_y) pendiente->max_y = columna->max_y;
        if (columna->min_columna < pendiente->min_columna) pendiente->min_columna = columna->min_columna;
        if (columna->max_columna > pendiente->max_columna) pendiente->max_columna = columna->max_columna;
    }
    return 0;
}

static void iniciar_columna(particionador *p, const pair_ll *punto) {
    p->primero = *punto;
    p->columna = (registro_bloque){
        .offset_bytes = p->total_puntos * sizeof(pair_ll),
        .cantidad_puntos = 1,
        .min_y = punto->second,
        .max_y = punto->second
    };
}

static void registrar_columna(particionador *p) {
    uint64_t cantidad = p->columna.cantidad_puntos;
    p->estadisticas.columnas++;
    p->estadisticas.puntos += cantidad;
    if (cantidad > p->estadisticas.max_columna) p->estadisticas.max_columna = cantidad;
    if (cantidad > p->capacidad) return;

    size_t grupo;
    if (cantidad <= UMBRAL_DETALLADO) grupo = (size_t)cantidad-2;
    else {
        grupo = UMBRAL_DETALLADO-1;
        size_t limite = UMBRAL_DETALLADO*2;
        while (limite < cantidad) {
            limite = limite > p->capacidad/2 ? p->capacidad : limite*2;
            grupo++;
        }
    }
    grupo_columnas *actual = p->estadisticas.grupos + grupo;
    actual->cantidad++;
    actual->parejas += (unsigned __int128)cantidad * (cantidad-1) / 2;
    actual->puntos += cantidad;
    if (cantidad > actual->maxima) actual->maxima = (size_t)cantidad;
}

static int terminar_columna(particionador *p) {
    if (p->columna.cantidad_puntos < 2) return 0;
    registrar_columna(p);
    p->columna.min_columna = p->columna.cantidad_puntos;
    p->columna.max_columna = p->columna.cantidad_puntos;
    p->total_puntos += p->columna.cantidad_puntos;
    return incorporar_columna(p->indice, &p->pendiente, &p->columna, p->capacidad);
}

int recibir_puntos(const pair_ll *puntos, size_t cantidad, void *contexto) {
    particionador *p = contexto;
    for (size_t i = 0; i < cantidad; i++) {
        const pair_ll *actual = puntos+i;
        if (!p->columna.cantidad_puntos) iniciar_columna(p, actual);
        else if (actual->first == p->primero.first) {
            if (p->columna.cantidad_puntos == 1) {
                if (fwrite(&p->primero, sizeof(p->primero), 1, p->datos) != 1) return -1;
                hll_agregar(&p->estadisticas.alturas, p->primero.second);
            }
            if (fwrite(actual, sizeof(*actual), 1, p->datos) != 1) return -1;
            hll_agregar(&p->estadisticas.alturas, actual->second);
            p->columna.cantidad_puntos++;
            p->columna.max_y = actual->second;
        } else {
            if (terminar_columna(p)) return -1;
            iniciar_columna(p, actual);
        }
    }
    return 0;
}

int cerrar_particionador(particionador *p, int estado) {
    if (!estado) estado = terminar_columna(p);
    if (!estado) estado = guardar_bloque(p->indice, &p->pendiente);
    int datos_abiertos = p->datos != NULL;
    int indice_abierto = p->indice != NULL;
    if (p->datos != NULL && fclose(p->datos)) estado = -1;
    if (p->indice != NULL && fclose(p->indice)) estado = -1;
    p->datos = NULL;
    p->indice = NULL;
    if (estado) {
        if (datos_abiertos) remove(p->ruta_datos);
        if (indice_abierto) remove(p->ruta_indice);
    }
    return estado;
}

int abrir_particionador(particionador *p, const char *datos, const char *indice, size_t capacidad) {
    *p = (particionador){ .ruta_datos = datos, .ruta_indice = indice, .capacidad = capacidad };
    if (!capacidad) return -1;
    p->datos = fopen(datos, "wb");
    if (p->datos == NULL) return -1;
    p->indice = fopen(indice, "wb");
    return p->indice == NULL ? cerrar_particionador(p, -1) : 0;
}
