typedef struct Vector2 Vector2;
struct Vector2 {
    float x;
    float y;
};
typedef struct Vector3 Vector3;
struct Vector3 {
    Vector2 base;
    float z;
};
typedef struct Point2 Point2;
struct Point2 {
    float x;
    float y;
};
typedef struct Point3 Point3;
struct Point3 {
    Point2 base;
    float z;
};
typedef struct Point4 Point4;
struct Point4 {
    Point3 base;
    float w;
};
int main(void) {
    Vector2 v = (Vector2){ .x = 0, .y = 0 };
    if (v.x != 0) {
        return 1;
    }
    if (v.y != 0) {
        return 2;
    }
    Vector3 v2 = (Vector3){ .base = { .x = 0, .y = 0 }, .z = 0 };
    if (v2.base.x != 0) {
        return 3;
    }
    if (v2.base.y != 0) {
        return 4;
    }
    if (v2.z != 0) {
        return 5;
    }
    Vector3 v3 = { .base = { .x = 0, .y = 0 }, .z = 0 };
    if (v3.base.x != 0) {
        return 6;
    }
    if (v3.base.y != 0) {
        return 7;
    }
    if (v3.z != 0) {
        return 8;
    }
    Point3 p3 = (Point3){ .base = { .x = 1.5, .y = 2.5 }, .z = 3.5 };
    if (p3.base.x != 1.5) {
        return 9;
    }
    if (p3.base.y != 2.5) {
        return 10;
    }
    if (p3.z != 3.5) {
        return 11;
    }
    Point3 p3_partial = (Point3){ .base = { .x = 10.0, .y = 2.5 }, .z = 3.5 };
    if (p3_partial.base.x != 10.0) {
        return 12;
    }
    if (p3_partial.base.y != 2.5) {
        return 13;
    }
    if (p3_partial.z != 3.5) {
        return 14;
    }
    Point3 p3_decl = { .base = { .x = 1.5, .y = 2.5 }, .z = 3.5 };
    if (p3_decl.base.x != 1.5) {
        return 15;
    }
    if (p3_decl.base.y != 2.5) {
        return 16;
    }
    if (p3_decl.z != 3.5) {
        return 17;
    }
    Point4 p4 = (Point4){ .base = { .base = { .x = 1.5, .y = 2.5 }, .z = 3.5 } };
    if (p4.base.base.x != 1.5) {
        return 18;
    }
    if (p4.base.base.y != 2.5) {
        return 19;
    }
    if (p4.base.z != 3.5) {
        return 20;
    }
    Point4 p4_partial = (Point4){ .base = { .base = { .x = 7.0, .y = 8.0 }, .z = 3.5 } };
    if (p4_partial.base.base.x != 7.0) {
        return 21;
    }
    if (p4_partial.base.base.y != 8.0) {
        return 22;
    }
    if (p4_partial.base.z != 3.5) {
        return 23;
    }
    return 0;
}
