#include <stdio.h>

int nell_module_3_base() { return 7; } int nell_module_2_hello() { return nell_module_3_base(); } int main() { printf("%d\n", nell_module_2_hello()); return 0; }
