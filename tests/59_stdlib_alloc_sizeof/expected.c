#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

typedef enum Mode {
    Mode_A,
    Mode_B
} Mode;

#include <stdlib.h>
void *stdlib__malloc(size_t size) {
    return malloc(size);
}
void *stdlib__calloc(size_t count, size_t size) {
    return calloc(count, size);
}
void *stdlib__realloc(void *ptr, size_t size) {
    return realloc(ptr, size);
}
void stdlib__free(void *ptr) {
    free(ptr);
}
void stdlib__exit(int code) {
    exit(code);
}
typedef struct vec__Vec vec__Vec;
struct vec__Vec {
    int x;
    int y;
};
typedef struct Ponto Ponto;
struct Ponto {
    int32_t x;
    int32_t y;
};
int main(void) {
    int32_t x = 10;
    int a = 3;
    int b = 4;
    Ponto p = (Ponto){ .x = 1, .y = 2 };
    const size_t sz_i = sizeof(int);
    const size_t sz_u8 = sizeof(uint8_t);
    const size_t sz_ptr = sizeof(int *);
    const size_t sz_p = sizeof(Ponto);
    const size_t sz_v = sizeof(vec__Vec);
    const size_t sz_vp = sizeof(vec__Vec *);
    const size_t sz_e = sizeof(Mode);
    const size_t sz_x = sizeof(x);
    const size_t sz_px = sizeof(p.x);
    const size_t sz_mul = sizeof(a * b);
    if (sz_u8 != 1) {
        return 1;
    }
    if (sz_p != 8) {
        return 2;
    }
    if (sz_x != 4) {
        return 3;
    }
    if (sz_px != 4) {
        return 4;
    }
    if (sz_mul != sz_i) {
        return 5;
    }
    if (sz_ptr == 0) {
        return 6;
    }
    if (sz_v == 0) {
        return 7;
    }
    if (sz_vp == 0) {
        return 8;
    }
    if (sz_e == 0) {
        return 9;
    }
    int *nums = (int *)calloc((size_t)(3), sizeof(int));
    if (nums == 0) {
        return 10;
    }
    if (*nums != 0) {
        return 11;
    }
    *nums = 10;
    *(nums + 1) = 20;
    *(nums + 2) = 30;
    if (*nums + *(nums + 1) + *(nums + 2) != 60) {
        return 12;
    }
    stdlib__free(nums);
    Ponto *pt = (Ponto *)calloc(1, sizeof(Ponto));
    if (pt == 0) {
        return 13;
    }
    pt->x = 7;
    pt->y = 8;
    if (pt->x + pt->y != 15) {
        return 14;
    }
    stdlib__free(pt);
    vec__Vec *mv = (vec__Vec *)calloc((size_t)(2), sizeof(vec__Vec));
    if (mv == 0) {
        return 15;
    }
    mv->x = 5;
    (mv + 1)->y = 9;
    if (mv->x + (mv + 1)->y != 14) {
        return 16;
    }
    stdlib__free(mv);
    int *raw = stdlib__malloc(sizeof(int) * 2);
    if (raw == 0) {
        return 17;
    }
    *raw = 42;
    raw = stdlib__realloc(raw, sizeof(int) * 4);
    if (raw == 0) {
        return 18;
    }
    *(raw + 1) = 8;
    if (*raw + *(raw + 1) != 50) {
        return 19;
    }
    stdlib__free(raw);
    uint8_t *zeroed = stdlib__calloc(4, sizeof(uint8_t));
    if (zeroed == 0) {
        return 20;
    }
    if (*zeroed != 0) {
        return 21;
    }
    stdlib__free(zeroed);
    if ((int)sizeof(uint8_t) != 1) {
        return 22;
    }
    int *one = (int *)(int *)calloc((size_t)(1), sizeof(int));
    if (one == 0) {
        return 23;
    }
    stdlib__free(one);
    return 0;
}
