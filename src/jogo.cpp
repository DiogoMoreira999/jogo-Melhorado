// src/jogo.cpp
#include "jogo.h"
#include "enemies.h"

#include "raylib.h"
#include "raymath.h"    // Clamp, Vector2Length, etc.
#include "json.hpp"     // nlohmann::json (single-header)

#include <fstream>
#include <vector>
#include <algorithm>
#include <string>
#include <cmath>

using nlohmann::json;
using namespace std;

static void DrawBar(int x,int y,int w,int h,float pct, Color fill){
    DrawRectangleLines(x, y, w, h, RAYWHITE);
    float pctClamped = Clamp(pct, 0.0f, 1.0f);
    int ww = (int)roundf(w * pctClamped);
    if (ww > 2) DrawRectangle(x+1, y+1, ww-2, h-2, fill);
}

//------------------ CONFIG sprites ------------------
struct SpriteSetCfg {
    const char* baseDir; // Diretório dos sprites da personagem.
    int idleCols, walkCols, runCols, attackCols;
    float idleFps, walkFps, runFps, attackFps;
    float escala;
};

static const SpriteSetCfg gSpriteSets[] = {
    { "assets/players/cavaleiro/",  14, 8, 8, 8, 6.0f, 10.0f, 12.0f, 12.0f, 1.0f },
    { "assets/players/Mago/", 14, 8, 9, 1, 6.0f, 10.0f, 12.0f, 0.0f, 0.4f },
};

//------------------ Helpers gerais ------------------
static std::string LerFicheiroTexto(const char* caminho){
    std::ifstream f(caminho);
    return std::string((std::istreambuf_iterator<char>(f)), {});
}

static Vector2 CalcularDeslocamento(float velPxSeg, float dt){
    Vector2 d{0,0};
    if (IsKeyDown(KEY_RIGHT) || IsKeyDown(KEY_D)) d.x += 1;
    if (IsKeyDown(KEY_LEFT ) || IsKeyDown(KEY_A)) d.x -= 1;
    if (IsKeyDown(KEY_DOWN ) || IsKeyDown(KEY_S)) d.y += 1;
    if (IsKeyDown(KEY_UP   ) || IsKeyDown(KEY_W)) d.y -= 1;

    if (d.x!=0 || d.y!=0){
        const float inv = 1.0f / sqrtf(d.x*d.x + d.y*d.y);
        d.x*=inv; d.y*=inv;
    }

    d.x *= velPxSeg * dt;
    d.y *= velPxSeg * dt;
    return d;
}

static void DesenharLayerTiles(Texture2D atlas, int firstgid, int colunasAtlas,int tileW, int tileH, int mapaW, int mapaH, const json& layer){
    const auto& data = layer["data"];
    for (int y=0; y<mapaH; ++y){
        for (int x=0; x<mapaW; ++x){
            int gid = data[y*mapaW + x].get<int>();
            if (gid==0) continue;
            const int idx = gid - firstgid;
            const int sx  = (idx % colunasAtlas) * tileW;
            const int sy  = (idx / colunasAtlas) * tileH;
            DrawTextureRec(atlas,
                Rectangle{ (float)sx, (float)sy, (float)tileW, (float)tileH },
                Vector2  { (float)(x*tileW), (float)(y*tileH) },
                WHITE);
        }
    }
}

//------------------ Colisão AABB ------------------
static inline bool IntersetaAABB(const Rectangle& a, const Rectangle& b){
    return !(a.x + a.width  <= b.x ||
             b.x + b.width  <= a.x ||
             a.y + a.height <= b.y ||
             b.y + b.height <= a.y);
}

void ResolverEixo(Rectangle& r, float dx, float dy, const std::vector<Rectangle>& colisores){
    r.x += dx;
    for (const auto& c : colisores){
        if (IntersetaAABB(r, c)){
            if (dx>0) r.x = c.x - r.width;
            else if (dx<0) r.x = c.x + c.width;
        }
    }
    r.y += dy;
    for (const auto& c : colisores){
        if (IntersetaAABB(r, c)){
            if (dy>0) r.y = c.y - r.height;
            else if (dy<0) r.y = c.y + c.height;
        }
    }
}

