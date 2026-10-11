#include "simulacion_gui.h"
#include <raylib.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "../struct/direccion.h"

#define MAX_SPRITES_CARROS 10

static Font fuente_pixel = { 0 };
static Font fuente_poppins = { 0 };

static void dibujar_texto_pixel(const char *texto, float pos_x, float pos_y, float tamano, Color color) {
    if (fuente_pixel.texture.id > 0) DrawTextEx(fuente_pixel, texto, (Vector2){ pos_x, pos_y }, tamano, 1.0f, color);
    else DrawText(texto, (int)pos_x, (int)pos_y, (int)tamano, color);
}

static Vector2 medir_texto_pixel(const char *texto, float tamano) {
    if (fuente_pixel.texture.id > 0) return MeasureTextEx(fuente_pixel, texto, tamano, 1.0f);
    else return (Vector2){ (float)MeasureText(texto, (int)tamano), tamano };
}

static void dibujar_texto_poppins(const char *texto, float pos_x, float pos_y, float tamano, Color color) {
    if (fuente_poppins.texture.id > 0) DrawTextEx(fuente_poppins, texto, (Vector2){ pos_x, pos_y }, tamano, 1.0f, color);
    else DrawText(texto, (int)pos_x, (int)pos_y, (int)tamano, color);
}

static Vector2 medir_texto_poppins(const char *texto, float tamano) {
    if (fuente_poppins.texture.id > 0) return MeasureTextEx(fuente_poppins, texto, tamano, 1.0f);
    else return (Vector2){ (float)MeasureText(texto, (int)tamano), tamano };
}

static void dibujar_vehiculo(Texture2D tex_carros[MAX_SPRITES_CARROS], Texture2D tex_amb, Texture2D tex_cola, 
                             int id, int es_ambulancia, Direccion dir, float centro_x, float centro_y, 
                             float largo, float ancho, int mostrar_badge, int es_cola) {
    Texture2D tex;
    if (es_cola && tex_cola.id > 0) tex = tex_cola;
    else if (es_ambulancia) tex = tex_amb;
    else tex = tex_carros[abs(id) % MAX_SPRITES_CARROS];
    
    if (tex.id > 0 && tex.width > 20) {
        float rotacion = (dir == OESTE) ? 90.0f : -90.0f;
        Rectangle rect_origen = { 0.0f, 0.0f, (float)tex.width, (float)tex.height };
        Rectangle rect_destino = { centro_x, centro_y, ancho, largo };
        Vector2 origen = { ancho / 2.0f, largo / 2.0f };
        
        float offset_sombra = largo * 0.04f;
        if (offset_sombra < 2.0f) offset_sombra = 2.0f;
        DrawRectangleRounded((Rectangle){ centro_x - largo / 2.0f + offset_sombra, centro_y - ancho / 2.0f + offset_sombra, largo, ancho }, 0.3f, 4, Fade(BLACK, 0.45f));
        
        Color tinte = es_cola ? (Color){ 220, 225, 230, 230 } : WHITE;
        DrawTexturePro(tex, rect_origen, rect_destino, origen, rotacion, tinte);
    } else {
        Color color_base = es_cola ? (Color){ 140, 145, 155, 220 } : 
                           (es_ambulancia ? (Color){ 225, 45, 45, 255 } : 
                           (dir == OESTE ? (Color){ 30, 120, 230, 255 } : 
                           (Color){ 45, 175, 235, 255 }));
        Rectangle rect = { centro_x - largo / 2.0f, centro_y - ancho / 2.0f, largo, ancho };
        Rectangle rect_sombra = { rect.x + 2, rect.y + 3, rect.width, rect.height };
        DrawRectangleRounded(rect_sombra, 0.28f, 4, Fade(BLACK, 0.4f));
        DrawRectangleRounded(rect, 0.28f, 4, color_base);
        DrawRectangleRoundedLines(rect, 0.28f, 4, Fade(WHITE, 0.6f));
    }
    
    if (mostrar_badge && id >= 0) {
        char id_str[16];
        snprintf(id_str, sizeof(id_str), "#%d", id);
        float tamano_fuente = largo * 0.22f;
        if (tamano_fuente < 11.0f) tamano_fuente = 11.0f;
        if (tamano_fuente > 16.0f) tamano_fuente = 16.0f;
        
        Vector2 tam_texto = medir_texto_poppins(id_str, tamano_fuente);
        float badge_w = tam_texto.x + 8.0f;
        float badge_h = tamano_fuente + 4.0f;
        float badge_x = centro_x - badge_w / 2.0f;
        float badge_y = centro_y - (ancho / 2.0f) - badge_h - 3.0f;
        
        DrawRectangleRounded((Rectangle){ badge_x, badge_y, badge_w, badge_h }, 0.4f, 4, Fade(BLACK, 0.8f));
        DrawRectangleRoundedLines((Rectangle){ badge_x, badge_y, badge_w, badge_h }, 0.4f, 4, Fade(WHITE, 0.25f));
        dibujar_texto_poppins(id_str, badge_x + 4.0f, badge_y + 2.0f, tamano_fuente, es_ambulancia ? (Color){ 255, 220, 40, 255 } : WHITE);
    }
}

