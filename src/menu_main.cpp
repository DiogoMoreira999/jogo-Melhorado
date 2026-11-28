#include "menu_main.h"
#include "raylib.h"

namespace {
bool Clicked(Rectangle rectangle){
    return CheckCollisionPointRec(GetMousePosition(), rectangle) && IsMouseButtonPressed(MOUSE_LEFT_BUTTON);
}

void Button(Rectangle rectangle, const char* label){
    const bool hover = CheckCollisionPointRec(GetMousePosition(), rectangle);
    DrawRectangleRec(rectangle, hover ? Color{55, 92, 150, 255} : Color{35, 57, 96, 255});
    DrawRectangleLinesEx(rectangle, 2.0f, hover ? GOLD : RAYWHITE);
    DrawText(label, (int)(rectangle.x + (rectangle.width - MeasureText(label, 26))*0.5f), (int)rectangle.y + 18, 26, RAYWHITE);
}
}

void MenuMain_Update(GameState& G, float){
    if (Clicked({330, 355, 240, 70}) || IsKeyPressed(KEY_ENTER)) G.screen = MENU_PLAYER;
    if (Clicked({330, 445, 240, 55}) || IsKeyPressed(KEY_ESCAPE)) CloseWindow();
}

void MenuMain_Draw(GameState&){
    ClearBackground(Color{12, 20, 42, 255});
    const char* title = "SURVIVORS";
    DrawText(title, (GetScreenWidth() - MeasureText(title, 64))/2, 165, 64, GOLD);
    DrawText("Sobrevive. Evolui. Derrota as hordas.", (GetScreenWidth() - MeasureText("Sobrevive. Evolui. Derrota as hordas.", 22))/2, 250, 22, LIGHTGRAY);
    Button({330, 355, 240, 70}, "JOGAR");
    Button({330, 445, 240, 55}, "SAIR");
}
