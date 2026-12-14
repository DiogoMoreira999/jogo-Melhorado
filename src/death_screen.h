#pragma once
#include "game.h"

// Atualiza os comandos do ecrã de fim de partida.
void DeathScreen_Update(GameState& G, float dt);
// Desenha o resumo da partida terminada.
void DeathScreen_Draw  (GameState& G);