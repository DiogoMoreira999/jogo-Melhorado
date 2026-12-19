#include "enemies.h"
#include "raymath.h"

#include <algorithm>
#include <cmath>
#include <vector>
#include <queue>
#include <limits>

// Estado do mundo pertencente ao módulo jogo.cpp, necessário para a perseguição e colisões.
extern Rectangle gHitbox;
extern Camera2D gCam;
extern std::vector<Rectangle> gColisores;
extern int gMapaW, gMapaH, gTileW, gTileH;
extern void ResolverEixo(Rectangle& r, float dx, float dy, const std::vector<Rectangle>& colisores);

struct EnemyConfig {
    float hp;
    float speed;
    int damage;
    int xp;
    Color tint;
    float scale;
};

// Valores-base por tipo. Enquanto não existirem outros sprites, as cores distinguem os tipos.
const EnemyConfig kConfigs[] = {
    { 24.0f, 42.0f,  6, 1, WHITE,     1.00f },
    { 52.0f, 58.0f, 10, 2, LIME,      1.12f },
    {110.0f, 32.0f, 16, 4, LIGHTGRAY, 1.28f },
};

// Obtém a configuração correspondente ao tipo de inimigo.
// Devolve false quando o enum não corresponde a nenhum tipo conhecido.
static bool GetEnemyConfig(EnemyKind kind, const EnemyConfig*& config) {
    const int index = static_cast<int>(kind);
    if (index < 0 || index >= static_cast<int>(sizeof(kConfigs) / sizeof(kConfigs[0])))
        return false;
    config = &kConfigs[index];
    return true;
}

struct Enemy {
    Rectangle hit{};
    float hp = 25.0f;
    float speed = 40.0f;
    int damage = 5;
    int xp = 1;
    float touchTimer = 0.0f;
    bool faceLeft = false;
    Color tint = WHITE;
    EnemyKind kind = EnemyKind::SLIME;
};

std::vector<Enemy> gEnemies;
Texture2D gSlimeTexture{};
float gAnimationTime = 0.0f;

// Testa a interseção entre dois retângulos alinhados aos eixos (AABB).
bool Intersects(const Rectangle& a, const Rectangle& b) {
    return !(a.x + a.width <= b.x || b.x + b.width <= a.x ||
             a.y + a.height <= b.y || b.y + b.height <= a.y);
}

// Calcula o centro geométrico de um retângulo.
Vector2 Center(const Rectangle& r) {
    return { r.x + r.width * 0.5f, r.y + r.height * 0.5f };
}

// A textura do slime é carregada uma só vez e partilhada por todos os inimigos.
// Carrega a textura partilhada pelos inimigos; evita carregar a mesma imagem várias vezes.
void Enemies_Load() {
    // Os inimigos usam formas vetoriais distintas; não dependem de sprites externos.
}

// Verifica se o hitbox do inimigo cabe dentro do mapa e não intersecta obstáculos.
// Esta validação é feita antes de criar a entidade.
bool Enemies_CanSpawnAt(EnemyKind kind, Vector2 center, float worldW, float worldH,
                        const std::vector<Rectangle>& colliders) {
    const EnemyConfig* config = nullptr;
    if (!GetEnemyConfig(kind, config) ||
        !std::isfinite(center.x) || !std::isfinite(center.y) ||
        !std::isfinite(worldW) || !std::isfinite(worldH) ||
        worldW <= 0.0f || worldH <= 0.0f) {
        return false;
    }

    const float size = 24.0f * config->scale;
    const Rectangle candidate{center.x - size * 0.5f, center.y - size * 0.5f, size, size};
    if (candidate.x < 0.0f || candidate.y < 0.0f ||
        candidate.x + candidate.width > worldW ||
        candidate.y + candidate.height > worldH) {
        return false;
    }

    for (const Rectangle& collider : colliders) {
        if (Intersects(candidate, collider)) return false;
    }
    return true;
}

// Cria um inimigo com atributos base ajustados à dificuldade atual.
void Enemies_Spawn(EnemyKind kind, Vector2 pos, float difficulty) {
    // Limites de segurança: evita estados inválidos e excesso de entidades.
    if (static_cast<int>(gEnemies.size()) >= 260 ||
        !std::isfinite(difficulty) || difficulty <= 0.0f) return;
    const EnemyConfig* config = nullptr;
    if (!GetEnemyConfig(kind, config)) return;

    const EnemyConfig& cfg = *config;
    Enemy enemy;
    const float size = 24.0f * cfg.scale;
    enemy.hit = { pos.x - size * 0.5f, pos.y - size * 0.5f, size, size };
    enemy.hp = cfg.hp * difficulty;
    enemy.speed = cfg.speed * (1.0f + (difficulty - 1.0f) * 0.10f);
    enemy.damage = std::max(1, (int)std::round(cfg.damage * (1.0f + (difficulty - 1.0f) * 0.25f)));
    enemy.xp = cfg.xp;
    enemy.tint = cfg.tint;
    enemy.kind = kind;
    gEnemies.push_back(enemy);
}

