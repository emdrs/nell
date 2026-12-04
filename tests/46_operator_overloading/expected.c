typedef struct Vector2 Vector2;
Vector2 nell_op_mul_Vector2_float(Vector2 left, float right);

typedef struct vec__Vec2 vec__Vec2;
struct vec__Vec2 {
    float x;
    float y;
};
vec__Vec2 vec__nell_op_add_vec__Vec2_vec__Vec2(vec__Vec2 a, vec__Vec2 b) {
    return (vec__Vec2){ .x = a.x + b.x, .y = a.y + b.y };
}
typedef struct Vector2 Vector2;
struct Vector2 {
    float x;
    float y;
};
Vector2 escala_antecipada(Vector2 a) {
    return nell_op_mul_Vector2_float(a, 2);
}
Vector2 nell_op_add_Vector2_Vector2(Vector2 left, Vector2 right) {
    return (Vector2){ .x = left.x + right.x, .y = left.y + right.y };
}
Vector2 nell_op_sub_Vector2_Vector2(Vector2 left, Vector2 right) {
    return (Vector2){ .x = left.x - right.x, .y = left.y - right.y };
}
Vector2 nell_op_neg_Vector2(Vector2 val) {
    return (Vector2){ .x = -val.x, .y = -val.y };
}
Vector2 nell_op_mul_Vector2_float(Vector2 left, float right) {
    return (Vector2){ .x = left.x * right, .y = left.y * right };
}
Vector2 nell_op_mul_float_Vector2(float left, Vector2 right) {
    return (Vector2){ .x = left * right.x, .y = left * right.y };
}
float nell_op_mul_Vector2_Vector2(Vector2 left, Vector2 right) {
    return left.x * right.x + left.y * right.y;
}
Vector2 nell_op_div_Vector2_float(Vector2 left, float right) {
    return (Vector2){ .x = left.x / right, .y = left.y / right };
}
int nell_op_eq_Vector2_Vector2(Vector2 left, Vector2 right) {
    if (left.x == right.x) {
        if (left.y == right.y) {
            return 1;
        }
    }
    return 0;
}
int nell_op_neq_Vector2_Vector2(Vector2 left, Vector2 right) {
    return !(nell_op_eq_Vector2_Vector2(left, right));
}
int nell_op_lt_Vector2_Vector2(Vector2 left, Vector2 right) {
    return nell_op_mul_Vector2_Vector2(left, left) < nell_op_mul_Vector2_Vector2(right, right);
}
int nell_op_not_Vector2(Vector2 val) {
    if (val.x == 0.0) {
        if (val.y == 0.0) {
            return 1;
        }
    }
    return 0;
}
void nell_op_add_assign_Vector2_ptr_Vector2(Vector2 *left, Vector2 right) {
    left->x = left->x + right.x;
    left->y = left->y + right.y;
}
int main(void) {
    Vector2 vec = (Vector2){ .x = 3.0, .y = 4.0 };
    Vector2 res = nell_op_mul_Vector2_float(vec, 2);
    if (res.x != 6.0) {
        return 1;
    }
    if (res.y != 8.0) {
        return 1;
    }
    Vector2 rev = nell_op_mul_float_Vector2(2.0, vec);
    if (nell_op_neq_Vector2_Vector2(rev, res)) {
        return 2;
    }
    Vector2 ant = escala_antecipada(vec);
    if (!(nell_op_eq_Vector2_Vector2(ant, res))) {
        return 3;
    }
    Vector2 soma = nell_op_add_Vector2_Vector2(vec, (Vector2){ .x = 1.0, .y = 2.0 });
    Vector2 diff = nell_op_sub_Vector2_Vector2(soma, (Vector2){ .x = 1.0, .y = 1.0 });
    Vector2 neg = nell_op_neg_Vector2(diff);
    if (neg.x != -3.0) {
        return 4;
    }
    if (neg.y != -5.0) {
        return 4;
    }
    Vector2 halved = nell_op_div_Vector2_float(res, 2.0);
    if (nell_op_neq_Vector2_Vector2(halved, vec)) {
        return 5;
    }
    Vector2 zero = (Vector2){ .x = 0.0, .y = 0.0 };
    if (nell_op_not_Vector2(zero) != 1) {
        return 6;
    }
    if (nell_op_not_Vector2(vec) != 0) {
        return 6;
    }
    if (!(nell_op_lt_Vector2_Vector2(vec, res))) {
        return 7;
    }
    nell_op_add_assign_Vector2_ptr_Vector2(&soma, (Vector2){ .x = 2.0, .y = 3.0 });
    if (soma.x != 6.0) {
        return 8;
    }
    if (soma.y != 9.0) {
        return 8;
    }
    vec__Vec2 m1 = (vec__Vec2){ .x = 1.0, .y = 2.0 };
    vec__Vec2 m2 = (vec__Vec2){ .x = 3.0, .y = 4.0 };
    vec__Vec2 m3 = vec__nell_op_add_vec__Vec2_vec__Vec2(m1, m2);
    if (m3.x != 4.0) {
        return 9;
    }
    if (m3.y != 6.0) {
        return 9;
    }
    return 0;
}
