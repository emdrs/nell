const int defs__LIMIT = 100;
const float defs__SCALE = 2.5;
const int GLOBAL_ID = 42;
char *const GLOBAL_MSG = "nell";
typedef struct Ponto Ponto;
struct Ponto {
    int x;
    int y;
};
int take_str(char *s) {
    if (s == 0) {
        return 1;
    }
    return 0;
}
int main(void) {
    const int a = 10;
    const int b = 20;
    char *const msg = "oi";
    int mut = 5;
    int *const ptr = &mut;
    *ptr = 15;
    const Ponto p = (Ponto){ .x = 7, .y = 8 };
    Ponto mut_p = (Ponto){ .x = 3, .y = 4 };
    Ponto *const cp = &mut_p;
    cp->x = 9;
    if (GLOBAL_ID != 42) {
        return 1;
    }
    if (a + b != 30) {
        return 2;
    }
    if (mut != 15) {
        return 3;
    }
    if (p.x + p.y != 15) {
        return 4;
    }
    if (mut_p.x != 9) {
        return 5;
    }
    if (defs__LIMIT != 100) {
        return 6;
    }
    if (defs__SCALE != 2.5) {
        return 7;
    }
    if (take_str(msg) != 0) {
        return 8;
    }
    if (take_str(GLOBAL_MSG) != 0) {
        return 9;
    }
    return 0;
}
