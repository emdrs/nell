#include <stdlib.h>

int main() { int * p = (int *) malloc(4); int * q; q = (int *) malloc(8); free(p); free(q); return 0; }
