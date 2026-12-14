#include <stddef.h>
#include <stdlib.h>
#include <string.h>

static inline void *_nell_new(const void *src, size_t size) {
    void *ptr = malloc(size);
    if (ptr != NULL) memcpy(ptr, src, size);
    return ptr;
}

#include <stdlib.h>
void *stdlib__malloc(size_t size) {
    return malloc(size);
}
void *stdlib__calloc(size_t count, size_t size) {
    return calloc(count, size);
}
void *stdlib__realloc(void *ptr, size_t size) {
    return realloc(ptr, size);
}
void stdlib__free(void *ptr) {
    free(ptr);
}
void stdlib__exit(int code) {
    exit(code);
}
typedef struct Base Base;
struct Base {
    int id;
};
int Base_get_id(const Base *self) {
    return self->id;
}
typedef struct Ponto Ponto;
struct Ponto {
    Base base;
    int x;
    int y;
};
int Ponto_soma(const Ponto *self) {
    return self->base.id + self->x + self->y;
}
Ponto *criar_ponto(int x, int y) {
    return (Ponto *)_nell_new(&(Ponto){ .base = { .id = 20 }, .x = x, .y = y }, sizeof(Ponto));
}
int main(void) {
    Ponto *const p1 = (Ponto *)_nell_new(&(Ponto){ .base = { .id = 10 }, .x = 1, .y = 2 }, sizeof(Ponto));
    if (p1 == 0) {
        return 1;
    }
    if (Ponto_soma(p1) != 13) {
        return 2;
    }
    Ponto *const p2 = (Ponto *)_nell_new(&(Ponto){ .base = { .id = 10 }, .x = 1, .y = 30 }, sizeof(Ponto));
    if (p2 == 0) {
        return 3;
    }
    if (p2->base.id != 10 || p2->x != 1 || p2->y != 30) {
        return 4;
    }
    Ponto *p3 = criar_ponto(3, 4);
    if (p3 == 0 || Base_get_id((const Base *)p3) != 20 || Ponto_soma(p3) != 27) {
        return 5;
    }
    Base *b = (Base *)(Ponto *)_nell_new(&(Ponto){ .base = { .id = 50 }, .x = 5, .y = 6 }, sizeof(Ponto));
    if (b == 0 || Base_get_id(b) != 50) {
        return 6;
    }
    if (Ponto_soma((Ponto *)_nell_new(&(Ponto){ .base = { .id = 1 }, .x = 2, .y = 3 }, sizeof(Ponto))) != 6) {
        return 7;
    }
    stdlib__free(p1);
    stdlib__free(p2);
    stdlib__free(p3);
    stdlib__free(b);
    return 0;
}
