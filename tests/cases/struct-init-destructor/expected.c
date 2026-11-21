#include <stdio.h>

struct Ponto { int x; int y; }; void Ponto_init(struct Ponto * self, int a, int b) { self->x = a; self->y = b; } void Ponto_destruir(struct Ponto * self) { printf("%d\n", self->x); } struct Ponto nell_construct_Ponto_Ponto_init(int a, int b) { struct Ponto value = { .x = 10, .y = 20 }; Ponto_init(&value, a, b); return value; } int main() { struct Ponto p = nell_construct_Ponto_Ponto_init(1, 2); printf("%d\n", p.x); printf("%d\n", p.y); Ponto_destruir(&p); return 0; }
