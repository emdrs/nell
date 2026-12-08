#ifndef API_H
#define API_H

#include <stddef.h>

typedef struct lexer Lexer;
typedef struct parser Parser;
typedef struct sema Sema;
typedef struct codegen Codegen;
typedef struct token Token;
typedef struct token_list TokenList;
typedef struct ast_node ASTNode;
typedef struct nell_api NellAPI;
typedef struct named_block NamedBlock;
typedef struct translator_config TranslatorConfig;

struct translator_config {
    char *c_compiler;      /* compilador C (padrão: "cc") */
    char **c_flags;        /* flags antes do arquivo .c (padrão: ["-std=c11"]) */
    size_t c_flag_count;
    size_t c_flag_capacity;
    char **c_args;         /* argumentos extras após -o <saida> (ex: "-lm") */
    size_t c_arg_count;
    size_t c_arg_capacity;
    int emit_c_only;       /* 1 = só gera o arquivo .c, sem invocar o compilador C */
    int keep_c_file;       /* 1 = mantém o arquivo .c intermediário */
    char *c_output_path;   /* caminho explícito do .c intermediário (opcional) */
    char *output_path;     /* caminho do executável ou saída final (opcional) */
};

struct named_block {
    const char *name; /* sem o '#'; copiado internamente ao registrar */
    void *user_data;
    void (*free_user_data)(void *user_data);

    /* Retorna 1 em sucesso (nenhum DIAGNOSTIC_ERROR; warnings podem existir
       em diagnostics) e 0 em falha (erro léxico registrado como DIAGNOSTIC_ERROR
       em diagnostics ou falha fatal de memória).
       Em retorno 0, a função deve liberar eventual lista parcial e deixar
       *out == NULL.
       Em retorno 1, *out é opcional: se permanecer NULL, nenhum token é
       adicionado na lista principal; se preenchido, a lista de tokens e
       eventual TOKEN_EOF são de responsabilidade do bloco. */
    int (*lex)(const NamedBlock *self, Lexer *sub_lexer, TokenList **out);

    /* Retorna 1 em sucesso (nenhum DIAGNOSTIC_ERROR) e 0 em erro sintático ou
       falta de memória. Pode emitir diagnósticos sintáticos via parser.
       Em retorno 0, deve liberar eventual nó parcial e deixar *out == NULL.
       Em retorno 1, *out é opcional: se permanecer NULL, nenhum nó é adicionado
       à ASTList principal. */
    int (*parse)(const NamedBlock *self, const TokenList *tokens, Parser *parser,
                 ASTNode **out);

    /* Retorna 1 em sucesso (nenhum DIAGNOSTIC_ERROR) e 0 em erro semântico ou
       falta de memória. */
    int (*sema)(const NamedBlock *self, Sema *sema, ASTNode *node);

    /* Retorna 1 em sucesso (nenhum DIAGNOSTIC_ERROR) e 0 em erro de codegen ou
       falta de memória. Quando NULL, o bloco não emite código C. */
    int (*emit)(const NamedBlock *self, Codegen *codegen, const ASTNode *node);

    /* Callbacks opcionais para inspeção e limpeza dos itens gerados pelo bloco.
       Quando NULL, o tradutor usa o comportamento genérico padrão. */
    void (*show_token)(const NamedBlock *self, const Token *token, size_t depth);
    void (*clear_node)(const NamedBlock *self, ASTNode *node);
    void (*show_node) (const NamedBlock *self, const ASTNode *node, size_t depth);
};

struct nell_api {
    NamedBlock **blocks;
    size_t block_count;
    size_t block_capacity;
    TranslatorConfig config;
};

void nell_init(NellAPI *api);
/* Deve ser chamada apenas após liberar TokenList e ASTList que referenciem
   blocos registrados nesta instância. */
void nell_clear(NellAPI *api);

/* Configuração do tradutor e do compilador C final */
TranslatorConfig       *nell_get_config(NellAPI *api);
const TranslatorConfig *nell_get_config_const(const NellAPI *api);

int         nell_config_set_compiler(NellAPI *api, const char *compiler);
const char *nell_config_get_compiler(const NellAPI *api);

int         nell_config_add_flag(NellAPI *api, const char *flag);
size_t      nell_config_flag_count(const NellAPI *api);
const char *nell_config_get_flag(const NellAPI *api, size_t index);
void        nell_config_clear_flags(NellAPI *api);

int         nell_config_add_arg(NellAPI *api, const char *arg);
size_t      nell_config_arg_count(const NellAPI *api);
const char *nell_config_get_arg(const NellAPI *api, size_t index);
void        nell_config_clear_args(NellAPI *api);

void        nell_config_set_emit_c_only(NellAPI *api, int emit_c_only);
int         nell_config_get_emit_c_only(const NellAPI *api);

void        nell_config_set_keep_c(NellAPI *api, int keep_c);
int         nell_config_get_keep_c(const NellAPI *api);

int         nell_config_set_c_output(NellAPI *api, const char *path);
const char *nell_config_get_c_output(const NellAPI *api);

int         nell_config_set_output(NellAPI *api, const char *path);
const char *nell_config_get_output(const NellAPI *api);

/* Ponteiro genérico para callbacks passados por blocos #run */
typedef void (*NellCallbackFn)(void);

/* Retorna 1 se registrou, 0 se inválido, duplicado ou sem memória. */
int nell_register_block(NellAPI *api, const NamedBlock *block);

int nell_add_named_block(NellAPI *api, const char *name,
                         NellCallbackFn lex,
                         NellCallbackFn parse,
                         NellCallbackFn sema,
                         NellCallbackFn emit);
int nell_add_named_block_full(NellAPI *api, const char *name,
                              NellCallbackFn lex,
                              NellCallbackFn parse,
                              NellCallbackFn sema,
                              NellCallbackFn emit,
                              NellCallbackFn clear_node,
                              NellCallbackFn show_node);

/* Busca por nome (sem '#'). Retorna ponteiro estável se achou, ou NULL. */
const NamedBlock *nell_find_block(const NellAPI *api, const char *name,
                                  size_t length);

#endif /* API_H */
