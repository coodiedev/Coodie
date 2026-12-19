#include "raylib.h"
#include <math.h>

int main()
{
    int velo = 0;
    const int screenWidth = 1000;
    const int screenHeight = 800;
    InitWindow(screenWidth, screenHeight, "raylib [core] example - 2d camera");
    Rectangle player = { 400, 280, 40, 40 };
    Rectangle platform = { 500, 300, 100, 100 };
    Camera2D camera = { 0 };
    camera.target = Vector2{ player.x + 20.0f, player.y + 20.0f };
    camera.offset = Vector2{ GetRenderWidth()/2.0f, GetRenderHeight()/2.0f };
    camera.rotation = 0.0f;
    camera.zoom = 1.0f;
    SetTargetFPS(60);                   
    bool isGrounded = false;
    while\ (!WindowShouldClose())
    {
        if (IsKeyDown(KEY_D))
        {
            player.x += 5;
            if (CheckCollisionRecs(player, platform))
            {
                player.x = platform.x - player.width;
            }
        }
        else if (IsKeyDown(KEY_A))
        {
            player.x -= 5;
            if (CheckCollisionRecs(player, platform))
            {
                player.x = platform.x + platform.width;
            }
        }

        isGrounded = false;
        player.y += velo;
        velo++;

        if (CheckCollisionRecs(player, platform))
        {
            if (velo > 0)
            {
                player.y = platform.y - player.height;
                velo = 0;
                isGrounded = true;
            }
            else if (velo < 0)
            {
                player.y = platform.y + platform.height;
                velo = 0;
            }
        }
        if (player.y >= 410)
        {
            player.y = 410;
            velo = 0;
            isGrounded = true;
        }
        
        if (IsKeyDown(KEY_SPACE) && isGrounded)
        { 
            velo = -20;
            isGrounded = false;
        }

        camera.target = Vector2{ player.x + 20.0f, player.y + 20.0f };
        if (camera.zoom > 3.0f) camera.zoom = 3.0f;
        else if (camera.zoom < 0.1f) camera.zoom = 0.1f;

        BeginDrawing();

            ClearBackground(RAYWHITE);

            BeginMode2D(camera);
                
                DrawRectangle(-500, 450, 13020, 18000, DARKGRAY);
                DrawRectangleRec(player, RED);
                DrawRectangleRec(platform, BLACK);

            EndMode2D();

            DrawRectangle(0, 0, screenWidth, 5, RED);
            DrawRectangle(0, 5, 5, screenHeight - 10, RED);
            DrawRectangle(screenWidth - 5, 5, 5, screenHeight - 10, RED);
            DrawRectangle(0, screenHeight - 5, screenWidth, 5, RED);

            DrawRectangle(10, 10, 250, 113, Fade(SKYBLUE, 0.5f));
            DrawRectangleLines(10, 10, 250, 113, BLUE);

        EndDrawing();
    }

    CloseWindow();

    return 0;
}
