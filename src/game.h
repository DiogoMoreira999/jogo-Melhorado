#pragma once

// Ecrãs disponíveis na aplicação.
enum ScreenId {
    MENU_MAIN,
    MENU_PLAYER,
    JOGO,
    PAUSE,
    OPTIONS,
    SCREEN_DEATH
};

// Atributos base, limites e valores atuais do jogador.
struct PlayerStats {
    int maxHP;
    int maxStamina;
    int maxMana;

    float baseSpeed;
    float runSpeed;
    float armor;
    float staminaRegenPs;
    float manaRegenPs;

    int hp;
    float stamina;
    float mana;
};

// Classes jogáveis.
enum PlayerClass {
    CAVALEIRO,
    MAGO
};

// Melhorias disponíveis ao subir de nível.
enum UpgradeType {
    UPGRADE_DAMAGE,
    UPGRADE_ATTACK_SPEED,
    UPGRADE_MOVE_SPEED,
    UPGRADE_MAX_HP,
    UPGRADE_EXTRA_PROJECTILE,
    UPGRADE_PICKUP_RADIUS,
    UPGRADE_ORBITAL_BLADES,
    UPGRADE_LIGHTNING,
    UPGRADE_NOVA
};

// Raridades que determinam a força e a apresentação das melhorias.
enum Rarity {
    COMMON,
    UNCOMMON,
    RARE,
    SUPER_RARE,
    LEGENDARY
};

// Estatísticas que existem apenas durante uma partida.
struct RunStats {
    float timeAlive = 0.0f;
    int level = 1;
    int xp = 0;
    int xpToNextLevel = 15;
    int pendingLevels = 0;
    int kills = 0;

    // Multiplicadores e níveis das habilidades acumulados nesta partida.
    float damageMultiplier = 1.0f;
    float attackCooldownMultiplier = 1.0f;
    float moveSpeedMultiplier = 1.0f;
    float pickupRadius = 48.0f;
    int extraProjectiles = 0;
    int bladeLevel = 0;
    int lightningLevel = 0;
    int novaLevel = 0;

    // Quando ativo, o jogo aguarda a escolha de uma das três melhorias.
    bool choosingUpgrade = false;
    UpgradeType offers[3] = {
        UPGRADE_DAMAGE,
        UPGRADE_ATTACK_SPEED,
        UPGRADE_MOVE_SPEED
    };
    Rarity offerRarities[3] = { COMMON, COMMON, COMMON };
};

// Estado central da aplicação.
struct GameState {
    ScreenId screen = MENU_MAIN;
    int selPlayer = 0;
    bool jogoInicializado = false;
    PlayerStats stats{};
    RunStats run{};
};
