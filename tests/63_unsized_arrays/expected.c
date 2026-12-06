#include <stddef.h>
#include <stdint.h>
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
const Vec2 Vec2_ZERO = { .x = 0, .y = 0 };
const Vec2 Vec2_ONE = { .x = 1, .y = 1 };
const int Vec2_BASE[3] = { 1, 2, 3 };
const int G_VALS[2] = { 5, 6 };
int sum_unsized(int *arr, int n) {
    int total = 0;
    {
        int _nell_start_0 = 0;
        int _nell_end_0 = n - 1;
        for (int it = _nell_start_0; it <= _nell_end_0; it++) {
            total += arr[it];
        }
    }
    return total;
}
int main(void) {
    int nums[3] = { 10, 20, 30 };
    const uint8_t bytes[4] = { 1, 2, 3, 4 };
    Color colors[2] = { Color_RED, Color_BLUE };
    Vec2 pts[3] = { Vec2_ZERO, Vec2_ONE, { .x = 2, .y = 3 } };
    if (nums[0] + nums[1] + nums[2] != 60) {
        return 1;
    }
    if (bytes[0] + bytes[3] != 5) {
        return 2;
    }
    if (colors[0] != Color_RED) {
        return 3;
    }
    if (colors[1] != Color_BLUE) {
        return 4;
    }
    if (pts[0].x != 0) {
        return 5;
    }
    if (pts[1].y != 1) {
        return 6;
    }
    if (pts[2].x + pts[2].y != 5) {
        return 7;
    }
    if (G_VALS[0] + G_VALS[1] != 11) {
        return 8;
    }
    if (Vec2_BASE[2] != 3) {
        return 9;
    }
    if (sizeof(nums) != 3 * sizeof(int)) {
        return 10;
    }
    if (sizeof(bytes) != 4 * sizeof(uint8_t)) {
        return 11;
    }
    if (sizeof(pts) != 3 * sizeof(Vec2)) {
        return 12;
    }
    if (sum_unsized(nums, 3) != 60) {
        return 13;
    }
    int *const dyn = (int *)calloc((size_t)(3), sizeof(int));
    if (dyn == 0) {
        return 14;
    }
    dyn[0] = 7;
    dyn[1] = 8;
    dyn[2] = 9;
    if (sum_unsized(dyn, 3) != 24) {
        stdlib__free(dyn);
        return 15;
    }
    stdlib__free(dyn);
    return 0;
}