static void dibujar_boya_semaforo(float boya_x, float boya_y, int luz_verde, float escala) {
    float centro_x = boya_x;
    float base_y = boya_y;

    DrawEllipse((int)(centro_x - 1.0f * escala), (int)(base_y + 15.0f * escala), (int)(24.0f * escala), (int)(8.5f * escala), Fade((Color){ 8, 25, 45, 255 }, 0.45f));
    DrawEllipse((int)centro_x, (int)(base_y + 7.0f * escala), (int)(18.0f * escala), (int)(9.0f * escala), (Color){ 150, 22, 20, 255 });
    DrawRectangleRounded((Rectangle){ centro_x - 17.0f * escala, base_y - 8.0f * escala, 34.0f * escala, 17.0f * escala }, 0.45f, 4, (Color){ 225, 38, 30, 255 });
    DrawRectangle((int)(centro_x - 17.0f * escala), (int)(base_y - 1.0f * escala), (int)(34.0f * escala), (int)(5.0f * escala), (Color){ 245, 245, 250, 240 });
    DrawRectangleRoundedLines((Rectangle){ centro_x - 17.0f * escala, base_y - 8.0f * escala, 34.0f * escala, 17.0f * escala }, 0.45f, 4, (Color){ 120, 15, 15, 255 });
    DrawRectangleRounded((Rectangle){ centro_x - 19.0f * escala, base_y - 9.0f * escala, 38.0f * escala, 6.0f * escala }, 0.5f, 4, (Color){ 245, 55, 45, 255 });

    float mastil_alto = 30.0f * escala;
    float sem_ancho = 28.0f * escala;
    float sem_alto = 56.0f * escala;
    float sem_x = centro_x - (sem_ancho / 2.0f);
    float sem_y = (base_y - 9.0f * escala) - mastil_alto - sem_alto + 6.0f * escala;

    DrawRectangle((int)(centro_x - 2.0f * escala), (int)(sem_y + sem_alto), (int)(4.0f * escala), (int)mastil_alto, (Color){ 45, 48, 55, 255 });
    DrawRectangle((int)(centro_x - 1.0f * escala), (int)(sem_y + sem_alto), (int)(1.5f * escala), (int)mastil_alto, (Color){ 140, 145, 155, 255 });

    DrawRectangleRounded((Rectangle){ sem_x + 3.0f, sem_y + 3.0f, sem_ancho, sem_alto }, 0.40f, 4, Fade(BLACK, 0.45f));
    DrawRectangleRounded((Rectangle){ sem_x, sem_y, sem_ancho, sem_alto }, 0.40f, 4, (Color){ 22, 24, 28, 255 });
    DrawRectangleRoundedLines((Rectangle){ sem_x, sem_y, sem_ancho, sem_alto }, 0.40f, 4, (Color){ 75, 80, 90, 255 });
    DrawRectangle((int)(sem_x - 2.0f * escala), (int)sem_y, (int)(sem_ancho + 4.0f * escala), (int)(3.0f * escala), (Color){ 35, 38, 44, 255 });

    float radio_luz = 8.0f * escala;
    float luz_roja_y = sem_y + 15.0f * escala;
    float luz_verde_y = sem_y + 40.0f * escala;

    if (!luz_verde) {
        DrawCircle((int)centro_x, (int)luz_roja_y, (int)(18.0f * escala), Fade(RED, 0.22f));
        DrawCircle((int)centro_x, (int)luz_roja_y, (int)(13.0f * escala), Fade(RED, 0.42f));
        DrawCircle((int)centro_x, (int)luz_roja_y, radio_luz, (Color){ 255, 45, 45, 255 });
        DrawCircle((int)(centro_x - 2.0f * escala), (int)(luz_roja_y - 2.0f * escala), radio_luz * 0.40f, (Color){ 255, 195, 195, 255 });

        DrawCircle((int)centro_x, (int)luz_verde_y, radio_luz, (Color){ 12, 50, 25, 255 });
        DrawCircle((int)centro_x, (int)luz_verde_y, radio_luz - 2.0f * escala, (Color){ 8, 35, 18, 255 });
    } else {
        DrawCircle((int)centro_x, (int)luz_roja_y, radio_luz, (Color){ 60, 15, 15, 255 });
        DrawCircle((int)centro_x, (int)luz_roja_y, radio_luz - 2.0f * escala, (Color){ 40, 10, 10, 255 });

        DrawCircle((int)centro_x, (int)luz_verde_y, (int)(18.0f * escala), Fade((Color){ 0, 240, 100, 255 }, 0.22f));
        DrawCircle((int)centro_x, (int)luz_verde_y, (int)(13.0f * escala), Fade((Color){ 0, 240, 100, 255 }, 0.42f));
        DrawCircle((int)centro_x, (int)luz_verde_y, radio_luz, (Color){ 0, 235, 90, 255 });
        DrawCircle((int)(centro_x - 2.0f * escala), (int)(luz_verde_y - 2.0f * escala), radio_luz * 0.40f, (Color){ 180, 255, 215, 255 });
    }
}

