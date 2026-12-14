typedef struct Base Base;
struct Base {
    int x;
};
int Base_get_x(const Base *self) {
    return self->x;
}
void Base_set_x(Base *self, int v) {
    self->x = v;
}
typedef struct Derived Derived;
struct Derived {
    Base base;
    int y;
};
int Derived_soma(const Derived *self) {
    return self->base.x + self->y;
}
typedef struct Grand Grand;
struct Grand {
    Derived base;
    int z;
};
int Grand_total(const Grand *self) {
    return Derived_soma((const Derived *)self) + self->z;
}
Derived unsafe_example(Base b) {
    return *(Derived *)&b;
}
int main(void) {
    Derived d = (Derived){ .base = { .x = 5 }, .y = 15 };
    if (d.base.x != 5) {
        return 1;
    }
    if (d.y != 15) {
        return 2;
    }
    if (Base_get_x((const Base *)&d) != 5) {
        return 3;
    }
    Base_set_x((Base *)&d, 7);
    if (Derived_soma(&d) != 22) {
        return 4;
    }
    Base *base = (Base *)&d;
    if (base->x != 7) {
        return 5;
    }
    Base_set_x(base, 9);
    if (d.base.x != 9) {
        return 6;
    }
    Derived *back = (Derived *)base;
    if (Derived_soma(back) != 24) {
        return 7;
    }
    Base b_copy = *(Base *)&d;
    if (b_copy.x != 9) {
        return 8;
    }
    Derived d_from_ptr = *(Derived *)&(*base);
    if (Derived_soma(&d_from_ptr) != 24) {
        return 9;
    }
    Grand g = (Grand){ .base = { .base = { .x = 2 }, .y = 3 }, .z = 4 };
    if (g.base.base.x != 2) {
        return 10;
    }
    if (Grand_total(&g) != 9) {
        return 11;
    }
    if (Base_get_x((const Base *)&g) != 2) {
        return 12;
    }
    int n = (int)3.9;
    int doubled = (n) * 2;
    if (doubled != 6) {
        return 13;
    }
    Base b_tmp = (Base){ .x = 11 };
    if (0) {
        Derived u = unsafe_example(b_tmp);
        (void)u;
    }
    return 0;
}
