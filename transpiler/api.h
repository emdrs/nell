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
       falta de memória.
       Em retorno 0, deve liberar eventual nó parcial e deixar *out == NULL.
       Em retorno 1, *out é opcional: se permanecer NULL, nenhum nó é adicionado
       à ASTList principal. */
    int (*parse)(const NamedBlock *self, const TokenList *tokens, NellAPI *api,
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
};

void nell_init(NellAPI *api);
/* Deve ser chamada apenas após liberar TokenList e ASTList que referenciem
   blocos registrados nesta instância. */
void nell_clear(NellAPI *api);

/* Retorna 1 se registrou, 0 se inválido, duplicado ou sem memória. */
int nell_register_block(NellAPI *api, const NamedBlock *block);

/* Busca por nome (sem '#'). Retorna ponteiro estável se achou, ou NULL. */
const NamedBlock *nell_find_block(const NellAPI *api, const char *name,
                                  size_t length);

#endif /* API_H */
