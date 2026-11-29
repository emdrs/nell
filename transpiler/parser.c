#include "parser.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>

/*=================================== AST ===================================*/

void ast_node_init(ASTNode *node, ASTType kind) {
    if (node == NULL)
        return;

    node->kind = kind;
    memset(&node->as, 0, sizeof node->as);
}

void ast_node_clear(ASTNode *node) {
    if (node == NULL)
        return;

    switch (node->kind) {
        case AST_VARIABLE:
            ast_node_destroy(node->as.variable.declared_type);
            ast_node_destroy(node->as.variable.initializer);
            node->as.variable.declared_type = NULL;
            node->as.variable.initializer = NULL;
            break;
        case AST_OPERATOR:
            ast_node_destroy(node->as.operator.left);
            ast_node_destroy(node->as.operator.right);
            node->as.operator.left = NULL;
            node->as.operator.right = NULL;
            break;
        case AST_GROUP:
            ast_node_destroy(node->as.group.expression);
            node->as.group.expression = NULL;
            break;
        case AST_TYPE:
            break;
        case AST_BLOCK:
            ast_list_destroy(node->as.block.statements);
            node->as.block.statements = NULL;
            break;
        case AST_LITERAL:
            break;
    }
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
        case AST_BLOCK:    fputs("AST_BLOCK",    stdout); break;
        case AST_LITERAL:  fputs("AST_LITERAL",  stdout); break;
        case AST_OPERATOR: fputs("AST_OPERATOR", stdout); break;
        case AST_GROUP:    fputs("AST_GROUP",    stdout); break;
        case AST_TYPE:     fputs("AST_TYPE",     stdout); break;
        default:           fputs("AST_UNKNOWN",  stdout); break;
    }

    Token token = {0};
    switch (node->kind) {
        case AST_VARIABLE: token = node->as.variable.name;   break;
        case AST_LITERAL:  token = node->as.literal.value;   break;
        case AST_OPERATOR: token = node->as.operator.symbol; break;
        case AST_TYPE:     token = node->as.type.name;       break;
        default: break;
    }
    if (token.text != NULL) {
        printf(" [%.*s", (int)token.length, token.text);
        if (node->kind == AST_VARIABLE && node->as.variable.infer_type)
            fputs(": inferred", stdout);
        if (node->kind == AST_TYPE) {
            for (unsigned int i = 0; i < node->as.type.pointer_level; i++)
                fputc('*', stdout);
        }
        fputc(']', stdout);
    }
    fputc('\n', stdout);

    switch (node->kind) {
        case AST_VARIABLE:
            ast_node_show(node->as.variable.declared_type, depth + 1);
            ast_node_show(node->as.variable.initializer, depth + 1);
            break;
        case AST_OPERATOR:
            ast_node_show(node->as.operator.left, depth + 1);
            ast_node_show(node->as.operator.right, depth + 1);
            break;
        case AST_GROUP:
            ast_node_show(node->as.group.expression, depth + 1);
            break;
        case AST_BLOCK:
            ast_list_show(node->as.block.statements, depth + 1);
            break;
        case AST_LITERAL:
        case AST_TYPE:
            break;
    }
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

        ASTNode *node = parse_variable(parser);
        if (!node) {
            if (token->kind != TOKEN_KW_VAR)
                parser_report_error(parser, token,
                                    "esperada uma declaração de variável");
            return 0;
        }

        if (!ast_list_push(out, *node)) {
            ast_node_destroy(node);
            return 0;
        }
        free(node);
    }
}

/*================================= RULES ===================================*/

ASTNode *parse_literal(Parser *parser) {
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
    literal->as.literal.value = *parser_advance(parser);
    return literal;
}

ASTNode *parse_identifier(Parser *parser) {
    const Token *token = parser_peek(parser);
    if (token == NULL || token->kind != TOKEN_IDENTIFIER)
        return NULL;

    ASTNode *identifier = malloc(sizeof(ASTNode));
    if (identifier == NULL)
        return NULL;

    ast_node_init(identifier, AST_LITERAL);
    identifier->as.literal.value = *parser_advance(parser);
    return identifier;
}

