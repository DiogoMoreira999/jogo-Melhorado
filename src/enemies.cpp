#include "enemies.h"
#include "raymath.h"

#include <algorithm>
#include <cmath>
#include <vector>

// Estado do mundo pertencente ao módulo jogo.cpp, necessário para a perseguição e colisões.
extern Rectangle gHitbox;
extern Camera2D gCam;
extern std::vector<Rectangle> gColisores;
extern void ResolverEixo(Rectangle& r, float dx, float dy, const std::vector<Rectangle>& colisores);
bool gVerDebugColisores=false;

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

struct Enemy {
    Rectangle hit{};
    float hp = 25.0f;
    float speed = 40.0f;
    int damage = 5;
    int xp = 1;
    float touchTimer = 0.0f;
    bool faceLeft = false;
    Color tint = WHITE;
};

std::vector<Enemy> gEnemies;
Texture2D gSlimeTexture{};
float gAnimationTime = 0.0f;

bool Intersects(const Rectangle& a, const Rectangle& b) {
    return !(a.x + a.width <= b.x || b.x + b.width <= a.x ||
             a.y + a.height <= b.y || b.y + b.height <= a.y);
}

Vector2 Center(const Rectangle& r) {
    return { r.x + r.width * 0.5f, r.y + r.height * 0.5f };
}

// A textura do slime é carregada uma só vez e partilhada por todos os inimigos.
void Enemies_Load() {
    if (!gSlimeTexture.id) {
        gSlimeTexture = LoadTexture("assets/enemies/slime/WALK.png");
        if (gSlimeTexture.id) SetTextureFilter(gSlimeTexture, TEXTURE_FILTER_POINT);
    }
}

void Enemies_Spawn(EnemyKind kind, Vector2 pos, float difficulty) {
    // Limite de segurança: evita criar demasiados inimigos numa partida longa.
    if ((int)gEnemies.size() >= 260) return;
    const EnemyConfig& cfg = kConfigs[(int)kind];
    Enemy enemy;
    const float size = 24.0f * cfg.scale;
    enemy.hit = { pos.x - size * 0.5f, pos.y - size * 0.5f, size, size };
    enemy.hp = cfg.hp * difficulty;
    enemy.speed = cfg.speed * (1.0f + (difficulty - 1.0f) * 0.10f);
    enemy.damage = std::max(1, (int)std::round(cfg.damage * (1.0f + (difficulty - 1.0f) * 0.25f)));
    enemy.xp = cfg.xp;
    enemy.tint = cfg.tint;
    gEnemies.push_back(enemy);
}

void Enemies_Update(GameState& G, float dt) {

    if (IsKeyPressed(KEY_F1)) gVerDebugColisores = !gVerDebugColisores; // Liga/desliga debug

    gAnimationTime += dt;
    const Vector2 player = Center(gHitbox);
    for (Enemy& enemy : gEnemies) {
        const Vector2 here = Center(enemy.hit);
        Vector2 direction = Vector2Subtract(player, here);
        const float length = Vector2Length(direction);
        if (length > 0.01f) direction = Vector2Scale(direction, 1.0f / length);

        // Todos os inimigos caminham diretamente até ao jogador, no estilo Vampire Survivors.
        const Vector2 movement = Vector2Scale(direction, enemy.speed * dt);
        ResolverEixo(enemy.hit, movement.x, 0.0f, gColisores);
        ResolverEixo(enemy.hit, 0.0f, movement.y, gColisores);
        enemy.faceLeft = direction.x < 0.0f;

        enemy.touchTimer -= dt;
        if (Intersects(enemy.hit, gHitbox) && enemy.touchTimer <= 0.0f) {
            const int finalDamage = std::max(1, (int)std::round(enemy.damage * (1.0f - G.stats.armor)));
            G.stats.hp = std::max(0, G.stats.hp - finalDamage);
            enemy.touchTimer = 0.65f;
        }
    }
}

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

int Enemies_Count() { return (int)gEnemies.size(); }

void Enemies_Draw() {
    // A animação alterna entre os quatro frames do sprite WALK.png.
    const int frameCount = 4;
    const int frameWidth = gSlimeTexture.id ? gSlimeTexture.width / frameCount : 0;
    const int frame = (int)(gAnimationTime * 7.0f) % frameCount;
    for (const Enemy& enemy : gEnemies) {
        if (!gSlimeTexture.id) {
            DrawCircleV(Center(enemy.hit), enemy.hit.width * 0.5f, enemy.tint);
            continue;
        }
        Rectangle source = { (float)(frame * frameWidth), 0.0f, (float)frameWidth, (float)gSlimeTexture.height };
        if (enemy.faceLeft) { source.x += source.width; source.width = -source.width; }
        DrawTexturePro(gSlimeTexture, source,
            { enemy.hit.x - 6.0f, enemy.hit.y - 10.0f, enemy.hit.width + 12.0f, enemy.hit.height + 16.0f },
            { 0.0f, 0.0f }, 0.0f, enemy.tint);
    }

    if (gVerDebugColisores){
        for (const auto& c : gColisores)
            DrawRectangleLines((int)c.x,(int)c.y,(int)c.width,(int)c.height, RED);
        DrawRectangleLines((int)gHitbox.x,(int)gHitbox.y,(int)gHitbox.width,(int)gHitbox.height, GREEN);
    }

}

void Enemies_Unload() {
    gEnemies.clear();
    if (gSlimeTexture.id) UnloadTexture(gSlimeTexture);
    gSlimeTexture = {};
    gAnimationTime = 0.0f;
}
