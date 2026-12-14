// src/enemies.h
#pragma once
#include "raylib.h"
#include <vector>
#include "jogo.h"   // para conhecer GameState
// Tipos de inimigo disponíveis
enum class EnemyKind { SLIME, GOBLIN, SKELETON };
// API do gestor de inimigos. O jogo usa estas funções para criar, atualizar e atacar inimigos.
void Enemies_Load();
bool Enemies_CanSpawnAt(EnemyKind kind, Vector2 center, float worldW, float worldH,
                        const std::vector<Rectangle>& colliders);
void Enemies_Spawn(EnemyKind kind, Vector2 pos, float difficulty = 1.0f);
void Enemies_Update(GameState& G, float dt);
void Enemies_Draw();
void Enemies_Unload();
int  Enemies_Count();
bool Enemies_GetNearest(Vector2 from, float maxDistance, Vector2& target);

// Informação deixada por um inimigo derrotado para o jogo criar uma gema de XP.
struct EnemyDrop {
    Vector2 position;
    int xp;
};

// Aplica dano numa área circular e devolve true se pelo menos um inimigo foi atingido.
bool Enemies_HitCircle(Vector2 center, float radius, float damage, std::vector<EnemyDrop>& drops, GameState& G);
