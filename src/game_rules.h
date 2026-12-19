#pragma once
#include "game.h"
#include <algorithm>
#include <cmath>

// Aplica XP e processa todos os níveis consecutivos, preservando o excedente.
inline int AccumulateExperience(RunStats& run, int amount){
    if (amount <= 0) return 0;
    run.xp += amount;
    int gained = 0;
    while (run.xp >= run.xpToNextLevel && run.xpToNextLevel > 0){
        run.xp -= run.xpToNextLevel;
        ++run.level;
        ++run.pendingLevels;
        ++gained;
        // Aumenta o requisito em 28%, arredondando para o múltiplo de cinco seguinte.
        run.xpToNextLevel = (int)(std::ceil((run.xpToNextLevel * 1.28f + 4.0f) / 5.0f) * 5.0f);
    }
    return gained;
}

// Calcula o dano inteiro usado pelos sistemas de combate.
inline int CalculateScaledDamage(float baseDamage, float multiplier){
    if (!std::isfinite(baseDamage) || !std::isfinite(multiplier) ||
        baseDamage <= 0.0f || multiplier <= 0.0f) return 1;
    return std::max(1, (int)std::lround(baseDamage * multiplier));
}

// Só consome mana quando existe saldo suficiente e o custo é válido.
inline bool TryConsumeMana(PlayerStats& stats, float cost){
    if (!std::isfinite(cost) || cost < 0.0f || stats.mana < cost) return false;
    stats.mana = std::max(0.0f, stats.mana - cost);
    return true;
}

 // Testa interseção AABB sem depender de raylib, permitindo testes unitários puros.
inline bool AabbOverlaps(float ax, float ay, float aw, float ah,
                         float bx, float by, float bw, float bh){
    return !(ax + aw <= bx || bx + bw <= ax || ay + ah <= by || by + bh <= ay);
}

// Aplica dano a uma entidade e devolve true apenas na transição para morta.
inline bool ApplyDamageToHealth(float& health, float damage){
    if (health <= 0.0f || damage <= 0.0f) return false;
    health -= damage;
    if (health <= 0.0f){ health = 0.0f; return true; }
    return false;
}

// Valida um GID do Tiled; zero representa uma célula vazia.
inline bool IsValidTileGid(long long gid, int firstGid, int tileCount){
    return gid == 0 || (gid > 0 && firstGid > 0 && tileCount > 0 &&
                        gid >= firstGid && gid <= (long long)firstGid + tileCount - 1);
}

 // Regenera mana de forma fracionária e limita o valor ao intervalo válido.
inline void RegenerateMana(PlayerStats& stats, float deltaTime){
    if (stats.maxMana <= 0 || !std::isfinite(deltaTime) || deltaTime <= 0.0f) return;
    const float regenerated = stats.mana + stats.manaRegenPs * deltaTime;
    stats.mana = std::max(0.0f, std::min((float)stats.maxMana, regenerated));
}
