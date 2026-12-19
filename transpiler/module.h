#ifndef MODULE_H
#define MODULE_H

#include "api.h"
#include "diagnostics.h"
#include "lexer.h"
#include "parser.h"
#include <stddef.h>

typedef struct module {
    char *canonical_path;
    char *c_prefix; /* NULL para o módulo raiz */
    char *source_code;
    DiagnosticSource source;
    TokenList tokens;
    ASTList ast;
    int is_root;
    int loaded;
} Module;

typedef struct {
    char working_directory[4096];
    char libs_dir[4096];
    DiagnosticList *diagnostics;
    NellAPI *api;
    Module **modules;
    size_t module_count;
    size_t module_capacity;
    Module **emit_order;
    size_t emit_count;
    size_t emit_capacity;
    int has_error;
    int oom;
    double lex_seconds;
    double parser_seconds;
} ModuleLoader;

void module_loader_init(ModuleLoader *loader,
                        const char *working_directory,
                        const char *argv0,
                        DiagnosticList *diagnostics,
                        NellAPI *api);
void module_loader_clear(ModuleLoader *loader);

/* Carrega o módulo raiz e recursivamente seus imports em loader->emit_order
   (dependências primeiro, módulo raiz por último). Retorna 1 em sucesso. */
int module_loader_load_root(ModuleLoader *loader, const char *root_path);

/* Resolve e carrega todos os AST_IMPORT de topo de uma AST já analisada
   (ex: corpo de um bloco #run), preenchendo loader->emit_order. */
int module_loader_load_imports_for_ast(ModuleLoader *loader,
                                       const char *importer_path,
                                       const DiagnosticSource *source,
                                       ASTList *ast);

/* Pré-carrega imports de nível superior antes do lexing principal, permitindo
   que blocos nomeados registrados em módulos importados fiquem visíveis. */
void module_loader_preload_imports(ModuleLoader *loader,
                                   const char *importer_path,
                                   const char *code,
                                   size_t code_len);

#endif /* MODULE_H */
