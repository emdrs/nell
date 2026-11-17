#ifndef SEMA_H
#define SEMA_H

typedef enum {
    SK_BUILTIN,
    SK_VARIABLE,
    SK_CONSTANT,
    SK_FUNCTION,
    SK_TYPEDEF,
    SK_STRUCT,
    SK_METHOD
} SymbolKind;

#endif // SEMA_H
