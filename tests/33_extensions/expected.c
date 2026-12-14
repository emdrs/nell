typedef struct Ponto Ponto;
struct Ponto {
    int x;
    int y;
    int z;
};
int Ponto_get_x(const Ponto *self) {
    return self->x;
}
int Ponto_soma(const Ponto *self) {
    return self->x + self->y;
}
int Ponto_total(const Ponto *self, int extra) {
    return Ponto_soma(self) + self->z + extra;
}
typedef struct Base Base;
struct Base {
    int id;
};
int Base_get_id(const Base *self) {
    return self->id;
}
typedef struct Sub Sub;
struct Sub {
    Base base;
    int tag;
};
int main(void) {
    Ponto p1 = (Ponto){ .x = 5, .y = 2, .z = 3 };
    if (Ponto_get_x(&p1) != 5) {
        return 1;
    }
    if (p1.y != 2) {
        return 2;
    }
    if (p1.z != 3) {
        return 7;
    }
    if (Ponto_soma(&p1) != 7) {
        return 3;
    }
    if (Ponto_total(&p1, 10) != 20) {
        return 4;
    }
    Ponto p2 = (Ponto){ .x = 10, .y = 20, .z = 30 };
    Ponto *ptr = &p2;
    if (Ponto_total(ptr, 5) != 65) {
        return 5;
    }
    Sub s = (Sub){ .base = { .id = 42 }, .tag = 99 };
    if (Base_get_id((const Base *)&s) != 42) {
        return 6;
    }
    if (s.tag != 99) {
        return 8;
    }
    return 0;
}
