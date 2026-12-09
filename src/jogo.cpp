// src/jogo.cpp
#include "jogo.h"
#include "enemies.h"
#include "jogo_internal.h"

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

//------------------ Helpers gerais ------------------
static std::string LerFicheiroTexto(const char* caminho){
    std::ifstream f(caminho);
    return std::string((std::istreambuf_iterator<char>(f)), {});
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
//------------------ Animação (tiras) ------------------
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

Vector2 PlayerCenter(){
    // A maioria das distâncias e ataques usa o centro do jogador, não o canto do hitbox.
    return { gHitbox.x + gHitbox.width * 0.5f, gHitbox.y + gHitbox.height * 0.5f };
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

    // Atualização da câmara isolada do ciclo principal.
    Camera_Update(mundoW, mundoH);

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

    GameUI_Draw(G);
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
