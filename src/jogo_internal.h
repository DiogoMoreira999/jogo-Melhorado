#pragma once

#include "jogo.h"
#include "player_animation.h"
#include "raylib.h"
#include "json.hpp"

#include <vector>

using nlohmann::json;

// Entidades temporárias criadas durante uma partida.
struct Projectile {
    Vector2 position;
    Vector2 velocity;
    float damage;
    float life;
};

struct XpGem {
    Vector2 position;
    int value;
};

// Estado global do mapa.
extern json gMapa;
extern Texture2D gAtlas;
extern int gMapaW, gMapaH, gTileW, gTileH, gFirstGid, gAtlasCols;
extern json gLayerGround, gLayerDecor, gLayerOver;
extern std::vector<Rectangle> gColisores;

// Estado global do jogador e da câmara.
extern Rectangle gHitbox;
extern float gVelPxSeg;
extern AnimadorJogador gAnim;
extern Camera2D gCam;
extern bool gVerDebugColisores;

// Entidades e temporizadores da partida.
extern std::vector<Projectile> gProjectiles;
extern std::vector<XpGem> gXpGems;
extern float gSpawnTimer, gAttackTimer, gBladeTimer, gLightningTimer, gNovaTimer;
extern float gLightningFlash, gNovaFlash;
extern Vector2 gLightningPosition;

// Jogador e colisões.
Vector2 PlayerCenter();
Vector2 CalcularDeslocamento(float velPxSeg, float dt);
void ResolverEixo(Rectangle& r, float dx, float dy, const std::vector<Rectangle>& colisores);
void InvalidateColliderIndex();
bool ProjectileHitsWall(Vector2 center, float radius);
bool Map_AreaCollides(const Rectangle& area);
Rectangle RectCentrado(float cx, float cy, float w, float h);
bool CarregarSpritesDoPlayerIndex(int selPlayer);
PlayerStats BaseStatsFor(PlayerClass c);

// Progressão.
const char* UpgradeName(UpgradeType upgrade);
const char* RarityName(Rarity rarity);
Color RarityColor(Rarity rarity);
void GenerateUpgradeOffers(GameState& G);
void ApplyUpgrade(GameState& G, UpgradeType upgrade, Rarity rarity);
void AddExperience(GameState& G, int amount);

// Combate e experiência.
void UpdateSpawning(GameState& G, float dt);
void UpdateWeapon(GameState& G, float dt);
void UpdateAbilities(GameState& G, float dt);
void UpdateExperience(GameState& G, float dt);
void AddXpGem(Vector2 position, int value);

// Câmara e interface.
void Camera_Update(float worldW, float worldH);
void GameUI_Draw(GameState& G);

// Mapa.
bool Map_Load();
void Map_Unload();
void Map_DrawGround();
void Map_DrawDecor();
void Map_DrawOver();
