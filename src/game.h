#pragma once
#include "raylib.h"

// Screen contract: each module exposes Update/Draw; Update may change G.screen.
// MENU_PLAYER publishes G.selPlayer; keeps names and selection rendering private.
// MENU_MAP publishes G.selMap; keeps map names and map rendering private.
// JOGO publishes pause through G.screen; keeps player, camera, and world dimensions private.
// PAUSE publishes resume, map-menu, and exit transitions; keeps overlay rendering private.
// OPTIONS publishes fullscreen changes and return to PAUSE; keeps option UI private.
// GameState is the only shared screen state; presentation details stay in each module.
enum ScreenId { MENU_PLAYER, MENU_MAP, JOGO, PAUSE, OPTIONS };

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

struct GameState {
    ScreenId screen = MENU_PLAYER;
    int selPlayer = 0;
    int selMap = 0;
    bool jogoInicializado = false;
    PlayerStats stats;   // por valor
};
