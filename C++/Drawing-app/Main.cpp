#include <iostream>
#include <raylib.h>
#include <vector>
#include <string>

int main()
{
    InitWindow(1000, 1000, "Mini Asprite");
    SetTargetFPS(120);

    int cellSize = 16;
    int offsetX = 2;
    int offsetY = 2;
    std::vector<Color> canvas(62 * 62, BLANK);
    std::vector<Color> palette = {
    WHITE, BLACK, RED, ORANGE, YELLOW, GREEN, SKYBLUE, BLUE, PURPLE, PINK
    };
    std::vector<std::string> colorNames = {
    "WHITE", "BLACK", "RED", "ORANGE", "YELLOW", "GREEN", "SKYBLUE", "BLUE", "PURPLE", "PINK"
    };
    int colorIndex = 0;

    while (!WindowShouldClose())
    {
        Vector2 mouse = GetMousePosition();
        int col = (int)mouse.x / cellSize;
        int row = (int)mouse.y / cellSize;

        if (col >= 0 && col < 62 && row >= 0 && row < 62) {
            if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) canvas[row * 62 + col] = palette[colorIndex];
            if (IsMouseButtonDown(MOUSE_BUTTON_RIGHT)) canvas[row * 62 + col] = BLANK;
        }
        if(IsKeyDown(KEY_LEFT_CONTROL) && IsKeyDown(KEY_C) || IsKeyDown(KEY_RIGHT_CONTROL) && IsKeyDown(KEY_C)){
            for(Color &canva: canvas)
                {
                    canva = BLANK;

                }
        }
        if (IsKeyPressed(KEY_E)) {
            colorIndex = (colorIndex + 1) % (int)palette.size();
        }
        if (IsKeyPressed(KEY_Q)) {
            colorIndex = (colorIndex - 1 + (int)palette.size()) % (int)palette.size();
        }
        if (IsKeyPressed(KEY_LEFT_ALT) || IsKeyPressed(KEY_RIGHT_ALT)) {
        Image img = GenImageColor(62, 62, BLANK);

        for (int row = 0; row < 62; row++) {
            for (int col = 0; col < 62; col++) {
                Color pixelColor = canvas[row * 62 + col];

                if (pixelColor.r == DARKGRAY.r && pixelColor.g == DARKGRAY.g && pixelColor.b == DARKGRAY.b) {
                    pixelColor = BLANK;
                }
                
                ImageDrawPixel(&img, col, row, pixelColor);
            }
        }
        ExportImage(img, "sprite.png");
        UnloadImage(img);
    }

        BeginDrawing();
        ClearBackground({25, 25, 30, 255});

        for (int i = 0; i < 62; i++)
        {
            for (int e = 0; e < 62; e++)
            {
                int x = offsetX + i * cellSize;
                int y = offsetY + e * cellSize;
                DrawRectangle(x, y, cellSize, cellSize, canvas[e * 62 + i]);
                DrawRectangleLines(x, y, cellSize, cellSize, BLACK);
                
            }
        }
        DrawText(colorNames[colorIndex].c_str(),900, 10, 25, WHITE);
        EndDrawing();
    }

    CloseWindow();
    return 0;
}
