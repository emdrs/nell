#include <stdbool.h>

typedef enum Dir {
    Dir_UP,
    Dir_DOWN,
    Dir_LEFT
} Dir;

int testar_int(int v) {
    int out = 0;
    switch (v) {
        case 1:
            break;
        case 2:
        case 3:
        case 4:
            break;
        default:
            break;
    }
    switch (v) {
        case -1: {
            out = 10;
            break;
        }
        case 1 + 1:
        case 3:
        case 4: {
            const int bonus = 20;
            out = bonus + v;
            break;
        }
        case 5: {
            out = 55;
            break;
        }
        default: {
            out = 99;
            break;
        }
    }
    return out;
}
int testar_enum_e_else(Dir d, int flag) {
    int r = 0;
    if (flag == 1) {
        r = 1;
    } else switch (d) {
        case Dir_UP: {
            r = 10;
            break;
        }
        case Dir_DOWN:
        case Dir_LEFT: {
            r = 20;
            break;
        }
        default: {
            r = 30;
            break;
        }
    }
    return r;
}
int main(void) {
    if (testar_int(-1) != 10) {
        return 1;
    }
    if (testar_int(2) != 22) {
        return 2;
    }
    if (testar_int(4) != 24) {
        return 3;
    }
    if (testar_int(5) != 55) {
        return 4;
    }
    if (testar_int(100) != 99) {
        return 5;
    }
    if (testar_enum_e_else(Dir_UP, 1) != 1) {
        return 6;
    }
    if (testar_enum_e_else(Dir_UP, 0) != 10) {
        return 7;
    }
    if (testar_enum_e_else(Dir_LEFT, 0) != 20) {
        return 8;
    }
    bool b = true;
    int ok = 0;
    switch ((int)b) {
        case true: {
            ok = 1;
            break;
        }
        case false: {
            ok = 2;
            break;
        }
    }
    if (ok != 1) {
        return 9;
    }
    return 0;
}
