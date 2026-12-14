#include "options.h"
#include "raylib.h"

// Processa a alteração para ecrã inteiro e o regresso ao menu de pausa.
void Options_Update(GameState& G, float){
    // Os dois botões também têm equivalentes no teclado para facilitar testes.
    const Rectangle fullscreenButton{300, 300, 300, 55};
    const Rectangle backButton{300, 390, 300, 55};
    if (IsKeyPressed(KEY_F) || (CheckCollisionPointRec(GetMousePosition(), fullscreenButton) && IsMouseButtonPressed(MOUSE_LEFT_BUTTON))) ToggleFullscreen();
    if (IsKeyPressed(KEY_ESCAPE) || (CheckCollisionPointRec(GetMousePosition(), backButton) && IsMouseButtonPressed(MOUSE_LEFT_BUTTON))) G.screen = PAUSE;
}

// Desenha as opções disponíveis e indica o estado atual do ecrã inteiro.
void Options_Draw(GameState&){
    // Estas áreas são iguais às verificadas em Options_Update().
    ClearBackground(DARKPURPLE);
    const char* title = "Opcoes";
    int titleWidth = MeasureText(title, 40);
    DrawText(title, (GetScreenWidth() - titleWidth) / 2, 220, 40, RAYWHITE);
    const Rectangle fullscreenButton{300, 300, 300, 55};
    const Rectangle backButton{300, 390, 300, 55};
    const bool fullHover = CheckCollisionPointRec(GetMousePosition(), fullscreenButton);
    const bool backHover = CheckCollisionPointRec(GetMousePosition(), backButton);
    DrawRectangleRec(fullscreenButton, fullHover ? PURPLE : DARKPURPLE);
    DrawRectangleLinesEx(fullscreenButton, 2.0f, GOLD);
    DrawText(TextFormat("Ecra inteiro: %s", IsWindowFullscreen() ? "Ligado" : "Desligado"), 322, 317, 20, YELLOW);
    DrawRectangleRec(backButton, backHover ? Color{65,65,90,255} : Color{40,40,60,255});
    DrawRectangleLinesEx(backButton, 2.0f, RAYWHITE);
    DrawText("VOLTAR", 402, 407, 20, RAYWHITE);
    DrawText("Tambem podes usar F ou ESC", 332, 470, 18, LIGHTGRAY);
}
