#include "raylib.h"
#include "game.h"


void DeathScreen_Update(GameState& G, float){
    if (IsKeyPressed(KEY_SPACE)) G.screen = MENU_PLAYER;
}

void DeathScreen_Draw(GameState&){
    ClearBackground(RED);
}
