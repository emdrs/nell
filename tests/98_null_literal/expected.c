#include <stddef.h>

int dobro(int x) {
    return x * 2;
}
int (*anula(void))(int) {
    return NULL;
}
int usa(int (*f)(int), int *p) {
    if (f == NULL || p == NULL) {
        return 0;
    }
    return (f)(*p);
}
int main(void) {
    int *p = NULL;
    void *vp = NULL;
    int (*f)(int) = NULL;
    if (p != NULL || vp != NULL || f != NULL) {
        return 1;
    }
    if (NULL == p) {
    } else {
        return 2;
    }
    int x = 4;
    p = &x;
    f = dobro;
    if (usa(f, p) != 8) {
        return 3;
    }
    if (usa(NULL, NULL) != 0) {
        return 4;
    }
    f = anula();
    if (f != NULL) {
        return 5;
    }
    int (*ponteiro)(int) = dobro;
    ponteiro = NULL;
    if (ponteiro == NULL) {
        return 0;
    }
    return 6;
}
