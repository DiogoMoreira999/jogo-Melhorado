#include "raylib.h"
#include "src/game.h"
#include "src/menu_player.h"
#include "src/menu_map.h"
#include "src/pause.h"
#include "src/jogo.h"
#include "src/options.h"
#include "src/death_screen.h"
#include "src/menu_main.h"

int main(){
  // Esta flag tem de ser definida antes da janela para o jogo iniciar em ecrã inteiro.
  //SetConfigFlags(FLAG_FULLSCREEN_MODE);
  InitWindow(900, 800, "Jogo");
  // O ESC é usado pela pausa, por isso não deve fechar a janela automaticamente.
  SetExitKey(KEY_NULL);
  SetTargetFPS(60);
  
  GameState G;

  while(!WindowShouldClose()){
    float dt = GetFrameTime();

    // Atualiza apenas o ecrã que está ativo.
    switch(G.screen){
      case MENU_MAIN:     MenuMain_Update(G, dt);     break;
      case MENU_PLAYER:   MenuPlayer_Update(G, dt);   break;
      case MENU_MAP:      MenuMap_Update(G, dt);      break;
      case JOGO:          Jogo_Update(G, dt);         break;
      case PAUSE:         Pause_Update(G, dt);        break;
      case OPTIONS:       Options_Update(G, dt);      break;
      case SCREEN_DEATH:  DeathScreen_Update(G, dt);  break;
    //  default:            break;
    }

    // Desenha o ecrã ativo; durante a pausa, desenha o jogo por baixo do menu.
    BeginDrawing(); ClearBackground(BLACK);
    switch(G.screen){
      case MENU_MAIN:     MenuMain_Draw(G);             break;
      case MENU_PLAYER:   MenuPlayer_Draw(G);           break;
      case MENU_MAP:      MenuMap_Draw(G);              break;
      case JOGO:          Jogo_Draw(G);                 break;
      case PAUSE:         Jogo_Draw(G); Pause_Draw(G);  break;
      case OPTIONS:       Options_Draw(G);              break;
      case SCREEN_DEATH:  DeathScreen_Draw(G);          break;
    //  default:            break;
    }
    EndDrawing();
  }

  if (G.jogoInicializado) Jogo_Unload(G);
  CloseWindow();
}
