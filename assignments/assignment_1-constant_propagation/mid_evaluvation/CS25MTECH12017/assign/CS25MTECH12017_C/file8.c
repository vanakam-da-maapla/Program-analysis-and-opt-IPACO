#include <stdio.h>

int x;
int main() {
    
    int y = 1;
    if(y == 1){
        y = 10;
    } else {
        x = 5;
    }

    int c = x + 1;
    printf("c: %d", c);
    
    return 1;
}