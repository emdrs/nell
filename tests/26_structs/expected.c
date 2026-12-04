typedef struct A A;
struct A {
    int field;
};
typedef struct Ponto Ponto;
struct Ponto {
    int x;
    int y;
};
typedef struct Rect Rect;
struct Rect {
    Ponto origem;
    int largura;
};
typedef struct Node Node;
struct Node {
    int valor;
    Node *next;
};
void mover_x(Ponto *p, int dx) {
    p->x += dx;
}
Ponto criar_ponto(int x, int y) {
    return (Ponto){ .x = x, .y = y };
}
int main(void) {
    A a = (A){ .field = 10 };
    Ponto p1 = (Ponto){ .x = 5, .y = 20 };
    Ponto p2 = { .y = 20 };
    Ponto p3 = criar_ponto(1, 2);
    Rect r = (Rect){ .origem = p1, .largura = 30 };
    Ponto *ptr = &p1;
    ptr->x = 7;
    ptr->y += 1;
    mover_x(ptr, 3);
    Node n2 = (Node){ .valor = 99 };
    Node n1 = (Node){ .valor = 42, .next = &n2 };
    if (a.field != 10) {
        return 1;
    }
    if (p1.x != 10) {
        return 2;
    }
    if (p1.y != 21) {
        return 3;
    }
    if (p2.x != 0) {
        return 4;
    }
    if (p2.y != 20) {
        return 5;
    }
    if (p3.x != 1) {
        return 6;
    }
    if (p3.y != 2) {
        return 7;
    }
    if (r.origem.x != 5) {
        return 8;
    }
    if (r.largura != 30) {
        return 9;
    }
    if (n1.valor != 42) {
        return 10;
    }
    if (n1.next->valor != 99) {
        return 11;
    }
    return 0;
}
