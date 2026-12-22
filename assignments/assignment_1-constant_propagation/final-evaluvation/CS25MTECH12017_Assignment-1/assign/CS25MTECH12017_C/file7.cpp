#include <iostream>

// A simple recursive function to calculate a depth-based multiplier
int calculateDepthFactor(int n, int &val) {
    if (n <= 0) return 1;
    return 1 + calculateDepthFactor(n - 1, val); // Simple recursion
}

int main() {
    int size = 2;
    int depth = 2;
    int val = 10;

    // 4-Level Nested Loop
    for (int i = 0; i < size; ++i) {         // Level 1
        for (int j = 0; j < size; ++j) {     // Level 2
            for (int k = 0; k < size; ++k) { // Level 3
                for (int l = 0; l < size; ++l) { // Level 4
                    
                    // Calculate a value based on coordinates and recursion
                    int result = (i + j + k + l) % 3;
                    int factor = calculateDepthFactor(depth, val);

                    std::cout << "Point[" << i << "][" << j << "][" << k << "][" << l << "] - Char: ";

                    //
                    if(result == 0){
                        std::cout << '*' << " (Factor: " << factor << ")" << std::endl;
                        break;}
                    if(result == 1) {
                        std::cout << '#' << " (Factor: " << factor << ")" << std::endl;
                        break;}
                    if(result == 2)
                        { std::cout << '@' << " (Factor: " << factor << ")" << std::endl;
                        break;}
                    else{std::cout << '?' << std::endl;}
                }
            }
        }
    }

    return 0;
}