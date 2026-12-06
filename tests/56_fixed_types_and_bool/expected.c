#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

bool check_after(uint32_t v);

typedef struct Color Color;
struct Color {
    uint8_t r;
    uint8_t g;
    uint8_t b;
    uint8_t a;
};
const Color Color_RED = { .r = 230, .g = 41, .b = 55, .a = 255 };
bool is_opaque(Color c) {
    return c.a == 255;
}
int classify__ov1(uint32_t x) {
    if (x == 0xFF0000FF) {
        return 1;
    }
    return 10;
}
int classify__ov2(int32_t x) {
    if (x < 0) {
        return 2;
    }
    return 20;
}
int classify__ov3(bool b) {
    if (b) {
        return 3;
    }
    return 30;
}
int main(void) {
    int8_t a8 = -5;
    uint8_t b8 = 250;
    int16_t a16 = -1000;
    uint16_t b16 = 60000;
    int32_t a32 = -42;
    uint32_t b32 = 0xFF0000FF;
    int64_t a64 = -100000;
    uint64_t b64 = 100000;
    ptrdiff_t si = -8;
    size_t su = 4;
    bool flag = true;
    bool off = false;
    bool inv = !flag;
    bool eq_bool = flag == true;
    bool cmp_bool = a8 < 0;
    if (!flag) {
        return 1;
    }
    if (off) {
        return 2;
    }
    if (inv) {
        return 3;
    }
    if (!eq_bool) {
        return 4;
    }
    if (!cmp_bool) {
        return 5;
    }
    while (!off) {
        off = true;
    }
    if (!off) {
        return 6;
    }
    uint8_t sum_u = b8 + (uint8_t)5;
    uint32_t promo_u = (uint32_t)sum_u + (uint32_t)10;
    int64_t promo_i = a32 + a64;
    if (promo_u != 265) {
        return 7;
    }
    if (promo_i != -100042) {
        return 8;
    }
    if (a16 + (int16_t)1000 != 0) {
        return 9;
    }
    if (b16 != 60000) {
        return 10;
    }
    if (b64 != 100000) {
        return 11;
    }
    if (si != -8) {
        return 12;
    }
    size_t acc = 0;
    {
        size_t _nell_start_0 = (size_t)1;
        size_t _nell_end_0 = su;
        for (size_t it = _nell_start_0; it <= _nell_end_0; it++) {
            acc += it;
        }
    }
    if (acc != 10) {
        return 13;
    }
    Color col = Color_RED;
    if (!is_opaque(col)) {
        return 14;
    }
    if (col.r != 230) {
        return 15;
    }
    if (classify__ov1(b32) != 1) {
        return 16;
    }
    if (classify__ov2(a32) != 2) {
        return 17;
    }
    if (classify__ov3(true) != 3) {
        return 18;
    }
    if (!check_after(0x10)) {
        return 19;
    }
    if ((int)true != 1) {
        return 20;
    }
    if (!((bool)1)) {
        return 21;
    }
    return 0;
}
bool check_after(uint32_t v) {
    return v == 0x10;
}
