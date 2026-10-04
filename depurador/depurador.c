#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include "depurador.h"
#include "structs/pair.h"

static int cmp_pair_ll(const void *a, const void *b) {
    const pair_ll *p = a;
    const pair_ll *q = b;

    if (p->first != q->first) return (p->first > q->first) - (p->first < q->first);
    return (p->second > q->second) - (p->second < q->second);
}

static int parsear_punto(const char *linea, pair_ll *p) {
    char *fin;
    errno = 0;
    long long x = strtoll(linea, &fin, 10);

    if (fin == linea || errno == ERANGE) return 0;
    if (!isspace((unsigned char)*fin)) return 0;

    const char *inicio_y = fin;
    errno = 0;
    long long y = strtoll(inicio_y, &fin, 10);

    if (fin == inicio_y || errno == ERANGE) return 0;
    while (isspace((unsigned char)*fin)) fin++;
    if (*fin != '\0') return 0;
       
    p->first = x;
    p->second = y;
    return 1;
}

static int leer_lote(FILE *archivo, pair_ll *buffer, size_t capacidad, size_t *n) {
    char linea[256];
    *n = 0;

    while (*n < capacidad) {
        if (fgets(linea, sizeof(linea), archivo) == NULL) return ferror(archivo) ? -1 : 0;

        if (strchr(linea, '\n') == NULL) {
            int c = fgetc(archivo);
            if (c != EOF) {
                while (c != '\n' && c != EOF) c = fgetc(archivo);
                if (ferror(archivo)) return -1;
                continue;
            }
            if (ferror(archivo)) return -1;
        }

        pair_ll punto;
        if (!parsear_punto(linea, &punto)) continue;
        buffer[*n] = punto;
        (*n)++;
    }
    return 0;
}

static void compactar_unicos(pair_ll *buffer, size_t *n) {
    if (*n == 0) return;
    size_t j = 1;
    for (size_t i = 1; i < *n; i++) {
        if (buffer[i].first != buffer[j - 1].first ||
            buffer[i].second != buffer[j - 1].second) {
            buffer[j++] = buffer[i];
        }
    }

    *n = j;
}

void save_to_file(const char *filename, pair_ll *buffer, size_t n) {
    FILE *file = fopen(filename, "w");
    for (size_t i = 0; i < n; i++) {
        fprintf(file, "%lld %lld\n", buffer[i].first, buffer[i].second);
    }
    fclose(file);
}


int ordenar_externo(const char *entrada, const char *salida, size_t ram_mb) {
    FILE *archivo = fopen(entrada, "r");
    size_t ram_bytes = ram_mb * 1024ULL * 1024ULL;
    size_t buffer_bytes = ram_bytes - ram_bytes / 4;
    size_t capacidad = buffer_bytes / sizeof(pair_ll);
    printf("Capacidad del buffer: %zu elementos\n", capacidad);

    pair_ll *buffer = malloc(capacidad * sizeof(*buffer));
    int estado = EXIT_SUCCESS;
    int i = 0;
    char *temp_filename = malloc(22);
    for (;;) {
        size_t n;
        if (leer_lote(archivo, buffer, capacidad, &n) != 0) {
            estado = EXIT_FAILURE;
            break;
        }

        if (n == 0) break;
        sprintf(temp_filename, "temp/temp_%d", i++);
        
        sort(buffer, n, sizeof(*buffer), cmp_pair_ll);
        compactar_unicos(buffer, &n);
        save_to_file(temp_filename, buffer, n);

    }
    free(temp_filename);
    free(buffer);
    fclose(archivo);
    return estado;
}
