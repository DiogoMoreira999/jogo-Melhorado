#include "jogo_internal.h"
#include "raylib.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

// Lê um ficheiro de texto completo; devolve uma string vazia se não for possível abri-lo.
static std::string LerFicheiroTexto(const char* caminho) {
    std::ifstream ficheiro(caminho);
    if (!ficheiro) return {};
    return std::string((std::istreambuf_iterator<char>(ficheiro)), {});
}

// Normaliza caminhos relativos, resolvendo segmentos "." e ".." sem depender de C++17.
static std::string NormalizarCaminho(const std::string& caminho) {
    std::vector<std::string> partes;
    std::string parte;

    for (size_t i = 0; i <= caminho.size(); ++i) {
        const char c = (i < caminho.size()) ? caminho[i] : '/';
        if (c == '/' || c == '\\') {
            if (parte == "..") {
                if (!partes.empty()) partes.pop_back();
            } else if (!parte.empty() && parte != ".") {
                partes.push_back(parte);
            }
            parte.clear();
        } else {
            parte += c;
        }
    }

    std::string resultado;
    for (const std::string& segmento : partes) {
        if (!resultado.empty()) resultado += '/';
        resultado += segmento;
    }
    return resultado;
}

// Converte o caminho da imagem exportado pelo Tiled num caminho relativo à raiz do projeto.
static std::string ResolverCaminhoImagem(const std::string& imagem) {
    return NormalizarCaminho(std::string("assets/maps/") + imagem);
}

// Procura o tileset responsável por um GID global, respeitando os firstgid e tilecount.
static const MapTileset* EncontrarTileset(int gid) {
    for (const MapTileset& tileset : gTilesets) {
        const int ultimoGid = tileset.firstGid + tileset.tileCount - 1;
        if (gid >= tileset.firstGid && gid <= ultimoGid) return &tileset;
    }
    return nullptr;
}

