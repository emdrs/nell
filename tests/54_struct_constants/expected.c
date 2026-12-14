typedef struct vec__Vec vec__Vec;
struct vec__Vec {
    int x;
    int y;
};
const vec__Vec vec__Vec_ONE = { .x = 1, .y = 1 };
const vec__Vec vec__Vec_TWO = { .x = 2, .y = 2 };
typedef struct Vector2 Vector2;
struct Vector2 {
    float x;
    float y;
};
const Vector2 Vector2_UP = { .x = 0.0, .y = 1.0 };
const Vector2 Vector2_ZERO = { .x = 0.0, .y = 0.0 };
const int Vector2_DIM = 2;
const Vector2 Vector2_DOWN = { .x = 0.0, .y = -1.0 };
typedef struct Color Color;
struct Color {
    int r;
    int g;
    int b;
};
const Color Color_RED = { .r = 230, .g = 41, .b = 55 };
const Color Color_BLUE = { .r = 0, .g = 121, .b = 241 };
int nell_op_eq_Vector2_Vector2(Vector2 a, Vector2 b) {
    if (a.x == b.x) {
        if (a.y == b.y) {
            return 1;
        }
    }
    return 0;
}
int nell_op_neq_Vector2_Vector2(Vector2 a, Vector2 b) {
    return !(nell_op_eq_Vector2_Vector2(a, b));
}
int pick__ov1(Vector2 v) {
    if (nell_op_eq_Vector2_Vector2(v, Vector2_UP)) {
        return 1;
    }
    return 2;
}
int pick__ov2(Color c) {
    if (c.r == 230) {
        return 3;
    }
    return 4;
}
typedef struct Dispatcher Dispatcher;
struct Dispatcher {
    int tag;
};
int Dispatcher_handle__ov1(const Dispatcher *self, Vector2 v) {
    if (nell_op_eq_Vector2_Vector2(v, Vector2_DOWN)) {
        return 10 + self->tag;
    }
    return 11;
}
int Dispatcher_handle__ov2(const Dispatcher *self, Color c) {
    if (c.b == 241) {
        return 20 + self->tag;
    }
    return 21;
}
Vector2 bounce(Vector2 v) {
    if (nell_op_eq_Vector2_Vector2(v, Vector2_UP)) {
        return Vector2_DOWN;
    }
    return Vector2_ZERO;
}
typedef struct Player Player;
struct Player {
    Vector2 pos;
    Color color;
};
int main(void) {
    Vector2 v = Vector2_UP;
    const Vector2 z = Vector2_ZERO;
    if (!(nell_op_eq_Vector2_Vector2(v, Vector2_UP))) {
        return 1;
    }
    if (nell_op_eq_Vector2_Vector2(Vector2_DOWN, v)) {
        return 2;
    }
    if (Vector2_DIM != 2) {
        return 3;
    }
    if (Vector2_UP.y != 1.0) {
        return 4;
    }
    if (nell_op_neq_Vector2_Vector2(z, Vector2_ZERO)) {
        return 5;
    }
    v = Vector2_DOWN;
    if (nell_op_neq_Vector2_Vector2(v, Vector2_DOWN)) {
        return 6;
    }
    if (pick__ov1(Vector2_UP) != 1) {
        return 7;
    }
    if (pick__ov2(Color_RED) != 3) {
        return 8;
    }
    Dispatcher disp = (Dispatcher){ .tag = 0 };
    if (Dispatcher_handle__ov1(&disp, Vector2_DOWN) != 10) {
        return 9;
    }
    if (Dispatcher_handle__ov2(&disp, Color_BLUE) != 20) {
        return 10;
    }
    if (nell_op_neq_Vector2_Vector2(bounce(Vector2_UP), Vector2_DOWN)) {
        return 11;
    }
    if (nell_op_neq_Vector2_Vector2(bounce(Vector2_DOWN), Vector2_ZERO)) {
        return 12;
    }
    Player p1 = (Player){ .pos = Vector2_UP, .color = Color_RED };
    if (nell_op_neq_Vector2_Vector2(p1.pos, Vector2_UP)) {
        return 13;
    }
    if (p1.color.r != 230) {
        return 14;
    }
    Player p2 = (Player){ .pos = Vector2_DOWN, .color = Color_BLUE };
    if (nell_op_neq_Vector2_Vector2(p2.pos, Vector2_DOWN)) {
        return 15;
    }
    if (p2.color.b != 241) {
        return 16;
    }
    vec__Vec mv = vec__Vec_ONE;
    vec__Vec mv2 = vec__Vec_TWO;
    if (mv.x + vec__Vec_ONE.y != 2) {
        return 17;
    }
    if (mv2.x + vec__Vec_TWO.y != 4) {
        return 18;
    }
    return 0;
}
