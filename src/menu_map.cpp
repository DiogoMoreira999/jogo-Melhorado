#include "menu_map.h"
#include "jogo.h"
#include "raylib.h"

// Apenas existe um mapa disponível no projeto.
static const char* MAPA_DISPONIVEL = "Floresta";

// Mantém o único mapa disponível selecionado e processa o avanço ou regresso do menu.
void MenuMap_Update(GameState& G, float){
    // Não há outros mapas para selecionar; mantém o índice válido.
    G.selMap = 0;

    if (IsKeyPressed(KEY_SPACE)) G.screen = MENU_PLAYER;

    if (IsKeyPressed(KEY_ENTER)) {
        if (!G.jogoInicializado && Jogo_Init(G)) {
            G.jogoInicializado = true;
        }
        G.screen = G.jogoInicializado ? JOGO : MENU_PLAYER;
    }
}

// Apresenta o nome do mapa disponível e as instruções de navegação.
void MenuMap_Draw(GameState& G){
    ClearBackground(DARKGREEN);
    DrawText("MAPA DISPONIVEL", 12, 40, 20, RAYWHITE);
    DrawText(TextFormat("Mapa: %s", MAPA_DISPONIVEL), 30, 80, 24, YELLOW);
    DrawText("Pressione ENTER para jogar ou ESPACO para voltar", 20, 760, 18, RAYWHITE);
}