// Atualiza perseguição, colisões com obstáculos e dano de contacto de cada inimigo.
void Enemies_Update(GameState& G, float dt) {
    gAnimationTime += dt;
    const Vector2 player = Center(gHitbox);
    for (Enemy& enemy : gEnemies) {
        const Vector2 here = Center(enemy.hit);
        Vector2 direction = Vector2Subtract(player, here);
        const float length = Vector2Length(direction);
        if (length > 0.01f) direction = Vector2Scale(direction, 1.0f / length);

        // Todos os inimigos caminham diretamente até ao jogador, mas não atravessam paredes.
        const Vector2 movement = Vector2Scale(direction, enemy.speed * dt);
        ResolverEixo(enemy.hit, movement.x, 0.0f, gColisores);
        ResolverEixo(enemy.hit, 0.0f, movement.y, gColisores);

        // Mantém o hitbox inteiro dentro do mapa, inclusive junto às quatro margens.
        const float worldW = static_cast<float>(gMapaW) * gTileW;
        const float worldH = static_cast<float>(gMapaH) * gTileH;
        if (worldW > 0.0f && worldH > 0.0f){
            enemy.hit.x = Clamp(enemy.hit.x, 0.0f, std::max(0.0f, worldW - enemy.hit.width));
            enemy.hit.y = Clamp(enemy.hit.y, 0.0f, std::max(0.0f, worldH - enemy.hit.height));
        }
        enemy.faceLeft = direction.x < 0.0f;

        enemy.touchTimer -= dt;
        if (Intersects(enemy.hit, gHitbox) && enemy.touchTimer <= 0.0f) {
            const int finalDamage = std::max(1, (int)std::round(enemy.damage * (1.0f - G.stats.armor)));
            G.stats.hp = std::max(0, G.stats.hp - finalDamage);
            enemy.touchTimer = 0.65f;
        }
    }
}

// Aplica dano a todos os inimigos dentro de uma área circular.
// Quando um inimigo morre, regista XP e contabiliza a eliminação.
bool Enemies_HitCircle(Vector2 center, float radius, float damage, std::vector<EnemyDrop>& drops, GameState& G) {
    bool hitSomething = false;
    for (Enemy& enemy : gEnemies) {
        if (enemy.hp <= 0.0f) continue;
        const float hitRadius = radius + enemy.hit.width * 0.45f;
        if (Vector2Distance(center, Center(enemy.hit)) <= hitRadius) {
            enemy.hp -= damage;
            hitSomething = true;
        }
        // Ao morrer, o inimigo deixa XP e aumenta o contador de mortes da partida.
        if (enemy.hp <= 0.0f) {
            drops.push_back({ Center(enemy.hit), enemy.xp });
            ++G.run.kills;
        }
    }
    gEnemies.erase(std::remove_if(gEnemies.begin(), gEnemies.end(), [](const Enemy& enemy) {
        return enemy.hp <= 0.0f;
    }), gEnemies.end());
    return hitSomething;
}

// Procura o inimigo vivo mais próximo dentro da distância máxima indicada.
bool Enemies_GetNearest(Vector2 from, float maxDistance, Vector2& target) {
    float best = maxDistance;
    bool found = false;
    for (const Enemy& enemy : gEnemies) {
        const float distance = Vector2Distance(from, Center(enemy.hit));
        if (distance < best) {
            best = distance;
            target = Center(enemy.hit);
            found = true;
        }
    }
    return found;
}

// Devolve o número atual de inimigos existentes no mundo.
int Enemies_Count() { return (int)gEnemies.size(); }

// Desenha cada tipo com uma silhueta própria, distinguível mesmo sem depender da cor.
void Enemies_Draw() {
    for (const Enemy& enemy : gEnemies) {
        const Vector2 c = Center(enemy.hit);
        const float half = enemy.hit.width * 0.5f;
        switch (enemy.kind) {
            case EnemyKind::SLIME:
                DrawEllipse((int)c.x, (int)(c.y + 2.0f), (int)half, (int)(half * 0.72f), enemy.tint);
                DrawCircle((int)(c.x - 4), (int)(c.y - 2), 2.0f, BLACK);
                DrawCircle((int)(c.x + 4), (int)(c.y - 2), 2.0f, BLACK);
                break;
            case EnemyKind::GOBLIN:
                DrawRectangle((int)(c.x - half * 0.65f), (int)(c.y - half * 0.65f),
                              (int)(half * 1.3f), (int)(half * 1.3f), enemy.tint);
                DrawTriangle({c.x - half, c.y - half * 0.4f},
                             {c.x - half * 0.45f, c.y - half * 1.25f},
                             {c.x - half * 0.1f, c.y - half * 0.45f}, enemy.tint);
                DrawTriangle({c.x + half, c.y - half * 0.4f},
                             {c.x + half * 0.45f, c.y - half * 1.25f},
                             {c.x + half * 0.1f, c.y - half * 0.45f}, enemy.tint);
                DrawCircle((int)(c.x - 4), (int)(c.y - 2), 2.0f, BLACK);
                DrawCircle((int)(c.x + 4), (int)(c.y - 2), 2.0f, BLACK);
                break;
            case EnemyKind::SKELETON:
                DrawCircleLines((int)c.x, (int)(c.y - half * 0.25f), half * 0.48f, enemy.tint);
                DrawCircle((int)(c.x - 4), (int)(c.y - half * 0.3f), 2.5f, enemy.tint);
                DrawCircle((int)(c.x + 4), (int)(c.y - half * 0.3f), 2.5f, enemy.tint);
                DrawLineEx({c.x, c.y + 1.0f}, {c.x, c.y + half}, 3.0f, enemy.tint);
                DrawLineEx({c.x - half * 0.55f, c.y + half * 0.25f},
                           {c.x + half * 0.55f, c.y + half * 0.25f}, 3.0f, enemy.tint);
                break;
        }
    }
}

// Remove todas as entidades e liberta a textura partilhada do módulo.
void Enemies_Unload() {
    gEnemies.clear();
    gAnimationTime = 0.0f;
}
