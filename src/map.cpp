#include "jogo_internal.h"
#include "game_rules.h"
#include "raylib.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>
#include <string>

// Lê um ficheiro de texto completo; devolve uma string vazia se não for possível abri-lo.
static std::string LerFicheiroTexto(const char* caminho) {
    std::ifstream ficheiro(caminho);
    if (!ficheiro) return {};
    return std::string((std::istreambuf_iterator<char>(ficheiro)), {});
}

// Confirma dimensões, quantidade de células e intervalo de GIDs de uma layer do Tiled.
static bool ValidarLayerTiles(const json& layer, int mapaW, int mapaH,
                              int firstgid, int tilecount, const char* nome) {
    if (!layer.is_object() ||
        layer.value("width", 0) != mapaW ||
        layer.value("height", 0) != mapaH ||
        !layer.contains("data") || !layer["data"].is_array()) {
        TraceLog(LOG_ERROR, "Layer '%s' tem dimensoes ou dados invalidos", nome);
        return false;
    }

    const json& data = layer["data"];
    const size_t expectedSize = static_cast<size_t>(mapaW) * static_cast<size_t>(mapaH);
    if (data.size() != expectedSize) {
        TraceLog(LOG_ERROR, "Layer '%s': esperados %zu GIDs, encontrados %zu",
                 nome, expectedSize, data.size());
        return false;
    }

    const long long maxGid = static_cast<long long>(firstgid) + tilecount - 1;
    for (size_t i = 0; i < data.size(); ++i) {
        if (!data[i].is_number_integer()) {
            TraceLog(LOG_ERROR, "Layer '%s': GID nao inteiro na celula %zu", nome, i);
            return false;
        }
        const long long gid = data[i].get<long long>();
        if (!IsValidTileGid(gid, firstgid, tilecount)) {
            TraceLog(LOG_ERROR, "Layer '%s': GID %lld invalido na celula %zu",
                     nome, gid, i);
            return false;
        }
    }
    return true;
}

// Valida os objetos da layer Collision e impede coordenadas inválidas ou fora do mapa.
static bool ValidarColisores(const json& layers, float worldW, float worldH) {
    for (const auto& layer : layers) {
        if (layer.value("type", "") != "objectgroup" ||
            layer.value("name", "") != "Collision") continue;

        if (!layer.contains("objects") || !layer["objects"].is_array()) {
            TraceLog(LOG_ERROR, "Layer Collision sem uma lista valida de objetos");
            return false;
        }

        for (const auto& object : layer["objects"]) {
            if (!object.is_object() ||
                !object.contains("x") || !object["x"].is_number() ||
                !object.contains("y") || !object["y"].is_number() ||
                !object.contains("width") || !object["width"].is_number() ||
                !object.contains("height") || !object["height"].is_number()) {
                TraceLog(LOG_ERROR, "Objeto de colisao com coordenadas invalidas");
                return false;
            }

            const float x = object["x"].get<float>();
            const float y = object["y"].get<float>();
            const float width = object["width"].get<float>();
            const float height = object["height"].get<float>();
            if (!std::isfinite(x) || !std::isfinite(y) ||
                !std::isfinite(width) || !std::isfinite(height) ||
                x < 0.0f || y < 0.0f || width <= 0.0f || height <= 0.0f ||
                x + width > worldW || y + height > worldH) {
                TraceLog(LOG_ERROR, "Objeto de colisao fora dos limites do mapa");
                return false;
            }
        }
    }
    return true;
}

