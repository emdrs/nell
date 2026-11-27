#include "parser.h"

#include <stdio.h>
#include <stdlib.h>

/*=================================== AST ===================================*/

void ast_node_init(ASTNode *node, ASTType kind) {
    if (node == NULL)
        return;

    node->kind = kind;
    node->token = (Token){0};
    node->left = NULL;
    node->right = NULL;
    node->children = NULL;
}

void ast_node_clear(ASTNode *node) {
    if (node == NULL)
        return;

    if (node->left != NULL) {
        ast_node_destroy(node->left);
    }
    if (node->right != NULL) {
        ast_node_destroy(node->right);
    }
    if (node->children != NULL) {
        ast_list_destroy(node->children);
    }

    node->left = NULL;
    node->right = NULL;
    node->children = NULL;
}

void ast_node_destroy(ASTNode *node) {
    if (node == NULL)
        return;

    ast_node_clear(node);
    free(node);
}

void ast_node_show(const ASTNode *node, size_t depth) {
    if (node == NULL)
        return;

    for (size_t i = 0; i < depth; i++)
        fputs("  ", stdout);

    switch (node->kind) {
        case AST_VARIABLE: fputs("AST_VARIABLE", stdout); break;
        case AST_BLOCK:    fputs("AST_BLOCK", stdout); break;
        case AST_LITERAL:  fputs("AST_LITERAL", stdout); break;
        default:           fputs("AST_UNKNOWN", stdout); break;
    }

    if (node->token.text != NULL)
        printf(" [%.*s]", (int)node->token.length, node->token.text);
    fputc('\n', stdout);

    ast_node_show(node->left, depth + 1);
    ast_node_show(node->right, depth + 1);
    ast_list_show(node->children, depth + 1);
}

void ast_list_init(ASTList *list) {
    if (list == NULL)
        return;

    list->items = NULL;
    list->size = 0;
    list->capacity = 0;
}

int ast_list_push(ASTList *list, ASTNode node) {
    if (list == NULL)
        return 0;

    if (list->size == list->capacity) {
        size_t new_capacity = list->capacity == 0 ? 8 : list->capacity * 2;
        if (new_capacity < list->capacity ||
            new_capacity > (size_t)-1 / sizeof *list->items)
            return 0;

        ASTNode *items = realloc(list->items, new_capacity * sizeof *items);
        if (items == NULL)
            return 0;

        list->items = items;
        list->capacity = new_capacity;
    }

    list->items[list->size++] = node;
    return 1;
}

void ast_list_clear(ASTList *list) {
    if (list == NULL)
        return;

    for (size_t i = 0; i < list->size; i++)
        ast_node_clear(&list->items[i]);

    free(list->items);
    ast_list_init(list);
}

void ast_list_destroy(ASTList *list) {
    if (list == NULL)
        return;

    ast_list_clear(list);
    free(list);
}

void ast_list_show(const ASTList *list, size_t depth) {
    if (list == NULL)
        return;

    for (size_t i = 0; i < list->size; i++)
        ast_node_show(&list->items[i], depth);
}

/*================================= PARSER ==================================*/

void parser_init(Parser *parser, const TokenList *tokens,
                 const DiagnosticSource *source,
                 DiagnosticList *diagnostics) {
    if (parser == NULL)
        return;

    parser->token_list = tokens;
    parser->source = source;
    parser->diagnostics = diagnostics;
    parser->pos = 0;
    parser->level = 0;
}

void parser_report_error(Parser *parser, const Token *token,
                         const char *message) {
    if (parser == NULL || parser->diagnostics == NULL || message == NULL)
        return;

    if (token == NULL)
        token = parser_peek(parser);

    SourceSpan span = {0};
    if (token != NULL) {
        span.offset = token->offset;
        span.length = token->length;
        span.line = token->line;
        span.column = token->column;
    } else if (parser->source != NULL) {
        span.offset = parser->source->length;
        span.line = 1;
        span.column = 1;
        for (size_t i = 0; i < parser->source->length; i++) {
            if (parser->source->text[i] == '\n') {
                span.line++;
                span.column = 1;
            } else {
                span.column++;
            }
        }
    }

    diagnostics_add(parser->diagnostics, parser->source, DIAGNOSTIC_PARSER,
                    DIAGNOSTIC_ERROR, span, "%s", message);
}

const Token *parser_peek(const Parser *parser) {
    if (parser == NULL || parser->token_list == NULL ||
        parser->pos >= parser->token_list->size)
        return NULL;

    return &parser->token_list->items[parser->pos];
}

const Token *parser_advance(Parser *parser) {
    const Token *token = parser_peek(parser);
    if (token != NULL && token->kind != TOKEN_EOF)
        parser->pos++;
    return token;
}

int parser_match(Parser *parser, TokenType kind) {
    const Token *token = parser_peek(parser);
    if (token == NULL || token->kind != kind)
        return 0;

    parser_advance(parser);
    return 1;
}

int parser_parse(Parser *parser, ASTList *out) {
    if (parser == NULL || parser->token_list == NULL || out == NULL)
        return 0;

    for (;;) {
        const Token *token = parser_peek(parser);
        if (token == NULL)
        {
            parser_report_error(parser, NULL,
                                "fim inesperado da lista de tokens");
            return 0; /* A lista de tokens precisa terminar com TOKEN_EOF. */
        }
        if (token->kind == TOKEN_EOF)
            return 1;
        if (token->kind == TOKEN_ERROR) {
            parser_report_error(parser, token,
                                "token inválido recebido pelo parser");
            return 0;
        }

        ASTNode node;
        if (!parser_parse_variable(parser, &node)) {
            if (token->kind != TOKEN_KW_VAR)
                parser_report_error(parser, token,
                                    "esperada uma declaração de variável");
            return 0;
        }

        if (!ast_list_push(out, node)) {
            ast_node_clear(&node);
            return 0;
        }
    }
}

/*================================= RULES ===================================*/

ASTNode *parser_parse_literal(Parser *parser) {
    const Token *token = parser_peek(parser);
    if (token == NULL || (token->kind != TOKEN_INT &&
                          token->kind != TOKEN_FLOAT &&
                          token->kind != TOKEN_STRING &&
                          token->kind != TOKEN_IDENTIFIER))
        return NULL;

    ASTNode *literal = malloc(sizeof *literal);
    if (literal == NULL)
        return NULL;

    ast_node_init(literal, AST_LITERAL);
    literal->token = *parser_advance(parser);
    return literal;
}

int parser_parse_variable(Parser *parser, ASTNode *out) {
    if (parser == NULL || out == NULL ||
        !parser_match(parser, TOKEN_KW_VAR))
        return 0;

    const Token *name = parser_peek(parser);
    if (name == NULL || name->kind != TOKEN_IDENTIFIER) {
        parser_report_error(parser, name,
                            "esperado um identificador depois de 'var'");
        return 0;
    }

    ast_node_init(out, AST_VARIABLE);
    out->token = *parser_advance(parser);

    if (parser_match(parser, TOKEN_ASSIGN)) {
        out->left = parser_parse_literal(parser);
        if (out->left == NULL) {
            parser_report_error(parser, NULL,
                                "esperado um valor depois de '='");
            ast_node_clear(out);
            return 0;
        }
    }

    if (!parser_match(parser, TOKEN_SEMICOLON)) {
        parser_report_error(parser, NULL,
                            "esperado ';' depois da declaração");
        ast_node_clear(out);
        return 0;
    }
    return 1;
}
