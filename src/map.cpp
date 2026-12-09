#include "jogo_internal.h"
#include "raylib.h"
#include <algorithm>
#include <fstream>
#include <iterator>
#include <string>

static std::string LerFicheiroTexto(const char* caminho) {
    std::ifstream ficheiro(caminho);
    return std::string((std::istreambuf_iterator<char>(ficheiro)), {});
}

static void DesenharLayerTiles(Texture2D atlas, int firstgid, int colunasAtlas,
                               int tileW, int tileH, int mapaW, int mapaH,
                               const json& layer) {
    const auto& data = layer["data"];
    for (int y = 0; y < mapaH; ++y) {
        for (int x = 0; x < mapaW; ++x) {
            const int gid = data[y * mapaW + x].get<int>();
            if (gid == 0) continue;
            const int idx = gid - firstgid;
            const int sx = (idx % colunasAtlas) * tileW;
            const int sy = (idx / colunasAtlas) * tileH;
            DrawTextureRec(atlas,
                Rectangle{(float)sx, (float)sy, (float)tileW, (float)tileH},
                Vector2{(float)(x * tileW), (float)(y * tileH)}, WHITE);
        }
    }
}

bool Map_Load() {
    const char* CAMINHO_MAPA = "assets/maps/map.json";
    const char* CAMINHO_ATLAS = "assets/tilesets/tiles.png";

    try {
        gMapa = json::parse(LerFicheiroTexto(CAMINHO_MAPA));
    } catch (const json::exception& e) {
        TraceLog(LOG_ERROR, "Falha ao carregar o mapa: %s", e.what());
        return false;
    }

    gMapaW = gMapa.value("width", 0);
    gMapaH = gMapa.value("height", 0);
    gTileW = gMapa.value("tilewidth", 0);
    gTileH = gMapa.value("tileheight", 0);

    if (gMapaW <= 0 || gMapaH <= 0 || gTileW <= 0 || gTileH <= 0 ||
        !gMapa.contains("tilesets") || gMapa["tilesets"].empty()) {
        TraceLog(LOG_ERROR, "Mapa com dimensoes ou tilesets invalidos");
        return false;
    }

    const auto& tileset = gMapa["tilesets"][0];
    gFirstGid = tileset.value("firstgid", 1);
    gAtlasCols = tileset.value("columns", 1);
    gAtlas = LoadTexture(CAMINHO_ATLAS);
    if (gAtlas.id == 0) {
        TraceLog(LOG_ERROR, "Falha ao carregar o atlas: %s", CAMINHO_ATLAS);
        return false;
    }
    SetTextureFilter(gAtlas, TEXTURE_FILTER_POINT);

    if (!gMapa.contains("layers") || !gMapa["layers"].is_array()) {
        TraceLog(LOG_ERROR, "Mapa sem lista valida de layers");
        return false;
    }

    const auto& layers = gMapa["layers"];
    const auto itGround = std::find_if(layers.begin(), layers.end(), [](const json& layer) {
        return layer.value("type", "") == "tilelayer" && layer.value("name", "") == "Ground";
    });
    const auto itDecor = std::find_if(layers.begin(), layers.end(), [](const json& layer) {
        return layer.value("type", "") == "tilelayer" && layer.value("name", "") == "Decor";
    });
    const auto itOver = std::find_if(layers.begin(), layers.end(), [](const json& layer) {
        return layer.value("type", "") == "tilelayer" && layer.value("name", "") == "Over";
    });

    gLayerGround = (itGround != layers.end()) ? *itGround : json();
    gLayerDecor = (itDecor != layers.end()) ? *itDecor : json();
    gLayerOver = (itOver != layers.end()) ? *itOver : json();

    gColisores.clear();
    for (const auto& layer : layers) {
        if (layer.value("type", "") != "objectgroup" ||
            layer.value("name", "") != "Collision") continue;
        if (!layer.contains("objects") || !layer["objects"].is_array()) continue;

        for (const auto& object : layer["objects"]) {
            gColisores.push_back(Rectangle{
                object.value("x", 0.0f), object.value("y", 0.0f),
                object.value("width", 0.0f), object.value("height", 0.0f)
            });
        }
    }
    return true;
}

void Map_DrawGround() {
    if (!gLayerGround.is_null())
        DesenharLayerTiles(gAtlas, gFirstGid, gAtlasCols, gTileW, gTileH, gMapaW, gMapaH, gLayerGround);
}
void Map_DrawDecor() {
    if (!gLayerDecor.is_null())
        DesenharLayerTiles(gAtlas, gFirstGid, gAtlasCols, gTileW, gTileH, gMapaW, gMapaH, gLayerDecor);
}
void Map_DrawOver() {
    if (!gLayerOver.is_null())
        DesenharLayerTiles(gAtlas, gFirstGid, gAtlasCols, gTileW, gTileH, gMapaW, gMapaH, gLayerOver);
}

void Map_Unload() {
    if (gAtlas.id) UnloadTexture(gAtlas);
    gAtlas = {};
    gMapa = json();
    gLayerGround = json();
    gLayerDecor = json();
    gLayerOver = json();
    gColisores.clear();
    gMapaW = gMapaH = gTileW = gTileH = 0;
    gFirstGid = 1;
    gAtlasCols = 1;
}
