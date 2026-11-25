#include "options.h"
#include "raylib.h"

void Options_Update(GameState& G, float){
    if (IsKeyPressed(KEY_F)) ToggleFullscreen();
    if (IsKeyPressed(KEY_ESCAPE)) G.screen = PAUSE;
}

void Options_Draw(GameState&){
    ClearBackground(DARKPURPLE);
    const char* title = "Opcoes";
    int titleWidth = MeasureText(title, 40);
    DrawText(title, (GetScreenWidth() - titleWidth) / 2, 220, 40, RAYWHITE);
    DrawText(TextFormat("Ecra inteiro: %s", IsWindowFullscreen() ? "Ligado" : "Desligado"),
             300, 310, 22, YELLOW);
    DrawText("F: Alternar ecra inteiro   ESC: Voltar", 245, 380, 18, LIGHTGRAY);
}