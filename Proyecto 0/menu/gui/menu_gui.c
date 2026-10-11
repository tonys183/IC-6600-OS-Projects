#include "menu_gui.h"
#include <raylib.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "../../simula/simula_fifo.h"
#include "../../simula/simula_semaforo.h"
#include "../../simula/simula_oficial.h"

static void dibujar_texto_pixel(Font font, const char *text, float posX, float posY, float fontSize, Color color) {
    if (font.texture.id > 0) DrawTextEx(font, text, (Vector2){ posX, posY }, fontSize, 1.0f, color);
    else DrawText(text, (int)posX, (int)posY, (int)fontSize, color);
}

static Vector2 medir_texto_pixel(Font font, const char *text, float fontSize) {
    if (font.texture.id > 0) return MeasureTextEx(font, text, fontSize, 1.0f);
    else return (Vector2){ (float)MeasureText(text, (int)fontSize), fontSize };
}

static void dibujar_torre(float towerX, float towerTopY, float towerW, float towerH, float roadY) {
    Color colRedMain = (Color){ 220, 55, 40, 255 };
    Color colRedLight = (Color){ 255, 110, 90, 255 };
    Color colRedDark = (Color){ 160, 32, 22, 255 };
    Color colRedDeep = (Color){ 100, 18, 12, 255 };
    Color colConcrete = (Color){ 175, 180, 190, 255 };
    Color colConcreteDark = (Color){ 120, 125, 135, 255 };

    float pierW = towerW + 18.0f;
    float pierH = 24.0f;
    float pierX = towerX - 9.0f;
    float pierY = towerTopY + towerH - pierH;

    DrawRectangle((int)pierX, (int)pierY, (int)pierW, (int)pierH, colConcrete);
    DrawRectangle((int)pierX, (int)pierY, (int)pierW, 3, (Color){ 220, 225, 235, 255 });
    DrawRectangle((int)pierX, (int)(pierY + pierH - 6), (int)pierW, 6, colConcreteDark);
    DrawRectangleLines((int)pierX, (int)pierY, (int)pierW, (int)pierH, colRedDeep);

    float crownBaseY = towerTopY;
    DrawRectangle((int)towerX - 4, (int)(crownBaseY - 6), (int)towerW + 8, 6, colRedMain);
    DrawRectangleLines((int)towerX - 4, (int)(crownBaseY - 6), (int)towerW + 8, 6, colRedDeep);

    DrawRectangle((int)towerX + 4, (int)(crownBaseY - 12), (int)towerW - 8, 6, colRedMain);
    DrawRectangleLines((int)towerX + 4, (int)(crownBaseY - 12), (int)towerW - 8, 6, colRedDeep);

    DrawRectangle((int)(towerX + towerW * 0.30f), (int)(crownBaseY - 18), (int)(towerW * 0.40f), 6, colRedMain);
    DrawRectangleLines((int)(towerX + towerW * 0.30f), (int)(crownBaseY - 18), (int)(towerW * 0.40f), 6, colRedDeep);

    DrawRectangle((int)(towerX + towerW * 0.45f), (int)(crownBaseY - 22), (int)(towerW * 0.10f), 4, (Color){ 255, 40, 40, 255 });

    float legW = towerW * 0.26f;
    float legLeftX = towerX;
    float legRightX = towerX + towerW - legW;
    float fullHeight = towerH - pierH;

    DrawRectangle((int)legLeftX, (int)towerTopY, (int)legW, (int)fullHeight, colRedMain);
    DrawRectangle((int)legLeftX, (int)towerTopY, 2, (int)fullHeight, colRedLight);
    DrawRectangle((int)(legLeftX + legW - 2), (int)towerTopY, 2, (int)fullHeight, colRedDark);
    DrawRectangleLines((int)legLeftX, (int)towerTopY, (int)legW, (int)fullHeight, colRedDeep);

    DrawRectangle((int)legRightX, (int)towerTopY, (int)legW, (int)fullHeight, colRedMain);
    DrawRectangle((int)legRightX, (int)towerTopY, 2, (int)fullHeight, colRedLight);
    DrawRectangle((int)(legRightX + legW - 2), (int)towerTopY, 2, (int)fullHeight, colRedDark);
    DrawRectangleLines((int)legRightX, (int)towerTopY, (int)legW, (int)fullHeight, colRedDeep);

    int numPortals = 4;
    float portalsTotalH = roadY - towerTopY - 10.0f;
    float portalH = portalsTotalH / (float)numPortals;
    float beamW = towerW - legW * 2.0f;
    float beamX = legLeftX + legW;

    for (int p = 0; p < numPortals; p++) {
        float py = towerTopY + 4.0f + (float)p * portalH;
        float strutH = 9.0f;

        DrawRectangle((int)beamX - 1, (int)py, (int)beamW + 2, (int)strutH, colRedMain);
        DrawRectangle((int)beamX - 1, (int)py, (int)beamW + 2, 2, colRedLight);
        DrawRectangle((int)beamX - 1, (int)(py + strutH - 2), (int)beamW + 2, 2, colRedDark);
        DrawRectangleLines((int)beamX - 1, (int)py, (int)beamW + 2, (int)strutH, colRedDeep);

        DrawRectangle((int)beamX - 1, (int)(py + portalH - strutH), (int)beamW + 2, (int)strutH, colRedMain);
        DrawRectangle((int)beamX - 1, (int)(py + portalH - strutH), (int)beamW + 2, 2, colRedLight);
        DrawRectangle((int)beamX - 1, (int)(py + portalH - 2), (int)beamW + 2, 2, colRedDark);
        DrawRectangleLines((int)beamX - 1, (int)(py + portalH - strutH), (int)beamW + 2, (int)strutH, colRedDeep);

        float archY = py + strutH;
        DrawRectangle((int)(beamX + 2), (int)archY, (int)(beamW - 4), 3, colRedDark);
        DrawRectangle((int)(beamX + 4), (int)archY + 3, (int)(beamW - 8), 2, colRedDark);
    }

    float underRoadY = roadY + 16.0f;
    float underRoadH = pierY - underRoadY;
    if (underRoadH > 10.0f) {
        float beamW2 = towerW - legW * 2.0f;
        float beamX2 = legLeftX + legW;

        DrawRectangle((int)beamX2, (int)underRoadY, (int)beamW2, 6, colRedMain);
        DrawRectangleLines((int)beamX2, (int)underRoadY, (int)beamW2, 6, colRedDeep);

        DrawLine((int)beamX2 + 2, (int)underRoadY + 6, (int)(beamX2 + beamW2) - 2, (int)pierY - 2, colRedDeep);
        DrawLine((int)beamX2 + 3, (int)underRoadY + 6, (int)(beamX2 + beamW2) - 1, (int)pierY - 2, colRedLight);

        DrawLine((int)(beamX2 + beamW2) - 2, (int)underRoadY + 6, (int)beamX2 + 2, (int)pierY - 2, colRedDeep);
        DrawLine((int)(beamX2 + beamW2) - 1, (int)underRoadY + 6, (int)beamX2 + 3, (int)pierY - 2, colRedLight);
    }
}

