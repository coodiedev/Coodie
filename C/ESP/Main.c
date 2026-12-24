#include <stdio.h>
#include <string.h>

typedef struct
{
    char Name[50];
    unsigned int Age;
    unsigned int Goals;
} FPlayer;

int main()
{
    FPlayer player = 
    {
        "Ronaldo",
        46,
        100

    };
    printf("%s\n", player.Name);
    return 0;
}