#include <iostream>
#include <cstdlib>

int main()
{
    int a;


    a = 6;
    int* arr = (int*)malloc(a * sizeof(int));
    *(arr + 0) = 10;
    *(arr + 1) = 20;    
    *(arr + 2) = 30;
    *(arr + 3) = 40;
    *(arr + 4) = 50;
    *(arr + 5) = 60;
    *(arr + 6) = 70;


    for(int x = 0; x < a; ++x){
        std::cout << *(arr + x) << "\n";

    }
    free(arr);

    return 0;
}