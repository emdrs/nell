int c1__ping(int n);

#include <stdio.h>
void stdio__print(char *text) {
    printf("%s", text);
}
void stdio__println(char *text) {
    printf("%s\n", text);
}
void stdio__print_int(int value) {
    printf("%d\n", value);
}
void stdio__print_float(double value) {
    printf("%g\n", value);
}
#include <math.h>
int math__abs_int(int x) {
    if (x < 0) {
        return -x;
    }
    return x;
}
double math__abs_double(double x) {
    return fabs(x);
}
double math__sqrt(double x) {
    return sqrt(x);
}
double math__pow(double base, double exp) {
    return pow(base, exp);
}
double math__floor(double x) {
    return floor(x);
}
double math__ceil(double x) {
    return ceil(x);
}
double math__sin(double x) {
    return sin(x);
}
double math__cos(double x) {
    return cos(x);
}
double math__tan(double x) {
    return tan(x);
}
double math__atan2(double y, double x) {
    return atan2(y, x);
}
typedef struct a__Ponto a__Ponto;
struct a__Ponto {
    int x;
    int z;
};
int a__Ponto_get_x(const a__Ponto *self) {
    return self->x;
}
int a__Ponto_total(const a__Ponto *self) {
    return a__Ponto_get_x(self) + self->z;
}
int a__VALOR = 100;
a__Ponto a__criar(int v) {
    return (a__Ponto){ .x = v, .z = 5 };
}
typedef struct b__Ponto b__Ponto;
struct b__Ponto {
    int x;
    int y;
};
int b__Ponto_soma(const b__Ponto *self) {
    return self->x + self->y;
}
int b__VALOR = 200;
b__Ponto b__criar(void) {
    return (b__Ponto){ .x = 10, .y = 20 };
}
int c2__pong(int n) {
    if (n <= 0) {
        return 0;
    }
    return c1__ping(n - 1) + 1;
}
int c1__ping(int n) {
    if (n <= 0) {
        return 0;
    }
    return c2__pong(n - 1) + 1;
}
typedef struct Sub Sub;
struct Sub {
    a__Ponto base;
    int extra;
};
int somar_a(a__Ponto *p) {
    return a__Ponto_total(p);
}
int main(void) {
    a__Ponto pa = a__criar(4);
    if (a__Ponto_get_x(&pa) != 4) {
        return 1;
    }
    if (a__Ponto_total(&pa) != 9) {
        return 2;
    }
    a__Ponto *ptr_a = &pa;
    if (somar_a(ptr_a) != 9) {
        return 3;
    }
    b__Ponto pb = b__criar();
    if (b__Ponto_soma(&pb) != 30) {
        return 4;
    }
    Sub sub = (Sub){ .base = { .x = 6, .z = 7 }, .extra = 8 };
    a__Ponto *cast_ptr = (a__Ponto *)&sub;
    if (a__Ponto_total(cast_ptr) != 13) {
        return 5;
    }
    if (a__VALOR != 100) {
        return 6;
    }
    a__VALOR = 105;
    if (a__VALOR != 105) {
        return 7;
    }
    if (b__VALOR != 200) {
        return 8;
    }
    if (math__abs_int(-9) != 9) {
        return 9;
    }
    double raiz = math__sqrt(16.0);
    if (raiz != 4.0) {
        return 10;
    }
    if (c1__ping(4) != 4) {
        return 11;
    }
    stdio__print_int(a__Ponto_total(&pa));
    return 0;
}
