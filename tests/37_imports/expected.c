typedef struct lib__Caixa lib__Caixa;
struct lib__Caixa {
    int valor;
};
int lib__Caixa_dobro(const lib__Caixa *self) {
    return self->valor * 2;
}
int lib__FATOR = 3;
int lib__soma_lib(int a, int b) {
    return a + b;
}
int helper__triplo(int x) {
    return x * 3;
}
int calc__calc(int x) {
    return lib__soma_lib(x, 1) * lib__FATOR;
}
int main(void) {
    lib__Caixa c = (lib__Caixa){ .valor = 7 };
    if (lib__Caixa_dobro(&c) != 14) {
        return 1;
    }
    if (lib__soma_lib(2, 3) != 5) {
        return 2;
    }
    if (helper__triplo(4) != 12) {
        return 3;
    }
    if (calc__calc(4) != 15) {
        return 4;
    }
    if (lib__FATOR != 3) {
        return 5;
    }
    return 0;
}
