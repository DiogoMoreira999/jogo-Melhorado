#include "../src/game_rules.h"
#include <cassert>
#include <cmath>
#include <iostream>

int main() {
    // XP suficiente para dois níveis: o excedente e os níveis pendentes têm de persistir.
    RunStats run{};
    const int gained = AccumulateExperience(run, 42);
    assert(gained == 2);
    assert(run.level == 3);
    assert(run.xp == 2);
    assert(run.pendingLevels == 2);
    assert(run.xpToNextLevel == 40);

    // XP insuficiente não deve alterar o nível nem perder o valor recebido.
    const int noLevel = AccumulateExperience(run, 10);
    assert(noLevel == 0);
    assert(run.xp == 12);
    assert(run.pendingLevels == 2);

    // O dano base e o dano escalado usam arredondamento inteiro consistente.
    assert(CalculateScaledDamage(25.0f, 1.0f) == 25);
    assert(CalculateScaledDamage(25.0f, 1.5f) == 38);

    // Mana suficiente é consumida; saldo insuficiente não permite a ação.
    PlayerStats player{};
    player.maxMana = 100;
    player.mana = 8.0f;
    assert(TryConsumeMana(player, 8.0f));
    assert(player.mana == 0.0f);
    assert(!TryConsumeMana(player, 0.1f));
    assert(player.mana >= 0.0f);

    // A regeneração é fracionária e nunca ultrapassa a mana máxima.
    player.mana = 5.0f;
    player.manaRegenPs = 10.0f;
    RegenerateMana(player, 1.0f);
    assert(player.mana == 15.0f);
    player.mana = 99.0f;
    RegenerateMana(player, 1.0f);
    assert(player.mana == 100.0f);

    // Dano reduz a vida e só assinala a morte na transição para zero.
    float enemyHealth = 30.0f;
    assert(!ApplyDamageToHealth(enemyHealth, 12.0f));
    assert(enemyHealth == 18.0f);
    assert(ApplyDamageToHealth(enemyHealth, 20.0f));
    assert(enemyHealth == 0.0f);
    assert(!ApplyDamageToHealth(enemyHealth, 5.0f));

    // A broad-phase AABB e a validação de GIDs mantêm os limites corretos.
    assert(AabbOverlaps(0, 0, 10, 10, 9, 9, 10, 10));
    assert(!AabbOverlaps(0, 0, 10, 10, 10, 0, 5, 5));
    assert(IsValidTileGid(0, 1, 100));
    assert(IsValidTileGid(100, 1, 100));
    assert(!IsValidTileGid(101, 1, 100));
    assert(!IsValidTileGid(-1, 1, 100));

    std::cout << "Todos os testes de regras passaram.\n";
    return 0;
}
