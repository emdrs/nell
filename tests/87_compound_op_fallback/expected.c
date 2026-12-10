typedef struct Vector2 Vector2;
struct Vector2 {
    float x;
    float y;
};
typedef struct Box Box;
struct Box {
    Vector2 v;
};
typedef struct Counter Counter;
struct Counter {
    int value;
};
Vector2 nell_op_add_Vector2_Vector2(Vector2 left, Vector2 right) {
    return (Vector2){ .x = left.x + right.x, .y = left.y + right.y };
}
Vector2 nell_op_sub_Vector2_Vector2(Vector2 left, Vector2 right) {
    return (Vector2){ .x = left.x - right.x, .y = left.y - right.y };
}
Vector2 nell_op_mul_Vector2_float(Vector2 left, float right) {
    return (Vector2){ .x = left.x * right, .y = left.y * right };
}
Vector2 nell_op_div_Vector2_float(Vector2 left, float right) {
    return (Vector2){ .x = left.x / right, .y = left.y / right };
}
Counter nell_op_mod_Counter_int(Counter left, int right) {
    return (Counter){ .value = left.value % right };
}
Counter nell_op_add_Counter_Counter(Counter left, Counter right) {
    return (Counter){ .value = left.value + right.value };
}
void nell_op_add_assign_Counter_ptr_Counter(Counter *left, Counter right) {
    left->value = left->value + right.value + 100;
}
int main(void) {
    Vector2 v = (Vector2){ .x = 1.0, .y = 2.0 };
    v = nell_op_add_Vector2_Vector2(v, (Vector2){ .x = 2.0, .y = 3.0 });
    if (v.x != 3.0 || v.y != 5.0) {
        return 1;
    }
    v = nell_op_sub_Vector2_Vector2(v, (Vector2){ .x = 1.0, .y = 1.0 });
    if (v.x != 2.0 || v.y != 4.0) {
        return 2;
    }
    v = nell_op_mul_Vector2_float(v, 2.5);
    if (v.x != 5.0 || v.y != 10.0) {
        return 3;
    }
    v = nell_op_div_Vector2_float(v, 2.0);
    if (v.x != 2.5 || v.y != 5.0) {
        return 4;
    }
    Box box = (Box){ .v = (Vector2){ .x = 2.0, .y = 3.0 } };
    box.v = nell_op_mul_Vector2_float(box.v, 2.0);
    if (box.v.x != 4.0 || box.v.y != 6.0) {
        return 5;
    }
    Vector2 *p = &v;
    *p = nell_op_mul_Vector2_float(*p, 2.0);
    if (v.x != 5.0 || v.y != 10.0) {
        return 6;
    }
    Vector2 r = (v = nell_op_mul_Vector2_float(v, 2.0));
    if (r.x != 10.0 || r.y != 20.0 || v.x != 10.0 || v.y != 20.0) {
        return 7;
    }
    Counter c = (Counter){ .value = 17 };
    c = nell_op_mod_Counter_int(c, 5);
    if (c.value != 2) {
        return 8;
    }
    nell_op_add_assign_Counter_ptr_Counter(&c, (Counter){ .value = 3 });
    if (c.value != 105) {
        return 9;
    }
    return 0;
}