//------------------ Hitbox helper ------------------
static inline Rectangle RectCentrado(float cx, float cy, float w, float h){
    return Rectangle{ cx - w*0.5f, cy - h*0.5f, w, h };
}

//------------------ Animação (tiras) ------------------
struct TiraAnim {
    Texture2D tex{};
    int colunas=1;
    int frameW=0, frameH=0;
    int frameAtual=0;
    float tempo=0.0f;
    float durFrame=0.1f;

    void Carregar(const char* caminho, int COLUNAS, float fps){
        tex = LoadTexture(caminho);
        if (!tex.id) {
            TraceLog(LOG_ERROR, "Falha ao carregar sprite: %s", caminho);
            return;
        }
        SetTextureFilter(tex, TEXTURE_FILTER_POINT);
        colunas = COLUNAS;
        frameW  = tex.width  / colunas;
        frameH  = tex.height;
        durFrame = (fps>0.0f) ? 1.0f/fps : 999999.0f;
        frameAtual=0; tempo=0.0f;
    }
    bool Atualizar(float dt, bool tocar, bool repetir=true){
        if (!tocar || durFrame>=999999.0f){ frameAtual=0; tempo=0.0f; return false; }
        tempo += dt;
        while (tempo>=durFrame){
            tempo-=durFrame;
            if (frameAtual + 1 < colunas) ++frameAtual;
            else if (repetir) frameAtual=0;
            else return true;
        }
        return false;
    }
    Rectangle ObterSrc(bool inverterX=false) const {
        Rectangle r{ (float)(frameAtual*frameW), 0, (float)frameW, (float)frameH };
        if (inverterX){ r.width = -r.width; r.x += frameW; }
        return r;
    }
    void Libertar(){ if (tex.id) UnloadTexture(tex); tex.id = 0; }
};

struct AnimadorJogador {
    TiraAnim idle, walk, run, attack, hurt;
    enum Estado { IDLE, WALK, RUN, ATTACK, HURT } estado = IDLE;
    bool inverterX=false;
    float escala = 1.0f;
    bool ataqueEmCurso=false;
    bool danoEmCurso=false;

    int FrameW() const { return idle.frameW ? idle.frameW : (walk.frameW ? walk.frameW : (run.frameW ? run.frameW : attack.frameW)); }
    int FrameH() const { return idle.frameH ? idle.frameH : (walk.frameH ? walk.frameH : (run.frameH ? run.frameH : attack.frameH)); }

    void Atualizar(float dt, Vector2 velPxFrame, bool isRunning){
        if (velPxFrame.x != 0) inverterX = (velPxFrame.x < 0);

        bool aMover = (velPxFrame.x != 0.0f || velPxFrame.y != 0.0f);

        const Estado movimento = !aMover ? IDLE : isRunning ? RUN : WALK;
        if (danoEmCurso){
            estado = HURT;
            if (hurt.Atualizar(dt, true, false)) danoEmCurso = false;
        } else {
            if (IsKeyPressed(KEY_SPACE) && attack.tex.id){
                ataqueEmCurso = true;
                attack.frameAtual = 0;
                attack.tempo = 0.0f;
            }
            estado = ataqueEmCurso ? ATTACK : movimento;
            if (ataqueEmCurso && attack.Atualizar(dt, true, false)) ataqueEmCurso = false;
        }

        idle.Atualizar(dt, estado==IDLE);
        walk.Atualizar(dt, estado==WALK);
        run .Atualizar(dt, estado==RUN );
    }
    void IniciarHurt(){
        if (!hurt.tex.id) return;
        danoEmCurso = true;
        hurt.frameAtual = 0;
        hurt.tempo = 0.0f;
    }
    void DesenharNoCentroDoHitbox(const Rectangle& hit) const {
        const TiraAnim* a = (estado==HURT) ? &hurt : (estado==ATTACK) ? &attack : (estado==RUN) ? &run : (estado==WALK) ? &walk : &idle;
        const float drawW = a->frameW * escala;
        const float drawH = a->frameH * escala;
        const float drawX = hit.x + (hit.width - drawW) * 0.5f;
        const float drawY = hit.y + (hit.height - drawH) * 0.8f;
        DrawTexturePro(a->tex, a->ObterSrc(inverterX),
                    Rectangle{ drawX, drawY, drawW, drawH },
                    Vector2{0,0}, 0.0f, WHITE);
    }
    void Libertar(){ idle.Libertar(); walk.Libertar(); run.Libertar(); attack.Libertar(); hurt.Libertar(); ataqueEmCurso=false; danoEmCurso=false; }
};

