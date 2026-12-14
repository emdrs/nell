#include <stddef.h>
#include <stdlib.h>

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
typedef struct Vec Vec;
struct Vec {
    int x;
    int y;
};
const Vec Vec_UP = { .x = 0, .y = 1 };
int Vec_soma(const Vec *self) {
    return self->x + self->y;
}
int Vec_dobro_soma(const Vec *self) {
    return Vec_soma(self) * 2;
}
void Vec_mover(Vec *self, int dx, int dy) {
    self->x += dx;
    self->y += dy;
}
void Vec_mover_e_dobrar(Vec *self, int dx, int dy) {
    Vec_mover(self, dx, dy);
    self->x = self->x + Vec_soma(self);
}
int Vec_prod(const Vec *self) {
    return self->x * self->y;
}
void Vec_escalar(Vec *self, int f) {
    self->x *= f;
    self->y *= f;
}
typedef struct Vec3 Vec3;
struct Vec3 {
    Vec base;
    int z;
};
int Vec3_total(const Vec3 *self) {
    return Vec_soma((const Vec *)self) + self->z;
}
int main(void) {
    const Vec c = (Vec){ .x = 3, .y = 4 };
    if (Vec_soma(&c) != 7) {
        return 1;
    }
    if (Vec_dobro_soma(&c) != 14) {
        return 2;
    }
    if (Vec_prod(&c) != 12) {
        return 3;
    }
    if (Vec_soma(&Vec_UP) != 1) {
        return 4;
    }
    const Vec arr[2] = { { .x = 1, .y = 2 }, { .x = 3, .y = 4 } };
    if (Vec_soma(&arr[0]) != 3 || Vec_prod(&arr[1]) != 12) {
        return 5;
    }
    const Vec3 d = (Vec3){ .base = { .x = 2, .y = 3 }, .z = 5 };
    if (Vec_soma((const Vec *)&d) != 5 || Vec3_total(&d) != 10) {
        return 6;
    }
    Vec v = (Vec){ .x = 1, .y = 2 };
    Vec_mover(&v, 2, 3);
    if (v.x != 3 || v.y != 5) {
        return 7;
    }
    Vec_escalar(&v, 2);
    if (v.x != 6 || v.y != 10) {
        return 8;
    }
    Vec *const cp = &v;
    Vec_mover(cp, 1, -2);
    if (Vec_soma(cp) != 15) {
        return 9;
    }
    Vec_mover_e_dobrar(&v, 1, 1);
    if (v.x != 25 || v.y != 9) {
        return 10;
    }
    Vec *const blk = (Vec *)calloc((size_t)(2), sizeof(Vec));
    if (blk == 0) {
        return 11;
    }
    blk->x = 10;
    (blk + 1)->x = 20;
    (blk + 1)->y = 30;
    if (blk->x + Vec_soma((blk + 1)) != 60) {
        stdlib__free(blk);
        return 12;
    }
    stdlib__free(blk);
    return 0;
}
