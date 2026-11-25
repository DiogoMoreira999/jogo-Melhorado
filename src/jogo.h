#pragma once
#include "game.h"

void Jogo_Init  (GameState& g);
void Jogo_Unload(GameState& g);
void Jogo_Update(GameState& g, float dt);
void Jogo_Draw  (GameState& g);