// Confirma dimensões, quantidade de células e se todos os GIDs pertencem a algum tileset.
static bool ValidarLayerTiles(const json& layer, int mapaW, int mapaH, const char* nome) {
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

    for (size_t i = 0; i < data.size(); ++i) {
        if (!data[i].is_number_integer()) {
            TraceLog(LOG_ERROR, "Layer '%s': GID nao inteiro na celula %zu", nome, i);
            return false;
        }

        const long long gid = data[i].get<long long>();
        if (gid < 0 || (gid != 0 && (gid > 0x0FFFFFFF || !EncontrarTileset(static_cast<int>(gid))))) {
            TraceLog(LOG_ERROR, "Layer '%s': GID %lld sem tileset valido na celula %zu",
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

// Desenha um GID usando o atlas correspondente, incluindo margem e espaçamento do Tiled.
static void DesenharTile(int gid, int x, int y) {
    const MapTileset* tileset = EncontrarTileset(gid);
    if (!tileset) return;

    const int indice = gid - tileset->firstGid;
    const int coluna = indice % tileset->columns;
    const int linha = indice / tileset->columns;
    const int origemX = tileset->margin + coluna * (tileset->tileWidth + tileset->spacing);
    const int origemY = tileset->margin + linha * (tileset->tileHeight + tileset->spacing);

    DrawTextureRec(tileset->texture,
        Rectangle{(float)origemX, (float)origemY,
                  (float)tileset->tileWidth, (float)tileset->tileHeight},
        Vector2{(float)(x * gTileW), (float)(y * gTileH)}, WHITE);
}

// Percorre a layer e delega cada célula ao tileset identificado pelo seu GID global.
static void DesenharLayerTiles(const json& layer) {
    const auto& data = layer["data"];
    for (int y = 0; y < gMapaH; ++y) {
        for (int x = 0; x < gMapaW; ++x) {
            const int gid = data[y * gMapaW + x].get<int>();
            if (gid != 0) DesenharTile(gid, x, y);
        }
    }
}

// Carrega e valida todos os tilesets, atlas, layers e colisores definidos no mapa Tiled.
bool Map_Load() {
    Map_Unload();
    const char* CAMINHO_MAPA = "assets/maps/map.json";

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

        // Carrega cada tileset embutido no JSON e guarda o seu intervalo de GIDs.
        for (const auto& definicao : gMapa["tilesets"]) {
            if (!definicao.is_object() || !definicao.contains("image") ||
                !definicao["image"].is_string()) {
                TraceLog(LOG_ERROR, "Tileset externo ou sem imagem nao e suportado");
                Map_Unload();
                return false;
            }

            MapTileset tileset{};
            tileset.firstGid = definicao.value("firstgid", 0);
            tileset.columns = definicao.value("columns", 0);
            tileset.tileCount = definicao.value("tilecount", 0);
            tileset.tileWidth = definicao.value("tilewidth", 0);
            tileset.tileHeight = definicao.value("tileheight", 0);
            tileset.margin = definicao.value("margin", 0);
            tileset.spacing = definicao.value("spacing", 0);
            const std::string caminhoImagem = ResolverCaminhoImagem(definicao["image"].get<std::string>());

            if (tileset.firstGid <= 0 || tileset.columns <= 0 || tileset.tileCount <= 0 ||
                tileset.tileWidth != gTileW || tileset.tileHeight != gTileH ||
                tileset.margin < 0 || tileset.spacing < 0) {
                TraceLog(LOG_ERROR, "Metadados invalidos no tileset: %s", caminhoImagem.c_str());
                Map_Unload();
                return false;
            }

            tileset.texture = LoadTexture(caminhoImagem.c_str());
            if (tileset.texture.id == 0) {
                TraceLog(LOG_ERROR, "Falha ao carregar tileset: %s", caminhoImagem.c_str());
                Map_Unload();
                return false;
            }
            SetTextureFilter(tileset.texture, TEXTURE_FILTER_POINT);

            // Calcula quantas células cabem realmente na imagem, tendo em conta margem e spacing.
            const int larguraUtil = tileset.texture.width - 2 * tileset.margin + tileset.spacing;
            const int alturaUtil = tileset.texture.height - 2 * tileset.margin + tileset.spacing;
            const int colunasDisponiveis = (larguraUtil > 0)
                ? larguraUtil / (tileset.tileWidth + tileset.spacing) : 0;
            const int linhasDisponiveis = (alturaUtil > 0)
                ? alturaUtil / (tileset.tileHeight + tileset.spacing) : 0;

            if (colunasDisponiveis < tileset.columns ||
                static_cast<long long>(tileset.columns) * linhasDisponiveis < tileset.tileCount) {
                TraceLog(LOG_ERROR, "Imagem incompativel com os metadados do tileset: %s",
                         caminhoImagem.c_str());
                Map_Unload();
                return false;
            }

            gTilesets.push_back(tileset);
        }

        // Ordena os tilesets por firstgid e rejeita intervalos de GIDs sobrepostos.
        std::sort(gTilesets.begin(), gTilesets.end(),
                  [](const MapTileset& a, const MapTileset& b) {
                      return a.firstGid < b.firstGid;
                  });
        for (size_t i = 1; i < gTilesets.size(); ++i) {
            const long long fimAnterior = static_cast<long long>(gTilesets[i - 1].firstGid) +
                                          gTilesets[i - 1].tileCount - 1;
            if (gTilesets[i].firstGid <= fimAnterior) {
                TraceLog(LOG_ERROR, "Intervalos de GID dos tilesets sobrepostos");
                Map_Unload();
                return false;
            }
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

        if (!ValidarLayerTiles(*itGround, gMapaW, gMapaH, "Ground") ||
            !ValidarLayerTiles(*itDecor, gMapaW, gMapaH, "Decor") ||
            !ValidarLayerTiles(*itOver, gMapaW, gMapaH, "Over")) {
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

        // Converte os objetos da layer Collision em retângulos usados pelo sistema físico.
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
    if (!gLayerGround.is_null()) DesenharLayerTiles(gLayerGround);
}
// Desenha a layer decorativa intermédia.
void Map_DrawDecor() {
    if (!gLayerDecor.is_null()) DesenharLayerTiles(gLayerDecor);
}
// Desenha a layer superior, usada para elementos que devem tapar o jogador.
void Map_DrawOver() {
    if (!gLayerOver.is_null()) DesenharLayerTiles(gLayerOver);
}

// Liberta todas as texturas dos tilesets e reinicializa os dados associados ao mapa.
void Map_Unload() {
    for (MapTileset& tileset : gTilesets) {
        if (tileset.texture.id) UnloadTexture(tileset.texture);
    }
    gTilesets.clear();
    gMapa = json();
    gLayerGround = json();
    gLayerDecor = json();
    gLayerOver = json();
    gColisores.clear();
    gMapaW = gMapaH = gTileW = gTileH = 0;
}
