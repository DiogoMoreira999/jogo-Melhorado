#pragma once
// Ecrãs possíveis. O MENU_MAP foi mantido por compatibilidade, mas já não faz parte do fluxo normal.
enum ScreenId { MENU_MAIN, MENU_PLAYER, MENU_MAP, JOGO, PAUSE, OPTIONS, SCREEN_DEATH };

// Atributos do personagem: valores máximos/base e valores atuais durante a partida.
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

// Parâmetros de configuração de inimigos mantidos no estado geral do jogo.
struct EnemyStats {
  int   hp;            // pontos de vida
  int   damage;        // dano por contacto (subtraído ao HP do player por “toque” válido)
  float patrolSpeed;   // velocidade em patrulha (px/s) — movimento só no eixo X
  float chaseSpeed;    // velocidade em perseguição (px/s) — direção normalizada para o player
  float aggroRadius;   // raio de deteção (px) — se o player entrar aqui, muda para “Chase”
  float touchCooldown; // intervalo mínimo entre toques que causam dano (segundos)
};

// Classes jogáveis disponíveis e usadas para selecionar atributos e sprites.
enum PlayerClass {
    CAVALEIRO,
    MAGO
};

// Todas as melhorias que podem aparecer quando o jogador sobe de nível.
// Identificadores das melhorias que podem ser sorteadas ao subir de nível.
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

// A raridade controla a força da melhoria escolhida.
// Níveis de raridade que determinam a força e a apresentação de cada melhoria.
enum Rarity {
    COMMON,
    UNCOMMON,
    RARE,
    SUPER_RARE,
    LEGENDARY
};

// Dados que só existem durante uma partida; são reiniciados em Jogo_Init().
// Estado exclusivo de uma partida, incluindo tempo, XP, eliminações e melhorias acumuladas.
struct RunStats {
    float timeAlive = 0.0f;
    int level = 1;
    int xp = 0;
    int xpToNextLevel = 15;
    int kills = 0;

    // Multiplicadores e níveis das habilidades desbloqueadas na partida atual.
    float damageMultiplier = 1.0f;
    float attackCooldownMultiplier = 1.0f;
    float moveSpeedMultiplier = 1.0f;
    float pickupRadius = 48.0f;
    int extraProjectiles = 0;
    int bladeLevel = 0;
    int lightningLevel = 0;
    int novaLevel = 0;

    // Quando true, o jogo para e mostra as três cartas de melhoria.
    bool choosingUpgrade = false;
    UpgradeType offers[3] = { UPGRADE_DAMAGE, UPGRADE_ATTACK_SPEED, UPGRADE_MOVE_SPEED };
    Rarity offerRarities[3] = { COMMON, COMMON, COMMON };
};

// Estado central da aplicação: ecrã ativo, seleção, estatísticas e progresso da partida.
struct GameState {
    ScreenId screen = MENU_MAIN;
    int selPlayer = 0;
    int selMap = 0;
    bool jogoInicializado = false;
    PlayerStats stats{}; // por valor; começa zerado até o mapa definir a classe
    EnemyStats enemyStats{}; // por valor; começa zerado até o mapa definir os stats dos inimigos
    RunStats run{};
};
