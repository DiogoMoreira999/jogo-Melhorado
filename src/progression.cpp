#include "jogo_internal.h"
#include "raylib.h"
#include <algorithm>
#include <cmath>

// Converte o identificador interno de uma melhoria no texto mostrado ao jogador.
const char* UpgradeName(UpgradeType upgrade){
    // Texto apresentado nas cartas de melhoria.
    switch (upgrade){
        case UPGRADE_DAMAGE:           return "+25% Dano";
        case UPGRADE_ATTACK_SPEED:     return "+20% Velocidade de ataque";
        case UPGRADE_MOVE_SPEED:       return "+12% Velocidade de movimento";
        case UPGRADE_MAX_HP:           return "+25 Vida maxima e cura";
        case UPGRADE_EXTRA_PROJECTILE: return "+1 Projetil por ataque";
        case UPGRADE_PICKUP_RADIUS:    return "+35 Raio para apanhar XP";
        case UPGRADE_ORBITAL_BLADES:   return "Laminas orbitais";
        case UPGRADE_LIGHTNING:        return "Raio celeste";
        case UPGRADE_NOVA:             return "Nova explosiva";
    }
    return "Melhoria";
}

// Devolve o nome legível da raridade de uma carta.
const char* RarityName(Rarity rarity){
    static const char* names[] = { "COMUM", "INCOMUM", "RARO", "SUPER RARO", "LENDARIO" };
    return names[rarity];
}

// Associa uma cor visual a cada nível de raridade.
Color RarityColor(Rarity rarity){
    static const Color colors[] = { LIGHTGRAY, LIME, SKYBLUE, VIOLET, GOLD };
    return colors[rarity];
}

// Converte a raridade num multiplicador numérico usado ao aplicar melhorias.
static float RarityPower(Rarity rarity){
    // Uma carta de raridade maior dá um efeito mais forte à mesma melhoria.
    static const float power[] = { 1.0f, 1.35f, 1.75f, 2.25f, 3.0f };
    return power[rarity];
}

// Sorteia a raridade de uma carta segundo as probabilidades definidas.
static Rarity RollRarity(){
    // Probabilidades: 50% comum, 27% incomum, 14% raro, 7% super raro e 2% lendário.
    const int roll = GetRandomValue(1, 100);
    if (roll <= 50) return COMMON;
    if (roll <= 77) return UNCOMMON;
    if (roll <= 91) return RARE;
    if (roll <= 98) return SUPER_RARE;
    return LEGENDARY;
}

// Gera três melhorias distintas e atribui uma raridade aleatória a cada uma.
void GenerateUpgradeOffers(GameState& G){
    // Gera três melhorias diferentes para evitar apresentar a mesma carta no mesmo nível.
    for (int i=0; i<3; ++i){
        UpgradeType offer;
        bool duplicate;
        do {
            offer = static_cast<UpgradeType>(GetRandomValue(0, UPGRADE_NOVA));
            duplicate = G.selPlayer == CAVALEIRO && offer == UPGRADE_EXTRA_PROJECTILE;
            for (int j=0; j<i; ++j) if (G.run.offers[j] == offer) duplicate = true;
        } while (duplicate);
        G.run.offers[i] = offer;
        G.run.offerRarities[i] = RollRarity();
    }
}

// Aplica ao estado da partida o efeito da melhoria escolhida, ajustado pela raridade.
void ApplyUpgrade(GameState& G, UpgradeType upgrade, Rarity rarity){
    // "power" aumenta todos os valores da melhoria conforme a raridade escolhida.
    const float power = RarityPower(rarity);
    switch (upgrade){
        case UPGRADE_DAMAGE:           G.run.damageMultiplier *= 1.0f + 0.25f * power; break;
        case UPGRADE_ATTACK_SPEED:     G.run.attackCooldownMultiplier *= std::max(0.35f, 1.0f - 0.16f * power); break;
        case UPGRADE_MOVE_SPEED:       G.run.moveSpeedMultiplier *= 1.0f + 0.10f * power; break;
        case UPGRADE_MAX_HP:
            G.stats.maxHP += (int)(25 * power);
            G.stats.hp = std::min(G.stats.maxHP, G.stats.hp + (int)(25 * power));
            break;
        case UPGRADE_EXTRA_PROJECTILE: G.run.extraProjectiles += (rarity >= SUPER_RARE) ? 2 : 1; break;
        case UPGRADE_PICKUP_RADIUS:    G.run.pickupRadius += 35.0f * power; break;
        case UPGRADE_ORBITAL_BLADES:   G.run.bladeLevel += (rarity >= RARE) ? 2 : 1; break;
        case UPGRADE_LIGHTNING:        G.run.lightningLevel += (rarity >= RARE) ? 2 : 1; break;
        case UPGRADE_NOVA:             G.run.novaLevel += (rarity >= RARE) ? 2 : 1; break;
    }
}

// Soma XP e trata a subida de nível, incluindo a geração das cartas de melhoria.
void AddExperience(GameState& G, int amount){
    // Ignora recompensas inválidas e preserva o excedente de XP entre vários níveis.
    if (amount <= 0) return;
    G.run.xp += amount;

    // Um único pickup pode ultrapassar vários requisitos de nível.
    while (G.run.xp >= G.run.xpToNextLevel){
        G.run.xp -= G.run.xpToNextLevel;
        ++G.run.level;
        // Arredondar para cima a múltiplos de cinco garante que o requisito acaba em 0 ou 5.
        G.run.xpToNextLevel = ((int)std::ceil((G.run.xpToNextLevel * 1.28f + 4.0f) / 5.0f)) * 5;
        ++G.run.pendingUpgradeChoices;
    }

    // Apresenta a primeira escolha; as restantes são mostradas uma a uma após cada seleção.
    if (G.run.pendingUpgradeChoices > 0 && !G.run.choosingUpgrade){
        G.run.choosingUpgrade = true;
        GenerateUpgradeOffers(G);
    }
}


