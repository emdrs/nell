#ifndef SEMA_H
#define SEMA_H

#include "parser.h"
#include <stddef.h>

#define SEMA_SCOPE_BUCKET_COUNT 64

typedef enum {
    SEMA_SYMBOL_VAR = 0,
    SEMA_SYMBOL_FUNC,
    SEMA_SYMBOL_STRUCT,
    SEMA_SYMBOL_ENUM,
    SEMA_SYMBOL_NAMESPACE
} SemaSymbolKind;

typedef struct sema_symbol {
    SemaSymbolKind kind;
    Token name;
    SemaType type;
    ASTNode *declaration;
    struct sema_scope *namespace_scope;
    int is_const_pointee;
    int is_imported;
    int is_const;
    struct sema_symbol *next;
} SemaSymbol;

typedef struct sema_scope {
    SemaSymbol *buckets[SEMA_SCOPE_BUCKET_COUNT];
    struct sema_scope *parent;
} SemaScope;

typedef struct {
    void *module_key; /* ponteiro opaco (Module*) para casar com AST_IMPORT.resolved_module */
    const DiagnosticSource *source;
    ASTList *ast;
    const char *c_prefix;
    SemaScope *scope; /* preenchido internamente por sema_analyze_modules */
} SemaModuleUnit;

struct sema {
    const DiagnosticSource *source;
    DiagnosticList *diagnostics;
    NellAPI *api;
    SemaScope *global_scope;
    SemaScope *current_scope;
    SemaScope **owned_scopes;
    size_t owned_scope_count;
    size_t owned_scope_capacity;
    int in_function;
    SemaType current_return_type;
    unsigned int loop_depth;
    unsigned int switch_depth;
    unsigned int implicit_for_depth;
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
int sema_analyze_modules(Sema *sema, SemaModuleUnit *units, size_t count);

int  sema_push_scope(Sema *sema);
void sema_pop_scope(Sema *sema);

const SemaSymbol *sema_lookup(const Sema *sema, const Token *name);
const SemaSymbol *sema_lookup_local(const Sema *sema, const Token *name);
int sema_declare(Sema *sema, Token name, SemaType type,
                 ASTNode *declaration);
int sema_declare_func(Sema *sema, Token name, SemaType return_type,
                      ASTNode *declaration);
int sema_declare_struct(Sema *sema, Token name, ASTNode *declaration);
int sema_declare_enum(Sema *sema, Token name, ASTNode *declaration);

SemaType sema_resolve_type(Sema *sema, ASTNode *type_node);
int sema_type_equals(SemaType a, SemaType b);
size_t sema_func_type_param_count(SemaType type);
SemaType sema_func_type_param(SemaType type, size_t index);
SemaType sema_func_type_return(SemaType type);
void sema_type_format(SemaType type, char *buffer, size_t size);
void sema_report_error(Sema *sema, SourceSpan span, const char *format, ...);
void sema_show(const Sema *sema);

#endif /* SEMA_H */