static void dibujar_plataforma_oficial(float centro_x, float base_y, float escala) {
    DrawEllipse((int)(centro_x - 1.0f * escala), (int)(base_y + 15.0f * escala), (int)(28.0f * escala), (int)(9.0f * escala), Fade((Color){ 8, 25, 45, 255 }, 0.45f));
    DrawEllipse((int)centro_x, (int)(base_y + 7.0f * escala), (int)(22.0f * escala), (int)(10.0f * escala), (Color){ 150, 22, 20, 255 });
    DrawRectangleRounded((Rectangle){ centro_x - 21.0f * escala, base_y - 8.0f * escala, 42.0f * escala, 17.0f * escala }, 0.45f, 4, (Color){ 225, 38, 30, 255 });
    DrawRectangle((int)(centro_x - 21.0f * escala), (int)(base_y - 1.0f * escala), (int)(42.0f * escala), (int)(5.0f * escala), (Color){ 245, 245, 250, 240 });
    DrawRectangleRoundedLines((Rectangle){ centro_x - 21.0f * escala, base_y - 8.0f * escala, 42.0f * escala, 17.0f * escala }, 0.45f, 4, (Color){ 120, 15, 15, 255 });
    DrawRectangleRounded((Rectangle){ centro_x - 23.0f * escala, base_y - 9.0f * escala, 46.0f * escala, 6.0f * escala }, 0.5f, 4, (Color){ 245, 55, 45, 255 });
}

