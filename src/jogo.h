#pragma once
#include "game.h"

// Prepara os recursos e o estado necessários para começar uma partida.
bool Jogo_Init  (GameState& g);
// Liberta os recursos de uma partida e repõe o estado temporário.
void Jogo_Unload(GameState& g);
// Atualiza a lógica da partida usando o tempo decorrido desde a frame anterior.
void Jogo_Update(GameState& g, float dt);
// Desenha o mundo, as entidades e a interface da partida.
void Jogo_Draw  (GameState& g);