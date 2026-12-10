#include <stdbool.h>

int side_effect(int *flag) {
    *flag = 1;
    return 1;
}
int main(void) {
    const int a = 5;
    const int b = 10;
    const bool ok = a > 0 && b == 10;
    if (!ok) {
        return 1;
    }
    const bool either = a < 0 || b == 10;
    if (!either) {
        return 2;
    }
    if (!(1 || 0 && 0)) {
        return 3;
    }
    int hit = 0;
    if (0 && side_effect(&hit)) {
        return 4;
    }
    if (hit != 0) {
        return 5;
    }
    if (1 || side_effect(&hit)) {
        if (hit != 0) {
            return 6;
        }
    }
    int val = 42;
    int *const p = &val;
    if (p != 0 && *p == 42) {
        val++;
    } else {
        return 7;
    }
    if (val != 43) {
        return 8;
    }
    int n = 0;
    while (n < 5 && val > 40) {
        n++;
    }
    if (n != 5) {
        return 9;
    }
    return 0;
}
