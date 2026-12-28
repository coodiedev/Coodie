#include <stdio.h>
#include <stdlib.h>
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
int main()
{   
    while (true)
    {
        if(GetAsyncKeyState('A') & 0b1)
        {
            MessageBox(0, "''A'' Pressed", "Check the content", 0);
        }
    }
    return 0;
}