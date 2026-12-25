#pragma once

#include "game.h"
#include "raylib.h"

#include <vector>

// Tipos de inimigo suportados.
enum class EnemyKind {
    SLIME,
    SKELETON,
    WITCH,
    ZOMBIE
};

// Recompensa deixada por um inimigo derrotado.
struct EnemyDrop {
    Vector2 position;
    int xp;
};

// Gestão do ciclo de vida dos inimigos.
void Enemies_Load();
void Enemies_Unload();

// Cria e valida inimigos.
bool Enemies_CanSpawnAt(
    EnemyKind kind,
    Vector2 center,
    float worldW,
    float worldH,
    const std::vector<Rectangle>& colliders
);
void Enemies_Spawn(EnemyKind kind, Vector2 pos, float difficulty = 1.0f);

// Atualiza e desenha os inimigos.
void Enemies_Update(GameState& G, float dt);
void Enemies_Draw();
int Enemies_Count();

// Consultas e deteção de impactos.
bool Enemies_GetNearest(Vector2 from, float maxDistance, Vector2& target);
bool Enemies_HitCircle(
    Vector2 center,
    float radius,
    float damage,
    std::vector<EnemyDrop>& drops,
    GameState& G
);
bool Enemies_HitSegment(
    Vector2 start,
    Vector2 end,
    float radius,
    float damage,
    std::vector<EnemyDrop>& drops,
    GameState& G
);
