typedef struct Ponto Ponto;
struct Ponto {
    float x;
    float y;
};
double Ponto_dobro_mag(const Ponto *self);
double Ponto_magnitude_sq(const Ponto *self) {
    return self->x * self->x + self->y * self->y;
}
void Ponto_mover(Ponto *self, float dx, float dy) {
    self->x += dx;
    self->y += dy;
}
double Ponto_chamar_outro(const Ponto *self) {
    return Ponto_dobro_mag(self);
}
double Ponto_dobro_mag(const Ponto *self) {
    return Ponto_magnitude_sq(self) * 2.0;
}
Ponto *Ponto_endereco(Ponto *self) {
    return self;
}
int main(void) {
    Ponto p = (Ponto){ .x = 3.0, .y = 4.0 };
    if (Ponto_magnitude_sq(&p) != 25.0) {
        return 1;
    }
    Ponto_mover(&p, 1.0, 0.0);
    if (p.x != 4.0) {
        return 2;
    }
    if (p.y != 4.0) {
        return 3;
    }
    Ponto *ptr = &p;
    Ponto_mover(ptr, -1.0, 0.0);
    if (Ponto_chamar_outro(ptr) != 50.0) {
        return 4;
    }
    if (Ponto_endereco(&p)->x != 3.0) {
        return 5;
    }
    return 0;
}
