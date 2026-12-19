// src/enemies.h
#pragma once
#include "raylib.h"
#include <vector>
#include "jogo.h"   // para conhecer GameState
// Tipos de inimigo disponíveis
// Tipos de inimigo suportados pelo sistema de combate.
enum class EnemyKind { SLIME, GOBLIN, SKELETON };
// API do gestor de inimigos. O jogo usa estas funções para criar, atualizar e atacar inimigos.
// Carrega os recursos gráficos necessários aos inimigos.
void Enemies_Load();
// Valida uma posição de spawn contra os limites do mundo e os obstáculos.
bool Enemies_CanSpawnAt(EnemyKind kind, Vector2 center, float worldW, float worldH,
                        const std::vector<Rectangle>& colliders);
// Cria um inimigo do tipo indicado, ajustando os atributos à dificuldade.
void Enemies_Spawn(EnemyKind kind, Vector2 pos, float difficulty = 1.0f);
// Atualiza movimento, perseguição e dano de contacto.
void Enemies_Update(GameState& G, float dt);
// Desenha todas as entidades inimigas.
void Enemies_Draw();
// Liberta recursos e limpa o estado do gestor de inimigos.
void Enemies_Unload();
// Devolve a quantidade atual de inimigos.
int  Enemies_Count();
// Procura o inimigo mais próximo dentro do alcance indicado.
bool Enemies_GetNearest(Vector2 from, float maxDistance, Vector2& target);

// Informação deixada por um inimigo derrotado para o jogo criar uma gema de XP.
struct EnemyDrop {
    Vector2 position;
    int xp;
};

// Aplica dano numa área circular e devolve true se pelo menos um inimigo foi atingido.
// Aplica dano em área e regista as recompensas dos inimigos derrotados.
bool Enemies_HitCircle(Vector2 center, float radius, float damage, std::vector<EnemyDrop>& drops, GameState& G);
// Testa o trajeto completo de um projétil numa única passagem pelo vetor de inimigos.
bool Enemies_HitSegment(Vector2 start, Vector2 end, float radius, float damage,
                        std::vector<EnemyDrop>& drops, GameState& G);
