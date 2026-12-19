#include <iostream>
#include <raylib.h>

#define SCREEN_WIDTH 800
#define SCREEN_HEIGHT 450
#define CELL_SIZE 2

#define GRID_WIDTH (SCREEN_WIDTH / CELL_SIZE) 
#define GRID_HEIGHT (SCREEN_HEIGHT / CELL_SIZE)

int main(void)
{
    InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "Falling Pixels");
    SetTargetFPS(60);

    static int pixels[GRID_WIDTH][GRID_HEIGHT] = { 0 };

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

        for (int y = GRID_HEIGHT - 2; y >= 0; y--)
        {
            for (int x = 0; x < GRID_WIDTH; x++)
            {
                if (pixels[x][y] == 1)
                {
                    if (pixels[x][y + 1] == 0)
                    {
                        pixels[x][y] = 0;
                        pixels[x][y + 1] = 1;
                    }
                    else if (x + 1 < GRID_WIDTH && pixels[x + 1][y + 1] == 0)
                    {
                        pixels[x][y] = 0;
                        pixels[x + 1][y + 1] = 1;
                    }
                    else if (x - 1 >= 0 && pixels[x - 1][y + 1] == 0)
                    {
                        pixels[x][y] = 0;
                        pixels[x - 1][y + 1] = 1;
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
        EndDrawing();
    }

    CloseWindow();
    return 0;
}
