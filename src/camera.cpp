#include "jogo_internal.h"
#include "raylib.h"
#include "raymath.h"

// Atualiza o alvo da câmara para o centro do jogador e limita a vista aos limites do mapa.
// Se o mapa for menor do que a área visível, centra a câmara nesse eixo.
void Camera_Update(float mundoW, float mundoH) {
    const float halfW = (float)GetScreenWidth() * 0.5f / gCam.zoom;
    const float halfH = (float)GetScreenHeight() * 0.5f / gCam.zoom;
    gCam.target = Vector2{gHitbox.x + gHitbox.width * 0.5f,
                          gHitbox.y + gHitbox.height * 0.5f};
    gCam.target.x = (mundoW > halfW * 2) ? Clamp(gCam.target.x, halfW, mundoW - halfW) : mundoW * 0.5f;
    gCam.target.y = (mundoH > halfH * 2) ? Clamp(gCam.target.y, halfH, mundoH - halfH) : mundoH * 0.5f;
}
