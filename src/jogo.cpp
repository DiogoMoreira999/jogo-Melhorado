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

using nlohmann::json;
using namespace std;

static void DrawBar(int x,int y,int w,int h,float pct, Color fill){
    DrawRectangleLines(x, y, w, h, RAYWHITE);
    float pctClamped = Clamp(pct, 0.0f, 1.0f);
    int ww = (int)roundf(w * pctClamped);
    if (ww > 2) DrawRectangle(x+1, y+1, ww-2, h-2, fill);
}

static const char* NomeClasse(int idx){
    static const char* N[] = {"Cavaleiro","Mago","Arqueiro"};
    return N[idx % 3];
}

//------------------ CONFIG sprites ------------------
struct SpriteSetCfg {
    const char* baseDir; // "assets/players/cavaleiro/", "mago/", "arqueiro/"
    int idleCols, walkCols, runCols;
    float idleFps, walkFps, runFps;
    float escala;
};

static const SpriteSetCfg gSpriteSets[] = {
    { "assets/players/cavaleiro/",  14, 8, 8, 6.0f, 10.0f, 12.0f, 1.0f },
    { "assets/players/mago/",       14, 8, 8, 6.0f, 10.0f, 12.0f, 0.4f },
    { "assets/players/arqueiro/",   4, 8, 8, 6.0f, 10.0f, 12.0f, 1.0f },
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
        SetTextureFilter(tex, TEXTURE_FILTER_POINT);
        colunas = COLUNAS;
        frameW  = tex.width  / colunas;
        frameH  = tex.height;
        durFrame = (fps>0.0f) ? 1.0f/fps : 999999.0f;
        frameAtual=0; tempo=0.0f;
    }
    void Atualizar(float dt, bool tocar){
        if (!tocar || durFrame>=999999.0f){ frameAtual=0; tempo=0.0f; return; }
        tempo += dt;
        while (tempo>=durFrame){ tempo-=durFrame; frameAtual=(frameAtual+1)%colunas; }
    }
    Rectangle ObterSrc(bool inverterX=false) const {
        Rectangle r{ (float)(frameAtual*frameW), 0, (float)frameW, (float)frameH };
        if (inverterX){ r.width = -r.width; r.x += frameW; }
        return r;
    }
    void Libertar(){ if (tex.id) UnloadTexture(tex); tex.id = 0; }
};

struct AnimadorJogador {
    TiraAnim idle, walk, run;
    enum Estado { IDLE, WALK, RUN } estado = IDLE;
    bool inverterX=false;
    float escala = 1.0f;

    int FrameW() const { return idle.frameW ? idle.frameW : (walk.frameW ? walk.frameW : run.frameW); }
    int FrameH() const { return idle.frameH ? idle.frameH : (walk.frameH ? walk.frameH : run.frameH); }

    void Atualizar(float dt, Vector2 velPxFrame, bool isRunning){
        if (velPxFrame.x != 0) inverterX = (velPxFrame.x < 0);

        bool aMover = (velPxFrame.x != 0.0f || velPxFrame.y != 0.0f);
        if (!aMover) estado = IDLE;
        else if (isRunning) estado = RUN;
        else estado = WALK;

        idle.Atualizar(dt, estado==IDLE);
        walk.Atualizar(dt, estado==WALK);
        run .Atualizar(dt, estado==RUN );
    }
    void DesenharNoCentroDoHitbox(const Rectangle& hit) const {
        const TiraAnim* a = (estado==RUN) ? &run : (estado==WALK) ? &walk : &idle;
        const float drawW = a->frameW * escala;
        const float drawH = a->frameH * escala;
        const float drawX = hit.x + (hit.width - drawW) * 0.5f;
        const float drawY = hit.y + (hit.height - drawH) * 0.8f;
        DrawTexturePro(a->tex, a->ObterSrc(inverterX),
                    Rectangle{ drawX, drawY, drawW, drawH },
                    Vector2{0,0}, 0.0f, WHITE);
    }
    void Libertar(){ idle.Libertar(); walk.Libertar(); run.Libertar(); }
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

static void CarregarSpritesDoPlayerIndex(int selPlayer){
    const SpriteSetCfg& s = gSpriteSets[ selPlayer % 3 ];
    string pIdle = string(s.baseDir) + "IDLE.png";
    string pWalk = string(s.baseDir) + "WALK.png";
    string pRun  = string(s.baseDir) + "RUN.png";
    gAnim.Libertar();
    gAnim.escala = s.escala;
    gAnim.idle.Carregar(pIdle.c_str(), s.idleCols, s.idleFps);
    gAnim.walk.Carregar(pWalk.c_str(), s.walkCols, s.walkFps);
    gAnim.run .Carregar(pRun .c_str(), s.runCols , s.runFps );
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
        case ARQUEIRO:  return PlayerStats{110, 130,  30,  140.f, 190.f, 0.10f, 22.f,  2.f,  110, 130,  30};
    }
    return PlayerStats{};
}

