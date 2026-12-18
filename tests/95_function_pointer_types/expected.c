#include <stdbool.h>

int lib__dobro(int x) {
    return x * 2;
}
int lib__soma(int a, int b) {
    return a + b;
}
int lib__multiplica(int a, int b) {
    return a * b;
}
int valor_global = 0;
int inc(int x) {
    return x + 1;
}
int dec(int x) {
    return x - 1;
}
int soma_local(int a, int b) {
    return a + b;
}
int multiplica_local(int a, int b) {
    return a * b;
}
int aplicar(int (*f)(int), int x) {
    return (f)(x);
}
int (*escolher(bool somar))(int, int) {
    if (somar) {
        return soma_local;
    }
    return multiplica_local;
}
int (*retorna_inc(int x))(int) {
    return inc;
}
int (*retorna_dec(int x))(int) {
    return dec;
}
int (*(*escolhe_operacao(bool somar))(int))(int) {
    if (somar) {
        return retorna_inc;
    }
    return retorna_dec;
}
void define(int x) {
    valor_global = x;
}
int le(void) {
    return valor_global;
}
typedef struct Caixa Caixa;
struct Caixa {
    int (*fn)(int);
    int (*padrao)(int);
};
int (*Caixa_operacao(const Caixa *self))(int) {
    return self->fn;
}
int main(void) {
    int (*f)(int) = inc;
    if ((f)(41) != 42) {
        return 1;
    }
    if (aplicar(f, 5) != 6) {
        return 2;
    }
    if (aplicar(lib__dobro, 7) != 14) {
        return 3;
    }
    int (*aplicador)(int) = lib__dobro;
    if ((aplicador)(8) != 16) {
        return 4;
    }
    if ((escolher(true))(3, 4) != 7) {
        return 5;
    }
    if ((escolher(false))(3, 4) != 12) {
        return 6;
    }
    if (((escolhe_operacao(true))(5))(2) != 3) {
        return 7;
    }
    if (((escolhe_operacao(false))(5))(2) != 1) {
        return 8;
    }
    int (*(*flex)(int))(int) = retorna_inc;
    if (((flex)(0))(9) != 10) {
        return 9;
    }
    Caixa caixa = (Caixa){ .fn = dec, .padrao = lib__dobro };
    if ((caixa.fn)(10) != 9 || (caixa.padrao)(6) != 12) {
        return 10;
    }
    Caixa *pcaixa = &caixa;
    if ((pcaixa->fn)(10) != 9) {
        return 11;
    }
    if ((Caixa_operacao(&caixa))(10) != 9) {
        return 12;
    }
    int (*copia)(int) = caixa.fn;
    copia = inc;
    if ((copia)(1) != 2) {
        return 13;
    }
    int (**ponteiro)(int) = &f;
    if (((*ponteiro))(20) != 21) {
        return 14;
    }
    void (*setter)(int) = define;
    int (*getter)(void) = le;
    (setter)(99);
    if ((getter)() != 99) {
        return 15;
    }
    int (*const fixo)(int) = inc;
    if ((fixo)(0) != 1) {
        return 16;
    }
    int (*nulo)(int) = 0;
    if (nulo == 0 && f != 0) {
    } else {
        return 17;
    }
    if (sizeof(int (*)(int)) == 0) {
        return 18;
    }
    return 0;
}