ASTNode *parse_type(Parser *parser) {
    ASTNode *identifier = parse_identifier(parser);
    if (identifier == NULL)
        return NULL;

    ASTNode *type = malloc(sizeof *type);
    if (type == NULL) {
        ast_node_destroy(identifier);
        return NULL;
    }
    ast_node_init(type, AST_TYPE);
    type->as.type.name = identifier->as.literal.value;
    ast_node_destroy(identifier);

    while (parser_match(parser, TOKEN_STAR)) {
        if (type->as.type.pointer_level == UINT_MAX) {
            parser_report_error(parser, parser_peek(parser),
                                "nível de ponteiro excede o limite suportado");
            ast_node_destroy(type);
            return NULL;
        }
        type->as.type.pointer_level++;
    }
    return type;
}

static int is_identifier_node(const ASTNode *node) {
    if (node == NULL)
        return 0;
    if (node->kind == AST_GROUP)
        return is_identifier_node(node->as.group.expression);
    return node->kind == AST_LITERAL &&
           node->as.literal.value.kind == TOKEN_IDENTIFIER;
}

ASTNode *parse_lvalue(Parser *parser) {
    if (parser == NULL)
        return NULL;

    const Token *token = parser_peek(parser);

    if (token == NULL)
        return NULL;

    ASTNode *node = token->kind == TOKEN_LPAREN
        ? parse_group(parser)
        : parse_identifier(parser);
    if (node != NULL && !is_identifier_node(node)) {
        parser_report_error(parser, parser_peek(parser),
                            "esperado um identificador atribuível");
        ast_node_destroy(node);
        return NULL;
    }
    return node;
}

ASTNode *parse_variable(Parser *parser) {
    if (parser == NULL || !parser_match(parser, TOKEN_KW_VAR))
        return NULL;

    ASTNode *name = parse_identifier(parser);
    if (name == NULL) {
        parser_report_error(parser, parser_peek(parser),
                            "esperado um identificador depois de 'var'");
        return NULL;
    }

    ASTNode *variable = malloc(sizeof(ASTNode));
    if (variable == NULL)
    {
        ast_node_destroy(name);
        return NULL;
    }
    ast_node_init(variable, AST_VARIABLE);
    variable->as.variable.name = name->as.literal.value;
    ast_node_destroy(name);

    if (parser_match(parser, TOKEN_COLON_ASSIGN)) {
        variable->as.variable.infer_type = 1;
        variable->as.variable.initializer = parse_rvalue(parser);
        if (variable->as.variable.initializer == NULL) {
            parser_report_error(parser, NULL,
                                "esperado um valor depois de ':='");
            ast_node_destroy(variable);
            return NULL;
        }
    } else if (parser_match(parser, TOKEN_COLON)) {
        ASTNode *type = parse_type(parser);
        if (type == NULL) {
            parser_report_error(parser, parser_peek(parser),
                                "esperado um tipo depois de ':'");
            ast_node_destroy(variable);
            return NULL;
        }
        variable->as.variable.declared_type = type;

        if (parser_match(parser, TOKEN_ASSIGN)) {
            variable->as.variable.initializer = parse_rvalue(parser);
            if (variable->as.variable.initializer == NULL) {
                parser_report_error(parser, NULL,
                                    "esperado um valor depois de '='");
                ast_node_destroy(variable);
                return NULL;
            }
        }
    } else {
        parser_report_error(parser, parser_peek(parser),
                            "esperado ':' ou ':=' depois do nome da variável");
        ast_node_destroy(variable);
        return NULL;
    }

    if (!parser_match(parser, TOKEN_SEMICOLON)) {
        parser_report_error(parser, NULL,
                            "esperado ';' depois da declaração");
        ast_node_destroy(variable);
        return NULL;
    }
    return variable;
}

/* Operadores guardam operandos; grupos preservam os parênteses escritos. */
int is_expression_operator(TokenType kind) {
    switch (kind) {
        case TOKEN_PLUS:      case TOKEN_MINUS:      case TOKEN_STAR:
        case TOKEN_SLASH:     case TOKEN_GREATER:    case TOKEN_GREATER_EQUAL:
        case TOKEN_LESS:      case TOKEN_LESS_EQUAL: case TOKEN_EQUALS:
        case TOKEN_NOT_EQUAL: case TOKEN_NOT:        case TOKEN_INCREMENT:
        case TOKEN_DECREMENT: return 1;
        default: return 0;
    }
}

static int is_prefix_operator(TokenType kind) {
    return kind == TOKEN_NOT || kind == TOKEN_PLUS || kind == TOKEN_MINUS ||
           kind == TOKEN_INCREMENT || kind == TOKEN_DECREMENT;
}

static ASTNode *new_operator(Parser *parser) {
    ASTNode *node = malloc(sizeof *node);
    if (node == NULL)
        return NULL;
    ast_node_init(node, AST_OPERATOR);
    node->as.operator.symbol = *parser_advance(parser);
    return node;
}

