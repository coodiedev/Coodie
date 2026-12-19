#include <raylib.h>
#include <raymath.h>

int main() {
    InitWindow(1000, 1000, "Ball");
    SetTargetFPS(120);

    Vector2 ball = {500.0f, 500.0f};
    Vector2 velocity = {2.0f, 1.0f};
    float ballRadius = 10.0f;

    Vector2 boundary = {500.0f, 500.0f};a
    float boundaryRadius = 100.0f;

    while (!WindowShouldClose()) {
        if (IsKeyDown(KEY_E)) {
            boundaryRadius += 1.0f;
        }
        if (IsKeyDown(KEY_Q) && boundaryRadius > ballRadius + 10.0f) {
            boundaryRadius -= 1.0f;
        }
        if (IsKeyPressed(KEY_A)) {
            velocity = Vector2Scale(velocity, 1.25f);
        }
        if (IsKeyPressed(KEY_D)) {
            if (Vector2Length(velocity) > 0.5f) {
                velocity = Vector2Scale(velocity, 0.8f);
            }
        }
        ball = Vector2Add(ball, velocity);
        float dist = Vector2Distance(ball, boundary);
        if (dist + ballRadius >= boundaryRadius) {
            if (ballRadius + 9.0f < boundaryRadius) {
                ballRadius += 1.0f;
            }
            Vector2 normal = Vector2Normalize(Vector2Subtract(ball, boundary));
            ball = Vector2Add(boundary, Vector2Scale(normal, boundaryRadius - ballRadius));
            velocity = Vector2Reflect(velocity, normal);
        }

        BeginDrawing();
        ClearBackground(BLACK);
        DrawCircleV(ball, ballRadius, WHITE);
        DrawCircleLinesV(boundary, boundaryRadius, WHITE);
        EndDrawing();
    }

    CloseWindow();
    return 0;
}
