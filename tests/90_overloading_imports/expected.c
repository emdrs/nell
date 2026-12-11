typedef struct lib__Pos lib__Pos;
struct lib__Pos {
    int x;
    int y;
};
int lib__desenhar(int x, int y, int escala) {
    return (x + y) * escala;
}
int lib__somar(int a) {
    return a + 1;
}
int lib2__somar(int a, int b) {
    return a + b;
}
int mid__desenhar(lib__Pos p) {
    return lib__desenhar(p.x, p.y, 1);
}
int desenhar(lib__Pos p, int escala) {
    return lib__desenhar(p.x, p.y, escala);
}
int main(void) {
    lib__Pos p = (lib__Pos){ .x = 2, .y = 3 };
    if (lib__desenhar(1, 2, 1) != 3) {
        return 1;
    }
    if (desenhar(p, 3) != 15) {
        return 2;
    }
    if (mid__desenhar(p) != 5) {
        return 3;
    }
    if (lib__somar(5) != 6) {
        return 4;
    }
    if (lib2__somar(5, 6) != 11) {
        return 5;
    }
    return 0;
}