static void dibujar_puente(float screenW, float screenH, float roadY) {
    float towerW = 60.0f;
    float towerH = screenH * 0.68f;
    float towerTopY = roadY - towerH * 0.72f;

    float tower1X = screenW * 0.18f;
    float tower2X = screenW * 0.82f - towerW;

    Color colCableMain = (Color){ 235, 60, 42, 255 };
    Color colCableLight = (Color){ 255, 125, 105, 255 };
    Color colCableDark = (Color){ 140, 25, 16, 255 };
    Color colWire = (Color){ 210, 55, 38, 200 };

    float cableTop1X = tower1X + towerW / 2.0f;
    float cableTop2X = tower2X + towerW / 2.0f;
    float cableTopY = towerTopY + 2.0f;

    float cableDipY = roadY - (roadY - cableTopY) * 0.28f;
    float anchorLeftY = roadY + 2.0f;
    float anchorRightY = roadY + 2.0f;

    float wireSpacing = 14.0f;

    for (float wx = 14.0f; wx < tower1X - 2.0f; wx += wireSpacing) {
        float u = wx / cableTop1X;
        float wy = anchorLeftY + u * (cableTopY - anchorLeftY);
        DrawLine((int)wx, (int)wy, (int)wx, (int)(roadY - 2.0f), colWire);
    }

    for (float wx = cableTop1X + 8.0f; wx <= cableTop2X - 8.0f; wx += wireSpacing) {
        float t = (wx - cableTop1X) / (cableTop2X - cableTop1X);
        float normT = (t - 0.5f) * 2.0f;
        float wy = cableTopY + (1.0f - normT * normT) * (cableDipY - cableTopY);
        DrawLine((int)wx, (int)wy, (int)wx, (int)(roadY - 2.0f), colWire);
    }

    for (float wx = tower2X + towerW + 4.0f; wx < screenW - 14.0f; wx += wireSpacing) {
        float u = (wx - cableTop2X) / (screenW - cableTop2X);
        float wy = cableTopY + u * (anchorRightY - cableTopY);
        DrawLine((int)wx, (int)wy, (int)wx, (int)(roadY - 2.0f), colWire);
    }

    for (float x = 0; x < screenW; x += 1.0f) {
        float cy = roadY;
        if (x < cableTop1X) {
            float u = x / cableTop1X;
            cy = anchorLeftY + u * (cableTopY - anchorLeftY);
        } else if (x <= cableTop2X) {
            float t = (x - cableTop1X) / (cableTop2X - cableTop1X);
            float normT = (t - 0.5f) * 2.0f;
            cy = cableTopY + (1.0f - normT * normT) * (cableDipY - cableTopY);
        } else {
            float u = (x - cableTop2X) / (screenW - cableTop2X);
            cy = cableTopY + u * (anchorRightY - cableTopY);
        }

        DrawRectangle((int)x, (int)cy - 1, 1, 1, colCableLight);
        DrawRectangle((int)x, (int)cy, 1, 2, colCableMain);
        DrawRectangle((int)x, (int)cy + 2, 1, 1, colCableDark);
    }

    dibujar_torre(tower1X, towerTopY, towerW, towerH, roadY);
    dibujar_torre(tower2X, towerTopY, towerW, towerH, roadY);

    float deckH = 16.0f;
    Color colTrussBase = (Color){ 205, 50, 36, 255 };
    Color colTrussLight = (Color){ 255, 115, 95, 255 };
    Color colTrussDark = (Color){ 115, 20, 14, 255 };

    DrawRectangle(0, (int)roadY, (int)screenW, (int)deckH, colTrussBase);
    DrawRectangle(0, (int)roadY, (int)screenW, 2, colTrussLight);
    DrawRectangle(0, (int)(roadY + deckH - 2), (int)screenW, 2, colTrussDark);

    for (float x = 0; x < screenW; x += 14.0f) {
        DrawLine((int)x, (int)(roadY + 2), (int)(x + 14.0f), (int)(roadY + deckH - 2), colTrussDark);
        DrawLine((int)(x + 14.0f), (int)(roadY + 2), (int)x, (int)(roadY + deckH - 2), colTrussDark);
        DrawLine((int)x, (int)roadY, (int)x, (int)(roadY + deckH), colTrussLight);
    }

    DrawRectangle(0, (int)(roadY - 5.0f), (int)screenW, 5, (Color){ 175, 40, 28, 255 });
    DrawRectangle(0, (int)(roadY - 5.0f), (int)screenW, 1, (Color){ 255, 110, 90, 255 });
    for (float x = 0; x < screenW; x += 8.0f) DrawRectangle((int)x, (int)(roadY - 4.0f), 2, 4, (Color){ 120, 22, 16, 255 });
    
    DrawRectangle(0, (int)roadY, (int)screenW, 3, (Color){ 40, 42, 48, 255 });
}

