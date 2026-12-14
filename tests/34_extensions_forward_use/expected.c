typedef struct B B;
struct B {
    int a;
    int b;
};
int B_get_total(const B *self) {
    return self->a + self->b;
}
typedef struct A A;
struct A {
    int x;
    int y;
};
int A_dobro(const A *self);
int A_usa_ext(const A *self) {
    return A_dobro(self) + self->y;
}
int A_dobro(const A *self) {
    return self->x * 2;
}
int antes(A a) {
    A criado = (A){ .x = 5, .y = 10 };
    return a.y + A_dobro(&a) + criado.y + A_usa_ext(&criado);
}
int main(void) {
    B b = (B){ .a = 10, .b = 20 };
    if (B_get_total(&b) != 30) {
        return 1;
    }
    A a = (A){ .x = 3, .y = 4 };
    if (A_usa_ext(&a) != 10) {
        return 2;
    }
    if (antes(a) != 40) {
        return 3;
    }
    return 0;
}
