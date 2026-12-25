#include "jogo_internal.h"
#include "game_rules.h"
#include "enemies.h"
#include "raymath.h"
#include <algorithm>
#include <cmath>
#include <vector>
#include <climits>
#include <limits>

// Escolhe o tipo e uma posição para um inimigo fora da zona imediata do jogador.
// Só cria a entidade quando a posição passa as verificações de limites e colisão.
static void SpawnEnemy(GameState& G){
    const float worldW = static_cast<float>(gMapaW) * gTileW;
    const float worldH = static_cast<float>(gMapaH) * gTileH;

    // Desbloqueia inimigos progressivamente, mantendo o Slime como inimigo mais comum.
    EnemyKind kind = EnemyKind::SLIME;
    const int tier = G.run.level / 5;
    const int roll = GetRandomValue(0, 99);

    if (tier >= 3) {
        if (roll < 20) kind = EnemyKind::SKELETON;
        else if (roll < 40) kind = EnemyKind::WITCH;
        else if (roll < 60) kind = EnemyKind::ZOMBIE;
    } else if (tier >= 2) {
        if (roll < 25) kind = EnemyKind::WITCH;
        else if (roll < 50) kind = EnemyKind::ZOMBIE;
    } else if (tier >= 1 && roll < 35) {
        kind = EnemyKind::ZOMBIE;
    }

    // Tenta várias posições; se não houver espaço livre, não cria o inimigo.
    const Vector2 player = PlayerCenter();
    for (int attempt = 0; attempt < 16; ++attempt) {
        const float angle = static_cast<float>(GetRandomValue(0, 628)) / 100.0f;
        const float distance = static_cast<float>(GetRandomValue(540, 700));
        Vector2 position = {
            player.x + std::cos(angle) * distance,
            player.y + std::sin(angle) * distance
        };
        position.x = Clamp(position.x, 16.0f, worldW - 16.0f);
        position.y = Clamp(position.y, 16.0f, worldH - 16.0f);

        if (Enemies_CanSpawnAt(kind, position, worldW, worldH, gColisores)) {
            Enemies_Spawn(kind, position, 1.0f + tier * 0.40f);
            return;
        }
    }
}

// Controla o ritmo e a quantidade de inimigos criados ao longo da partida.
// O nível aumenta a dificuldade e reduz o intervalo entre vagas.
void UpdateSpawning(GameState& G, float dt){
    gSpawnTimer -= dt;
    const int tier = G.run.level / 5;
    const float interval = std::max(0.16f, 0.85f - tier * 0.10f);
    if (gSpawnTimer > 0.0f || Enemies_Count() >= 250) return;
    const int amount = 1 + tier; // Cada patamar acrescenta mais inimigos a cada spawn.
    for (int i=0; i<amount; ++i) SpawnEnemy(G);
    gSpawnTimer = interval;
}

// Atualiza o ataque automático, desloca projéteis e deteta impactos em paredes ou inimigos.
// Os inimigos derrotados são convertidos em objetos de experiência.
void UpdateWeapon(GameState& G, float dt){
    if(G.selPlayer != CAVALEIRO){
        // A arma base aponta automaticamente para o inimigo mais próximo.
        gAttackTimer -= dt;
        const Vector2 player = PlayerCenter();
        if (gAttackTimer <= 0.0f){
            Vector2 target{};
            if (Enemies_GetNearest(player, 650.0f, target)){
                const int projectileCount = 1 + G.run.extraProjectiles;
                const Vector2 baseDirection = Vector2Normalize(Vector2Subtract(target, player));
                const float manaCost = G.selPlayer == MAGO ? 8.0f : 0.0f;
                if (TryConsumeMana(G.stats, manaCost)){
                    for (int i=0; i<projectileCount; ++i){
                        const float spread = (i - (projectileCount - 1) * 0.5f) * 0.18f;
                        const float c = std::cos(spread), s = std::sin(spread);
                        const Vector2 direction = { baseDirection.x*c - baseDirection.y*s, baseDirection.x*s + baseDirection.y*c };
                        gProjectiles.push_back({ player, Vector2Scale(direction, 460.0f), 18.0f * G.run.damageMultiplier, 1.4f });
                    }
                    gAttackTimer = 0.65f * G.run.attackCooldownMultiplier;
                }
            }
        }
    }

    std::vector<EnemyDrop> drops;
    for (Projectile& projectile : gProjectiles){
        const Vector2 previous = projectile.position;
        const Vector2 next = Vector2Add(previous, Vector2Scale(projectile.velocity, dt));
        projectile.life -= dt;
        if (projectile.life <= 0.0f) continue;

        // Amostra apenas a colisão com paredes; o impacto em inimigos é testado uma vez
        // através do segmento livre, evitando percorrer o vetor de inimigos por amostra.
        const float distance = Vector2Distance(previous, next);
        const int steps = std::max(1, (int)std::ceil(distance / 6.0f));
        bool collision = false;
        Vector2 freeEnd = previous;

        for (int step = 1; step <= steps; ++step){
            const float t = (float)step / (float)steps;
            const Vector2 sample = {
                previous.x + (next.x - previous.x) * t,
                previous.y + (next.y - previous.y) * t
            };
            if (ProjectileHitsWall(sample, 6.0f)){
                collision = true;
                break;
            }
            freeEnd = sample;
        }

        if (Enemies_HitSegment(previous, freeEnd, 9.0f, projectile.damage, drops, G)){
            projectile.life = 0.0f;
            collision = true;
        }
        if (collision) projectile.life = 0.0f;
        if (!collision) projectile.position = next;
    }
    gProjectiles.erase(std::remove_if(gProjectiles.begin(), gProjectiles.end(), [](const Projectile& projectile){
        return projectile.life <= 0.0f;
    }), gProjectiles.end());
    for (const EnemyDrop& drop : drops) AddXpGem(drop.position, drop.xp);
}

