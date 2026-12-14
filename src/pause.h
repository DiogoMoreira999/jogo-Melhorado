#pragma once
#include "game.h"

// Atualiza as ações disponíveis enquanto a partida está pausada.
void Pause_Update(GameState& G, float dt);
// Desenha a sobreposição do menu de pausa.
void Pause_Draw  (GameState& G);