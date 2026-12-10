#include "jogo_internal.h"
#include "raylib.h"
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
Rectangle RectCentrado(float cx, float cy, float w, float h){
    return Rectangle{ cx - w*0.5f, cy - h*0.5f, w, h };
}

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
