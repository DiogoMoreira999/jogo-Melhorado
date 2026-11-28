#pragma once
enum ScreenId { MENU_MAIN, MENU_PLAYER, MENU_MAP, JOGO, PAUSE, OPTIONS, SCREEN_DEATH };

struct PlayerStats {
    // Base / máximos
    int   maxHP, maxStamina, maxMana;
    float baseSpeed, runSpeed;   // px/s
    float armor;                 // 0..1 (mitigação)
    float staminaRegenPs, manaRegenPs;
    // Runtime
    int   hp;
    float stamina;
    int   mana;
};

struct EnemyStats {
  int   damage;        // dano por contacto (subtraído ao HP do player por “toque” válido)
  float patrolSpeed;   // velocidade em patrulha (px/s) — movimento só no eixo X
  float chaseSpeed;    // velocidade em perseguição (px/s) — direção normalizada para o player
  float aggroRadius;   // raio de deteção (px) — se o player entrar aqui, muda para “Chase”
  float touchCooldown; // intervalo mínimo entre toques que causam dano (segundos)
};

enum PlayerClass {
    CAVALEIRO,
    MAGO,
    ARQUEIRO
};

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

enum Rarity {
    COMMON,
    UNCOMMON,
    RARE,
    SUPER_RARE,
    LEGENDARY
};

struct RunStats {
    float timeAlive = 0.0f;
    int level = 1;
    int xp = 0;
    int xpToNextLevel = 15;
    int kills = 0;

    float damageMultiplier = 1.0f;
    float attackCooldownMultiplier = 1.0f;
    float moveSpeedMultiplier = 1.0f;
    float pickupRadius = 48.0f;
    int extraProjectiles = 0;
    int bladeLevel = 0;
    int lightningLevel = 0;
    int novaLevel = 0;

    bool choosingUpgrade = false;
    UpgradeType offers[3] = { UPGRADE_DAMAGE, UPGRADE_ATTACK_SPEED, UPGRADE_MOVE_SPEED };
    Rarity offerRarities[3] = { COMMON, COMMON, COMMON };
};

struct GameState {
    ScreenId screen = MENU_MAIN;
    int selPlayer = 0;
    int selMap = 0;
    bool jogoInicializado = false;
    PlayerStats stats{}; // por valor; começa zerado até o mapa definir a classe
    RunStats run{};
};
