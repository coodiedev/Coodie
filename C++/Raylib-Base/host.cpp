#include <filesystem>
#include <cstdlib>
#include <vector>
#include <cstring>
#include "raylib.h"

namespace fs = std::filesystem;
using UpdateFn = void(*)(void*, bool);

#if defined(_WIN32)
    #define WIN32_LEAN_AND_MEAN
    #define NOGDI
    #define NOUSER
    #include <windows.h>

    // Declare GetAsyncKeyState directly so NOUSER doesn't hide it
    extern "C" __declspec(dllimport) short __stdcall GetAsyncKeyState(int vKey);

    using LibHandle = HMODULE;
    LibHandle LoadGameLib(const char* path) { return LoadLibraryA(path); }
    void UnloadGameLib(LibHandle lib) { if (lib) FreeLibrary(lib); }
    UpdateFn GetUpdateFn(LibHandle lib) { return reinterpret_cast<UpdateFn>(GetProcAddress(lib, "UpdateAndRender")); }
    const char* BUILD_CMD  = "g++ -std=c++17 -shared game.cpp -o game.dll -O2 -I\"C:/raylib/raylib/src\" -L\"C:/raylib/raylib/src\" -lraylibdll";
    const char* RAW_LIB    = "game.dll";
    const char* LOADED_LIB = "game_loaded.dll";

    // Returns: 0 = none, 1 = Ctrl+S (keep state), 2 = Ctrl+Shift+S (reset initialized)
    int CheckSaveShortcut() {
        static bool wasDown = false;
        bool ctrl  = (GetAsyncKeyState(0x11) & 0x8000) != 0; // VK_CONTROL = 0x11
        bool shift = (GetAsyncKeyState(0x10) & 0x8000) != 0; // VK_SHIFT   = 0x10
        bool sKey  = (GetAsyncKeyState('S')  & 0x8000) != 0;

        bool isDown = ctrl && sKey;
        int action = 0;
        if (isDown && !wasDown) {
            action = shift ? 2 : 1;
        }
        wasDown = isDown;
        return action;
    }
#elif defined(__APPLE__)
    #include <dlfcn.h>
    using LibHandle = void*;
    LibHandle LoadGameLib(const char* path) { return dlopen(path, RTLD_NOW); }
    void UnloadGameLib(LibHandle lib) { if (lib) dlclose(lib); }
    UpdateFn GetUpdateFn(LibHandle lib) { return reinterpret_cast<UpdateFn>(dlsym(lib, "UpdateAndRender")); }
    const char* BUILD_CMD  = "g++ -std=c++17 -shared -fPIC game.cpp -o libgame.dylib -lraylib";
    const char* RAW_LIB    = "./libgame.dylib";
    const char* LOADED_LIB = "./libgame_loaded.dylib";

    int CheckSaveShortcut() {
        bool ctrl  = IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL) || IsKeyDown(KEY_LEFT_SUPER);
        bool shift = IsKeyDown(KEY_LEFT_SHIFT)   || IsKeyDown(KEY_RIGHT_SHIFT);
        if (ctrl && IsKeyPressed(KEY_S)) return shift ? 2 : 1;
        return 0;
    }
#else
    #include <dlfcn.h>
    using LibHandle = void*;
    LibHandle LoadGameLib(const char* path) { return dlopen(path, RTLD_NOW); }
    void UnloadGameLib(LibHandle lib) { if (lib) dlclose(lib); }
    UpdateFn GetUpdateFn(LibHandle lib) { return reinterpret_cast<UpdateFn>(dlsym(lib, "UpdateAndRender")); }
    const char* BUILD_CMD  = "g++ -std=c++17 -shared -fPIC game.cpp -o libgame.so -lraylib";
    const char* RAW_LIB    = "./libgame.so";
    const char* LOADED_LIB = "./libgame_loaded.so";

    int CheckSaveShortcut() {
        bool ctrl  = IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL);
        bool shift = IsKeyDown(KEY_LEFT_SHIFT)   || IsKeyDown(KEY_RIGHT_SHIFT);
        if (ctrl && IsKeyPressed(KEY_S)) return shift ? 2 : 1;
        return 0;
    }
#endif

void RecompileAndLoad(LibHandle& gameLib, UpdateFn& updateAndRender) {
    if (std::system(BUILD_CMD) == 0) {
        UnloadGameLib(gameLib);
        gameLib = nullptr;
        updateAndRender = nullptr;

        std::error_code ec;
        fs::copy_file(RAW_LIB, LOADED_LIB, fs::copy_options::overwrite_existing, ec);
        gameLib = LoadGameLib(LOADED_LIB);
        if (gameLib) {
            updateAndRender = GetUpdateFn(gameLib);
        }
    }
}

int main() {
    InitWindow(1000, 1000, "Raylib Single-File Hot Reload");
    SetTargetFPS(60);

    std::vector<unsigned char> gameMemory(1024 * 1024, 0);

    LibHandle gameLib = nullptr;
    UpdateFn updateAndRender = nullptr;

    if (fs::exists("game.cpp")) {
        RecompileAndLoad(gameLib, updateAndRender);
    }

    while (!WindowShouldClose()) {
        int saveAction = CheckSaveShortcut();
        bool reset = IsKeyPressed(KEY_R);

        if (saveAction > 0 && fs::exists("game.cpp")) {
            WaitTime(0.1);
            RecompileAndLoad(gameLib, updateAndRender);
            if (saveAction == 2) {
                reset = true;
            }
        }

        if (reset) {
            std::memset(gameMemory.data(), 0, gameMemory.size());
        }

        if (updateAndRender) {
            updateAndRender(gameMemory.data(), reset);
        } else {
            BeginDrawing();
                ClearBackground(BLACK);
                DrawText("Waiting for game.cpp to compile...", 230, 210, 20, RED);
            EndDrawing();
        }
    }

    UnloadGameLib(gameLib);
    CloseWindow();
    return 0;
}
