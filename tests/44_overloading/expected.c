int soma__ov1(int a, int b);
int calc__ov1(int a, int b);
int calc__ov2(float a);

int lib__dobro__ov1(int x) {
    return x * 2;
}
float lib__dobro__ov2(float x) {
    return x + x;
}
int chamador(void) {
    int a = soma__ov1(10, 20);
    int b = calc__ov1(5, 10);
    int c = calc__ov1(5, 7);
    int d = calc__ov2(2.5);
    return a + b + c + d;
}
int soma__ov1(int a, int b) {
    return a + b;
}
float soma__ov2(float a, float b) {
    return a + b;
}
int soma__ov3(int a, int b, int c) {
    return a + b + c;
}
int calc__ov1(int a, int b) {
    return a + b;
}
int calc__ov2(float a) {
    if (a > 2.0) {
        return 100;
    }
    return 0;
}
typedef struct Ponto Ponto;
struct Ponto {
    int x;
    int y;
};
void Ponto_mover__ov1(Ponto *self, int dx) {
    self->x = self->x + dx;
}
void Ponto_mover__ov2(Ponto *self, int dx, int dy) {
    self->x = self->x + dx;
    self->y = self->y + dy;
}
void Ponto_mover__ov3(Ponto *self, float fator) {
    if (fator > 1.0) {
        self->x = self->x * 2;
        self->y = self->y * 2;
    }
}
int descrever__ov1(char *msg) {
    if (msg == 0) {
        return 0;
    }
    return 1;
}
int descrever__ov2(Ponto p) {
    return p.x + p.y;
}
typedef struct Base Base;
struct Base {
    int v;
};
int Base_eval__ov1(const Base *self, int x) {
    return self->v + x;
}
int Base_eval__ov2(const Base *self, int x, int y) {
    return self->v + x + y;
}
typedef struct Derivada Derivada;
struct Derivada {
    Base base;
    int extra;
};
int Derivada_eval(const Derivada *self, int x) {
    return self->base.v + self->extra + x;
}
int main(void) {
    if (chamador() != 157) {
        return 1;
    }
    if (soma__ov3(1, 2, 3) != 6) {
        return 3;
    }
    if (soma__ov2(1.5, 2.5) < 3.9) {
        return 4;
    }
    Ponto p = (Ponto){ .x = 1, .y = 2 };
    Ponto_mover__ov1(&p, 3);
    Ponto_mover__ov2(&p, 1, 4);
    Ponto_mover__ov3(&p, 2.0);
    if (p.x != 10) {
        return 5;
    }
    if (p.y != 12) {
        return 5;
    }
    if (descrever__ov1("ok") != 1) {
        return 6;
    }
    if (descrever__ov2(p) != 22) {
        return 6;
    }
    Derivada d = (Derivada){ .base = { .v = 10 }, .extra = 5 };
    if (Derivada_eval(&d, 3) != 18) {
        return 7;
    }
    if (Base_eval__ov2((const Base *)&d, 3, 4) != 17) {
        return 7;
    }
    if (lib__dobro__ov1(4) != 8) {
        return 8;
    }
    if (lib__dobro__ov2(1.5) < 2.9) {
        return 8;
    }
    return 0;
}
