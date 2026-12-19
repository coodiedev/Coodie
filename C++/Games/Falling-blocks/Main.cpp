#include <iostream>
#include <raylib.h>
#include <vector>
#include <string>
//        int bx = GetRandomValue(1, 999);
//        Blocks.x = bx;
int speed = 3;
class player {
    public:
        Rectangle player = {500.0f, 910.0f, 20.0f, 20.0f};
    public:
        void changex(std::string m)
            {
                if ("m" == m)
                {
                    player.x -= speed;
                }
                if ("p" == m)
                {
                    player.x += speed;
                }
            }


};

int main()
{

    //Variables
    Rectangle Ground = {0.0f, 932.99f, 1000.0f, 100.0f};
    player P;
    std::vector<Rectangle> Blocks; 
    int cd = 0;
    unsigned int score = 0;
    unsigned int cooldown = 0;
    //Initialization
    InitWindow(1000, 1000, "Falling blocks");
    SetTargetFPS(120);
    while (!WindowShouldClose())
    {
        if (cooldown > 0) cooldown--;
        if (Blocks.size() < 10)
        {
        Blocks.push_back( { (float)GetRandomValue(0, 990), (float)GetRandomValue(0, 60), 20, 20 } );
        }
        if (IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT)) P.changex("m");
        if (IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) P.changex("p");
        if (P.player.x < -2) P.player.x = 1006;
        if (P.player.x > 1006) P.player.x = -3;
        if (cd > 0)
        { 
            cd --;
            speed = 5;
        
        }
        else
        {
            speed = 3;
        }
        BeginDrawing();
            ClearBackground(SKYBLUE);
            for (int i = 0; i < Blocks.size(); i++)
            {
                Blocks[i].y += 3;
                DrawRectangleRec(Blocks[i], RED);
                if(Blocks[i].y > 932)
                {
                    Blocks[i].y = 0;
                    Blocks[i].x = (float)GetRandomValue(0, 990);
                    cd = 120;

                }
                if (CheckCollisionRecs(Blocks[i], P.player) && score != 0)
                {
                    score -= 1;
                    Blocks[i].y = 0;
                    Blocks[i].x = (float)GetRandomValue(0, 990);
                    cooldown = 120;
                    
                }
                else if(!CheckCollisionRecs(Blocks[i], P.player) && Blocks[i].y > 900 && cooldown == 0)
                {
                    score += 1;
                    
                }
                for(int e = i + 1; e < Blocks.size(); e++)
                {
                    if(CheckCollisionRecs(Blocks[i], Blocks[e]))
                    {
                        Blocks[e].x++;
                    }

                }
                
            }
            DrawText(std::to_string(score).c_str(), 960, 100, 50, WHITE);
            DrawRectangleRec(P.player, PURPLE);
            DrawRectangleRec(Ground, GREEN);    


        EndDrawing();
    }
    



    return 0;
}