struct S { int x; }; void S_set(struct S * self, int a) { self->x = a; } int main() { struct S s; S_set(&s, 5); return 0; }
