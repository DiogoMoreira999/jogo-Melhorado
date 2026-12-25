#include "enemies.h"
#include "jogo_internal.h"
#include "game_rules.h"
#include "raymath.h"

#include <algorithm>
#include <cmath>
#include <vector>
#include <queue>
#include <limits>
#include <functional>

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

// Valores-base de cada inimigo: vida, velocidade, dano, XP, cor de recurso e escala.
const EnemyConfig kConfigs[] = {
    { 24.0f, 42.0f,  6, 1, LIME,       1.00f }, // Slime: fraco e equilibrado.
    { 52.0f, 58.0f, 10, 2, LIGHTGRAY,  1.12f }, // Esqueleto: rápido e resistente.
    { 70.0f, 35.0f,  8, 3, VIOLET,     1.08f }, // Bruxa: mais lenta e com dano moderado.
    {110.0f, 27.0f, 16, 4, DARKGREEN,  1.28f }, // Zombie: lento, resistente e perigoso.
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
    std::vector<Vector2> path;
    size_t nextWaypoint = 0;
    float pathTimer = 0.0f;
    int targetCellX = -1;
    int targetCellY = -1;
};

std::vector<Enemy> gEnemies;
// Uma textura por tipo, na mesma ordem do enum EnemyKind.
Texture2D gEnemyTextures[4]{};
float gAnimationTime = 0.0f;

// Testa a interseção entre dois retângulos alinhados aos eixos (AABB).
bool Intersects(const Rectangle& a, const Rectangle& b) {
    return AabbOverlaps(a.x, a.y, a.width, a.height,
                        b.x, b.y, b.width, b.height);
}

// Calcula o centro geométrico de um retângulo.
Vector2 Center(const Rectangle& r) {
    return { r.x + r.width * 0.5f, r.y + r.height * 0.5f };
}

// Calcula uma rota A* em grelha. Cada célula só é transitável se o hitbox inteiro couber.
static bool FindPath(const Enemy& enemy, Vector2 target, std::vector<Vector2>& result) {
    if (gMapaW <= 0 || gMapaH <= 0 || gTileW <= 0 || gTileH <= 0) return false;
    const int width = gMapaW, height = gMapaH;
    const int total = width * height;
    const Vector2 startCenter = Center(enemy.hit);
    const int startX = std::max(0, std::min(width - 1, (int)(startCenter.x / gTileW)));
    const int startY = std::max(0, std::min(height - 1, (int)(startCenter.y / gTileH)));
    const int goalX = std::max(0, std::min(width - 1, (int)(target.x / gTileW)));
    const int goalY = std::max(0, std::min(height - 1, (int)(target.y / gTileH)));
    const int start = startY * width + startX;
    const int goal = goalY * width + goalX;
    if (start == goal) return true;

    const auto walkable = [&](int x, int y) {
        if (x < 0 || y < 0 || x >= width || y >= height) return false;
        const float cx = (x + 0.5f) * gTileW;
        const float cy = (y + 0.5f) * gTileH;
        const Rectangle candidate{cx - enemy.hit.width * 0.5f,
                                  cy - enemy.hit.height * 0.5f,
                                  enemy.hit.width, enemy.hit.height};
        if (candidate.x < 0.0f || candidate.y < 0.0f ||
            candidate.x + candidate.width > width * gTileW ||
            candidate.y + candidate.height > height * gTileH) return false;
        if (Map_AreaCollides(candidate)) return false;
        return true;
    };

    std::vector<float> costs(total, std::numeric_limits<float>::infinity());
    std::vector<int> parent(total, -1);
    std::vector<bool> visited(total, false);
    using QueueEntry = std::pair<float, int>;
    std::priority_queue<QueueEntry, std::vector<QueueEntry>, std::greater<QueueEntry>> open;
    costs[start] = 0.0f;
    open.push({0.0f, start});
    const int dx[4] = {1, -1, 0, 0};
    const int dy[4] = {0, 0, 1, -1};

    while (!open.empty()) {
        const int current = open.top().second;
        open.pop();
        if (visited[current]) continue;
        visited[current] = true;
        if (current == goal) break;
        const int x = current % width, y = current / width;
        for (int d = 0; d < 4; ++d) {
            const int nx = x + dx[d], ny = y + dy[d];
            if (!walkable(nx, ny)) continue;

            // Verifica também o corredor entre centros: um obstáculo estreito não pode ficar
            // escondido entre duas células individualmente transitáveis.
            const float fromX = (x + 0.5f) * gTileW;
            const float fromY = (y + 0.5f) * gTileH;
            const float toX = (nx + 0.5f) * gTileW;
            const float toY = (ny + 0.5f) * gTileH;
            const Rectangle swept{
                std::min(fromX, toX) - enemy.hit.width * 0.5f,
                std::min(fromY, toY) - enemy.hit.height * 0.5f,
                enemy.hit.width + std::fabs(toX - fromX),
                enemy.hit.height + std::fabs(toY - fromY)
            };
            if (Map_AreaCollides(swept)) continue;

            const int next = ny * width + nx;
            const float candidateCost = costs[current] + 1.0f;
            if (candidateCost >= costs[next]) continue;
            costs[next] = candidateCost;
            parent[next] = current;
            const float heuristic = (float)(std::abs(goalX - nx) + std::abs(goalY - ny));
            open.push({candidateCost + heuristic, next});
        }
    }

    if (parent[goal] == -1) return false;
    std::vector<Vector2> reversed;
    for (int cell = goal; cell != start; cell = parent[cell]) {
        const int x = cell % width, y = cell / width;
        reversed.push_back({(x + 0.5f) * gTileW, (y + 0.5f) * gTileH});
    }
    result.assign(reversed.rbegin(), reversed.rend());
    return !result.empty();
}