//------------------ Estado privado (globais ao módulo) ------------------
// Mapa/Tiled
json gMapa;
Texture2D gAtlas{};
int gMapaW=0, gMapaH=0, gTileW=0, gTileH=0, gFirstGid=1, gAtlasCols=1;

json gLayerGround, gLayerDecor, gLayerOver;
std::vector<Rectangle> gColisores;

// Jogador & câmara
Rectangle gHitbox{};
float gVelPxSeg = 140.0f;
AnimadorJogador gAnim;
Camera2D gCam{};
bool gVerDebugColisores=false;

struct Projectile {
    // Projétil criado pela arma automática básica do jogador.
    Vector2 position;
    Vector2 velocity;
    float damage;
    float life;
};

struct XpGem {
    // Gema deixada por inimigos mortos; aproxima-se do jogador dentro do raio de recolha.
    Vector2 position;
    int value;
};

// Estado temporário da partida, apagado sempre que Jogo_Init/Jogo_Unload é chamado.
std::vector<Projectile> gProjectiles;
std::vector<XpGem> gXpGems;
float gSpawnTimer = 0.0f;
float gAttackTimer = 0.0f;
float gBladeTimer = 0.0f;
float gLightningTimer = 0.0f;
float gNovaTimer = 0.0f;
float gLightningFlash = 0.0f;
float gNovaFlash = 0.0f;
Vector2 gLightningPosition{};

static Vector2 PlayerCenter(){
    // A maioria das distâncias e ataques usa o centro do jogador, não o canto do hitbox.
    return { gHitbox.x + gHitbox.width * 0.5f, gHitbox.y + gHitbox.height * 0.5f };
}

