#ifndef PARSER_H
#define PARSER_H

#include "lexer.h"
#include <stddef.h>

/*================================== AST ====================================*/

typedef enum {
    AST_VARIABLE,
    AST_BLOCK,
    AST_LITERAL,
    AST_OPERATOR,
    AST_GROUP,
    AST_TYPE
} ASTType;

typedef struct ast_list ASTList;

typedef struct ast_node {
    ASTType kind;
    union {
        struct {
            Token name;
            struct ast_node *declared_type;
            struct ast_node *initializer;
            int infer_type;
        } variable;
        struct { Token value; }                                                 literal;
        struct { Token symbol; struct ast_node *left; struct ast_node *right; } operator;
        struct { struct ast_node *expression; }                                 group;
        struct { ASTList *statements; }                                         block;
        struct { Token name; unsigned int pointer_level; }                       type;
    } as;
} ASTNode;

void ast_node_init(ASTNode *node, ASTType kind);
void ast_node_clear(ASTNode *node);   /* Libera recursos, mantém o próprio nó */
void ast_node_destroy(ASTNode *node); /* Libera recursos e nó alocado */
void ast_node_show(const ASTNode *node, size_t depth);

struct ast_list {
    ASTNode *items;  /* Valores */
    size_t size;     /* Quantidade atual */
    size_t capacity; /* Capacidade máxima */
};

void ast_list_init(ASTList *list);
int  ast_list_push(ASTList *list, ASTNode node); /* 1 sucesso, 0 falha */
void ast_list_clear(ASTList *list);   /* Libera o buffer, mantém a estrutura */
void ast_list_destroy(ASTList *list); /* Libera o buffer e a estrutura alocada */
void ast_list_show(const ASTList *list, size_t depth);

/*================================ PARSER ===================================*/

typedef struct {
    const TokenList *token_list; /* Tokens de entrada; não pertence ao parser */
    const DiagnosticSource *source;
    DiagnosticList *diagnostics;
    size_t pos;
    unsigned int level;          /* 0 raiz */
} Parser;

void parser_init(Parser *parser, const TokenList *tokens,
                 const DiagnosticSource *source,
                 DiagnosticList *diagnostics);
/* Analisa os tokens restantes e acrescenta nós em uma ASTList inicializada.
   Retorna 1 em sucesso ou 0 em erro. */
const Token *parser_peek(const Parser *parser);    /* Token atual, sem avançar */
const Token *parser_advance(Parser *parser);       /* Consome sem passar do EOF */
int  parser_match(Parser *parser, TokenType kind); /* Consome se o tipo corresponder */
int  parser_parse(Parser *parser, ASTList *out);
void parser_report_error(Parser *parser, const Token *token,
                         const char *message);

/*================================= RULES ===================================*/

ASTNode *parse_literal(Parser *parser);
ASTNode *parse_identifier(Parser *parser);
ASTNode *parse_type(Parser *parser);
ASTNode *parse_rvalue(Parser *parser);
ASTNode *parse_variable(Parser *parser);

int      is_expression_operator(TokenType kind);
ASTNode *parse_expression(Parser *parser);
ASTNode *parse_lvalue(Parser *parser);
ASTNode *parse_group(Parser *parser);

#endif /* ifndef PARSER_H */
