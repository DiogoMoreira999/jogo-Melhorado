#include "pause.h"
#include "jogo.h"
#include "raylib.h"

// Processa retomar, abrir opções ou terminar a partida e voltar à seleção.
void Pause_Update(GameState& G, float){
    if (IsKeyPressed(KEY_ESCAPE)) G.screen = JOGO; // retomar
    if (IsKeyPressed(KEY_ENTER)) {                      // voltar ao menu de personagem
        if (G.jogoInicializado) { Jogo_Unload(G); G.jogoInicializado = false; }
        G.screen = MENU_PLAYER;
    }
    if (IsKeyPressed(KEY_O)) G.screen = OPTIONS;
}

// Desenha a camada escurecida e as instruções do menu de pausa.
void Pause_Draw(GameState&){
    DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), Fade(BLACK, 0.6f));
    const char* t = "PAUSADO";
    int w = MeasureText(t, 40);
    DrawText(t, (GetScreenWidth()-w)/2, GetScreenHeight()/2 - 40, 40, RAYWHITE);
    DrawText("ESC: Retomar   O: Opcoes   ENTER: Menu Personagem", 20, GetScreenHeight()-36, 18, LIGHTGRAY);
}
