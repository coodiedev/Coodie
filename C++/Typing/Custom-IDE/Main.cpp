#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <vector>
#include <string>
#include <fstream>
#include <cstdlib>

int main(int argc, char* argv[]) {
    SDL_Init(SDL_INIT_VIDEO);

    SDL_Window* window = SDL_CreateWindow("Custom IDE", 800, 600, SDL_WINDOW_RESIZABLE);
    SDL_Renderer* renderer = SDL_CreateRenderer(window, nullptr);

    SDL_StartTextInput(window);

    std::vector<std::string> lines = { "" };
    int cursorRow = 0;
    int cursorCol = 0;

    bool running = true;
    SDL_Event event;

    while (running) {
        while (SDL_PollEvent(&event)) {
            SDL_Keycode key = event.key.key;
            if (event.type == SDL_EVENT_QUIT) {
                running = false;
            }
            if (event.type == SDL_EVENT_QUIT) {
                running = false;
            }
            else if (event.type == SDL_EVENT_TEXT_INPUT) {
                std::string typed = event.text.text;
                if (typed == "\"") {
                    lines[cursorRow].insert(cursorCol, "\"\"");
                    cursorCol += 1;
                }
                else if (typed == "(")
                {
                    lines[cursorRow].insert(cursorCol, "()");
                    cursorCol += 1;
                }
                else if (typed == "{")
                {
                    lines[cursorRow].insert(cursorCol, "{}");
                    cursorCol += 1;
                }
                else if (typed == "<") {
                    lines[cursorRow].insert(cursorCol, "<>");
                    cursorCol += 1;
                }
                else {
                    lines[cursorRow].insert(cursorCol, typed);
                    cursorCol += (int)typed.size();
                }

            }
            else if (key == SDLK_S && (event.key.mod & SDL_KMOD_CTRL)) {
            std::ofstream outFile("output.cpp");
            if (outFile.is_open()) {
                for (int i = 0; i < (int)lines.size(); i++) {
                    outFile << lines[i];
                    if (i + 1 < (int)lines.size()) {
                        outFile << "\n";
                    }
                }
                outFile.close();
                std::system("start cmd");

            }
        }

            else if (event.type == SDL_EVENT_KEY_DOWN) {
                SDL_Keycode key = event.key.key;
                if (key == SDLK_BACKSPACE) {
                    if (cursorCol > 0) {
                        lines[cursorRow].erase(cursorCol - 1, 1);
                        cursorCol--;
                    } else if (cursorRow > 0) {
              
                        cursorCol = (int)lines[cursorRow - 1].size();
                        lines[cursorRow - 1] += lines[cursorRow];
                        lines.erase(lines.begin() + cursorRow);
                        cursorRow--;
                    }
                }
            
                else if (key == SDLK_RETURN) {
               
                    std::string remainder = lines[cursorRow].substr(cursorCol);
                    lines[cursorRow] = lines[cursorRow].substr(0, cursorCol);
                    lines.insert(lines.begin() + cursorRow + 1, remainder);
                    cursorRow++;
                    cursorCol = 0;
                }
                else if (key == SDLK_TAB) {
                    lines[cursorRow].insert(cursorCol, "    ");
                    cursorCol += 4;
                }
                else if (key == SDLK_LEFT && cursorCol > 0) {
                    cursorCol--;
                }
                else if (key == SDLK_RIGHT && cursorCol < (int)lines[cursorRow].size()) {
                    cursorCol++;
                }
                else if (key == SDLK_UP && cursorRow > 0) {
                    cursorRow--;
                    if (cursorCol > (int)lines[cursorRow].size())
                        cursorCol = (int)lines[cursorRow].size();
                }
                else if (key == SDLK_DOWN && cursorRow + 1 < (int)lines.size()) {
                    cursorRow++;
                    if (cursorCol > (int)lines[cursorRow].size())
                        cursorCol = (int)lines[cursorRow].size();
                }
            }
        }
        SDL_SetRenderDrawColor(renderer, 25, 28, 36, 255);
        SDL_RenderClear(renderer);

        SDL_SetRenderScale(renderer, 2.0f, 2.0f);

        float startX = 20.0f;
        float startY = 20.0f;
        float lineHeight = 14.0f; 
        SDL_SetRenderDrawColor(renderer, 230, 235, 245, 255);
        for (int i = 0; i < (int)lines.size(); i++) {
            SDL_RenderDebugText(renderer, startX, startY + i * lineHeight, lines[i].c_str());
        }
        SDL_FRect cursor = {
            startX + cursorCol * 8.0f,
            startY + cursorRow * lineHeight - 1.0f,
            2.0f,
            10.0f
        };
        SDL_SetRenderDrawColor(renderer, 100, 200, 255, 255);
        SDL_RenderFillRect(renderer, &cursor);

        SDL_SetRenderScale(renderer, 1.0f, 1.0f);
        SDL_RenderPresent(renderer);
    }

    SDL_StopTextInput(window);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