void iniciar_gui(Puente *puente, Config *config, int modo_simulacion, volatile Direccion *estado_direccion, volatile int *cupo_oficial) {
    (void)config;
    const int ancho_base = 1280;
    const int alto_base = 720;
    
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_MSAA_4X_HINT);
    InitWindow(ancho_base, alto_base, "Simulacion");
    SetWindowMinSize(900, 500);
    SetTargetFPS(60);

    if (FileExists("assets/font/Game.otf")) {
        fuente_pixel = LoadFontEx("assets/font/Game.otf", 64, NULL, 0);
        if (fuente_pixel.texture.id > 0) SetTextureFilter(fuente_pixel.texture, TEXTURE_FILTER_BILINEAR);
    }

    if (FileExists("assets/font/Poppins-Regular.ttf")) {
        fuente_poppins = LoadFontEx("assets/font/Poppins-Regular.ttf", 64, NULL, 0);
        if (fuente_poppins.texture.id > 0) SetTextureFilter(fuente_poppins.texture, TEXTURE_FILTER_BILINEAR);
    }

    Texture2D tex_fondo = { 0 };
    if (FileExists("assets/img/background.png")) {
        tex_fondo = LoadTexture("assets/img/background.png");
        if (tex_fondo.id > 0) SetTextureFilter(tex_fondo, TEXTURE_FILTER_BILINEAR);
    }
    
    Texture2D tex_carros[MAX_SPRITES_CARROS] = { 0 };
    for (int i = 0; i < MAX_SPRITES_CARROS; i++) {
        char ruta[64];
        snprintf(ruta, sizeof(ruta), "assets/img/cars/car_%d.png", i);
        if (FileExists(ruta)) {
            tex_carros[i] = LoadTexture(ruta);
            if (tex_carros[i].id > 0) SetTextureFilter(tex_carros[i], TEXTURE_FILTER_BILINEAR);
        }
    }

    Texture2D tex_amb = { 0 };
    if (FileExists("assets/img/cars/ambulance.png")) {
        tex_amb = LoadTexture("assets/img/cars/ambulance.png");
        if (tex_amb.id > 0) SetTextureFilter(tex_amb, TEXTURE_FILTER_BILINEAR);
    }

    Texture2D tex_cola = { 0 };
    if (FileExists("assets/img/cars/car_queue.png")) {
        tex_cola = LoadTexture("assets/img/cars/car_queue.png");
        if (tex_cola.id > 0) SetTextureFilter(tex_cola, TEXTURE_FILTER_BILINEAR);
    }

    Texture2D tex_oficial_neutral = { 0 };
    if (FileExists("assets/img/officer/officer_neutral.png")) {
        tex_oficial_neutral = LoadTexture("assets/img/officer/officer_neutral.png");
        if (tex_oficial_neutral.id > 0) SetTextureFilter(tex_oficial_neutral, TEXTURE_FILTER_BILINEAR);
    }

    Texture2D tex_oficial_este = { 0 };
    if (FileExists("assets/img/officer/officer_este.png")) {
        tex_oficial_este = LoadTexture("assets/img/officer/officer_este.png");
        if (tex_oficial_este.id > 0) SetTextureFilter(tex_oficial_este, TEXTURE_FILTER_BILINEAR);
    }

    Texture2D tex_oficial_oeste = { 0 };
    if (FileExists("assets/img/officer/officer_oeste.png")) {
        tex_oficial_oeste = LoadTexture("assets/img/officer/officer_oeste.png");
        if (tex_oficial_oeste.id > 0) SetTextureFilter(tex_oficial_oeste, TEXTURE_FILTER_BILINEAR);
    }

    while (!WindowShouldClose()) {
        int ancho_actual = GetScreenWidth();
        int alto_actual = GetScreenHeight();

        BeginDrawing();
        
        if (tex_fondo.id > 0) DrawTexturePro(tex_fondo, (Rectangle){ 0, 0, (float)tex_fondo.width, (float)tex_fondo.height }, 
                                                        (Rectangle){ 0, 0, (float)ancho_actual, (float)alto_actual }, 
                                                        (Vector2){ 0, 0 }, 0.0f, WHITE);
        else ClearBackground((Color){ 34, 139, 34, 255 });

        int ancho_orilla = (int)(ancho_actual * 0.20f);
        int ancho_puente = ancho_actual - (ancho_orilla * 2);
        int alto_calle = (int)(alto_actual * 0.18f);
        if (alto_calle < 80) alto_calle = 80;
        int calle_y = (alto_actual - alto_calle) / 2;
        int puente_x = ancho_orilla;

        DrawRectangle(puente_x, calle_y, ancho_puente, alto_calle, Fade(BLACK, 0.22f));

        int cant_tramos = (puente != NULL && puente->longitud > 0) ? puente->longitud : 10;
        float ancho_tramo = (float)ancho_puente / (float)cant_tramos;



        float largo_carro = ancho_tramo * 0.82f;
        float max_largo_carro = alto_calle * 1.05f;
        if (largo_carro > max_largo_carro) largo_carro = max_largo_carro;
        if (largo_carro < 30.0f) largo_carro = 30.0f;
        
        float ancho_carro = largo_carro * 0.48f;
        if (ancho_carro > alto_calle * 0.70f) {
            ancho_carro = alto_calle * 0.70f;
            largo_carro = ancho_carro / 0.48f;
        }

        if (puente != NULL && puente->longitud > 0) {
            for (int i = 0; i < puente->longitud; i++) {
                if (puente->tramo_vehiculo_id[i] != -1) {
                    int v_id = puente->tramo_vehiculo_id[i];
                    int es_amb = puente->tramo_es_ambulancia[i];
                    Direccion dir = puente->direccion_actual;
                    float centro_x = puente_x + (i * ancho_tramo) + (ancho_tramo / 2.0f);
                    float centro_y = calle_y + (alto_calle / 2.0f);
                    dibujar_vehiculo(tex_carros, tex_amb, tex_cola, v_id, es_amb, dir, centro_x, centro_y, largo_carro, ancho_carro, 1, 0);
                }
            }

            float espaciado_cola = largo_carro * 1.20f;
            
            int cola_oeste = puente->cantidad_cola_oeste;
            float inicio_oeste_x = puente_x - (largo_carro / 2.0f) - 30.0f;
            int max_dibujo_oeste = (int)((inicio_oeste_x - 10.0f) / espaciado_cola);
            if (max_dibujo_oeste < 0) max_dibujo_oeste = 0;

            for (int i = 0; i < cola_oeste && i < max_dibujo_oeste; i++) {
                float centro_x = inicio_oeste_x - (i * espaciado_cola);
                float centro_y = calle_y + (alto_calle / 2.0f);
                dibujar_vehiculo(tex_carros, tex_amb, tex_cola, -1, 0, OESTE, centro_x, centro_y, largo_carro, ancho_carro, 0, 1);
            }
            
            int cola_este = puente->cantidad_cola_este;
            float inicio_este_x = puente_x + ancho_puente + (largo_carro / 2.0f) + 30.0f;
            int max_dibujo_este = (int)(((ancho_actual - 10.0f) - inicio_este_x) / espaciado_cola);
            if (max_dibujo_este < 0) max_dibujo_este = 0;

            for (int i = 0; i < cola_este && i < max_dibujo_este; i++) {
                float centro_x = inicio_este_x + (i * espaciado_cola);
                float centro_y = calle_y + (alto_calle / 2.0f);
                dibujar_vehiculo(tex_carros, tex_amb, tex_cola, -1, 0, ESTE, centro_x, centro_y, largo_carro, ancho_carro, 0, 1);
            }

            float tamano_fuente_cola = alto_actual * 0.028f;
            if (tamano_fuente_cola < 16.0f) tamano_fuente_cola = 16.0f;
            if (tamano_fuente_cola > 28.0f) tamano_fuente_cola = 28.0f;

            const char *txt_oeste = TextFormat("Cola Oeste: %d", cola_oeste);
            Vector2 tam_oeste = medir_texto_poppins(txt_oeste, tamano_fuente_cola);

            const char *txt_este = TextFormat("Cola Este: %d", cola_este);
            Vector2 tam_este = medir_texto_poppins(txt_este, tamano_fuente_cola);

            float pad_x = 10.0f;
            float pad_y = 4.0f;
            float tarjeta_h = tamano_fuente_cola + (pad_y * 2.0f);
            float tarjeta_y = calle_y + alto_calle + (alto_actual * 0.055f);
            if (tarjeta_y + tarjeta_h > alto_actual - 8.0f) tarjeta_y = (float)(alto_actual - tarjeta_h - 8.0f);

            float tarjeta_oeste_w = tam_oeste.x + (pad_x * 2.0f);
            float tarjeta_oeste_x = (puente_x / 2.0f) - (tarjeta_oeste_w / 2.0f);
            DrawRectangleRounded((Rectangle){ tarjeta_oeste_x, tarjeta_y, tarjeta_oeste_w, tarjeta_h }, 0.35f, 4, Fade((Color){ 8, 14, 24, 255 }, 0.85f));
            DrawRectangleRoundedLines((Rectangle){ tarjeta_oeste_x, tarjeta_y, tarjeta_oeste_w, tarjeta_h }, 0.35f, 4, Fade((Color){ 45, 110, 180, 255 }, 0.35f));
            dibujar_texto_poppins(txt_oeste, tarjeta_oeste_x + pad_x, tarjeta_y + pad_y, tamano_fuente_cola, (Color){ 75, 175, 255, 255 });

            float tarjeta_este_w = tam_este.x + (pad_x * 2.0f);
            float tarjeta_este_x = (puente_x + ancho_puente + (ancho_actual - (puente_x + ancho_puente)) / 2.0f) - (tarjeta_este_w / 2.0f);
            DrawRectangleRounded((Rectangle){ tarjeta_este_x, tarjeta_y, tarjeta_este_w, tarjeta_h }, 0.35f, 4, Fade((Color){ 8, 14, 24, 255 }, 0.85f));
            DrawRectangleRoundedLines((Rectangle){ tarjeta_este_x, tarjeta_y, tarjeta_este_w, tarjeta_h }, 0.35f, 4, Fade((Color){ 45, 110, 180, 255 }, 0.35f));
            dibujar_texto_poppins(txt_este, tarjeta_este_x + pad_x, tarjeta_y + pad_y, tamano_fuente_cola, (Color){ 75, 175, 255, 255 });
        }

        if (modo_simulacion == MODO_SEMAFORO && estado_direccion != NULL) {
            int luz_verde_este = (*estado_direccion == ESTE);
            int luz_verde_oeste = (*estado_direccion == OESTE);

            float escala_semaforo = ((float)alto_actual / 720.0f) * 1.15f;
            if (escala_semaforo < 0.75f) escala_semaforo = 0.75f;
            if (escala_semaforo > 1.35f) escala_semaforo = 1.35f;

            float boya_y = alto_actual * 0.22f;
            float boya_x1 = ancho_actual * 0.16f;
            float boya_x2 = ancho_actual * 0.84f;

            dibujar_boya_semaforo(boya_x1, boya_y, luz_verde_oeste, escala_semaforo);
            dibujar_boya_semaforo(boya_x2, boya_y, luz_verde_este, escala_semaforo);
        }

        if (modo_simulacion == MODO_OFICIALES) {
            float escala_oficial = (float)alto_actual / 720.0f;
            if (escala_oficial < 0.65f) escala_oficial = 0.65f;
            if (escala_oficial > 1.55f) escala_oficial = 1.55f;

            float centro_oficial_x = (float)(ancho_actual / 2.0f);
            float boya_oficial_y = (alto_actual * 0.29f) + 3.0f;

            dibujar_plataforma_oficial(centro_oficial_x, boya_oficial_y, escala_oficial);

            Direccion dir_oficial = (estado_direccion != NULL) ? *estado_direccion : SIN_DIRECCION;
            Texture2D tex_activa_oficial = tex_oficial_neutral;
            float ratio_centro_cuerpo = 0.5f;

            if (dir_oficial == ESTE && tex_oficial_este.id > 0) {
                tex_activa_oficial = tex_oficial_este;
                ratio_centro_cuerpo = 0.35803f;
            } else if (dir_oficial == OESTE && tex_oficial_oeste.id > 0) {
                tex_activa_oficial = tex_oficial_oeste;
                ratio_centro_cuerpo = 0.64672f;
            }

            float alto_oficial = 75.0f * escala_oficial;
            float ancho_oficial = alto_oficial;
            if (tex_activa_oficial.id > 0 && tex_activa_oficial.height > 0) {
                ancho_oficial = alto_oficial * ((float)tex_activa_oficial.width / (float)tex_activa_oficial.height);
            }

            float oficial_base_y = boya_oficial_y - 8.0f * escala_oficial;
            float oficial_tope_y = oficial_base_y - alto_oficial;

            if (tex_activa_oficial.id > 0) {
                float sprite_izq_x = centro_oficial_x - (ancho_oficial * ratio_centro_cuerpo);
                DrawTexturePro(tex_activa_oficial, (Rectangle){ 0, 0, (float)tex_activa_oficial.width, (float)tex_activa_oficial.height }, 
                                                   (Rectangle){ sprite_izq_x, oficial_tope_y, ancho_oficial, alto_oficial }, 
                                                   (Vector2){ 0, 0 }, 0.0f, WHITE);
            }

            const char *dir_str = (dir_oficial == ESTE) ? "Paso: Este" : (dir_oficial == OESTE) ? "Paso: Oeste" : "Paso: Espera";
            int cupo_k = (cupo_oficial != NULL) ? *cupo_oficial : 0;
            if (cupo_k < 0) cupo_k = 0;
            const char *k_str = TextFormat("Cupo K: %d", cupo_k);

            float tamano_fuente_oficial = 14.0f * escala_oficial;
            if (tamano_fuente_oficial < 10.0f) tamano_fuente_oficial = 10.0f;
            if (tamano_fuente_oficial > 18.0f) tamano_fuente_oficial = 18.0f;

            Vector2 tam_dir = medir_texto_poppins(dir_str, tamano_fuente_oficial);
            Vector2 tam_k = medir_texto_poppins(k_str, tamano_fuente_oficial);

            float max_ancho_texto = (tam_dir.x > tam_k.x) ? tam_dir.x : tam_k.x;
            float caja_oficial_w = max_ancho_texto + 20.0f * escala_oficial;
            float caja_oficial_h = (tamano_fuente_oficial * 2.0f) + 10.0f * escala_oficial;
            float caja_oficial_x = centro_oficial_x - (caja_oficial_w / 2.0f);
            float caja_oficial_y = oficial_tope_y - caja_oficial_h - 5.0f;
            if (caja_oficial_y < 6.0f) caja_oficial_y = 6.0f;

            DrawRectangleRounded((Rectangle){ caja_oficial_x, caja_oficial_y, caja_oficial_w, caja_oficial_h }, 0.35f, 4, Fade(BLACK, 0.82f));

            Color color_dir = (dir_oficial == ESTE) ? (Color){ 100, 220, 255, 255 } : (dir_oficial == OESTE) ? (Color){ 255, 180, 80, 255 } : (Color){ 200, 200, 200, 255 };

            dibujar_texto_poppins(dir_str, caja_oficial_x + (caja_oficial_w - tam_dir.x) / 2.0f, caja_oficial_y + 4.0f * escala_oficial, tamano_fuente_oficial, color_dir);
            dibujar_texto_poppins(k_str, caja_oficial_x + (caja_oficial_w - tam_k.x) / 2.0f, caja_oficial_y + 4.0f * escala_oficial + tamano_fuente_oficial + 2.0f, tamano_fuente_oficial, (Color){ 255, 220, 40, 255 });
        }

        const char *modo_str = (modo_simulacion == MODO_FIFO) ? "Modo FIFO" : (modo_simulacion == MODO_SEMAFORO) ? "Modo Semaforo" : (modo_simulacion == MODO_OFICIALES) ? "Modo Oficiales" : "Puente Estrecho";
        
        float tamano_titulo = alto_actual * 0.068f;
        if (tamano_titulo < 34.0f) tamano_titulo = 34.0f;
        if (tamano_titulo > 60.0f) tamano_titulo = 60.0f;

        Vector2 tam_titulo = medir_texto_pixel(modo_str, tamano_titulo);
        float titulo_x = (ancho_actual - tam_titulo.x) / 2.0f;
        float titulo_y = alto_actual * 0.035f;

        for (int ox = -2; ox <= 2; ox++)
            for (int oy = -2; oy <= 2; oy++)
                if (ox != 0 || oy != 0) dibujar_texto_pixel(modo_str, titulo_x + (float)ox, titulo_y + (float)oy, tamano_titulo, BLACK);

        dibujar_texto_pixel(modo_str, titulo_x, titulo_y, tamano_titulo, WHITE);
        EndDrawing();
    }

    if (fuente_pixel.texture.id > 0) UnloadFont(fuente_pixel);
    if (fuente_poppins.texture.id > 0) UnloadFont(fuente_poppins);
    if (tex_fondo.id > 0) UnloadTexture(tex_fondo);
    for (int i = 0; i < MAX_SPRITES_CARROS; i++) if (tex_carros[i].id > 0) UnloadTexture(tex_carros[i]);
    if (tex_amb.id > 0) UnloadTexture(tex_amb);
    if (tex_cola.id > 0) UnloadTexture(tex_cola);
    if (tex_oficial_neutral.id > 0) UnloadTexture(tex_oficial_neutral);
    if (tex_oficial_este.id > 0) UnloadTexture(tex_oficial_este);
    if (tex_oficial_oeste.id > 0) UnloadTexture(tex_oficial_oeste);

    CloseWindow();
}
