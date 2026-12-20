#pragma once
#include "game.h"

// Aplica XP e processa todos os níveis consecutivos, preservando o excedente.
int AccumulateExperience(RunStats& run, int amount);

// Calcula o dano inteiro usado pelos sistemas de combate.
int CalculateScaledDamage(float baseDamage, float multiplier);

// Só consome mana quando existe saldo suficiente e o custo é válido.
bool TryConsumeMana(PlayerStats& stats, float cost);

// Testa interseção AABB sem depender de raylib, permitindo testes unitários puros.
bool AabbOverlaps(float ax, float ay, float aw, float ah,
                  float bx, float by, float bw, float bh);

// Aplica dano a uma entidade e devolve true apenas na transição para morta.
bool ApplyDamageToHealth(float& health, float damage);

// Valida um GID do Tiled; zero representa uma célula vazia.
bool IsValidTileGid(long long gid, int firstGid, int tileCount);

// Regenera mana de forma fracionária e limita o valor ao intervalo válido.
void RegenerateMana(PlayerStats& stats, float deltaTime);
