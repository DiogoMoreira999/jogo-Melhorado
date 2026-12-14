// src/jogo.cpp
#include "jogo.h"
#include "enemies.h"
#include "jogo_internal.h"

#include "raylib.h"
#include "raymath.h"    // Clamp, Vector2Length, etc.
#include "json.hpp"     // nlohmann::json (single-header)

#include <vector>
#include <algorithm>
#include <string>
#include <cmath>

using nlohmann::json;
using namespace std;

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
float gManualAttackTimer = 0.0f; // Cooldown do ataque manual do Cavaleiro.
float gBladeTimer = 0.0f;
float gLightningTimer = 0.0f;
float gNovaTimer = 0.0f;
float gLightningFlash = 0.0f;
float gNovaFlash = 0.0f;
Vector2 gLightningPosition{};

// Devolve o centro do hitbox do jogador para cálculos de distância, mira e habilidades.
Vector2 PlayerCenter(){
    // A maioria das distâncias e ataques usa o centro do jogador, não o canto do hitbox.
    return { gHitbox.x + gHitbox.width * 0.5f, gHitbox.y + gHitbox.height * 0.5f };
}

// Cria uma gema de XP sem permitir que o vetor cresça indefinidamente.
// Quando o limite é atingido, substitui a gema mais antiga pela nova recompensa.
void AddXpGem(Vector2 position, int value){
    constexpr size_t MAX_XP_GEMS = 500;
    if (value <= 0) return;

    if (gXpGems.size() >= MAX_XP_GEMS){
        const auto oldest = std::max_element(gXpGems.begin(), gXpGems.end(),
            [](const XpGem& a, const XpGem& b){ return a.age < b.age; });
        if (oldest != gXpGems.end()) gXpGems.erase(oldest);
    }

    gXpGems.push_back({ position, value, 0.0f });
}

//================== Ciclo de vida do ecrã ==================
// Inicializa uma partida: carrega mapa e sprites, define atributos e reinicia temporizadores.
// Se um recurso obrigatório falhar, liberta o que já foi carregado e devolve false.
bool Jogo_Init(GameState& G){

    if (!Map_Load()) {
        Jogo_Unload(G);
        return false;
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
    gManualAttackTimer = 0.0f;
    gBladeTimer = gLightningTimer = gNovaTimer = 0.0f;
    gLightningFlash = gNovaFlash = 0.0f;
    Enemies_Unload();
    Enemies_Load();
    return true;
}

// Atualiza toda a lógica de uma frame: input, movimento, colisões, inimigos, combate e XP.
// dt representa o tempo decorrido desde a frame anterior, mantendo a lógica independente do FPS.
void Jogo_Update(GameState& G, float dt){
    if (G.run.choosingUpgrade){
        for (int i=0; i<3; ++i){
            const Rectangle card{75.0f + i * 275.0f, 280.0f, 235.0f, 155.0f};
            if (IsKeyPressed(KEY_ONE + i) ||
                (CheckCollisionPointRec(GetMousePosition(), card) && IsMouseButtonPressed(MOUSE_LEFT_BUTTON))){
                ApplyUpgrade(G, G.run.offers[i], G.run.offerRarities[i]);
                // Cada nível pendente exige uma escolha; só retoma a partida quando a fila terminar.
                if (G.run.pendingUpgradeChoices > 0) --G.run.pendingUpgradeChoices;
                if (G.run.pendingUpgradeChoices > 0){
                    GenerateUpgradeOffers(G);
                    G.run.choosingUpgrade = true;
                } else {
                    G.run.pendingUpgradeChoices = 0;
                    G.run.choosingUpgrade = false;
                }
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

    // O temporizador reduz-se apenas durante a partida ativa e é influenciado pela melhoria de ataque.
    gManualAttackTimer = std::max(0.0f, gManualAttackTimer - dt);
    if (IsKeyPressed(KEY_SPACE) && gManualAttackTimer <= 0.0f){
        const float raio = 50.0f;
        // O dano manual também recebe o multiplicador acumulado nas melhorias.
        const int dano = std::max(1, static_cast<int>(std::round(25.0f * G.run.damageMultiplier)));
        std::vector<EnemyDrop> drops;
        Enemies_HitCircle(PlayerCenter(), raio, static_cast<float>(dano), drops, G);
        for (const EnemyDrop& drop : drops) AddXpGem(drop.position, drop.xp);
        // O Cavaleiro pode atacar mais depressa ao escolher melhorias de velocidade de ataque.
        gManualAttackTimer = 0.55f * G.run.attackCooldownMultiplier;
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

// Desenha o mundo dentro da câmara 2D e o HUD fora dela.
// A ordem das layers garante que a layer Over aparece por cima das entidades.
void Jogo_Draw(GameState& G){
    BeginMode2D(gCam);

    Map_DrawGround();
    Map_DrawDecor();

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

    Map_DrawOver();

    if (gVerDebugColisores){
        for (const auto& c : gColisores)
            DrawRectangleLines((int)c.x,(int)c.y,(int)c.width,(int)c.height, RED);
        DrawRectangleLines((int)gHitbox.x,(int)gHitbox.y,(int)gHitbox.width,(int)gHitbox.height, GREEN);
    }

    EndMode2D();

    GameUI_Draw(G);
}

// Liberta texturas e limpa entidades, temporizadores e estado temporário da partida.
// Pode ser chamada também durante uma inicialização incompleta.
void Jogo_Unload(GameState& G){
    G.jogoInicializado = false;
    Enemies_Unload();
    gProjectiles.clear();
    gXpGems.clear();
    gSpawnTimer = 0.0f;
    gAttackTimer = 0.0f;
    gManualAttackTimer = 0.0f;
    gBladeTimer = gLightningTimer = gNovaTimer = 0.0f;
    gAnim.Libertar();
    Map_Unload();
    gHitbox = Rectangle{};
    gCam = Camera2D{};
    gVerDebugColisores = false;
}
