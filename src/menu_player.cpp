#include "menu_player.h"
#include "jogo.h"
#include "raylib.h"

namespace {
// Dados visuais dos dois cartões de personagem.
const char* kNames[] = {"Cavaleiro", "Mago"};
const char* kDescriptions[] = {"Muita vida e armadura", "Ataques fortes e mana"};
const char* kIdlePaths[] = {
    "assets/players/cavaleiro/IDLE.png",
    "assets/players/Mago/IDLE.png"
};
Texture2D gPreviews[2]{}; // Texturas usadas nas pré-visualizações do menu.
bool gLoaded = false;

// Carrega as imagens de pré-visualização apenas uma vez.
void LoadPreviews(){
    if (gLoaded) return;
    for (int i=0; i<2; ++i) {
        if (kIdlePaths[i]) {
            gPreviews[i] = LoadTexture(kIdlePaths[i]);
            if (gPreviews[i].id) SetTextureFilter(gPreviews[i], TEXTURE_FILTER_POINT);
        }
    }
    gLoaded = true;
}

// Devolve a posição do cartão conforme o índice do personagem.
Rectangle Card(int index){ return { 190.0f + index * 280.0f, 215.0f, 240.0f, 350.0f }; }
bool Clicked(Rectangle rectangle){ return CheckCollisionPointRec(GetMousePosition(), rectangle) && IsMouseButtonPressed(MOUSE_LEFT_BUTTON); }
}

// Liberta as texturas de pré-visualização antes de destruir o contexto gráfico.
// A função também repõe o estado para permitir carregar novamente o menu, se necessário.
void MenuPlayer_Unload(){
    for (Texture2D& preview : gPreviews){
        if (preview.id) UnloadTexture(preview);
        preview = {};
    }
    gLoaded = false;
}

// Processa seleção por rato/teclado e inicia uma partida com o personagem escolhido.
void MenuPlayer_Update(GameState& G, float){
    LoadPreviews();
    for (int i=0; i<2; ++i) if (Clicked(Card(i))) G.selPlayer = i;

    // Mantém a seleção dentro dos dois personagens disponíveis, respeitando o sentido da tecla.
    const int playerCount = 2;
    if (IsKeyPressed(KEY_RIGHT)) G.selPlayer = (G.selPlayer + 1) % playerCount;
    if (IsKeyPressed(KEY_LEFT))  G.selPlayer = (G.selPlayer + playerCount - 1) % playerCount;

    // Começar uma partida nova limpa a anterior, inicializa o mapa e entra diretamente no jogo.
    const Rectangle startButton{330, 640, 240, 62};
    if (Clicked(startButton) || IsKeyPressed(KEY_ENTER)) {
        if (G.jogoInicializado) Jogo_Unload(G);
        if (Jogo_Init(G)) {
            G.jogoInicializado = true;
            G.screen = JOGO;
        } else {
            G.jogoInicializado = false;
            G.screen = MENU_PLAYER;
        }
    }
    if (IsKeyPressed(KEY_ESCAPE)) G.screen = MENU_MAIN;
}

// Desenha os cartões dos personagens, as pré-visualizações e o botão para jogar.
void MenuPlayer_Draw(GameState& G){
    LoadPreviews();
    ClearBackground(Color{13, 24, 46, 255});
    const char* title = "ESCOLHE O TEU PERSONAGEM";
    DrawText(title, (GetScreenWidth() - MeasureText(title, 34))/2, 70, 34, RAYWHITE);
    DrawText("Clica num personagem e depois em Jogar", 290, 120, 19, LIGHTGRAY);

    for (int i=0; i<2; ++i){
        const Rectangle card = Card(i);
        const bool hover = CheckCollisionPointRec(GetMousePosition(), card);
        const bool selected = G.selPlayer == i;
        DrawRectangleRec(card, selected ? Color{38, 76, 130, 255} : Color{24, 42, 73, 255});
        DrawRectangleLinesEx(card, selected ? 4.0f : 2.0f, selected ? GOLD : (hover ? SKYBLUE : DARKGRAY));
        DrawText(kNames[i], (int)(card.x + (card.width - MeasureText(kNames[i], 25))*0.5f), (int)card.y + 20, 25, selected ? GOLD : RAYWHITE);

        // Se existir sprite, apresenta o primeiro frame de IDLE; caso contrário mostra "EM BREVE".
        if (gPreviews[i].id){
            const int frameW = gPreviews[i].width / 14;
            const Rectangle source{0, 0, (float)frameW, (float)gPreviews[i].height};
            const float scale = i == 1 ? 2.2f : 1.65f;
            const float drawW = frameW * scale, drawH = gPreviews[i].height * scale;
            DrawTexturePro(gPreviews[i], source, {card.x + (card.width-drawW)*0.5f, card.y + 75, drawW, drawH}, {0,0}, 0, WHITE);
        }
        DrawText(kDescriptions[i], (int)card.x + 18, (int)card.y + 295, 16, LIGHTGRAY);
    }

    const Rectangle startButton{330, 640, 240, 62};
    const bool hover = CheckCollisionPointRec(GetMousePosition(), startButton);
    DrawRectangleRec(startButton, hover ? Color{58, 124, 82, 255} : Color{35, 92, 59, 255});
    DrawRectangleLinesEx(startButton, 3.0f, GOLD);
    DrawText("JOGAR", 405, 657, 27, RAYWHITE);
    DrawText("ESC: voltar", 20, 755, 16, LIGHTGRAY);
}
