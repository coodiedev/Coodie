#include <raylib.h>

int main()
{
    InitWindow(1000, 1000, "dodging");
    SetTargetFPS(120);
    int x = 500;
    int y = 500;
    while (!WindowShouldClose())
    {
        if (IsKeyDown(KEY_W))
        {
            y -= 10;
        }
        if (IsKeyDown(KEY_S))
        {
            y += 10;
        }
        if(IsKeyDown(KEY_A))
        {
            x -= 10;
        }
        if(IsKeyDown(KEY_D))
        {
            x += 10;
        }   
        BeginDrawing();
            ClearBackground(BLACK);
            DrawRectangle(x, y, 200, 200, YELLOW);
        EndDrawing();
    }
    CloseWindow();
    return 0;
}