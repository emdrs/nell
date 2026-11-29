#ifndef SEMA_H
#define SEMA_H

#include "parser.h"
#include <stddef.h>

typedef struct {
    ASTNode *nodes;
    size_t pos;
} Sema;

#endif /* ifndef SEMA_H */
