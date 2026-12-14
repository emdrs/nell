int dobro(int a) {
    return a * 2;
}
void noop(int a) {
    (void)a;
}
typedef struct Box Box;
struct Box {
    int v;
};
int Box_soma(const Box *self, int x) {
    return self->v + x;
}
int magic(void) {
    return 99;
}
int main(void) {
    noop(1);
    if (dobro(21) != 42) {
        return 1;
    }
    Box b = (Box){ .v = 10 };
    if (Box_soma(&b, 5) != 15) {
        return 2;
    }
    if (magic() != 99) {
        return 3;
    }
    return 0;
}
