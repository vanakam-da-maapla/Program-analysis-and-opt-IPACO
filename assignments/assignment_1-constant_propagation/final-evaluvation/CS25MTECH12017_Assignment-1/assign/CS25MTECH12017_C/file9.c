#include <stdio.h>

// Recursive function using unary operators
int processValue(int n) {
    // 1. Base Case
    if (n <= 0) {
        return 1;
    }

    // 2. Unary Operators in Action
    // ~n: Bitwise NOT (flips bits)
    // -n: Arithmetic Negation
    // !n: Logical NOT (checks if zero)
    int bitwiseInvert = ~n; 
    int absoluteNeg = -n;

    printf("Recursive Depth %d: ~n = %d, -n = %d\n", n, bitwiseInvert, absoluteNeg);

    // 3. Recursive Call
    // Using the decrement unary operator (n - 1)
    return n * processValue(--n); 
}

int main() {
    int input = 5;
    int x = 0;
    int y = input/x;
    int z = y;
    
    printf("Starting recursion with: %d\n", input);
    printf("---------------------------\n");

    int result = processValue(input);

    printf("---------------------------\n");
    printf("Final Result: %d\n", result);

    return 0;
}