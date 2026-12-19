#include "jogo_internal.h"
#include "raylib.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

struct MapTileset { Texture2D texture{}; int first=0, count=0, cols=0, tw=0, th=0, margin=0, spacing=0; };
static std::vector<MapTileset> tilesets;

static std::string ReadFile(const char* path) {
    std::ifstream f(path);
    return f ? std::string((std::istreambuf_iterator<char>(f)), {}) : std::string();
}
static std::string ResolvePath(const std::string& path) {
    std::vector<std::string> parts; std::string part, out;
    const std::string full="assets/maps/"+path;
    for (size_t i=0;i<=full.size();++i) {
        char c=i<full.size()?full[i]:'/';
        if (c=='/' || c=='\\') {
            if (part=="..") { if (!parts.empty()) parts.pop_back(); }
            else if (!part.empty() && part!=".") parts.push_back(part);
            part.clear();
        } else part+=c;
    }
    for (const auto& p:parts) { if (!out.empty()) out+='/'; out+=p; }
    return out;
}
static const MapTileset* FindTileset(long long gid) {
    for (const auto& s:tilesets)
        if (gid>=s.first && gid<=(long long)s.first+s.count-1) return &s;
    return nullptr;
}
static bool ValidateLayer(const json& l, const char* name) {
    if (!l.is_object() || l.value("width",0)!=gMapaW || l.value("height",0)!=gMapaH ||
        !l.contains("data") || !l["data"].is_array() || l["data"].size()!=(size_t)gMapaW*gMapaH) return false;
    for (size_t i=0;i<l["data"].size();++i) {
        if (!l["data"][i].is_number_integer()) return false;
        long long gid=l["data"][i].get<long long>();
        if (gid<0 || gid>0x0FFFFFFF || (gid && !FindTileset(gid))) {
            TraceLog(LOG_ERROR,"Layer '%s': GID invalido na celula %zu",name,i); return false;
        }
    }
    return true;
}
static bool ValidateColliders(const json& layers,float ww,float wh) {
    for (const auto& l:layers) {
        if (l.value("type","")!="objectgroup" || l.value("name","")!="Collision") continue;
        if (!l.contains("objects") || !l["objects"].is_array()) return false;
        for (const auto& o:l["objects"]) {
            if (!o.is_object() || !o.contains("x") || !o["x"].is_number() ||
                !o.contains("y") || !o["y"].is_number() || !o.contains("width") || !o["width"].is_number() ||
                !o.contains("height") || !o["height"].is_number()) return false;
            float x=o["x"].get<float>(),y=o["y"].get<float>(),w=o["width"].get<float>(),h=o["height"].get<float>();
            if (!std::isfinite(x)||!std::isfinite(y)||!std::isfinite(w)||!std::isfinite(h)||x<0||y<0||w<=0||h<=0||x+w>ww||y+h>wh) return false;
        }
    }
    return true;
}
static void DrawLayer(const json& layer) {
    const auto& data=layer["data"];
    Vector2 a=GetScreenToWorld2D({0,0},gCam), b=GetScreenToWorld2D({(float)GetScreenWidth(),(float)GetScreenHeight()},gCam);
    int x0=std::max(0,(int)std::floor(std::min(a.x,b.x)/gTileW)-1), x1=std::min(gMapaW,(int)std::ceil(std::max(a.x,b.x)/gTileW)+1);
    int y0=std::max(0,(int)std::floor(std::min(a.y,b.y)/gTileH)-1), y1=std::min(gMapaH,(int)std::ceil(std::max(a.y,b.y)/gTileH)+1);
    for(int y=y0;y<y1;++y) for(int x=x0;x<x1;++x) {
        long long gid=data[y*gMapaW+x].get<long long>(); if(!gid) continue;
        const MapTileset* s=FindTileset(gid); if(!s) continue;
        int n=(int)(gid-s->first), col=n%s->cols, row=n/s->cols;
        int sx=s->margin+col*(s->tw+s->spacing), sy=s->margin+row*(s->th+s->spacing);
        DrawTextureRec(s->texture,{(float)sx,(float)sy,(float)s->tw,(float)s->th},{(float)(x*gTileW),(float)(y*gTileH)},WHITE);
    }
}

