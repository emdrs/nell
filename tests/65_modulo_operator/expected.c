#include <stddef.h>
#include <stdint.h>

typedef enum ModEnum {
    ModEnum_A = 10 % 7,
    ModEnum_B = 25 % 6
} ModEnum;

typedef struct Vec Vec;
struct Vec {
    int x;
    int y;
};
Vec nell_op_mod_Vec_int(Vec a, int b) {
    return (Vec){ .x = a.x % b, .y = a.y % b };
}
void nell_op_mod_assign_Vec_ptr_int(Vec *a, int b) {
    a->x %= b;
    a->y %= b;
}
int main(void) {
    int a = 17;
    int b = 5;
    if (a % b != 2) {
        return 1;
    }
    a %= 5;
    if (a != 2) {
        return 2;
    }
    if (1 + 10 % 3 != 2) {
        return 3;
    }
    uint8_t u = 250;
    uint8_t r_u8 = u % 10;
    if (r_u8 != 0) {
        return 4;
    }
    int64_t big = 100;
    big %= 7;
    if (big != 2) {
        return 5;
    }
    size_t us = 19;
    if (us % 4 != 3) {
        return 6;
    }
    int arr[3] = { 4, 5, 6 };
    if (arr[0] + arr[1] + arr[2] != 15) {
        return 7;
    }
    if ((int)ModEnum_A != 3) {
        return 8;
    }
    if ((int)ModEnum_B != 1) {
        return 9;
    }
    Vec v = (Vec){ .x = 14, .y = 23 };
    Vec v2 = nell_op_mod_Vec_int(v, 5);
    if (v2.x != 4) {
        return 10;
    }
    if (v2.y != 3) {
        return 11;
    }
    nell_op_mod_assign_Vec_ptr_int(&v, 6);
    if (v.x != 2) {
        return 12;
    }
    if (v.y != 5) {
        return 13;
    }
    return 0;
}
