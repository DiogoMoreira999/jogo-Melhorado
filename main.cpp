// Inclui a biblioteca raylib, responsável pela janela, pelo desenho e pela leitura do teclado.
#include "raylib.h"
// Inclui as estruturas centrais que guardam o estado do jogo.
#include "src/game.h"
// Inclui as funções que atualizam e desenham o menu de seleção de personagem.
#include "src/menu_player.h"
// Inclui as funções responsáveis pelo ecrã de pausa.
#include "src/pause.h"
// Inclui as funções que inicializam, atualizam, desenham e terminam uma partida.
#include "src/jogo.h"
// Inclui as funções do ecrã de opções.
#include "src/options.h"
// Inclui as funções do ecrã apresentado quando o jogador perde.
#include "src/death_screen.h"
// Inclui as funções do menu principal.
#include "src/menu_main.h"

// A função main é o ponto de entrada: o sistema operativo começa a execução do programa aqui.
int main(){
  // Esta chamada configuraria a janela para iniciar em ecrã inteiro.
  // Está comentada, por isso não é executada e a janela usa o modo normal.
  //SetConfigFlags(FLAG_FULLSCREEN_MODE);
  // Cria a janela com 900 píxeis de largura, 800 de altura e o título "Jogo".
  InitWindow(900, 800, "Jogo");
  // Desativa a tecla de saída automática da raylib, para podermos usar ESC dentro do jogo.
  SetExitKey(KEY_NULL);
  // Define o limite pretendido de atualização/desenho para 60 frames por segundo.
  SetTargetFPS(60);
  
  // Cria o estado central da aplicação; os valores iniciais são definidos em GameState.
  GameState G;

  // Mantém o jogo a correr enquanto o utilizador não pedir para fechar a janela.
  while(!WindowShouldClose()){
    // Obtém o tempo, em segundos, desde o frame anterior; serve para movimento independente do FPS.
    float dt = GetFrameTime();

    // Escolhe a lógica de atualização com base no identificador do ecrã atualmente ativo.
    switch(G.screen){
      // Atualiza o menu principal; break impede a execução dos casos seguintes.
      case MENU_MAIN:     MenuMain_Update(G, dt);     break;
      // Atualiza a seleção de personagem.
      case MENU_PLAYER:   MenuPlayer_Update(G, dt);   break;
      // Atualiza a lógica da partida.
      case JOGO:          Jogo_Update(G, dt);         break;
      // Atualiza os controlos do menu de pausa.
      case PAUSE:         Pause_Update(G, dt);        break;
      // Atualiza as opções.
      case OPTIONS:       Options_Update(G, dt);      break;
      // Atualiza os controlos do ecrã de fim de partida.
      case SCREEN_DEATH:  DeathScreen_Update(G, dt);  break;
    //  default:            break;
    }

    // Inicia o desenho de um novo frame; todas as instruções de desenho devem ocorrer entre BeginDrawing e EndDrawing.
    BeginDrawing();
    // Limpa o frame anterior e preenche o fundo com preto antes de desenhar o ecrã atual.
    ClearBackground(BLACK);
    // Escolhe a função de desenho correspondente ao ecrã ativo.
    switch(G.screen){
      // Desenha o menu principal.
      case MENU_MAIN:     MenuMain_Draw(G);             break;
      // Desenha o menu de seleção de personagem.
      case MENU_PLAYER:   MenuPlayer_Draw(G);           break;
      // Desenha o mundo e a interface da partida.
      case JOGO:          Jogo_Draw(G);                 break;
      // Desenha primeiro o jogo e depois a camada de pausa por cima.
      case PAUSE:         Jogo_Draw(G); Pause_Draw(G);  break;
      // Desenha o ecrã de opções.
      case OPTIONS:       Options_Draw(G);              break;
      // Desenha o resumo da partida terminada.
      case SCREEN_DEATH:  DeathScreen_Draw(G);          break;
    //  default:            break;
    }
    // Termina o desenho do frame e apresenta-o no ecrã.
    EndDrawing();
  }

  // Só descarrega os recursos da partida se esta tiver sido inicializada com sucesso.
  if (G.jogoInicializado) Jogo_Unload(G);
  // Liberta as texturas de pré-visualização usadas pelo menu de personagens.
  MenuPlayer_Unload();
  // Fecha a janela e liberta os recursos internos da raylib.
  CloseWindow();
  // Devolve zero ao sistema operativo para indicar que o programa terminou normalmente.
  return 0;
}
