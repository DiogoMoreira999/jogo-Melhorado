#include "raylib.h"
#include "game.h"
#include "jogo.h"


// Processa os comandos do ecrã de fim de partida: reiniciar ou regressar à seleção.
// Descarrega sempre a partida anterior antes de inicializar outra.
void DeathScreen_Update(GameState& G, float){
    // R cria uma partida nova com o mesmo personagem selecionado.
    if (IsKeyPressed(KEY_R)) {
        if (G.jogoInicializado) Jogo_Unload(G);
        if (Jogo_Init(G)) {
            G.jogoInicializado = true;
            G.screen = JOGO;
        } else {
            G.jogoInicializado = false;
            G.screen = SCREEN_DEATH;
        }
    }
    // ENTER/ESPAÇO descarregam a partida antes de regressar ao menu de personagens.
    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE)) {
        if (G.jogoInicializado) { Jogo_Unload(G); G.jogoInicializado = false; }
        G.screen = MENU_PLAYER;
    }
}

// Apresenta o resumo da partida terminada e os comandos disponíveis.
void DeathScreen_Draw(GameState& G){
    ClearBackground({45, 10, 20, 255});
    const char* title = "FIM DA PARTIDA";
    DrawText(title, (GetScreenWidth() - MeasureText(title, 46))/2, 170, 46, RED);
    DrawText(TextFormat("Sobreviveste: %02d:%02d", (int)G.run.timeAlive/60, (int)G.run.timeAlive%60), 330, 275, 24, RAYWHITE);
    DrawText(TextFormat("Nivel alcancado: %d", G.run.level), 330, 315, 24, RAYWHITE);
    DrawText(TextFormat("Inimigos derrotados: %d", G.run.kills), 330, 355, 24, RAYWHITE);
    DrawText("R: Recomeçar     ENTER/ESPAÇO: Menu", 245, 485, 22, YELLOW);
}