// Executa as habilidades desbloqueadas: lâminas orbitais, raio e nova.
// Também atualiza os temporizadores visuais e recolhe as recompensas dos inimigos atingidos.
void UpdateAbilities(GameState& G, float dt){
    // As três habilidades extras só funcionam depois de serem escolhidas numa carta.
    std::vector<EnemyDrop> drops;
    const Vector2 player = PlayerCenter();

    if (G.run.bladeLevel > 0){ // Lâminas que rodam à volta do jogador.
        gBladeTimer -= dt;
        if (gBladeTimer <= 0.0f){
            const int blades = std::min(6, 1 + G.run.bladeLevel);
            const float rotation = G.run.timeAlive * 3.5f;
            for (int i=0; i<blades; ++i){
                const float angle = rotation + i * 6.283185f / blades;
                const Vector2 blade = { player.x + std::cos(angle) * 58.0f, player.y + std::sin(angle) * 58.0f };
                Enemies_HitCircle(blade, 15.0f, 11.0f * G.run.bladeLevel * G.run.damageMultiplier, drops, G);
            }
            gBladeTimer = 0.38f;
        }
    }

    if (G.run.lightningLevel > 0){ // Raio que acerta o inimigo mais próximo.
        gLightningTimer -= dt;
        if (gLightningTimer <= 0.0f){
            if (Enemies_GetNearest(player, 700.0f, gLightningPosition)){
                Enemies_HitCircle(gLightningPosition, 30.0f, 28.0f * G.run.lightningLevel * G.run.damageMultiplier, drops, G);
                gLightningFlash = 0.16f;
            }
            gLightningTimer = std::max(0.45f, 2.2f - 0.10f * G.run.lightningLevel);
        }
    }

    if (G.run.novaLevel > 0){ // Explosão circular centrada no jogador.
        gNovaTimer -= dt;
        if (gNovaTimer <= 0.0f){
            Enemies_HitCircle(player, 105.0f + G.run.novaLevel * 8.0f, 19.0f * G.run.novaLevel * G.run.damageMultiplier, drops, G);
            gNovaFlash = 0.22f;
            gNovaTimer = std::max(0.8f, 4.5f - 0.18f * G.run.novaLevel);
        }
    }
    gLightningFlash = std::max(0.0f, gLightningFlash - dt);
    gNovaFlash = std::max(0.0f, gNovaFlash - dt);
    for (const EnemyDrop& drop : drops) AddXpGem(drop.position, drop.xp);
}

// Mantém um limite de 500 gemas; quando está cheio, agrega o XP à gema mais próxima.
void AddXpGem(Vector2 position, int value){
    if (value <= 0) return;
    if (gXpGems.size() < 500){
        gXpGems.push_back({position, value});
        return;
    }
    XpGem* nearest = nullptr;
    float bestDistance = std::numeric_limits<float>::max();
    for (XpGem& gem : gXpGems){
        const float distance = Vector2Distance(position, gem.position);
        if (distance < bestDistance){ bestDistance = distance; nearest = &gem; }
    }
    if (nearest) nearest->value = (value > INT_MAX - nearest->value) ? INT_MAX : nearest->value + value;
}

// Atrai as gemas de experiência quando o jogador está suficientemente perto.
// Ao recolher uma gema, adiciona o respetivo valor de XP e remove-a do mundo.
void UpdateExperience(GameState& G, float dt){
    // Gemas próximas são atraídas; ao tocar no jogador, dão experiência.
    const Vector2 player = PlayerCenter();
    for (XpGem& gem : gXpGems){
        Vector2 direction = Vector2Subtract(player, gem.position);
        const float distance = Vector2Length(direction);
        if (distance < G.run.pickupRadius && distance > 0.01f){
            gem.position = Vector2Add(gem.position, Vector2Scale(direction, 240.0f * dt / distance));
        }
    }
    for (size_t i=0; i<gXpGems.size(); ){
        if (Vector2Distance(gXpGems[i].position, player) < 14.0f){
            AddExperience(G, gXpGems[i].value);
            gXpGems.erase(gXpGems.begin() + i);
        } else ++i;
    }
}
