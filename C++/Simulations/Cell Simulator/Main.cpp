#include <iostream>
#include <raylib.h>

#define SCREEN_WIDTH 800
#define SCREEN_HEIGHT 450
#define CELL_SIZE 7

#define GRID_WIDTH (SCREEN_WIDTH / CELL_SIZE)
#define GRID_HEIGHT (SCREEN_HEIGHT / CELL_SIZE)

int main(void)
{
    InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "Cell Simulator");
    SetTargetFPS(60);

    static int pixels[GRID_WIDTH][GRID_HEIGHT] = {0};
    static int nextPixels[GRID_WIDTH][GRID_HEIGHT] = {0};

    bool start = false;
    float timer = 0.0f;
    float updateInterval = 0.1f;

    while (!WindowShouldClose())
    {
        if (IsMouseButtonDown(MOUSE_BUTTON_LEFT))
        {
            int x = GetMouseX() / CELL_SIZE;
            int y = GetMouseY() / CELL_SIZE;

            if (x >= 0 && x < GRID_WIDTH && y >= 0 && y < GRID_HEIGHT)
            {
                pixels[x][y] = 1;
            }
        }

        if (IsMouseButtonDown(MOUSE_BUTTON_RIGHT))
        {
            int x = GetMouseX() / CELL_SIZE;
            int y = GetMouseY() / CELL_SIZE;

            if (x >= 0 && x < GRID_WIDTH && y >= 0 && y < GRID_HEIGHT)
            {
                pixels[x][y] = 0;
            }
        }

        if (IsKeyPressed(KEY_C))
        {
            for (int y = 0; y < GRID_HEIGHT; y++)
            {
                for (int x = 0; x < GRID_WIDTH; x++)
                {
                    pixels[x][y] = 0;
                }
            }
        }

        if (IsKeyPressed(KEY_E))
        {
            start = !start;
        }

        if (IsKeyPressed(KEY_DOWN))
            updateInterval += 0.05f;
        if (IsKeyPressed(KEY_UP) && updateInterval > 0.05f)
            updateInterval -= 0.05f;

        if (start)
        {
            timer += GetFrameTime();

            if (timer >= updateInterval)
            {
                timer = 0.0f;

                for (int y = 1; y < GRID_HEIGHT - 1; y++)
                {
                    for (int x = 1; x < GRID_WIDTH - 1; x++)
                    {
                        int neighbors = 0;
                        for (int dy = -1; dy <= 1; dy++)
                        {
                            for (int dx = -1; dx <= 1; dx++)
                            {
                                if (dx == 0 && dy == 0)
                                    continue;
                                if (pixels[x + dx][y + dy] == 1)
                                    neighbors++;
                            }
                        }

                        if (pixels[x][y] == 1)
                        {
                            if (neighbors == 2 || neighbors == 3)
                                nextPixels[x][y] = 1;
                            else
                                nextPixels[x][y] = 0;
                        }
                        else
                        {
                            if (neighbors == 3)
                                nextPixels[x][y] = 1;
                            else
                                nextPixels[x][y] = 0;
                        }
                    }
                }

                // Copy next generation back to pixels
                for (int y = 0; y < GRID_HEIGHT; y++)
                {
                    for (int x = 0; x < GRID_WIDTH; x++)
                    {
                        pixels[x][y] = nextPixels[x][y];
                    }
                }
            }
        }

        BeginDrawing();
        ClearBackground(BLACK);

        for (int y = 0; y < GRID_HEIGHT; y++)
        {
            for (int x = 0; x < GRID_WIDTH; x++)
            {
                if (pixels[x][y] == 1)
                {
                    DrawRectangle(x * CELL_SIZE, y * CELL_SIZE, CELL_SIZE, CELL_SIZE, WHITE);
                }
            }
        }

        DrawText(TextFormat("%s | Delay: %.2fs (UP/DOWN: Speed | E: Pause | C: Clear)",
                            start ? "RUNNING" : "PAUSED", updateInterval),
                 10, 10, 16, GREEN);
        EndDrawing();
    }

    CloseWindow();
    return 0;
}
