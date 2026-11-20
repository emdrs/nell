#include <stdio.h>

int base() { return 7; } int hello() { return base(); } int main() { printf("%d\n", hello()); return 0; }
