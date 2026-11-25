// src/enemies.h
#pragma once
#include "raylib.h"
#include "jogo.h"   // para conhecer GameState
// Tipos de inimigo disponíveis
enum class EnemyKind { SLIME, GOBLIN, SKELETON };
// API do gestor de inimigos
void Enemies_Load();
void Enemies_Spawn(EnemyKind kind, Vector2 pos, float patrolLeftX, float patrolRightX, int dir = +1);
void Enemies_Update(GameState& G, float dt);
void Enemies_Draw();
void Enemies_Unload();