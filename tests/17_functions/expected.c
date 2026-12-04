int dobro(int v);

void noop(void) {
}
void early(int flag) {
    if (flag == 0) {
        return;
    }
}
int soma(int a, int b) {
    return a + b;
}
int *inc(int *p) {
    *p = *p + 1;
    return p;
}
int fatorial(int n) {
    if (n <= 1) {
        return 1;
    }
    return n * fatorial(n - 1);
}
int main(void) {
    noop();
    early(0);
    int x = soma(10, 5);
    int *ptr = inc(&x);
    int f = fatorial(5);
    int d = dobro(4);
    if (*ptr != 16) {
        return 1;
    }
    if (f != 120) {
        return 2;
    }
    if (d != 8) {
        return 3;
    }
    return 0;
}
int dobro(int v) {
    return v * 2;
}
