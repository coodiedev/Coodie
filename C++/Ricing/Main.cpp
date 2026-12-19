#include <windows.h>
#include <iostream>

int main() {
    bool wasDown[256] = {false};

    std::cout << "Polling for ANY key (Press ESC to quit)...\n";

    while (true) {
        if (GetAsyncKeyState(VK_ESCAPE) & 0x8000) break;

        for (int vk = 8; vk <= 254; ++vk) {
            if (vk == VK_SHIFT || vk == VK_CONTROL || vk == VK_MENU) continue;
            bool isDown = (GetAsyncKeyState(vk) & 0x8000) != 0;
            if (isDown && !wasDown[vk]) {
                UINT scanCode = MapVirtualKeyA(vk, MAPVK_VK_TO_VSC);
                char keyName[64] = {0};
                if (GetKeyNameTextA(scanCode << 16, keyName, sizeof(keyName)) > 0)
                {
                        

                }
            }
            wasDown[vk] = isDown;
        }

        Sleep(10);
    }

    return 0;
}
