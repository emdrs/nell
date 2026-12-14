typedef enum Color {
    Color_RED = 1,
    Color_GREEN = 2
} Color;

int lib__calc(int a, int b, int c) {
    return a * 100 + b * 10 + c;
}
typedef struct Ponto Ponto;
struct Ponto {
    int x;
    int y;
};
void Ponto_mover(Ponto *self, int dx, int dy) {
    self->x += dx;
    self->y += dy;
}
typedef struct Derivada Derivada;
struct Derivada {
    Ponto base;
    int z;
};
int Derivada_soma(const Derivada *self, int extra) {
    return self->base.x + self->base.y + self->z + extra;
}
int soma(int a, int b, int c) {
    return a + b + c;
}
int draw(int size, Color color) {
    return size * 10 + (int)color;
}
int pick__ov1(int a, int scale) {
    return a * scale + 100;
}
int pick__ov2(int a, float tag) {
    return a + (int)tag + 200;
}
int main(void) {
    if (soma(10, 10, 10) != 30) {
        return 1;
    }
    if (soma(1, 20, 5) != 26) {
        return 2;
    }
    if (soma(3, 2, 1) != 6) {
        return 3;
    }
    if (soma(4, 6, 5) != 15) {
        return 4;
    }
    if (draw(3, Color_GREEN) != 32) {
        return 5;
    }
    if (draw(8, Color_GREEN) != 82) {
        return 6;
    }
    Ponto p = (Ponto){ .x = 1, .y = 20 };
    if (p.x != 1) {
        return 7;
    }
    if (p.y != 20) {
        return 8;
    }
    Ponto_mover(&p, 2, 5);
    if (p.x != 3) {
        return 9;
    }
    if (p.y != 25) {
        return 10;
    }
    Derivada d = (Derivada){ .base = { .x = 10, .y = 2 }, .z = 7 };
    if (d.base.x != 10) {
        return 11;
    }
    if (d.base.y != 2) {
        return 12;
    }
    if (d.z != 7) {
        return 13;
    }
    Ponto_mover((Ponto *)&d, 0, 4);
    if (Derivada_soma(&d, 1) != 24) {
        return 14;
    }
    if (lib__calc(1, 10, 9) != 209) {
        return 15;
    }
    if (pick__ov1(5, 2) != 110) {
        return 16;
    }
    if (pick__ov2(5, 3.0) != 208) {
        return 17;
    }
    return 0;
}
