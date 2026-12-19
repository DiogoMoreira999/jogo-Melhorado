#pragma once
#include "jogo.h"
#include "raylib.h"
#include "json.hpp"
#include <cmath>
#include <vector>
using nlohmann::json;

// Representa uma spritesheet horizontal e o estado necessário para percorrer os seus frames.
struct TiraAnim {
    Texture2D tex{};
    int colunas=1;
    int frameW=0, frameH=0;
    int frameAtual=0;
    float tempo=0.0f;
    float durFrame=0.1f;

    // Carrega e valida a spritesheet: caminho, número de colunas e dimensões da textura.
    bool Carregar(const char* caminho, int COLUNAS, float fps){
        Libertar();
        if (!caminho || COLUNAS <= 0 || !std::isfinite(fps) || fps < 0.0f) {
            TraceLog(LOG_ERROR, "Configuracao invalida para spritesheet: %s",
                     caminho ? caminho : "(caminho nulo)");
            return false;
        }

        tex = LoadTexture(caminho);
        if (!tex.id) {
            TraceLog(LOG_ERROR, "Falha ao carregar sprite: %s", caminho);
            return false;
        }

        if (tex.width <= 0 || tex.height <= 0 || tex.width < COLUNAS ||
            tex.width % COLUNAS != 0) {
            TraceLog(LOG_ERROR,
                     "Spritesheet invalida: %s (largura=%d, altura=%d, colunas=%d)",
                     caminho, tex.width, tex.height, COLUNAS);
            Libertar();
            return false;
        }

        SetTextureFilter(tex, TEXTURE_FILTER_POINT);
        colunas = COLUNAS;
        frameW = tex.width / colunas;
        frameH = tex.height;
        durFrame = (fps > 0.0f) ? 1.0f / fps : 999999.0f;
        frameAtual = 0;
        tempo = 0.0f;
        return true;
    }
    // Acumula tempo e avança frames quando passa a duração de cada frame.
    // Devolve true quando uma animação sem repetição chega ao fim.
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
    // Calcula o retângulo da textura correspondente ao frame atual; pode espelhar horizontalmente.
    Rectangle ObterSrc(bool inverterX=false) const {
        Rectangle r{ (float)(frameAtual*frameW), 0, (float)frameW, (float)frameH };
        if (inverterX){ r.width = -r.width; r.x += frameW; }
        return r;
    }
    // Liberta a textura e repõe todos os campos no estado inicial.
    // Liberta todas as spritesheets do jogador e cancela estados de ataque/dano.
    void Libertar(){
        if (tex.id) UnloadTexture(tex);
        tex = {};
        colunas = 1;
        frameW = frameH = frameAtual = 0;
        tempo = 0.0f;
        durFrame = 0.1f;
    }
};

// Coordena as spritesheets e escolhe qual estado visual do jogador deve ser apresentado.
struct AnimadorJogador {
    TiraAnim idle, walk, run, attack, hurt;
    enum Estado { IDLE, WALK, RUN, ATTACK, HURT } estado = IDLE;
    bool inverterX=false;
    float escala = 1.0f;
    bool ataqueEmCurso=false;
    bool danoEmCurso=false;

    int FrameW() const { return idle.frameW ? idle.frameW : (walk.frameW ? walk.frameW : (run.frameW ? run.frameW : attack.frameW)); }
    int FrameH() const { return idle.frameH ? idle.frameH : (walk.frameH ? walk.frameH : (run.frameH ? run.frameH : attack.frameH)); }

    // Escolhe entre IDLE, WALK, RUN, ATTACK e HURT e atualiza a animação ativa.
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
    // Reinicia a animação de dano, se existir uma spritesheet HURT carregada.
    void IniciarHurt(){
        if (!hurt.tex.id) return;
        danoEmCurso = true;
        hurt.frameAtual = 0;
        hurt.tempo = 0.0f;
    }
    // Desenha o frame atual alinhado visualmente ao centro do hitbox físico.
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



struct Projectile { Vector2 position; Vector2 velocity; float damage; float life; };
struct XpGem { Vector2 position; int value; };

extern json gMapa;
extern Texture2D gAtlas;
extern int gMapaW, gMapaH, gTileW, gTileH, gFirstGid, gAtlasCols;
extern json gLayerGround, gLayerDecor, gLayerOver;
extern std::vector<Rectangle> gColisores;
extern Rectangle gHitbox;
extern float gVelPxSeg;
extern AnimadorJogador gAnim;
extern Camera2D gCam;
extern bool gVerDebugColisores;
extern std::vector<Projectile> gProjectiles;
extern std::vector<XpGem> gXpGems;
extern float gSpawnTimer, gAttackTimer, gBladeTimer, gLightningTimer, gNovaTimer;
extern float gLightningFlash, gNovaFlash;
extern Vector2 gLightningPosition;

Vector2 PlayerCenter();
Vector2 CalcularDeslocamento(float velPxSeg, float dt);
void ResolverEixo(Rectangle& r, float dx, float dy, const std::vector<Rectangle>& colisores);
// Invalida o índice espacial quando o mapa substitui a lista de colisores.
void InvalidateColliderIndex();
// Consulta apenas colisores próximos de um círculo de projétil.
bool ProjectileHitsWall(Vector2 center, float radius);
// Consulta colisão de uma área retangular com os obstáculos próximos.
bool Map_AreaCollides(const Rectangle& area);
Rectangle RectCentrado(float cx, float cy, float w, float h);
bool CarregarSpritesDoPlayerIndex(int selPlayer);
PlayerStats BaseStatsFor(PlayerClass c);

const char* UpgradeName(UpgradeType upgrade);
const char* RarityName(Rarity rarity);
Color RarityColor(Rarity rarity);
void GenerateUpgradeOffers(GameState& G);
void ApplyUpgrade(GameState& G, UpgradeType upgrade, Rarity rarity);
void AddExperience(GameState& G, int amount);

void UpdateSpawning(GameState& G, float dt);
void UpdateWeapon(GameState& G, float dt);
void UpdateAbilities(GameState& G, float dt);
void UpdateExperience(GameState& G, float dt);
// Adiciona uma gema respeitando o limite de entidades e preservando o XP total.
void AddXpGem(Vector2 position, int value);
void Camera_Update(float worldW, float worldH);
void GameUI_Draw(GameState& G);

bool Map_Load();
void Map_Unload();
void Map_DrawGround();
void Map_DrawDecor();
void Map_DrawOver();