//================== Ciclo de vida do ecrã ==================
void Jogo_Init(GameState& G){

    const char* CAMINHO_MAPA  = "assets/maps/map.json";
    const char* CAMINHO_ATLAS = "assets/tilesets/tiles.png";

    try {
        gMapa = json::parse(LerFicheiroTexto(CAMINHO_MAPA));
    } catch (const json::exception& e) {
        TraceLog(LOG_ERROR, "Falha ao carregar o mapa: %s", e.what());
        G.screen = MENU_MAP;
        return;
    }

    gMapaW = gMapa.value("width", 0);
    gMapaH = gMapa.value("height", 0);
    gTileW = gMapa.value("tilewidth", 0);
    gTileH = gMapa.value("tileheight", 0);

    if (gMapaW <= 0 || gMapaH <= 0 || gTileW <= 0 || gTileH <= 0 || !gMapa.contains("tilesets") || gMapa["tilesets"].empty()) {
        TraceLog(LOG_ERROR, "Mapa com dimensoes ou tilesets invalidos");
        G.screen = MENU_MAP;
        return;
    }

    const auto& ts = gMapa["tilesets"][0];
    gFirstGid  = ts.value("firstgid",1);
    gAtlasCols = ts.value("columns",1);
    gAtlas     = LoadTexture(CAMINHO_ATLAS);
    if (gAtlas.id == 0) {
        TraceLog(LOG_ERROR, "Falha ao carregar o atlas: %s", CAMINHO_ATLAS);
    } else {
        SetTextureFilter(gAtlas, TEXTURE_FILTER_POINT);
    }

    gLayerGround = json();
    gLayerDecor  = json();
    gLayerOver   = json();

    if (!gMapa.contains("layers") || !gMapa["layers"].is_array()) {
        TraceLog(LOG_ERROR, "Mapa sem lista valida de layers");
        G.screen = MENU_MAP;
        return;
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

    // Animações
    CarregarSpritesDoPlayerIndex(G.selPlayer);
    PlayerClass cls = static_cast<PlayerClass>(G.selPlayer % 3);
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

    //inimigos
    Enemies_Unload(); // (opcional) limpa se estiveres a reiniciar
    // kind           pos(x,y)   limites de patrulha [L, R]   dir inicial (-1/+1)
    Enemies_Spawn(EnemyKind::SLIME,    { 120,  100 },  32, 160, +1);
    Enemies_Spawn(EnemyKind::SLIME,    { 120,  120 },  80, 200, -1);
    //Enemies_Spawn(EnemyKind::GOBLIN,   { 240, 120 }, 220, 360, -1);
    //Enemies_Spawn(EnemyKind::SKELETON, { 360,  96 }, 320, 420, +1);
    //Enemies_Spawn(EnemyKind::GOBLIN,   { 520, 200 }, 480, 600, +1);
}

void Jogo_Update(GameState& G, float dt){
    // Shortcut para mudar de ecrã e toggles de debug
    if (IsKeyPressed(KEY_P)) { G.screen = PAUSE; return; } // Vai para ecrã de pausa
    if (IsKeyPressed(KEY_F1)) gVerDebugColisores = !gVerDebugColisores; // Liga/desliga debug
    if (IsKeyPressed(KEY_SPACE)) { G.screen = MENU_MAP; return; }

    auto& S = G.stats; // Referência direta às estatísticas do jogador

    // Intenção de correr = shift pressionado; só pode se houver stamina
    bool runIntent = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
    bool podeCorrer = (S.stamina > 0);
    float vel = (runIntent && podeCorrer) ? S.runSpeed : S.baseSpeed; // Velocidade efetiva

    // Tecla de demonstração de "balão" (bubble) acima do jogador
    // if (IsKeyPressed(KEY_E)) {
    //     Bubble_Show("Olá! Isto é programação C++", 2.5f); // Mostra durante 2.5s
    // }
    //Bubble_Update(dt); // Atualiza temporizador da bubble a cada frame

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

    //Quando a vida chegar a 0, o jogador morre e volta ao menu de seleção de personagem
    if (S.hp <= 0) {
        G.screen = static_cast<decltype(G.screen)>(SCREEN_DEATH);
        return;
    }

    // 2) Colisão resolvida por eixo (separa em X e Y para comportamento estável)
    ResolverEixo(gHitbox, delta.x, 0.0f, gColisores);
    ResolverEixo(gHitbox, 0.0f, delta.y, gColisores);

    // 3) Restringe o jogador aos limites do mundo (não sair do mapa)
    const float mundoW = (float)gMapaW * gTileW;
    const float mundoH = (float)gMapaH * gTileH;
    gHitbox.x = Clamp(gHitbox.x, 0.0f, mundoW - gHitbox.width);
    gHitbox.y = Clamp(gHitbox.y, 0.0f, mundoH - gHitbox.height);

    // 4) Atualiza animação segundo o delta aplicado (usa delta em px/frame)
    gAnim.Atualizar(dt, delta, isRunning);

    // 5) Câmara segue o centro do hitbox com limites para não mostrar "fora do mapa"
    const float halfW = (float)GetScreenWidth()  * 0.5f / gCam.zoom;
    const float halfH = (float)GetScreenHeight() * 0.5f / gCam.zoom;
    gCam.target = Vector2{ gHitbox.x + gHitbox.width*0.5f, gHitbox.y + gHitbox.height*0.5f };
    gCam.target.x = (mundoW > halfW*2) ? Clamp(gCam.target.x, halfW, mundoW - halfW) : mundoW*0.5f;
    gCam.target.y = (mundoH > halfH*2) ? Clamp(gCam.target.y, halfH, mundoH - halfH) : mundoH*0.5f;

    Enemies_Update(G, dt);

}

void Jogo_Draw(GameState& G){
    BeginMode2D(gCam);

    if (!gLayerGround.is_null()) DesenharLayerTiles(gAtlas, gFirstGid, gAtlasCols, gTileW, gTileH, gMapaW, gMapaH, gLayerGround);
    if (!gLayerDecor .is_null()) DesenharLayerTiles(gAtlas, gFirstGid, gAtlasCols, gTileW, gTileH, gMapaW, gMapaH, gLayerDecor);

    gAnim.DesenharNoCentroDoHitbox(gHitbox);
    Enemies_Draw();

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
    DrawText(TextFormat("%s", NomeClasse(G.selPlayer)), x, y, 18, RAYWHITE); y+=22;
    DrawText(TextFormat("HP: %d/%d", S.hp, S.maxHP), x, y, 14, RAYWHITE);
    DrawBar(barX, y, w, h, S.maxHP > 0 ? (float)S.hp / S.maxHP : 0.0f, RED); y+=20;
    DrawText(TextFormat("STA: %.0f/%d", S.stamina, S.maxStamina), x, y, 14, RAYWHITE);
    DrawBar(barX, y, w, h, S.maxStamina > 0 ? (float)S.stamina / S.maxStamina : 0.0f, GREEN); y+=20;
    if (S.maxMana > 0){
        DrawText(TextFormat("MANA: %d/%d", S.mana, S.maxMana), x, y, 14, RAYWHITE);
        DrawBar(barX, y, w, h, S.maxMana > 0 ? (float)S.mana / S.maxMana : 0.0f, BLUE); y+=20;
    }

    DrawText(TextFormat("FPS: %d", GetFPS()), x, y + 6, 16, RAYWHITE);
    DrawText("F1: colisores   P: Pausa   ESPAÇO: Menu", x, y + 28, 14, LIGHTGRAY);
}

void Jogo_Unload(GameState& G){
    Enemies_Unload();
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
