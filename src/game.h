#pragma once
enum ScreenId { MENU_PLAYER, MENU_MAP, JOGO, PAUSE, OPTIONS, SCREEN_DEATH };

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
    PlayerStats stats{}; // por valor; começa zerado até o mapa definir a classe
};
