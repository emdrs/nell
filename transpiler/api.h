#ifndef API_H
#define API_H

#include "lexer.h"

typedef struct name_block_list NamedBlockList;

typedef struct {
    NamedBlockList *blocks; /* NamedBlock* registrados */
} NellAPI;

typedef struct {
    const char *name;                 /* sem o '#' */
    int  (*lex)(Lexer *l, TokenList *out); /* Analisador léxico, out: lista de tokens */
    // int  (*parse)(const List *tokens, NellAPI *ctx, AstNode **out);
    // int  (*sema) (AstNode *node, NellAPI *ctx); /* escopo */
    // int  (*emit) (const AstNode *node, NellAPI *ctx); /* saída C */
    // void (*free_node)(AstNode *node, NellAPI *ctx);
} NamedBlock;

struct named_block_list {
    NamedBlock *items; /* Valores */
    size_t size;       /* Quantidade atual */
    size_t capacity;   /* Capacidade máxima */
};

void named_block_list_init(NamedBlockList *list);
int  named_block_list_push(NamedBlockList *list, NamedBlock token); /* 1 sucesso, 0 falha */
void named_block_list_free(NamedBlockList *list);

void nell_init(NellAPI *api);
void nell_free(NellAPI *api);
int  nell_register_block(NellAPI *api, const NamedBlock *block);

/* name/length vêm direto do token: t.text + 1, t.length - 1 */
const NamedBlock *nell_find_block(const NellAPI *api, const char *name,
                                  size_t length);

#endif /* API_H */