// Converte cada GID numa posição do atlas e desenha o tile na respetiva célula do mundo.
static void DesenharLayerTiles(Texture2D atlas, int firstgid, int colunasAtlas,
                               int tileW, int tileH, int mapaW, int mapaH,
                               const json& layer) {
    const auto& data = layer["data"];

    // A câmara já está ativa neste ponto; converte os cantos do ecrã para o mundo.
    const Vector2 worldTopLeft = GetScreenToWorld2D({0.0f, 0.0f}, gCam);
    const Vector2 worldBottomRight = GetScreenToWorld2D(
        {(float)GetScreenWidth(), (float)GetScreenHeight()}, gCam);
    const float minWorldX = std::min(worldTopLeft.x, worldBottomRight.x);
    const float maxWorldX = std::max(worldTopLeft.x, worldBottomRight.x);
    const float minWorldY = std::min(worldTopLeft.y, worldBottomRight.y);
    const float maxWorldY = std::max(worldTopLeft.y, worldBottomRight.y);
    // Margem de uma célula para não cortar tiles parcialmente visíveis nas extremidades.
    const int firstX = std::max(0, (int)std::floor(minWorldX / tileW) - 1);
    const int lastX = std::min(mapaW, (int)std::ceil(maxWorldX / tileW) + 1);
    const int firstY = std::max(0, (int)std::floor(minWorldY / tileH) - 1);
    const int lastY = std::min(mapaH, (int)std::ceil(maxWorldY / tileH) + 1);

    for (int y = firstY; y < lastY; ++y) {
        for (int x = firstX; x < lastX; ++x) {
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

// Carrega e valida o JSON, o tileset, o atlas, as layers e os colisores do mapa.
// Em qualquer falha, chama Map_Unload para evitar recursos ou dados parciais.
bool Map_Load() {
    Map_Unload();
    const char* CAMINHO_MAPA = "assets/maps/map.json";
    const char* CAMINHO_ATLAS = "assets/tilesets/tiles.png";

    try {
        const std::string conteudo = LerFicheiroTexto(CAMINHO_MAPA);
        if (conteudo.empty()) {
            TraceLog(LOG_ERROR, "Nao foi possivel ler o ficheiro do mapa: %s", CAMINHO_MAPA);
            return false;
        }
        gMapa = json::parse(conteudo);

        if (!gMapa.is_object()) {
            TraceLog(LOG_ERROR, "A raiz do mapa JSON nao e um objeto");
            Map_Unload();
            return false;
        }

        gMapaW = gMapa.value("width", 0);
        gMapaH = gMapa.value("height", 0);
        gTileW = gMapa.value("tilewidth", 0);
        gTileH = gMapa.value("tileheight", 0);

        if (gMapaW <= 0 || gMapaH <= 0 || gTileW <= 0 || gTileH <= 0 ||
            !gMapa.contains("tilesets") || !gMapa["tilesets"].is_array() ||
            gMapa["tilesets"].empty()) {
            TraceLog(LOG_ERROR, "Mapa com dimensoes ou tilesets invalidos");
            Map_Unload();
            return false;
        }

        const auto& tileset = gMapa["tilesets"][0];
        if (!tileset.is_object()) {
            TraceLog(LOG_ERROR, "Primeiro tileset com estrutura invalida");
            Map_Unload();
            return false;
        }

        gFirstGid = tileset.value("firstgid", 0);
        gAtlasCols = tileset.value("columns", 0);
        const int tilecount = tileset.value("tilecount", 0);
        const int tilesetTileW = tileset.value("tilewidth", 0);
        const int tilesetTileH = tileset.value("tileheight", 0);
        if (gFirstGid <= 0 || gAtlasCols <= 0 || tilecount <= 0 ||
            tilesetTileW != gTileW || tilesetTileH != gTileH) {
            TraceLog(LOG_ERROR, "Metadados do primeiro tileset invalidos ou incompativeis");
            Map_Unload();
            return false;
        }

        gAtlas = LoadTexture(CAMINHO_ATLAS);
        if (gAtlas.id == 0) {
            TraceLog(LOG_ERROR, "Falha ao carregar o atlas: %s", CAMINHO_ATLAS);
            Map_Unload();
            return false;
        }
        SetTextureFilter(gAtlas, TEXTURE_FILTER_POINT);

        const int atlasRows = gAtlas.height / gTileH;
        if (gAtlas.width < gAtlasCols * gTileW ||
            atlasRows <= 0 ||
            tilecount > gAtlasCols * atlasRows) {
            TraceLog(LOG_ERROR, "Dimensoes do atlas incompativeis com o tileset");
            Map_Unload();
            return false;
        }

        if (!gMapa.contains("layers") || !gMapa["layers"].is_array()) {
            TraceLog(LOG_ERROR, "Mapa sem lista valida de layers");
            Map_Unload();
            return false;
        }

        const auto& layers = gMapa["layers"];
        const auto itGround = std::find_if(layers.begin(), layers.end(), [](const json& layer) {
            return layer.is_object() && layer.value("type", "") == "tilelayer" &&
                   layer.value("name", "") == "Ground";
        });
        const auto itDecor = std::find_if(layers.begin(), layers.end(), [](const json& layer) {
            return layer.is_object() && layer.value("type", "") == "tilelayer" &&
                   layer.value("name", "") == "Decor";
        });
        const auto itOver = std::find_if(layers.begin(), layers.end(), [](const json& layer) {
            return layer.is_object() && layer.value("type", "") == "tilelayer" &&
                   layer.value("name", "") == "Over";
        });

        if (itGround == layers.end() || itDecor == layers.end() || itOver == layers.end()) {
            TraceLog(LOG_ERROR, "Mapa sem uma das layers obrigatorias: Ground, Decor ou Over");
            Map_Unload();
            return false;
        }

        if (!ValidarLayerTiles(*itGround, gMapaW, gMapaH, gFirstGid, tilecount, "Ground") ||
            !ValidarLayerTiles(*itDecor, gMapaW, gMapaH, gFirstGid, tilecount, "Decor") ||
            !ValidarLayerTiles(*itOver, gMapaW, gMapaH, gFirstGid, tilecount, "Over")) {
            Map_Unload();
            return false;
        }

        const float worldW = static_cast<float>(gMapaW) * gTileW;
        const float worldH = static_cast<float>(gMapaH) * gTileH;
        if (!ValidarColisores(layers, worldW, worldH)) {
            Map_Unload();
            return false;
        }

        gLayerGround = *itGround;
        gLayerDecor = *itDecor;
        gLayerOver = *itOver;

        gColisores.clear();
        for (const auto& layer : layers) {
            if (layer.value("type", "") != "objectgroup" ||
                layer.value("name", "") != "Collision") continue;
            for (const auto& object : layer["objects"]) {
                gColisores.push_back(Rectangle{
                    object["x"].get<float>(), object["y"].get<float>(),
                    object["width"].get<float>(), object["height"].get<float>()
                });
            }
        }
        return true;
    } catch (const json::exception& e) {
        TraceLog(LOG_ERROR, "Estrutura JSON do mapa invalida: %s", e.what());
    } catch (const std::exception& e) {
        TraceLog(LOG_ERROR, "Erro ao carregar o mapa: %s", e.what());
    }

    Map_Unload();
    return false;
}

// Desenha a layer de chão, que fica por baixo das restantes entidades.
void Map_DrawGround() {
    if (!gLayerGround.is_null())
        DesenharLayerTiles(gAtlas, gFirstGid, gAtlasCols, gTileW, gTileH, gMapaW, gMapaH, gLayerGround);
}
// Desenha a layer decorativa intermédia.
void Map_DrawDecor() {
    if (!gLayerDecor.is_null())
        DesenharLayerTiles(gAtlas, gFirstGid, gAtlasCols, gTileW, gTileH, gMapaW, gMapaH, gLayerDecor);
}
// Desenha a layer superior, usada para elementos que devem tapar o jogador.
void Map_DrawOver() {
    if (!gLayerOver.is_null())
        DesenharLayerTiles(gAtlas, gFirstGid, gAtlasCols, gTileW, gTileH, gMapaW, gMapaH, gLayerOver);
}

// Liberta a textura do atlas e reinicializa todos os dados associados ao mapa.
void Map_Unload() {
    InvalidateColliderIndex();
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