static int dibujar_boton_pixel(Rectangle rect, const char *text, Font font, float fontSize, int isExit) {
    Vector2 mousePos = GetMousePosition();
    bool isHovered = CheckCollisionPointRec(mousePos, rect);
    bool isPressed = isHovered && IsMouseButtonDown(MOUSE_BUTTON_LEFT);
    bool isClicked = isHovered && IsMouseButtonReleased(MOUSE_BUTTON_LEFT);

    float offsetY = isPressed ? 4.0f : (isHovered ? -2.0f : 0.0f);
    float drawX = rect.x;
    float drawY = rect.y + offsetY;
    float w = rect.width;
    float h = rect.height;

    DrawRectangleRounded((Rectangle){ rect.x, rect.y + 6.0f, w, h }, 0.35f, 4, Fade(BLACK, 0.45f));
    Color colOutline = isHovered ? (isExit ? (Color){ 120, 25, 25, 255 } : (Color){ 30, 45, 60, 255 }) : (Color){ 20, 25, 35, 255 };
    Color colTop = isHovered ? (isExit ? (Color){ 255, 150, 150, 255 } : (Color){ 240, 248, 255, 255 }) : (Color){ 195, 215, 230, 255 };
    Color colFace = isHovered ? (isExit ? (Color){ 225, 75, 75, 255 } : (Color){ 165, 195, 220, 255 }) : (Color){ 130, 155, 175, 255 };
    Color colBottom = isHovered ? (isExit ? (Color){ 150, 35, 35, 255 } : (Color){ 95, 125, 150, 255 }) : (Color){ 75, 95, 115, 255 };

    DrawRectangleRounded((Rectangle){ drawX, drawY, w, h }, 0.35f, 4, colOutline);
    DrawRectangleRounded((Rectangle){ drawX + 3.0f, drawY + 3.0f, w - 6.0f, h - 6.0f }, 0.30f, 4, colFace);

    DrawRectangleRounded((Rectangle){ drawX + 3.0f, drawY + 3.0f, w - 6.0f, (h - 6.0f) * 0.40f }, 0.25f, 4, colTop);
    DrawRectangleRounded((Rectangle){ drawX + 4.0f, drawY + 6.0f, w - 8.0f, h - 12.0f }, 0.25f, 4, colFace);
    DrawRectangleRounded((Rectangle){ drawX + 4.0f, drawY + h * 0.62f, w - 8.0f, h * 0.32f }, 0.25f, 4, colBottom);

    Vector2 textSize = medir_texto_pixel(font, text, fontSize);
    float textX = drawX + (w - textSize.x) / 2.0f;
    float textY = drawY + (h - textSize.y) / 2.0f;

    Color colTextShadow = (Color){ 20, 30, 40, 255 };
    Color colText = isHovered ? WHITE : (Color){ 240, 245, 250, 255 };

    for (int ox = -2; ox <= 2; ox++)
        for (int oy = -2; oy <= 2; oy++) 
            if (ox != 0 || oy != 0) dibujar_texto_pixel(font, text, textX + (float)ox, textY + (float)oy, fontSize, colTextShadow);

    dibujar_texto_pixel(font, text, textX, textY, fontSize, colText);
    return isClicked;
}

