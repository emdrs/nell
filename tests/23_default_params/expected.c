int forward_def(int a, int b);

int BASE = 10;
int soma(int a, int b) {
    return a + b;
}
int calc(int a, int b, int c) {
    return a + b * 10 + c * 100;
}
int add_base(int x, int y) {
    return x + y;
}
int read_ptr(int *p) {
    return *p;
}
int main(void) {
    if (soma(4, 2) != 6) {
        return 1;
    }
    if (soma(4, 10) != 14) {
        return 2;
    }
    if (calc(1, 2, 3) != 321) {
        return 3;
    }
    if (calc(5, 2, 3) != 325) {
        return 4;
    }
    if (calc(5, 6, 3) != 365) {
        return 5;
    }
    if (calc(5, 6, 7) != 765) {
        return 6;
    }
    if (add_base(3, BASE + 5) != 18) {
        return 7;
    }
    if (read_ptr(&BASE) != 10) {
        return 8;
    }
    if (forward_def(2, 10) != 12) {
        return 9;
    }
    return 0;
}
int forward_def(int a, int b) {
    return a + b;
}
