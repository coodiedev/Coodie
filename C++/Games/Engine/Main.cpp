#include <raylib.h>
#include <raymath.h>

int main()
{
    InitWindow(1000, 1000, "Game Engine");
    SetTargetFPS(120);

    Camera3D camera = {0};
    camera.position = (Vector3){0.0f, 10.0f, 10.0f};
    camera.target = (Vector3){0.0f, 0.0f, 0.0f};
    camera.up = (Vector3){0.0f, 1.0f, 0.0f};
    camera.fovy = 45.0f;
    camera.projection = CAMERA_PERSPECTIVE;
    Vector3 cubePosition = {0.0f, 0.0f, 0.0f};

    const float moveSpeed = 10.0f;   
    const float turnSpeed = 1.5f;    

    while (!WindowShouldClose())
    {
        float dt = GetFrameTime();
        Vector3 forward = Vector3Normalize(Vector3Subtract(camera.target, camera.position));
        Vector3 right = Vector3Normalize(Vector3CrossProduct(forward, camera.up));

        Vector3 move = {0, 0, 0};
        if (IsKeyDown(KEY_UP))    move = Vector3Add(move, forward);
        if (IsKeyDown(KEY_DOWN))  move = Vector3Subtract(move, forward);
        if (IsKeyDown(KEY_RIGHT)) move = Vector3Add(move, right);
        if (IsKeyDown(KEY_LEFT))  move = Vector3Subtract(move, right);

        move = Vector3Scale(move, moveSpeed * dt);
        camera.position = Vector3Add(camera.position, move);
        camera.target   = Vector3Add(camera.target, move);


        float yaw = 0.0f, pitch = 0.0f;
        if (IsKeyDown(KEY_A)) yaw   += turnSpeed * dt;
        if (IsKeyDown(KEY_D)) yaw   -= turnSpeed * dt;
        if (IsKeyDown(KEY_W)) pitch += turnSpeed * dt;
        if (IsKeyDown(KEY_S)) pitch -= turnSpeed * dt;

        forward = Vector3RotateByAxisAngle(forward, camera.up, yaw);
        forward = Vector3RotateByAxisAngle(forward, right, pitch);
        camera.target = Vector3Add(camera.position, forward);

        if (IsKeyPressed(KEY_Q))
        {
            camera.position = (Vector3){0.0f, 10.0f, 10.0f};
            camera.target = (Vector3){0.0f, 0.0f, 0.0f};
            camera.up = (Vector3){0.0f, 1.0f, 0.0f};
        }
        BeginDrawing();
        ClearBackground(BLACK);
            BeginMode3D(camera);
                DrawCube(cubePosition, 2.0f, 2.0f, 2.0f, RED);
                DrawCubeWires(cubePosition, 2.0f, 2.0f, 2.0f, MAROON);
                DrawGrid(10, 1.0f);
            EndMode3D();
        DrawLine(490, 500, 510, 500, WHITE);
        DrawLine(500, 490, 500, 510, WHITE);
        EndDrawing();
    }

    CloseWindow();
    return 0;
}