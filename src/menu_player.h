#pragma once
#include "game.h"

// Atualiza a seleção de personagem e o início da partida.
void MenuPlayer_Update(GameState& G, float dt);
// Desenha as opções e pré-visualizações das personagens.
void MenuPlayer_Draw  (GameState& G);
// Liberta as texturas carregadas pelo menu antes de fechar a janela.
void MenuPlayer_Unload();