void menu_gui(Config *config) {
    int ejecutarOpcion = 0;

    while (ejecutarOpcion != 4) {
        SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_MSAA_4X_HINT);
        InitWindow(1600, 980, "Menu");
        SetTargetFPS(60);

        Font fontPixel = { 0 };
        if (FileExists("assets/font/Game.otf")) {
            fontPixel = LoadFontEx("assets/font/Game.otf", 64, NULL, 0);
            if (fontPixel.texture.id > 0) SetTextureFilter(fontPixel.texture, TEXTURE_FILTER_BILINEAR);
        }
        if (fontPixel.texture.id <= 0) fontPixel = GetFontDefault();

        int seleccion = 0;

        while (!WindowShouldClose() && seleccion == 0) {
            float curW = (float)GetScreenWidth();
            float curH = (float)GetScreenHeight();
            float roadY = curH * 0.76f;

            BeginDrawing();
            DrawRectangleGradientV(0, 0, (int)curW, (int)(curH * 0.82f), (Color){ 30, 40, 85, 255 }, (Color){ 245, 135, 75, 255 });

            for (float x = 0; x < curW; x += 1.0f) {
                float hill1Y = roadY - 45.0f + sinf(x * 0.005f) * 22.0f + sinf(x * 0.012f) * 10.0f;
                DrawLine((int)x, (int)hill1Y, (int)x, (int)roadY, (Color){ 75, 45, 70, 200 });
            }

            float waterY = roadY + 12.0f;
            DrawRectangleGradientV(0, (int)waterY, (int)curW, (int)(curH - waterY), (Color){ 25, 70, 110, 255 }, (Color){ 12, 35, 65, 255 });

            dibujar_puente(curW, curH, roadY);

            float btnW = curW * 0.38f;
            if (btnW < 260.0f) btnW = 260.0f;
            if (btnW > 380.0f) btnW = 380.0f;

            float btnH = curH * 0.082f;
            if (btnH < 44.0f) btnH = 44.0f;
            if (btnH > 60.0f) btnH = 60.0f;

            float startY = curH * 0.22f;
            float gapY = curH * 0.022f;
            if (gapY < 10.0f) gapY = 10.0f;

            float btnX = (curW - btnW) / 2.0f;
            float btnFontSize = btnH * 0.44f;
            if (btnFontSize < 16.0f) btnFontSize = 16.0f;

            if (dibujar_boton_pixel((Rectangle){ btnX, startY, btnW, btnH }, "MODO FIFO", fontPixel, btnFontSize, 0)) seleccion = 1;
            if (dibujar_boton_pixel((Rectangle){ btnX, startY + (btnH + gapY), btnW, btnH }, "MODO SEMAFORO", fontPixel, btnFontSize, 0)) seleccion = 2;
            if (dibujar_boton_pixel((Rectangle){ btnX, startY + (btnH + gapY) * 2.0f, btnW, btnH }, "MODO OFICIALES", fontPixel, btnFontSize, 0)) seleccion = 3;

            float exitW = 120.0f;
            float exitH = 38.0f;
            float exitX = curW - exitW - 24.0f;
            float exitY = 22.0f;
            if (dibujar_boton_pixel((Rectangle){ exitX, exitY, exitW, exitH }, "SALIR", fontPixel, 18.0f, 1)) seleccion = 4;

            EndDrawing();
        }

        if (fontPixel.texture.id > 0) UnloadFont(fontPixel);

        CloseWindow();

        if (seleccion == 0 || seleccion == 4) ejecutarOpcion = 4;
        else if (seleccion == 1) ejecutar_fifo(config);
        else if (seleccion == 2) ejecutar_semaforo(config);
        else if (seleccion == 3) ejecutar_oficial(config);
    }
}
