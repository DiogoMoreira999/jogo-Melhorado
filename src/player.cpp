#include "jogo_internal.h"
#include "game_rules.h"
#include "raylib.h"
#include <algorithm>
#include <cmath>
#include <string>
using namespace std;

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

// Lê as teclas de movimento, normaliza a direção e calcula o deslocamento desta frame.
// A normalização impede que a diagonal seja mais rápida do que os eixos individuais.
Vector2 CalcularDeslocamento(float velPxSeg, float dt){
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

// Deteta sobreposição entre dois hitboxes retangulares alinhados aos eixos.
static inline bool IntersetaAABB(const Rectangle& a, const Rectangle& b){
    return AabbOverlaps(a.x, a.y, a.width, a.height,
                        b.x, b.y, b.width, b.height);
}

// Índice espacial uniforme: cada célula guarda apenas os colisores que a intersectam.
namespace {
constexpr float COLLIDER_CELL_SIZE = 128.0f;
std::vector<std::vector<size_t>> gColliderBuckets;
int gColliderGridW = 0, gColliderGridH = 0;
const std::vector<Rectangle>* gIndexedColliderList = nullptr;
bool gColliderIndexReady = false;
std::vector<unsigned int> gColliderVisitStamp;
unsigned int gColliderQueryStamp = 0;

void BuildColliderIndex(const std::vector<Rectangle>& colliders){
    gColliderGridW = std::max(1, (int)std::ceil((gMapaW * (float)gTileW) / COLLIDER_CELL_SIZE));
    gColliderGridH = std::max(1, (int)std::ceil((gMapaH * (float)gTileH) / COLLIDER_CELL_SIZE));
    gColliderBuckets.assign((size_t)gColliderGridW * gColliderGridH, {});
    gColliderVisitStamp.assign(colliders.size(), 0);
    gColliderQueryStamp = 0;
    for (size_t i = 0; i < colliders.size(); ++i){
        const Rectangle& c = colliders[i];
        const int minX = std::max(0, std::min(gColliderGridW - 1, (int)(c.x / COLLIDER_CELL_SIZE)));
        const int minY = std::max(0, std::min(gColliderGridH - 1, (int)(c.y / COLLIDER_CELL_SIZE)));
        const int maxX = std::max(0, std::min(gColliderGridW - 1, (int)((c.x + c.width) / COLLIDER_CELL_SIZE)));
        const int maxY = std::max(0, std::min(gColliderGridH - 1, (int)((c.y + c.height) / COLLIDER_CELL_SIZE)));
        for (int y = minY; y <= maxY; ++y)
            for (int x = minX; x <= maxX; ++x)
                gColliderBuckets[(size_t)y * gColliderGridW + x].push_back(i);
    }
    gIndexedColliderList = &colliders;
    gColliderIndexReady = true;
}

const std::vector<size_t>& NearbyColliderIndices(const Rectangle& area,
                                          const std::vector<Rectangle>& colliders){
    if (!gColliderIndexReady || gIndexedColliderList != &colliders)
        BuildColliderIndex(colliders);
    static std::vector<size_t> indices;
    indices.clear();
    if (gColliderBuckets.empty()) return indices;
    const int minX = std::max(0, std::min(gColliderGridW - 1, (int)(area.x / COLLIDER_CELL_SIZE)));
    const int minY = std::max(0, std::min(gColliderGridH - 1, (int)(area.y / COLLIDER_CELL_SIZE)));
    const int maxX = std::max(0, std::min(gColliderGridW - 1, (int)((area.x + area.width) / COLLIDER_CELL_SIZE)));
    const int maxY = std::max(0, std::min(gColliderGridH - 1, (int)((area.y + area.height) / COLLIDER_CELL_SIZE)));
    if (++gColliderQueryStamp == 0){
        std::fill(gColliderVisitStamp.begin(), gColliderVisitStamp.end(), 0);
        gColliderQueryStamp = 1;
    }
    for (int y = minY; y <= maxY; ++y)
        for (int x = minX; x <= maxX; ++x)
            for (size_t index : gColliderBuckets[(size_t)y * gColliderGridW + x])
                if (gColliderVisitStamp[index] != gColliderQueryStamp){
                    gColliderVisitStamp[index] = gColliderQueryStamp;
                    indices.push_back(index);
                }
    return indices;
}
}

// Invalida o cache para reconstruir o índice após trocar os dados do mapa.
void InvalidateColliderIndex(){
    gColliderBuckets.clear();
    gIndexedColliderList = nullptr;
    gColliderIndexReady = false;
}

// Consulta colisões circulares apenas nos buckets próximos da posição do projétil.
bool ProjectileHitsWall(Vector2 center, float radius){
    const Rectangle bounds{center.x - radius, center.y - radius, radius * 2.0f, radius * 2.0f};
    for (size_t index : NearbyColliderIndices(bounds, gColisores))
        if (CheckCollisionCircleRec(center, radius, gColisores[index])) return true;
    return false;
}

// Consulta se uma área do mundo intersecta algum colisor próximo.
bool Map_AreaCollides(const Rectangle& area){
    for (size_t index : NearbyColliderIndices(area, gColisores))
        if (IntersetaAABB(area, gColisores[index])) return true;
    return false;
}

// Move o retângulo primeiro em X e depois em Y, corrigindo interseções com obstáculos.
// Separar os eixos permite deslizar ao longo das paredes.
void ResolverEixo(Rectangle& r, float dx, float dy, const std::vector<Rectangle>& colisores){
    r.x += dx;
    Rectangle sweptX{std::min(r.x, r.x - dx), r.y, r.width + std::fabs(dx), r.height};
    for (size_t index : NearbyColliderIndices(sweptX, colisores)){
        const Rectangle& c = colisores[index];
        if (IntersetaAABB(r, c)){
            if (dx>0) r.x = c.x - r.width;
            else if (dx<0) r.x = c.x + c.width;
        }
    }
    r.y += dy;
    Rectangle sweptY{r.x, std::min(r.y, r.y - dy), r.width, r.height + std::fabs(dy)};
    for (size_t index : NearbyColliderIndices(sweptY, colisores)){
        const Rectangle& c = colisores[index];
        if (IntersetaAABB(r, c)){
            if (dy>0) r.y = c.y - r.height;
            else if (dy<0) r.y = c.y + c.height;
        }
    }
}

//------------------ Hitbox helper ------------------
// Cria um retângulo a partir do seu centro e das dimensões pretendidas.
Rectangle RectCentrado(float cx, float cy, float w, float h){
    return Rectangle{ cx - w*0.5f, cy - h*0.5f, w, h };
}

// Seleciona a configuração da personagem e carrega os sprites obrigatórios.
// Se algum sprite essencial falhar, liberta os restantes e impede o início da partida.
bool CarregarSpritesDoPlayerIndex(int selPlayer){
    const int spriteCount = static_cast<int>(sizeof(gSpriteSets) / sizeof(gSpriteSets[0]));
    if (selPlayer < 0 || selPlayer >= spriteCount) {
        TraceLog(LOG_ERROR, "Indice de personagem invalido: %d", selPlayer);
        return false;
    }

    const SpriteSetCfg& s = gSpriteSets[selPlayer];
    const string pIdle = string(s.baseDir) + "IDLE.png";
    const string pWalk = string(s.baseDir) + "WALK.png";
    const string pRun  = string(s.baseDir) + "RUN.png";

    gAnim.Libertar();
    gAnim.escala = s.escala;
    const bool idleOk = gAnim.idle.Carregar(pIdle.c_str(), s.idleCols, s.idleFps);
    const bool walkOk = gAnim.walk.Carregar(pWalk.c_str(), s.walkCols, s.walkFps);
    const bool runOk = gAnim.run.Carregar(pRun.c_str(), s.runCols, s.runFps);

    if (selPlayer == CAVALEIRO && s.attackCols > 1) {
        const string pAttack = string(s.baseDir) + "ATTACK 1.png";
        gAnim.attack.Carregar(pAttack.c_str(), s.attackCols, s.attackFps);
        const string pHurt = string(s.baseDir) + "HURT.png";
        if (FileExists(pHurt.c_str())) gAnim.hurt.Carregar(pHurt.c_str(), 8, 12.0f);
    }

    if (!idleOk || !walkOk || !runOk) {
        TraceLog(LOG_ERROR, "Sprites obrigatorios invalidos para a personagem (indice %d)", selPlayer);
        gAnim.Libertar();
        return false;
    }
    return true;
}

// Devolve os atributos iniciais de cada classe jogável (vida, stamina, mana, velocidade e armadura).
PlayerStats BaseStatsFor( PlayerClass c){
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
