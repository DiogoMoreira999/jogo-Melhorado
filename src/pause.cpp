#include "pause.h"
#include "jogo.h"
#include "raylib.h"

void Pause_Update(GameState& G, float){
    if (IsKeyPressed(KEY_P))       G.screen = JOGO;     // retomar
    if (IsKeyPressed(KEY_ENTER)) {                      // voltar aos mapas
        if (G.jogoInicializado) { Jogo_Unload(G); G.jogoInicializado = false; }
        G.screen = MENU_MAP;
    }
    if (IsKeyPressed(KEY_ESCAPE)) CloseWindow();        // sair
    if (IsKeyPressed(KEY_O)) G.screen = OPTIONS;
}

void Pause_Draw(GameState&){
    DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), Fade(BLACK, 0.6f));
    const char* t = "PAUSADO";
    int w = MeasureText(t, 40);
    DrawText(t, (GetScreenWidth()-w)/2, GetScreenHeight()/2 - 40, 40, RAYWHITE);
    DrawText("P: Retomar   O: Opcoes   ENTER: Menu Mapas   ESC: Sair", 20, GetScreenHeight()-36, 18, LIGHTGRAY);
}