bool Map_Load() {
    Map_Unload();
    const auto fail=[](){Map_Unload();return false;};
    try {
        std::string text=ReadFile("assets/maps/map.json"); if(text.empty()) return fail();
        gMapa=json::parse(text); if(!gMapa.is_object()) return fail();
        gMapaW=gMapa.value("width",0); gMapaH=gMapa.value("height",0);
        gTileW=gMapa.value("tilewidth",0); gTileH=gMapa.value("tileheight",0);
        if(gMapaW<=0||gMapaH<=0||gTileW<=0||gTileH<=0||!gMapa.contains("tilesets")||!gMapa["tilesets"].is_array()||gMapa["tilesets"].empty()) return fail();
        for(const auto& d:gMapa["tilesets"]) {
            if(!d.is_object()||!d.contains("image")||!d["image"].is_string()) return fail();
            MapTileset s{}; s.first=d.value("firstgid",0); s.cols=d.value("columns",0); s.count=d.value("tilecount",0);
            s.tw=d.value("tilewidth",0); s.th=d.value("tileheight",0); s.margin=d.value("margin",0); s.spacing=d.value("spacing",0);
            std::string path=ResolvePath(d["image"].get<std::string>());
            if(s.first<=0||s.cols<=0||s.count<=0||s.tw!=gTileW||s.th!=gTileH||s.margin<0||s.spacing<0||(long long)s.first+s.count-1>0x0FFFFFFF) return fail();
            tilesets.push_back(s); MapTileset& loaded=tilesets.back(); loaded.texture=LoadTexture(path.c_str());
            if(!loaded.texture.id) { TraceLog(LOG_ERROR,"Falha ao carregar tileset: %s",path.c_str()); return fail(); }
            SetTextureFilter(loaded.texture,TEXTURE_FILTER_POINT);
            int uw=loaded.texture.width-2*loaded.margin+loaded.spacing, uh=loaded.texture.height-2*loaded.margin+loaded.spacing;
            int cols=uw>0?uw/(loaded.tw+loaded.spacing):0, rows=uh>0?uh/(loaded.th+loaded.spacing):0;
            if(cols<loaded.cols||rows<=0||(long long)loaded.cols*rows<loaded.count) return fail();
        }
        std::sort(tilesets.begin(),tilesets.end(),[](const MapTileset&a,const MapTileset&b){return a.first<b.first;});
        for(size_t i=1;i<tilesets.size();++i) if(tilesets[i].first<=(long long)tilesets[i-1].first+tilesets[i-1].count-1) return fail();
        if(!gMapa.contains("layers")||!gMapa["layers"].is_array()) return fail();
        const auto& layers=gMapa["layers"];
        auto find=[&layers](const char* n){return std::find_if(layers.begin(),layers.end(),[n](const json& l){return l.is_object()&&l.value("type","")=="tilelayer"&&l.value("name","")==n;});};
        auto ground=find("Ground"),decor=find("Decor"),over=find("Over");
        if(ground==layers.end()||decor==layers.end()||over==layers.end()||!ValidateLayer(*ground,"Ground")||!ValidateLayer(*decor,"Decor")||!ValidateLayer(*over,"Over")) return fail();
        if(!ValidateColliders(layers,(float)gMapaW*gTileW,(float)gMapaH*gTileH)) return fail();
        gLayerGround=*ground; gLayerDecor=*decor; gLayerOver=*over;
        for(const auto& l:layers) if(l.value("type","")=="objectgroup"&&l.value("name","")=="Collision")
            for(const auto& o:l["objects"]) gColisores.push_back({o["x"].get<float>(),o["y"].get<float>(),o["width"].get<float>(),o["height"].get<float>()});
        return true;
    } catch(const std::exception& e) { TraceLog(LOG_ERROR,"Erro ao carregar mapa: %s",e.what()); }
    return fail();
}
void Map_DrawGround(){if(!gLayerGround.is_null())DrawLayer(gLayerGround);}
void Map_DrawDecor(){if(!gLayerDecor.is_null())DrawLayer(gLayerDecor);}
void Map_DrawOver(){if(!gLayerOver.is_null())DrawLayer(gLayerOver);}
void Map_Unload(){
    InvalidateColliderIndex();
    for(auto& s:tilesets) if(s.texture.id) UnloadTexture(s.texture);
    tilesets.clear(); gMapa=json(); gLayerGround=json(); gLayerDecor=json(); gLayerOver=json();
    gColisores.clear(); gMapaW=gMapaH=gTileW=gTileH=0;
}
