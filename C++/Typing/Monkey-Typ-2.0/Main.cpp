#include <iostream>
#include <vector>
#include <raylib.h>
#include <string>

void DrawWrappedCenteredText(const std::string& text, int typedIndex, int maxWidth, int fontSize) {
    std::vector<std::string> lines;
    std::string currentLine;
    std::string word;

    for (size_t i = 0; i <= text.size(); i++) {
        if (i == text.size() || text[i] == ' ') {
            std::string testLine = currentLine.empty() ? word : currentLine + " " + word;
            if (MeasureText(testLine.c_str(), fontSize) > maxWidth && !currentLine.empty()) {
                lines.push_back(currentLine);
                currentLine = word;
            } else {
                currentLine = testLine;
            }
            word.clear();
        } else {
            word += text[i];
        }
    }
    if (!currentLine.empty()) lines.push_back(currentLine);

    int lineHeight = fontSize + 12;
    int startY = (GetScreenHeight() - (int)lines.size() * lineHeight) / 2;
    int charTracker = 0;

    for (size_t i = 0; i < lines.size(); i++) {
        int lineWidth = MeasureText(lines[i].c_str(), fontSize);
        int cursorX = (GetScreenWidth() - lineWidth) / 2;
        int posY = startY + (int)i * lineHeight;

        for (size_t j = 0; j < lines[i].size(); j++) {
            Color col = (charTracker < typedIndex) ? GREEN : GRAY;
            if (charTracker == typedIndex) col = WHITE; 

            std::string singleChar(1, lines[i][j]);
            DrawText(singleChar.c_str(), cursorX, posY, fontSize, col);
            cursorX += MeasureText(singleChar.c_str(), fontSize) + (fontSize / 10);
            charTracker++;
        }
        charTracker++;
    }
}


int main()
{
    InitWindow(1000, 1000, "Monkey-type-2.0");
    SetTargetFPS(120);
    std::vector<std::string> sentences = {
    "The quick brown fox jumps over the lazy dog",
    "Practice makes progress when you type every single day",
    "Clean code is always better than clever code",
    "A journey of a thousand miles begins with a single keystroke",
    "Debugging is like being the detective in a crime movie",
    "Speed comes naturally once your fingers learn accuracy",
    "Simple games teach the best programming fundamentals",
    "Early birds catch the worm but night owls fix the bugs",
    "Every expert programmer started with a blank screen",
    "Focus on rhythm first and let your speed build over time"
    };
    int sent = 0;
    int rad = GetRandomValue(0, sentences.size() - 1);

    std::string target = sentences[rad];
    std::vector<bool> correct(target.size(), false);
    int index = 0;
    while (!WindowShouldClose())
    {
        char key = GetCharPressed();
        if(index < (int)target.size())
        {
            if(key == target[index])
            {
                correct[index] = true;
                std::cout << "sui";
                index++;

            }


        }
        else
        {
            rad = GetRandomValue(0, sentences.size() - 1);
            target = sentences[rad];
            correct.assign(target.size(), false);
            index = 0;
            sent++;
        }
        int fontSize = 50;
        int textWidth = MeasureText(target.c_str(), fontSize);
        int posX = (GetScreenWidth() - textWidth) / 2;

        BeginDrawing();
        ClearBackground(BLACK);
        DrawWrappedCenteredText(target, index, 750, 50);

        DrawText(std::to_string(sent).c_str(), 900, 10, 25, WHITE);

        EndDrawing();
    }
    CloseWindow();
    return 0;
}