void Enemies_Load() {
    // Cada inimigo carrega o seu próprio ficheiro; uma falha não impede os restantes.
    const char* paths[] = {
        "assets/enemies/slime/WALK.png",
        "assets/enemies/skeleton/skeleton.png",
        "assets/enemies/witch/witch.png",
        "assets/enemies/zombie/zombie.png"
    };

    for (int i = 0; i < 4; ++i) {
        if (!gEnemyTextures[i].id) {
            gEnemyTextures[i] = LoadTexture(paths[i]);
            if (gEnemyTextures[i].id)
                SetTextureFilter(gEnemyTextures[i], TEXTURE_FILTER_POINT);
        }
    }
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
    enemy.pathTimer = static_cast<float>(GetRandomValue(0, 60)) / 100.0f; // Distribui o custo das pesquisas entre frames.
    gEnemies.push_back(enemy);
}

// Atualiza perseguição, colisões com obstáculos e dano de contacto de cada inimigo.
void Enemies_Update(GameState& G, float dt) {
    gAnimationTime += dt;
    const Vector2 player = Center(gHitbox);
    for (Enemy& enemy : gEnemies) {
        const Vector2 here = Center(enemy.hit);
        const int targetX = (int)(player.x / std::max(1, gTileW));
        const int targetY = (int)(player.y / std::max(1, gTileH));
        enemy.pathTimer -= dt;
        // Recalcula a rota periodicamente ou quando o jogador muda de célula.
        if (enemy.pathTimer <= 0.0f || targetX != enemy.targetCellX || targetY != enemy.targetCellY) {
            enemy.path.clear();
            enemy.nextWaypoint = 0;
            FindPath(enemy, player, enemy.path);
            enemy.targetCellX = targetX;
            enemy.targetCellY = targetY;
            enemy.pathTimer = 0.55f;
        }

        Vector2 destination = player;
        if (!enemy.path.empty()) {
            while (enemy.nextWaypoint < enemy.path.size() &&
                   Vector2Distance(here, enemy.path[enemy.nextWaypoint]) < 7.0f)
                ++enemy.nextWaypoint;
            if (enemy.nextWaypoint < enemy.path.size())
                destination = enemy.path[enemy.nextWaypoint];
        }
        Vector2 direction = Vector2Subtract(destination, here);
        const float length = Vector2Length(direction);
        if (length > 0.01f) direction = Vector2Scale(direction, 1.0f / length);

        // A rota A* contorna obstáculos; a resolução AABB continua a impedir atravessamentos.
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
    bool killedEnemy = false;
    for (Enemy& enemy : gEnemies) {
        if (enemy.hp <= 0.0f) continue;
        const float hitRadius = radius + enemy.hit.width * 0.45f;
        if (Vector2Distance(center, Center(enemy.hit)) <= hitRadius) {
            hitSomething = true;
            // A morte só é registada na transição de vida positiva para zero.
            if (ApplyDamageToHealth(enemy.hp, damage)) {
                drops.push_back({ Center(enemy.hit), enemy.xp });
                ++G.run.kills;
                killedEnemy = true;
            }
        }
    }
    // Só compacta o vetor quando houve uma morte, não em cada amostra sem impacto.
    if (killedEnemy) gEnemies.erase(std::remove_if(gEnemies.begin(), gEnemies.end(), [](const Enemy& enemy) {
        return enemy.hp <= 0.0f;
    }), gEnemies.end());
    return hitSomething;
}

// Deteta interseção entre o segmento percorrido por um projétil e os hitboxes inimigos.
bool Enemies_HitSegment(Vector2 start, Vector2 end, float radius, float damage,
                        std::vector<EnemyDrop>& drops, GameState& G){
    const Vector2 segment = Vector2Subtract(end, start);
    const float lengthSquared = Vector2DotProduct(segment, segment);
    float firstImpactT = 2.0f;

    // Descobre o primeiro ponto de impacto ao longo do segmento.
    for (const Enemy& enemy : gEnemies){
        if (enemy.hp <= 0.0f) continue;
        const Vector2 center = Center(enemy.hit);
        float t = 0.0f;
        if (lengthSquared > 0.0001f)
            t = Clamp(Vector2DotProduct(Vector2Subtract(center, start), segment) / lengthSquared, 0.0f, 1.0f);
        const Vector2 closest = Vector2Add(start, Vector2Scale(segment, t));
        const float hitRadius = radius + enemy.hit.width * 0.45f;
        if (Vector2Distance(closest, center) <= hitRadius)
            firstImpactT = std::min(firstImpactT, t);
    }
    if (firstImpactT > 1.0f) return false;

    // O projétil pára no primeiro impacto; só afeta inimigos agrupados nesse ponto.
    const Vector2 impact = Vector2Add(start, Vector2Scale(segment, firstImpactT));
    bool killedEnemy = false;
    for (Enemy& enemy : gEnemies){
        if (enemy.hp <= 0.0f) continue;
        const Vector2 center = Center(enemy.hit);
        const float hitRadius = radius + enemy.hit.width * 0.45f;
        if (Vector2Distance(impact, center) <= hitRadius &&
            ApplyDamageToHealth(enemy.hp, damage)){
            drops.push_back({center, enemy.xp});
            ++G.run.kills;
            killedEnemy = true;
        }
    }
    if (killedEnemy) gEnemies.erase(std::remove_if(gEnemies.begin(), gEnemies.end(),
        [](const Enemy& enemy){ return enemy.hp <= 0.0f; }), gEnemies.end());
    return true;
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

// Desenha cada inimigo com a sua própria textura.
void Enemies_Draw() {
    for (const Enemy& enemy : gEnemies) {
        const int textureIndex = static_cast<int>(enemy.kind);
        if (textureIndex < 0 || textureIndex >= 4) continue;

        const Texture2D texture = gEnemyTextures[textureIndex];
        const Vector2 center = Center(enemy.hit);

        // Se o ficheiro não carregar, mantém uma representação simples em vez de ocultar o inimigo.
        if (!texture.id || texture.width <= 0 || texture.height <= 0) {
            DrawCircleV(center, enemy.hit.width * 0.5f, enemy.tint);
            continue;
        }

        // Só o Slime usa WALK.png, que contém quatro frames na horizontal.
        Rectangle source = { 0.0f, 0.0f, (float)texture.width, (float)texture.height };
        if (enemy.kind == EnemyKind::SLIME) {
            const int frameCount = 4;
            const int frameWidth = texture.width / frameCount;
            if (frameWidth > 0) {
                const int frame = static_cast<int>(gAnimationTime * 7.0f) % frameCount;
                source = { (float)(frame * frameWidth), 0.0f,
                           (float)frameWidth, (float)texture.height };
            }
        }

        // Espelha horizontalmente a imagem quando o inimigo se desloca para a esquerda.
        if (enemy.faceLeft) {
            source.x += source.width;
            source.width = -source.width;
        }

        // Ajusta a imagem ao hitbox sem deformar a proporção original do sprite.
        const float maxWidth = enemy.hit.width + 12.0f;
        const float maxHeight = enemy.hit.height + 16.0f;
        const float scale = std::min(maxWidth / std::fabs(source.width), maxHeight / source.height);
        const float drawWidth = source.width * scale;
        const float drawHeight = source.height * scale;
        const Rectangle destination = {
            center.x - drawWidth * 0.5f,
            center.y - drawHeight * 0.5f,
            drawWidth,
            drawHeight
        };

        // Usa branco para preservar as cores originais de cada sprite.
        DrawTexturePro(texture, source, destination, { 0.0f, 0.0f }, 0.0f, WHITE);
    }
}

// Remove todas as entidades e reinicia o estado do módulo.
void Enemies_Unload() {
    gEnemies.clear();
    // Liberta todas as texturas carregadas, incluindo as que foram carregadas parcialmente.
    for (Texture2D& texture : gEnemyTextures) {
        if (texture.id) UnloadTexture(texture);
        texture = {};
    }
    gAnimationTime = 0.0f;
}
