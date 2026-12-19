#include <raylib.h>
#include <cmath>
#include <string>
#include <vector>

#define WIDTH 1000
#define HEIGHT 1000

Color tableYellow = { 245, 215, 130, 255 };

enum class SlotColor { SLOT_GREEN, SLOT_RED, SLOT_BLACK };

SlotColor GetSlotColor(int slotIndex)
{
    if (slotIndex == 0) return SlotColor::SLOT_GREEN;
    if (slotIndex % 2 == 0) return SlotColor::SLOT_RED;
    return SlotColor::SLOT_BLACK;
}

SlotColor GetLandedColor(float ballAngle, float wheelAngle, int totalSlots)
{
    float sliceAngle = 360.0f / totalSlots;
    float rel = fmodf(ballAngle - wheelAngle, 360.0f);
    if (rel < 0.0f) rel += 360.0f;

    int slotIndex = (int)(rel / sliceAngle) % totalSlots;
    return GetSlotColor(slotIndex);
}

int main()
{
    int cash = 100;
    int amountused = 0;
    int lockedBet = 0;
    bool betActive = false;

    InitWindow(WIDTH, HEIGHT, "Casino");
    SetTargetFPS(120);
    std::vector<std::string> choices = {"RED", "GREEN", "BLACK"};
    Vector2 center = { WIDTH / 2.0f, HEIGHT / 2.0f };
    int totalSlots = 37;
    float sliceAngle = 360.0f / totalSlots;
    int i = 0;
    float wheelAngle = 0.0f;
    float spinSpeed = 120.0f;

    float ballAngle = 0.0f;
    float ballSpeed = -180.0f;

    bool hasStopped = false;
    std::string statusText = "Press SPACE to spin";

    while (!WindowShouldClose())
    {
        float dt = GetFrameTime();
        std::string Selected = choices[i];

        if (amountused > cash) amountused = cash;

        wheelAngle = fmodf(wheelAngle + spinSpeed * dt, 360.0f);
        ballAngle = fmodf(ballAngle + ballSpeed * dt, 360.0f);

        if (spinSpeed > 0.0f) {
            spinSpeed = fmaxf(0.0f, spinSpeed - 20.0f * dt);
        }
        if (ballSpeed < 0.0f) {
            ballSpeed = fminf(0.0f, ballSpeed + 35.0f * dt);
        }

        if (spinSpeed == 0.0f && ballSpeed == 0.0f && !hasStopped)
        {
            hasStopped = true;
            SlotColor landed = GetLandedColor(ballAngle, wheelAngle, totalSlots);

            if (landed == SlotColor::SLOT_GREEN) statusText = "Landed on GREEN!";
            else if (landed == SlotColor::SLOT_RED) statusText = "Landed on RED!";
            else statusText = "Landed on BLACK!";

            if (betActive && lockedBet > 0)
            {
                int payoutMultiplier = 0;
                if (landed == SlotColor::SLOT_GREEN && Selected == "GREEN") {
                    payoutMultiplier = 9; // 8x profit + 1x original bet returned
                } else if (landed == SlotColor::SLOT_RED && Selected == "RED") {
                    payoutMultiplier = 2; // 1x profit + 1x original bet returned
                } else if (landed == SlotColor::SLOT_BLACK && Selected == "BLACK") {
                    payoutMultiplier = 2; // 1x profit + 1x original bet returned
                }

                if (payoutMultiplier > 0) {
                    cash += lockedBet * payoutMultiplier * 2;
                    statusText += " - YOU WIN!";
                } else {
                    statusText += " - YOU LOSE!";
                }
            }

            betActive = false;
            lockedBet = 0;
        }

        if (IsKeyPressed(KEY_SPACE) && !betActive && amountused <= cash)
        {
            lockedBet = amountused;
            cash -= lockedBet;
            betActive = (lockedBet > 0);
            if (amountused > cash) amountused = cash;

            spinSpeed = (float)GetRandomValue(200, 300);
            ballSpeed = (float)GetRandomValue(-450, -300);
            hasStopped = false;
            statusText = "Spinning...";
        }

        if (IsKeyPressed(KEY_E) && !betActive)
        {
            i = (i + 1) % choices.size();
        }

        if (IsKeyPressed(KEY_Q) && !betActive)
        {
            if (amountused + 10 <= cash) {
                amountused += 10;
            }
        }

        BeginDrawing();
            ClearBackground(tableYellow);

            DrawCircleV(center, 400, DARKBROWN);
            DrawCircleV(center, 370, BLACK);

            for (int slot = 0; slot < totalSlots; slot++)
            {
                float start = wheelAngle + (slot * sliceAngle);
                float end = start + sliceAngle;

                SlotColor type = GetSlotColor(slot);
                Color drawColor = (type == SlotColor::SLOT_GREEN) ? DARKGREEN :
                                  (type == SlotColor::SLOT_RED)   ? RED : BLACK;

                DrawCircleSector(center, 350, start, end, 0, drawColor);
            }

            DrawCircleV(center, 220, tableYellow);
            DrawCircleLinesV(center, 220, GOLD);
            DrawCircleV(center, 25, GOLD);

            float ballRad = DEG2RAD * ballAngle;
            Vector2 ballPos = {
                center.x + cosf(ballRad) * 285.0f,
                center.y + sinf(ballRad) * 285.0f
            };
            DrawCircleV(ballPos, 10, WHITE);

            DrawText(statusText.c_str(), 30, 30, 32, BLACK);
            DrawText("Press SPACE to spin | Q: +$10 | E: Color", 30, 70, 20, DARKGRAY);
            DrawText(TextFormat("Choice: %s", Selected.c_str()), 30, 100, 20, DARKGRAY);
            DrawText(TextFormat("Cash: $%d", cash), 30, 130, 20, DARKGRAY);
            DrawText(TextFormat("Betting: $%d", amountused), 30, 160, 20, DARKGRAY);
        EndDrawing();
    }

    CloseWindow();
    return 0;
}