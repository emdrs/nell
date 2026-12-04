#ifndef SEMA_H
#define SEMA_H

#include "parser.h"
#include <stddef.h>

#define SEMA_SCOPE_BUCKET_COUNT 64

typedef enum {
    SEMA_SYMBOL_VAR = 0,
    SEMA_SYMBOL_FUNC,
    SEMA_SYMBOL_STRUCT
} SemaSymbolKind;

typedef struct sema_symbol {
    SemaSymbolKind kind;
    Token name;
    SemaType type;
    ASTNode *declaration;
    int is_self;
    struct sema_symbol *next;
} SemaSymbol;

typedef struct sema_scope {
    SemaSymbol *buckets[SEMA_SCOPE_BUCKET_COUNT];
    struct sema_scope *parent;
} SemaScope;

struct sema {
    const DiagnosticSource *source;
    DiagnosticList *diagnostics;
    NellAPI *api;
    SemaScope *global_scope;
    SemaScope *current_scope;
    int in_function;
    SemaType current_return_type;
    unsigned int loop_depth;
    int in_default_param;
    int has_error;
    int oom;
};

/* Sema mantém referências ao source, diagnostics e api; todos pertencem ao
   chamador. Os tokens referenciados permanecem válidos enquanto o source e a
   AST estiverem vivos. Retorna 1 em sucesso, 0 em falha de memória. */
int  sema_init(Sema *sema, const DiagnosticSource *source,
               DiagnosticList *diagnostics, NellAPI *api);
void sema_clear(Sema *sema);

/* Analisa a AST na ordem das instruções, registrando símbolos e persistindo
   resolved_type em cada nó. Retorna 1 se não houver erros nem OOM. */
int sema_analyze(Sema *sema, ASTList *program);

int  sema_push_scope(Sema *sema);
void sema_pop_scope(Sema *sema);

const SemaSymbol *sema_lookup(const Sema *sema, const Token *name);
const SemaSymbol *sema_lookup_local(const Sema *sema, const Token *name);
int sema_declare(Sema *sema, Token name, SemaType type,
                 ASTNode *declaration);
int sema_declare_func(Sema *sema, Token name, SemaType return_type,
                      ASTNode *declaration);
int sema_declare_struct(Sema *sema, Token name, ASTNode *declaration);

SemaType sema_resolve_type(Sema *sema, ASTNode *type_node);
void sema_type_format(SemaType type, char *buffer, size_t size);
void sema_report_error(Sema *sema, SourceSpan span, const char *format, ...);
void sema_show(const Sema *sema);

#endif /* SEMA_H */
