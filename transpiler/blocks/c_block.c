#include "c_block.h"
#include "../codegen.h"
#include "../parser.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TOKEN_C_RAW TOKEN_USER_BASE

typedef struct {
    Token code;
} CBlockData;

static Token normalize_c_slice(const Lexer *sub_lexer, const NamedBlock *self) {
    const char *src = sub_lexer->source;
    size_t start = sub_lexer->pos;
    size_t end = sub_lexer->length;
    unsigned int line = sub_lexer->line;
    unsigned int col = sub_lexer->column;

    int has_newline = end > start &&
                      memchr(src + start, '\n', end - start) != NULL;

    if (!has_newline) {
        while (start < end && (src[start] == ' ' || src[start] == '\t')) {
            start++;
            col++;
        }
        while (end > start && (src[end - 1] == ' ' || src[end - 1] == '\t'))
            end--;
    } else {
        int trimmed_leading_newline = 0;
        size_t scan = start;
        while (scan < end && (src[scan] == ' ' || src[scan] == '\t' || src[scan] == '\r'))
            scan++;
        if (scan < end && src[scan] == '\n') {
            start = scan + 1;
            line++;
            col = 1;
            trimmed_leading_newline = 1;
        }

        size_t trim_end = end;
        while (trim_end > start &&
               (src[trim_end - 1] == ' ' || src[trim_end - 1] == '\t'))
            trim_end--;
        if ((trim_end > start && src[trim_end - 1] == '\n') ||
            (trim_end == start && trimmed_leading_newline))
            end = trim_end;
    }

    Token token = {0};
    token.kind = TOKEN_C_RAW;
    token.text = src + start;
    token.length = end - start;
    token.offset = start;
    token.line = line;
    token.column = col;
    token.block = self;
    token.token_list = NULL;
    return token;
}

static int c_block_lex(const NamedBlock *self, Lexer *sub_lexer,
                       TokenList **out) {
    if (out == NULL || sub_lexer == NULL)
        return 0;

    *out = NULL;
    TokenList *list = malloc(sizeof *list);
    if (list == NULL)
        return 0;
    token_list_init(list);

    Token tok = normalize_c_slice(sub_lexer, self);
    if (!token_list_push(list, tok)) {
        token_list_free(list);
        free(list);
        return 0;
    }

    *out = list;
    return 1;
}

static int c_block_parse(const NamedBlock *self, const TokenList *tokens,
                         Parser *parser, ASTNode **out) {
    (void)parser;
    if (out == NULL)
        return 0;

    *out = NULL;
    ASTNode *node = malloc(sizeof *node);
    if (node == NULL)
        return 0;
    ast_node_init(node, AST_CUSTOM);

    CBlockData *data = calloc(1, sizeof *data);
    if (data == NULL) {
        ast_node_destroy(node);
        return 0;
    }

    if (tokens != NULL && tokens->size > 0) {
        data->code = tokens->items[0];
        if (data->code.length > 0)
            node->span = span_from_token(&data->code);
    }

    node->as.custom.block = self;
    node->as.custom.data = data;
    *out = node;
    return 1;
}

static int c_block_sema(const NamedBlock *self, Sema *sema, ASTNode *node) {
    (void)self;
    (void)sema;
    if (node != NULL)
        node->resolved_type.kind = SEMA_TYPE_VOID;
    return 1;
}

static int c_block_emit(const NamedBlock *self, Codegen *cg,
                        const ASTNode *node) {
    (void)self;
    if (node == NULL)
        return 1;

    const CBlockData *data = node->as.custom.data;
    if (data == NULL || data->code.text == NULL || data->code.length == 0)
        return 1;

    if (cg->indent > 0 && !codegen_write_indent(cg))
        return 0;
    if (!codegen_write_n(cg, data->code.text, data->code.length))
        return 0;
    if (data->code.text[data->code.length - 1] != '\n' &&
        !codegen_write(cg, "\n"))
        return 0;
    return 1;
}

static void c_block_clear_node(const NamedBlock *self, ASTNode *node) {
    (void)self;
    if (node == NULL)
        return;

    free(node->as.custom.data);
    node->as.custom.data = NULL;
}

static void c_block_show_token(const NamedBlock *self, const Token *token,
                               size_t depth) {
    (void)self;
    if (token == NULL)
        return;

    for (size_t i = 0; i < depth; i++)
        fputs("  ", stdout);
    fputs("C_RAW", stdout);
    if (token->text != NULL && token->length > 0)
        printf(" [%.*s]", (int)token->length, token->text);
    fputc('\n', stdout);
}

static void c_block_show_node(const NamedBlock *self, const ASTNode *node,
                              size_t depth) {
    (void)self;
    if (node == NULL)
        return;

    for (size_t i = 0; i < depth; i++)
        fputs("  ", stdout);
    fputs("AST_CUSTOM [#C]", stdout);
    const CBlockData *data = node->as.custom.data;
    if (data != NULL && data->code.text != NULL && data->code.length > 0)
        printf(" [%.*s]", (int)data->code.length, data->code.text);
    fputc('\n', stdout);
}

int nell_register_c_block(NellAPI *api) {
    NamedBlock block = {
        .name = "C",
        .user_data = NULL,
        .free_user_data = NULL,
        .lex = c_block_lex,
        .parse = c_block_parse,
        .sema = c_block_sema,
        .emit = c_block_emit,
        .show_token = c_block_show_token,
        .clear_node = c_block_clear_node,
        .show_node = c_block_show_node
    };
    return nell_register_block(api, &block);
}
