#include <stdio.h>

int nell_module_2_add(int a, int b) { return a + b; } int nell_module_2_multiply(int a, int b) { return a * b; } int main() { int x = nell_module_2_add(10, 5); int y = nell_module_2_multiply(4, 3); printf("%d\n", x); printf("%d\n", y); return 0; }