static ASTNode *parse_expression_primary(Parser *parser) {
    const Token *token = parser_peek(parser);
    if (token == NULL)
        return NULL;

    if (token->kind == TOKEN_LPAREN)
        return parse_group(parser);

    ASTNode *operand = parse_identifier(parser);
    if (operand == NULL)
        operand = parse_literal(parser);
    return operand;
}

static ASTNode *parse_expression_operand(Parser *parser) {
    const Token *token = parser_peek(parser);
    if (token == NULL)
        return NULL;

    if (is_prefix_operator(token->kind)) {
        TokenType op_kind = token->kind;
        ASTNode *node = new_operator(parser);
        if (node == NULL)
            return NULL;

        if (op_kind == TOKEN_INCREMENT || op_kind == TOKEN_DECREMENT) {
            node->as.operator.right = parse_lvalue(parser);
            if (node->as.operator.right == NULL) {
                parser_report_error(parser, parser_peek(parser),
                                    "'++' e '--' prefixos exigem um identificador");
                ast_node_destroy(node);
                return NULL;
            }
        } else {
            node->as.operator.right = parse_expression_operand(parser);
            if (node->as.operator.right == NULL) {
                parser_report_error(parser, parser_peek(parser),
                                    "esperado um operando depois do operador");
                ast_node_destroy(node);
                return NULL;
            }
        }
        return node;
    }

    ASTNode *operand = parse_expression_primary(parser);
    if (operand == NULL)
        return NULL;

    token = parser_peek(parser);
    if (token != NULL && (token->kind == TOKEN_INCREMENT ||
                          token->kind == TOKEN_DECREMENT)) {
        if (!is_identifier_node(operand)) {
            parser_report_error(parser, token,
                                "'++' e '--' pós-fixos exigem um identificador");
            ast_node_destroy(operand);
            return NULL;
        }
        ASTNode *node = new_operator(parser);
        if (node == NULL) {
            ast_node_destroy(operand);
            return NULL;
        }
        node->as.operator.left = operand;
        operand = node;
    }
    return operand;
}

static ASTNode *parse_expression_tail(Parser *parser, ASTNode *left) {
    const Token *token = parser_peek(parser);
    if (token == NULL || token->kind == TOKEN_EOF ||
        token->kind == TOKEN_SEMICOLON || token->kind == TOKEN_RPAREN)
        return left;

    if (token->kind == TOKEN_INCREMENT || token->kind == TOKEN_DECREMENT) {
        parser_report_error(parser, token,
                            "incremento ou decremento sem operando válido");
        ast_node_destroy(left);
        return NULL;
    }
    if (!is_expression_operator(token->kind) || token->kind == TOKEN_NOT) {
        parser_report_error(parser, token, "operador inesperado na expressão");
        ast_node_destroy(left);
        return NULL;
    }

    ASTNode *node = new_operator(parser);
    if (node == NULL) {
        ast_node_destroy(left);
        return NULL;
    }
    node->as.operator.left = left;

    node->as.operator.right = parse_expression_operand(parser);
    if (node->as.operator.right == NULL) {
        parser_report_error(parser, parser_peek(parser),
                            "esperado um operando depois do operador");
        ast_node_destroy(node);
        return NULL;
    }
    return parse_expression_tail(parser, node);
}

ASTNode *parse_expression(Parser *parser) {
    if (parser == NULL)
        return NULL;
    ASTNode *left = parse_expression_operand(parser);
    if (left == NULL) {
        parser_report_error(parser, parser_peek(parser), "esperada uma expressão");
        return NULL;
    }
    return parse_expression_tail(parser, left);
}

ASTNode *parse_group(Parser *parser) {
    if (parser == NULL || !parser_match(parser, TOKEN_LPAREN))
        return NULL;

    ASTNode *expression = parse_expression(parser);
    if (expression == NULL || !parser_match(parser, TOKEN_RPAREN)) {
        parser_report_error(parser, parser_peek(parser),
                "esperado ')' na expressão");
        ast_node_destroy(expression);
        return NULL;
    }

    ASTNode *group = malloc(sizeof *group);
    if (group == NULL) {
        ast_node_destroy(expression);
        return NULL;
    }
    ast_node_init(group, AST_GROUP);
    group->as.group.expression = expression;
    return group;
}

ASTNode *parse_rvalue(Parser *parser) {
    return parse_expression(parser);
}
