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
