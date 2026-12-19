#pragma once

#include "raylib.h"
#include <cmath>

// Gere os frames de uma spritesheet horizontal.
struct TiraAnim {
    Texture2D tex{};
    int colunas = 1;
    int frameW = 0;
    int frameH = 0;
    int frameAtual = 0;
    float tempo = 0.0f;
    float durFrame = 0.1f;

    // Carrega e valida a spritesheet.
    bool Carregar(const char* caminho, int COLUNAS, float fps) {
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

    // Avança a animação e indica quando uma sequência sem repetição termina.
    bool Atualizar(float dt, bool tocar, bool repetir = true) {
        if (!tocar || durFrame >= 999999.0f) {
            frameAtual = 0;
            tempo = 0.0f;
            return false;
        }

        tempo += dt;
        while (tempo >= durFrame) {
            tempo -= durFrame;
            if (frameAtual + 1 < colunas) {
                ++frameAtual;
            } else if (repetir) {
                frameAtual = 0;
            } else {
                return true;
            }
        }
        return false;
    }

    // Obtém a região da textura do frame atual, com opção de espelhamento horizontal.
    Rectangle ObterSrc(bool inverterX = false) const {
        Rectangle retangulo{
            static_cast<float>(frameAtual * frameW),
            0.0f,
            static_cast<float>(frameW),
            static_cast<float>(frameH)
        };

        if (inverterX) {
            retangulo.width = -retangulo.width;
            retangulo.x += frameW;
        }
        return retangulo;
    }

    // Liberta a textura e repõe o estado inicial.
    void Libertar() {
        if (tex.id) UnloadTexture(tex);

        tex = {};
        colunas = 1;
        frameW = 0;
        frameH = 0;
        frameAtual = 0;
        tempo = 0.0f;
        durFrame = 0.1f;
    }
};

// Seleciona, atualiza e desenha a animação atual do jogador.
struct AnimadorJogador {
    TiraAnim idle;
    TiraAnim walk;
    TiraAnim run;
    TiraAnim attack;
    TiraAnim hurt;

    enum Estado { IDLE, WALK, RUN, ATTACK, HURT } estado = IDLE;

    bool inverterX = false;
    float escala = 1.0f;
    bool ataqueEmCurso = false;
    bool danoEmCurso = false;

    int FrameW() const {
        return idle.frameW ? idle.frameW :
               walk.frameW ? walk.frameW :
               run.frameW ? run.frameW : attack.frameW;
    }

    int FrameH() const {
        return idle.frameH ? idle.frameH :
               walk.frameH ? walk.frameH :
               run.frameH ? run.frameH : attack.frameH;
    }

    // Escolhe entre IDLE, WALK, RUN, ATTACK e HURT e atualiza o frame ativo.
    void Atualizar(float dt, Vector2 velocidade, bool isRunning) {
        if (velocidade.x != 0.0f) inverterX = (velocidade.x < 0.0f);

        const bool aMover = (velocidade.x != 0.0f || velocidade.y != 0.0f);
        const Estado movimento = !aMover ? IDLE : isRunning ? RUN : WALK;

        if (danoEmCurso) {
            estado = HURT;
            if (hurt.Atualizar(dt, true, false)) danoEmCurso = false;
        } else {
            if (IsKeyPressed(KEY_SPACE) && attack.tex.id) {
                ataqueEmCurso = true;
                attack.frameAtual = 0;
                attack.tempo = 0.0f;
            }

            estado = ataqueEmCurso ? ATTACK : movimento;
            if (ataqueEmCurso && attack.Atualizar(dt, true, false)) {
                ataqueEmCurso = false;
            }
        }

        idle.Atualizar(dt, estado == IDLE);
        walk.Atualizar(dt, estado == WALK);
        run.Atualizar(dt, estado == RUN);
    }

    // Inicia a animação de dano, se existir uma spritesheet HURT.
    void IniciarHurt() {
        if (!hurt.tex.id) return;

        danoEmCurso = true;
        hurt.frameAtual = 0;
        hurt.tempo = 0.0f;
    }

    // Desenha o frame atual alinhado com o centro do hitbox físico.
    void DesenharNoCentroDoHitbox(const Rectangle& hit) const {
        const TiraAnim* animacao =
            (estado == HURT) ? &hurt :
            (estado == ATTACK) ? &attack :
            (estado == RUN) ? &run :
            (estado == WALK) ? &walk : &idle;

        const float drawW = animacao->frameW * escala;
        const float drawH = animacao->frameH * escala;
        const float drawX = hit.x + (hit.width - drawW) * 0.5f;
        const float drawY = hit.y + (hit.height - drawH) * 0.8f;

        DrawTexturePro(
            animacao->tex,
            animacao->ObterSrc(inverterX),
            Rectangle{drawX, drawY, drawW, drawH},
            Vector2{0, 0},
            0.0f,
            WHITE
        );
    }

    // Liberta todas as spritesheets e reinicia os estados de ataque e dano.
    void Libertar() {
        idle.Libertar();
        walk.Libertar();
        run.Libertar();
        attack.Libertar();
        hurt.Libertar();
        ataqueEmCurso = false;
        danoEmCurso = false;
        estado = IDLE;
        inverterX = false;
    }
};