static const char* UpgradeName(UpgradeType upgrade){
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

static const char* RarityName(Rarity rarity){
    static const char* names[] = { "COMUM", "INCOMUM", "RARO", "SUPER RARO", "LENDARIO" };
    return names[rarity];
}

static Color RarityColor(Rarity rarity){
    static const Color colors[] = { LIGHTGRAY, LIME, SKYBLUE, VIOLET, GOLD };
    return colors[rarity];
}

static float RarityPower(Rarity rarity){
    // Uma carta de raridade maior dá um efeito mais forte à mesma melhoria.
    static const float power[] = { 1.0f, 1.35f, 1.75f, 2.25f, 3.0f };
    return power[rarity];
}

static Rarity RollRarity(){
    // Probabilidades: 50% comum, 27% incomum, 14% raro, 7% super raro e 2% lendário.
    const int roll = GetRandomValue(1, 100);
    if (roll <= 50) return COMMON;
    if (roll <= 77) return UNCOMMON;
    if (roll <= 91) return RARE;
    if (roll <= 98) return SUPER_RARE;
    return LEGENDARY;
}

static void GenerateUpgradeOffers(GameState& G){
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

static void ApplyUpgrade(GameState& G, UpgradeType upgrade, Rarity rarity){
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

static void AddExperience(GameState& G, int amount){
    G.run.xp += amount;
    if (G.run.xp >= G.run.xpToNextLevel){
        G.run.xp -= G.run.xpToNextLevel;
        ++G.run.level;
        // Arredondar para cima a múltiplos de cinco garante que o requisito acaba em 0 ou 5.
        G.run.xpToNextLevel = ((int)std::ceil((G.run.xpToNextLevel * 1.28f + 4.0f) / 5.0f)) * 5;
        G.run.choosingUpgrade = true;
        GenerateUpgradeOffers(G);
    }
}

static void SpawnEnemy(GameState& G){
    // O inimigo nasce num anel fora da vista do jogador para não aparecer em cima dele.
    const float worldW = (float)gMapaW * gTileW;
    const float worldH = (float)gMapaH * gTileH;
    const Vector2 player = PlayerCenter();
    const float angle = (float)GetRandomValue(0, 628) / 100.0f;
    const float distance = (float)GetRandomValue(540, 700);
    Vector2 position = { player.x + std::cos(angle) * distance, player.y + std::sin(angle) * distance };
    position.x = Clamp(position.x, 16.0f, worldW - 16.0f);
    position.y = Clamp(position.y, 16.0f, worldH - 16.0f);

    EnemyKind kind = EnemyKind::SLIME;
    // A dificuldade aumenta exatamente nos níveis 5, 10, 15, etc.
    const int tier = G.run.level / 5;
    if (tier >= 3 && GetRandomValue(0, 99) < 20) kind = EnemyKind::SKELETON;
    else if (tier >= 1 && GetRandomValue(0, 99) < 35) kind = EnemyKind::GOBLIN;
    Enemies_Spawn(kind, position, 1.0f + tier * 0.40f);
}

static void UpdateSpawning(GameState& G, float dt){
    gSpawnTimer -= dt;
    const int tier = G.run.level / 5;
    const float interval = std::max(0.16f, 0.85f - tier * 0.10f);
    if (gSpawnTimer > 0.0f || Enemies_Count() >= 250) return;
    const int amount = 1 + tier; // Cada patamar acrescenta mais inimigos a cada spawn.
    for (int i=0; i<amount; ++i) SpawnEnemy(G);
    gSpawnTimer = interval;
}

static void UpdateWeapon(GameState& G, float dt){
    if(G.selPlayer != CAVALEIRO){
        // A arma base aponta automaticamente para o inimigo mais próximo.
        gAttackTimer -= dt;
        const Vector2 player = PlayerCenter();
        if (gAttackTimer <= 0.0f){
            Vector2 target{};
            if (Enemies_GetNearest(player, 650.0f, target)){
                const int projectileCount = 1 + G.run.extraProjectiles;
                const Vector2 baseDirection = Vector2Normalize(Vector2Subtract(target, player));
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

    std::vector<EnemyDrop> drops;
    for (Projectile& projectile : gProjectiles){
        const Vector2 previous = projectile.position;
        const Vector2 next = Vector2Add(previous, Vector2Scale(projectile.velocity, dt));
        projectile.life -= dt;
        if (projectile.life <= 0.0f) continue;

        // Percorre o trajeto em pequenos passos para não atravessar paredes/inimigos num frame.
        const float distance = Vector2Distance(previous, next);
        const int steps = std::max(1, (int)std::ceil(distance / 4.0f));
        bool collision = false;

        for (int step = 1; step <= steps; ++step){
            const float t = (float)step / (float)steps;
            const Vector2 sample = {
                previous.x + (next.x - previous.x) * t,
                previous.y + (next.y - previous.y) * t
            };

            bool hitWall = false;
            for (const Rectangle& wall : gColisores){
                if (CheckCollisionCircleRec(sample, 6.0f, wall)){
                    hitWall = true;
                    break;
                }
            }

            if (hitWall){
                projectile.life = 0.0f;
                collision = true;
                break;
            }

            if (Enemies_HitCircle(sample, 9.0f, projectile.damage, drops, G)){
                projectile.life = 0.0f;
                collision = true;
                break;
            }
        }

        if (!collision) projectile.position = next;
    }
    gProjectiles.erase(std::remove_if(gProjectiles.begin(), gProjectiles.end(), [](const Projectile& projectile){
        return projectile.life <= 0.0f;
    }), gProjectiles.end());
    for (const EnemyDrop& drop : drops) gXpGems.push_back({ drop.position, drop.xp });
}

static void UpdateAbilities(GameState& G, float dt){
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
    for (const EnemyDrop& drop : drops) gXpGems.push_back({ drop.position, drop.xp });
}

static void UpdateExperience(GameState& G, float dt){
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

static bool CarregarSpritesDoPlayerIndex(int selPlayer){
    const SpriteSetCfg& s = gSpriteSets[ selPlayer % 2 ];
    string pIdle = string(s.baseDir) + "IDLE.png";
    string pWalk = string(s.baseDir) + "WALK.png";
    string pRun  = string(s.baseDir) + "RUN.png";
    gAnim.Libertar();
    gAnim.escala = s.escala;
    gAnim.idle.Carregar(pIdle.c_str(), s.idleCols, s.idleFps);
    gAnim.walk.Carregar(pWalk.c_str(), s.walkCols, s.walkFps);
    gAnim.run .Carregar(pRun .c_str(), s.runCols , s.runFps );
    if (selPlayer == CAVALEIRO && s.attackCols > 1){
        const string pAttack = string(s.baseDir) + "ATTACK 1.png";
        gAnim.attack.Carregar(pAttack.c_str(), s.attackCols, s.attackFps);
        const string pHurt = string(s.baseDir) + "HURT.png";
        if (FileExists(pHurt.c_str())) gAnim.hurt.Carregar(pHurt.c_str(), 8, 12.0f);
    }

    if (!gAnim.idle.tex.id || !gAnim.walk.tex.id || !gAnim.run.tex.id) {
        TraceLog(LOG_ERROR, "Falha ao carregar os sprites obrigatorios do jogador (indice %d)", selPlayer);
        gAnim.Libertar();
        return false;
    }
    return true;
}

static PlayerStats BaseStatsFor( PlayerClass c){
    switch (c){
        case CAVALEIRO: return PlayerStats{
            /*maxHP*/150, 
            /*maxSt*/100, 
            /*maxMana*/0,
            /*base*/120.f, 
            /*run*/160.f, 
            /*armor*/0.25f,
            /*stRegen*/18.f, 
            /*mnRegen*/0.f,
            /*hp*/150, 
            /*st*/100, 
            /*mana*/0
        };
        case MAGO:      return PlayerStats{ 85,  70, 140,  115.f, 150.f, 0.05f, 14.f, 10.f,   85,  70, 140};
    }
    return PlayerStats{};
}

//================== Ciclo de vida do ecrã ==================
bool Jogo_Init(GameState& G){

    const char* CAMINHO_MAPA  = "assets/maps/map.json";
    const char* CAMINHO_ATLAS = "assets/tilesets/tiles.png";

    try {
        gMapa = json::parse(LerFicheiroTexto(CAMINHO_MAPA));
    } catch (const json::exception& e) {
        TraceLog(LOG_ERROR, "Falha ao carregar o mapa: %s", e.what());
        Jogo_Unload(G);
        return false;
    }

    gMapaW = gMapa.value("width", 0);
    gMapaH = gMapa.value("height", 0);
    gTileW = gMapa.value("tilewidth", 0);
    gTileH = gMapa.value("tileheight", 0);

    if (gMapaW <= 0 || gMapaH <= 0 || gTileW <= 0 || gTileH <= 0 || !gMapa.contains("tilesets") || gMapa["tilesets"].empty()) {
        TraceLog(LOG_ERROR, "Mapa com dimensoes ou tilesets invalidos");
        Jogo_Unload(G);
        return false;
    }

    const auto& ts = gMapa["tilesets"][0];
    gFirstGid  = ts.value("firstgid",1);
    gAtlasCols = ts.value("columns",1);
    gAtlas     = LoadTexture(CAMINHO_ATLAS);
    if (gAtlas.id == 0) {
        TraceLog(LOG_ERROR, "Falha ao carregar o atlas: %s", CAMINHO_ATLAS);
        Jogo_Unload(G);
        return false;
    }
    SetTextureFilter(gAtlas, TEXTURE_FILTER_POINT);

    gLayerGround = json();
    gLayerDecor  = json();
    gLayerOver   = json();

    if (!gMapa.contains("layers") || !gMapa["layers"].is_array()) {
        TraceLog(LOG_ERROR, "Mapa sem lista valida de layers");
        Jogo_Unload(G);
        return false;
    }

    const auto& layers = gMapa["layers"];
    auto itGround = std::find_if(layers.begin(), layers.end(),[](const json& L){return L.value("type","")=="tilelayer" && L.value("name","")=="Ground";});
    auto itDecor  = std::find_if(layers.begin(), layers.end(),[](const json& L){return L.value("type","")=="tilelayer" && L.value("name","")=="Decor";});
    auto itOver   = std::find_if(layers.begin(), layers.end(),[](const json& L){return L.value("type","")=="tilelayer" && L.value("name","")=="Over";});
    gLayerGround  = (itGround!=layers.end()) ? *itGround : json();
    gLayerDecor   = (itDecor !=layers.end()) ? *itDecor  : json();
    gLayerOver    = (itOver  !=layers.end()) ? *itOver   : json();

    gColisores.clear();
    for (const auto& L : layers){
        if (L.value("type","")=="objectgroup" && L.value("name","")=="Collision"){
            if (!L.contains("objects") || !L["objects"].is_array()) continue;
            for (const auto& o : L["objects"]){
                gColisores.push_back(Rectangle{
                    o.value("x",0.0f), o.value("y",0.0f),
                    o.value("width",0.0f), o.value("height",0.0f)
                });
            }
        }
    }

    // Animações: a partida só avança se os sprites essenciais forem carregados.
    if (!CarregarSpritesDoPlayerIndex(G.selPlayer)) {
        Jogo_Unload(G);
        return false;
    }
    PlayerClass cls = static_cast<PlayerClass>(G.selPlayer % 2);
    G.stats = BaseStatsFor(cls);

    // Hitbox inicial
    const float HIT_W = 30.0f, HIT_H = 30.0f;
    const float spawnCX = 100.0f, spawnCY = 100.0f;
    gHitbox = RectCentrado(spawnCX, spawnCY, HIT_W, HIT_H);

    // Câmara
    gCam = Camera2D{};
    gCam.zoom   = 1.0f;
    gCam.offset = Vector2{ (float)GetScreenWidth()*0.5f, (float)GetScreenHeight()*0.5f };
    gCam.target = Vector2{ gHitbox.x + gHitbox.width*0.5f, gHitbox.y + gHitbox.height*0.5f };

    gVerDebugColisores = false;
    G.run = RunStats{};
    gProjectiles.clear();
    gXpGems.clear();
    gSpawnTimer = 0.25f;
    gAttackTimer = 0.0f;
    gBladeTimer = gLightningTimer = gNovaTimer = 0.0f;
    gLightningFlash = gNovaFlash = 0.0f;
    Enemies_Unload();
    Enemies_Load();
    return true;
}

void Jogo_Update(GameState& G, float dt){
    if (G.run.choosingUpgrade){
        for (int i=0; i<3; ++i){
            const Rectangle card{75.0f + i * 275.0f, 280.0f, 235.0f, 155.0f};
            if (IsKeyPressed(KEY_ONE + i) ||
                (CheckCollisionPointRec(GetMousePosition(), card) && IsMouseButtonPressed(MOUSE_LEFT_BUTTON))){
                ApplyUpgrade(G, G.run.offers[i], G.run.offerRarities[i]);
                G.run.choosingUpgrade = false;
                return;
            }
        }
        return;
    }

    // Atalhos do jogo
    if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_P)) {
        G.screen = PAUSE;
        return;
    }

    if(IsKeyPressed(KEY_SPACE)){
        float raio = 50.0f;
        int dano = 25;
        std::vector<EnemyDrop> drops;
        int n = Enemies_HitCircle(PlayerCenter(), raio, dano, drops, G);
        for (const EnemyDrop& drop : drops) gXpGems.push_back({ drop.position, drop.xp });
        if (n > 0){
            G.enemyStats.hp -= dano;
        }
    }

    if (IsKeyPressed(KEY_F1)) gVerDebugColisores = !gVerDebugColisores; // Liga/desliga debug

    auto& S = G.stats; // Referência direta às estatísticas do jogador

    // Intenção de correr = shift pressionado; só pode se houver stamina
    bool runIntent = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
    bool podeCorrer = (S.stamina > 0);
    float vel = ((runIntent && podeCorrer) ? S.runSpeed : S.baseSpeed) * G.run.moveSpeedMultiplier;

    // 1) Input -> deslocamento (aplica velocidade escolhida)
    Vector2 delta = CalcularDeslocamento(vel, dt);

    // Estado de movimento e corrida (para consumir/recuperar stamina)
    bool aMover = (fabsf(delta.x) > 0.0f || fabsf(delta.y) > 0.0f);
    bool isRunning = (runIntent && aMover && S.stamina > 0.0f); // Só corre se a mover e tiver stamina
    if (isRunning) {
        S.stamina -= 25.0f * dt;            // Dreno por segundo enquanto corre
        if (S.stamina < 0.0f) S.stamina = 0.0f; // Clamp inferior
    } else {
        S.stamina += S.staminaRegenPs * dt; // Regeneração quando não está a correr
        if (S.stamina > S.maxStamina) S.stamina = S.maxStamina; // Clamp superior
    }

    // 2) Colisão resolvida por eixo (separa em X e Y para comportamento estável)
    ResolverEixo(gHitbox, delta.x, 0.0f, gColisores);
    ResolverEixo(gHitbox, 0.0f, delta.y, gColisores);

    // 3) Restringe o jogador aos limites do mundo (não sair do mapa)
    const float mundoW = (float)gMapaW * gTileW;
    const float mundoH = (float)gMapaH * gTileH;
    gHitbox.x = Clamp(gHitbox.x, 0.0f, mundoW - gHitbox.width);
    gHitbox.y = Clamp(gHitbox.y, 0.0f, mundoH - gHitbox.height);

    // 5) Câmara segue o centro do hitbox com limites para não mostrar "fora do mapa"
    const float halfW = (float)GetScreenWidth()  * 0.5f / gCam.zoom;
    const float halfH = (float)GetScreenHeight() * 0.5f / gCam.zoom;
    gCam.target = Vector2{ gHitbox.x + gHitbox.width*0.5f, gHitbox.y + gHitbox.height*0.5f };
    gCam.target.x = (mundoW > halfW*2) ? Clamp(gCam.target.x, halfW, mundoW - halfW) : mundoW*0.5f;
    gCam.target.y = (mundoH > halfH*2) ? Clamp(gCam.target.y, halfH, mundoH - halfH) : mundoH*0.5f;

    G.run.timeAlive += dt;
    UpdateSpawning(G, dt);
    const int hpAntesDoContato = S.hp;
    Enemies_Update(G, dt);
    if (S.hp < hpAntesDoContato) gAnim.IniciarHurt();
    // Atualiza depois do contato para o estado HURT começar no mesmo frame do dano.
    gAnim.Atualizar(dt, delta, isRunning);
    UpdateWeapon(G, dt);
    UpdateAbilities(G, dt);
    UpdateExperience(G, dt);

    if (S.hp <= 0) {
        G.screen = SCREEN_DEATH;
        return;
    }

}

void Jogo_Draw(GameState& G){
    BeginMode2D(gCam);

    if (!gLayerGround.is_null()) DesenharLayerTiles(gAtlas, gFirstGid, gAtlasCols, gTileW, gTileH, gMapaW, gMapaH, gLayerGround);
    if (!gLayerDecor .is_null()) DesenharLayerTiles(gAtlas, gFirstGid, gAtlasCols, gTileW, gTileH, gMapaW, gMapaH, gLayerDecor);

    gAnim.DesenharNoCentroDoHitbox(gHitbox);
    Enemies_Draw();

    for (const XpGem& gem : gXpGems) DrawCircleV(gem.position, 5.0f, SKYBLUE);
    for (const Projectile& projectile : gProjectiles) DrawCircleV(projectile.position, 6.0f, GOLD);
    if (gNovaFlash > 0.0f) DrawCircleLinesV(PlayerCenter(), 105.0f + G.run.novaLevel * 8.0f, Fade(VIOLET, gNovaFlash * 3.5f));
    if (gLightningFlash > 0.0f){
        DrawLineEx(PlayerCenter(), gLightningPosition, 3.0f, Fade(SKYBLUE, gLightningFlash * 5.0f));
        DrawCircleV(gLightningPosition, 22.0f, Fade(SKYBLUE, gLightningFlash * 4.0f));
    }
    if (G.run.bladeLevel > 0){
        const int blades = std::min(6, 1 + G.run.bladeLevel);
        const float rotation = G.run.timeAlive * 3.5f;
        for (int i=0; i<blades; ++i){
            const float angle = rotation + i * 6.283185f / blades;
            const Vector2 blade = { PlayerCenter().x + std::cos(angle) * 58.0f, PlayerCenter().y + std::sin(angle) * 58.0f };
            DrawRectanglePro({blade.x - 10.0f, blade.y - 3.0f, 20.0f, 6.0f}, {10.0f, 3.0f}, angle * RAD2DEG, RAYWHITE);
        }
    }

    if (!gLayerOver  .is_null()) DesenharLayerTiles(gAtlas, gFirstGid, gAtlasCols, gTileW, gTileH, gMapaW, gMapaH, gLayerOver);

    if (gVerDebugColisores){
        for (const auto& c : gColisores)
            DrawRectangleLines((int)c.x,(int)c.y,(int)c.width,(int)c.height, RED);
        DrawRectangleLines((int)gHitbox.x,(int)gHitbox.y,(int)gHitbox.width,(int)gHitbox.height, GREEN);
    }

    EndMode2D();

    // HUD em coordenadas fixas do ecrã (fora de BeginMode2D/EndMode2D)
    auto& S = G.stats;
    int x=10, y=10, w=180, h=16;
    const int barX = x + 125;
    DrawText(G.selPlayer == CAVALEIRO ? "Cavaleiro" : "Mago", x, y, 18, RAYWHITE); y+=22;
    DrawText(TextFormat("HP: %d/%d", S.hp, S.maxHP), x, y, 14, RAYWHITE);
    DrawBar(barX, y, w, h, S.maxHP > 0 ? (float)S.hp / S.maxHP : 0.0f, RED); y+=20;
    DrawText(TextFormat("STA: %.0f/%d", S.stamina, S.maxStamina), x, y, 14, RAYWHITE);
    DrawBar(barX, y, w, h, S.maxStamina > 0 ? (float)S.stamina / S.maxStamina : 0.0f, GREEN); y+=20;
    if (S.maxMana > 0){
        DrawText(TextFormat("MANA: %d/%d", S.mana, S.maxMana), x, y, 14, RAYWHITE);
        DrawBar(barX, y, w, h, S.maxMana > 0 ? (float)S.mana / S.maxMana : 0.0f, BLUE); y+=20;
    }

    DrawText(TextFormat("Nivel %d   XP: %d/%d", G.run.level, G.run.xp, G.run.xpToNextLevel), x, y + 6, 18, YELLOW);
    DrawText(TextFormat("Tempo: %02d:%02d   Mortes: %d   Inimigos: %d",
        (int)G.run.timeAlive / 60, (int)G.run.timeAlive % 60, G.run.kills, Enemies_Count()), x, y + 30, 16, RAYWHITE);
    DrawText("F1: colisores   ESC/P: Pausa", x, y + 52, 14, LIGHTGRAY);

    if (G.run.choosingUpgrade){
        DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), Fade(BLACK, 0.78f));
        const char* title = "SUBISTE DE NIVEL - ESCOLHE UMA MELHORIA";
        DrawText(title, (GetScreenWidth() - MeasureText(title, 26)) / 2, 145, 26, YELLOW);
        for (int i=0; i<3; ++i){
            const int cardW = 235, cardH = 155;
            const int cardX = 75 + i * 275;
            const int cardY = 280;
            DrawRectangle(cardX, cardY, cardW, cardH, Fade(DARKBLUE, 0.95f));
            const Rectangle card{(float)cardX, (float)cardY, (float)cardW, (float)cardH};
            const bool hover = CheckCollisionPointRec(GetMousePosition(), card);
            DrawRectangleLinesEx(card, hover ? 5.0f : 3.0f, RarityColor(G.run.offerRarities[i]));
            DrawText(TextFormat("[%d]", i + 1), cardX + 18, cardY + 18, 30, RAYWHITE);
            DrawText(RarityName(G.run.offerRarities[i]), cardX + 58, cardY + 25, 16, RarityColor(G.run.offerRarities[i]));
            DrawText(UpgradeName(G.run.offers[i]), cardX + 18, cardY + 80, 18, WHITE);
        }
    }
}

void Jogo_Unload(GameState& G){
    G.jogoInicializado = false;
    Enemies_Unload();
    gProjectiles.clear();
    gXpGems.clear();
    gSpawnTimer = 0.0f;
    gAttackTimer = 0.0f;
    gBladeTimer = gLightningTimer = gNovaTimer = 0.0f;
    gAnim.Libertar();
    if (gAtlas.id) { UnloadTexture(gAtlas); gAtlas.id = 0; }
    gMapa = json();
    gLayerGround = json();
    gLayerDecor = json();
    gLayerOver = json();
    gColisores.clear();
    gMapaW = gMapaH = gTileW = gTileH = gFirstGid = gAtlasCols = 0;
    gHitbox = Rectangle{};
    gCam = Camera2D{};
    gVerDebugColisores = false;
}
