#include "raylib.h"
#include <new>

#if defined(_WIN32)
    #define GAME_API extern "C" __declspec(dllexport)
#else
    #define GAME_API extern "C"
#endif
struct State {
    bool initialized = false;
    Vector2 pos = { 400.0f, 900.0f };
    Vector2 size = {100.0f, 100.0f};
    float speed = 300.0f;
    int score = 0;
};

GAME_API void UpdateAndRender(void* rawMemory, bool reset) {
    State* s = static_cast<State*>(rawMemory);

    if (!s->initialized || reset) {
        new (s) State();
        s->initialized = true;
    }

    float dt = GetFrameTime();

    // Edit Place
    s->speed = 350.0f;

    if (IsKeyDown(KEY_RIGHT) || IsKeyDown(KEY_D)) s->pos.x += s->speed * dt;
    if (IsKeyDown(KEY_LEFT)  || IsKeyDown(KEY_A)) s->pos.x -= s->speed * dt;

    BeginDrawing();
        ClearBackground(RAYWHITE);
        DrawRectangleV(s->pos, s->size, RED);
        DrawText("WASD: Move ", 20, 20, 20, DARKGRAY);
        DrawText(TextFormat("Score: %d", s->score), 20, 50, 24, BLACK);
    EndDrawing();
}

#ifdef RELEASE_BUILD
#include <vector>

int main() {
    InitWindow(800, 450, "My Finished Game");
    SetTargetFPS(60);

    std::vector<unsigned char> gameMemory(1024 * 1024, 0);

    while (!WindowShouldClose()) {
        UpdateAndRender(gameMemory.data(), false);
    }

    CloseWindow();
    return 0;
}
#endif

