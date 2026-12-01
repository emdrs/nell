#ifndef API_H
#define API_H

#include <stddef.h>

typedef struct lexer Lexer;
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

    // int  (*parse)(const NamedBlock *self, const TokenList *tokens, NellAPI *api, ASTNode **out);
    // int  (*sema) (const NamedBlock *self, ASTNode *node, NellAPI *api);
    // int  (*emit) (const NamedBlock *self, const ASTNode *node, NellAPI *api);
    // void (*free_node)(const NamedBlock *self, ASTNode *node, NellAPI *api);
};

struct nell_api {
    NamedBlock *blocks;
    size_t block_count;
    size_t block_capacity;
};

void nell_init(NellAPI *api);
void nell_clear(NellAPI *api);

/* Retorna 1 se registrou, 0 se inválido, duplicado ou sem memória. */
int nell_register_block(NellAPI *api, const NamedBlock *block);

/* Busca por nome (sem '#'). Retorna 1 se achou (escrevendo em *out_id), 0 caso contrário. */
int nell_find_block(const NellAPI *api, const char *name, size_t length,
                    size_t *out_id);
const NamedBlock *nell_get_block(const NellAPI *api, size_t block_id);

#endif /* API_H */
