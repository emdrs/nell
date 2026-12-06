#include <stddef.h>
#include <stdlib.h>

typedef enum Color {
    Color_RED = 1,
    Color_GREEN,
    Color_BLUE
} Color;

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
typedef struct Vec2 Vec2;
struct Vec2 {
    int x;
    int y;
};
void Vec2_add(Vec2 *self, int dx, int dy) {
    self->x += dx;
    self->y += dy;
}
typedef struct Buf Buf;
struct Buf {
    int data[3];
    int len;
};
const int G_SIZE = 3;
const int G_ARR[3] = { 10, 20, 30 };
Vec2 g_pts[2] = { { .x = 1, .y = 2 }, { .x = 3, .y = 4 } };
int sum_ptr(int *p, int n) {
    int total = 0;
    {
        int _nell_start_0 = 0;
        int _nell_end_0 = n - 1;
        for (int it = _nell_start_0; it <= _nell_end_0; it++) {
            total += p[it];
        }
    }
    return total;
}
int sum_arr(int arr[3]) {
    return arr[0] + arr[1] + arr[2];
}
int main(void) {
    int a[3] = { 10, 20, 30 };
    int b[3] = { 1, 2, 3 };
    int z[3];
    z[0] = 7;
    z[1] = 8;
    z[2] = 9;
    int p[4] = { 1, 2 };
    if (p[0] != 1) {
        return 1;
    }
    if (p[1] != 2) {
        return 2;
    }
    if (p[2] != 0) {
        return 3;
    }
    if (p[3] != 0) {
        return 4;
    }
    int empty[3] = {0};
    if (empty[0] != 0) {
        return 5;
    }
    if (empty[2] != 0) {
        return 6;
    }
    const int c[2] = { 4, 5 };
    if (c[0] + c[1] != 9) {
        return 7;
    }
    const int N = 3;
    int sized[3] = { 7, 8, 9 };
    if (sized[0] + sized[1] + sized[2] != 21 + N) {
        return 8;
    }
    Color colors[2] = { Color_RED, Color_BLUE };
    if (colors[0] != Color_RED) {
        return 9;
    }
    if (colors[1] != Color_BLUE) {
        return 10;
    }
    Vec2 pts[2] = { { .x = 1, .y = 2 }, { .x = 3, .y = 4 } };
    Vec2_add(&pts[0], 10, 20);
    if (pts[0].x != 11) {
        return 11;
    }
    if (pts[0].y != 22) {
        return 12;
    }
    if (g_pts[1].x != 3) {
        return 13;
    }
    if (G_ARR[2] != 30) {
        return 14;
    }
    int *p_elem = &a[1];
    *p_elem = 99;
    if (a[1] != 99) {
        return 15;
    }
    Buf buf = (Buf){ .data = { 9, 8, 7 }, .len = 3 };
    Buf def_buf = (Buf){ .data = { 1, 2, 3 }, .len = 3 };
    if (buf.data[0] != 9) {
        return 16;
    }
    if (def_buf.data[2] != 3) {
        return 17;
    }
    int *ptr_a = a;
    if (ptr_a[0] != 10) {
        return 18;
    }
    if (ptr_a[1] != 99) {
        return 19;
    }
    if (sum_ptr(b, 3) != 6) {
        return 20;
    }
    if (sum_ptr((int[3]){ 5, 6, 7 }, 3) != 18) {
        return 21;
    }
    if (sum_arr(b) != 6) {
        return 22;
    }
    if (z[0] + z[1] + z[2] != 24) {
        return 23;
    }
    if (sizeof(a) != 3 * sizeof(int)) {
        return 24;
    }
    if (sizeof(a[0]) != sizeof(int)) {
        return 25;
    }
    if (sizeof(int[3]) != 3 * sizeof(int)) {
        return 26;
    }
    if (sizeof(Vec2[2]) != 2 * sizeof(Vec2)) {
        return 27;
    }
    int *const dyn = (int *)calloc((size_t)(3), sizeof(int));
    if (dyn == 0) {
        return 28;
    }
    dyn[0] = 10;
    dyn[1] = 20;
    dyn[1] += 5;
    dyn[2] = dyn[0] + dyn[1];
    dyn[0]++;
    if (dyn[0] != 11) {
        stdlib__free(dyn);
        return 29;
    }
    if (dyn[1] != 25) {
        stdlib__free(dyn);
        return 30;
    }
    if (dyn[2] != 35) {
        stdlib__free(dyn);
        return 31;
    }
    stdlib__free(dyn);
    Vec2 *vptr = (Vec2 *)calloc((size_t)(2), sizeof(Vec2));
    if (vptr == 0) {
        return 32;
    }
    vptr[0].x = 4;
    vptr[1] = (Vec2){ .x = 7, .y = 8 };
    Vec2_add(&vptr[1], 1, 2);
    if (vptr[0].x != 4) {
        stdlib__free(vptr);
        return 33;
    }
    if (vptr[1].x != 8) {
        stdlib__free(vptr);
        return 34;
    }
    if (vptr[1].y != 10) {
        stdlib__free(vptr);
        return 35;
    }
    stdlib__free(vptr);
    return 0;
}
