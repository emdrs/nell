#ifndef SEMA_H
#define SEMA_H

#include "parser.h"

#define SEMA_SCOPE_BUCKET_COUNT 64

typedef enum {
    SEMA_TYPE_ERROR,
    SEMA_TYPE_UNKNOWN,
    SEMA_TYPE_INTEGER,
    SEMA_TYPE_FLOAT,
    SEMA_TYPE_STRING,
    SEMA_TYPE_BOOLEAN,
    SEMA_TYPE_NAMED
} SemaTypeKind;

typedef struct {
    SemaTypeKind kind;
    Token name;             /* Nome exato de um tipo nomeado ou builtin */
    unsigned int pointer_level;
} SemaType;

typedef struct SemaSymbol {
    Token name;
    SemaType type;
    const ASTNode *declaration; /* Nó AST_VARIABLE que introduziu o símbolo */
    struct SemaSymbol *next;
} SemaSymbol;

typedef struct SemaScope {
    SemaSymbol *buckets[SEMA_SCOPE_BUCKET_COUNT];
    struct SemaScope *parent;
} SemaScope;

typedef struct {
    const DiagnosticSource *source;
    DiagnosticList *diagnostics;
    SemaScope *global_scope;
    SemaScope *current_scope;
} Sema;

/* Sema mantém referências ao source e diagnostics; ambos pertencem ao chamador.
   Os tokens de símbolos e tipos apontam para o source, que deve permanecer vivo. */
int  sema_init(Sema *sema, const DiagnosticSource *source,
               DiagnosticList *diagnostics);
void sema_destroy(Sema *sema);

/* Analisa as declarações na ordem da AST e registra os símbolos no escopo global.
   Retorna 1 se não houver erros semânticos, ou 0 caso contrário. */
int sema_analyze(Sema *sema, const ASTList *program);

/* Procura no escopo atual e nos escopos ancestrais. */
const SemaSymbol *sema_lookup(const Sema *sema, const Token *name);

#endif /* SEMA_H */
