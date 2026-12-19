#include "jogo_internal.h"
#include "enemies.h"
#include "raylib.h"
#include "raymath.h"
#include <cmath>

// Desenha uma barra de progresso e limita a percentagem ao intervalo [0, 1].
static void DrawBar(int x,int y,int w,int h,float pct, Color fill){
    DrawRectangleLines(x, y, w, h, RAYWHITE);
    float pctClamped = Clamp(pct, 0.0f, 1.0f);
    int ww = (int)roundf(w * pctClamped);
    if (ww > 2) DrawRectangle(x+1, y+1, ww-2, h-2, fill);
}



// Desenha o HUD e, quando necessário, o painel de escolha de melhorias.
// Esta função é chamada depois de sair do modo de câmara, para usar coordenadas do ecrã.
void GameUI_Draw(GameState& G) {
    // HUD em coordenadas fixas do ecrã (fora de BeginMode2D/EndMode2D)
    auto& S = G.stats;
    int x=10, y=10, w=180, h=16;
    const int barX = x + 125;
    DrawText(G.selPlayer == CAVALEIRO ? "Cavaleiro" : "Mago", x, y, 18, RAYWHITE); y+=22;
    DrawText(TextFormat("HP: %d/%d", S.hp, S.maxHP), x, y, 14, RAYWHITE);
    DrawBar(barX, y, w, h, S.maxHP > 0 ? (float)S.hp / S.maxHP : 0.0f, RED); y+=20;
    DrawText(TextFormat("STA: %.0f/%d", S.stamina, S.maxStamina), x, y, 14, RAYWHITE);
    DrawBar(barX, y, w, h, S.maxStamina > 0 ? (float)S.stamina / S.maxStamina : 0.0f, GREEN); y+=20;
    if (S.maxMana > 0){
        DrawText(TextFormat("MANA: %.0f/%d", S.mana, S.maxMana), x, y, 14, RAYWHITE);
        DrawBar(barX, y, w, h, S.maxMana > 0 ? (float)S.mana / S.maxMana : 0.0f, BLUE); y+=20;
    }

    DrawText(TextFormat("Nivel %d   XP: %d/%d", G.run.level, G.run.xp, G.run.xpToNextLevel), x, y + 6, 18, YELLOW);
    DrawText(TextFormat("Tempo: %02d:%02d   Mortes: %d   Inimigos: %d",
        (int)G.run.timeAlive / 60, (int)G.run.timeAlive % 60, G.run.kills, Enemies_Count()), x, y + 30, 16, RAYWHITE);
    DrawText("F1: colisores   ESC/P: Pausa", x, y + 52, 14, LIGHTGRAY);

    if (G.run.choosingUpgrade){
        DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), Fade(BLACK, 0.78f));
        const char* title = "SUBISTE DE NIVEL - ESCOLHE UMA MELHORIA";
        DrawText(title, (GetScreenWidth() - MeasureText(title, 26)) / 2, 145, 26, YELLOW);
        for (int i=0; i<3; ++i){
            const int cardW = 235, cardH = 155;
            const int cardX = 75 + i * 275;
            const int cardY = 280;
            DrawRectangle(cardX, cardY, cardW, cardH, Fade(DARKBLUE, 0.95f));
            const Rectangle card{(float)cardX, (float)cardY, (float)cardW, (float)cardH};
            const bool hover = CheckCollisionPointRec(GetMousePosition(), card);
            DrawRectangleLinesEx(card, hover ? 5.0f : 3.0f, RarityColor(G.run.offerRarities[i]));
            DrawText(TextFormat("[%d]", i + 1), cardX + 18, cardY + 18, 30, RAYWHITE);
            DrawText(RarityName(G.run.offerRarities[i]), cardX + 58, cardY + 25, 16, RarityColor(G.run.offerRarities[i]));
            DrawText(UpgradeName(G.run.offers[i]), cardX + 18, cardY + 80, 18, WHITE);
        }
    }
}
