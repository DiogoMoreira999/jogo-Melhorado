#include "raylib.h"
#include "src/game.h"
#include "src/menu_player.h"
#include "src/menu_map.h"
#include "src/pause.h"
#include "src/jogo.h"
#include "src/options.h"

int main(){
  InitWindow(900, 800, "Jogo");
  SetTargetFPS(60);
  
  GameState G;

  while(!WindowShouldClose()){
    float dt = GetFrameTime();

    // UPDATE
    switch(G.screen){
      case MENU_PLAYER: MenuPlayer_Update(G, dt); break;
      case MENU_MAP:    MenuMap_Update(G, dt);    break;
      case JOGO:        Jogo_Update(G, dt);       break;
      case PAUSE:       Pause_Update(G, dt);      break;
      case OPTIONS:     Options_Update(G, dt);    break;
    }

    // DRAW
    BeginDrawing(); ClearBackground(BLACK);
    switch(G.screen){
      case MENU_PLAYER: MenuPlayer_Draw(G); break;
      case MENU_MAP:    MenuMap_Draw(G);    break;
      case JOGO:        Jogo_Draw(G);       break;
      case PAUSE:       Jogo_Draw(G); Pause_Draw(G); break;
      case OPTIONS:     Options_Draw(G);          break;
    }
    EndDrawing();
  }

  if (G.jogoInicializado) Jogo_Unload(G);
  CloseWindow();
}