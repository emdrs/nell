#ifndef PARSER_H
#define PARSER_H

#include "api.h"
#include "lexer.h"
#include <stddef.h>

/*================================== AST ====================================*/

typedef unsigned int ASTKind;

enum {
    AST_VARIABLE = 0,
    AST_BLOCK,
    AST_IF,
    AST_SWITCH,
    AST_SWITCH_CASE,
    AST_WHILE,
    AST_FOR,
    AST_LITERAL,
    AST_IDENTIFIER,
    AST_OPERATOR,
    AST_GROUP,
    AST_TYPE,
    AST_FUNC,
    AST_PARAM,
    AST_RETURN,
    AST_BREAK,
    AST_CONTINUE,
    AST_CALL,
    AST_STRUCT,
    AST_ENUM,
    AST_ENUM_VARIANT,
    AST_FIELD,
    AST_MEMBER,
    AST_CAST,
    AST_EXTENSION,
    AST_IMPORT,
    AST_SIZEOF,
    AST_ALLOC,
    AST_INDEX,
    AST_ARRAY_LITERAL,
    AST_NAMED_ARG,
    AST_CUSTOM,
    AST_USER_BASE = 256
};

typedef struct ast_list ASTList;

typedef enum {
    SEMA_TYPE_UNRESOLVED = 0,
    SEMA_TYPE_ERROR,
    SEMA_TYPE_VOID,
    SEMA_TYPE_BOOL,
    SEMA_TYPE_CHAR,
    SEMA_TYPE_INT,
    SEMA_TYPE_I8,
    SEMA_TYPE_I16,
    SEMA_TYPE_I32,
    SEMA_TYPE_I64,
    SEMA_TYPE_U8,
    SEMA_TYPE_U16,
    SEMA_TYPE_U32,
    SEMA_TYPE_U64,
    SEMA_TYPE_ISIZE,
    SEMA_TYPE_USIZE,
    SEMA_TYPE_FLOAT,
    SEMA_TYPE_DOUBLE,
    SEMA_TYPE_NAMED,
    SEMA_TYPE_ENUM,
    SEMA_TYPE_CALLBACK,
    SEMA_TYPE_FUNCTION
} SemaTypeKind;

typedef struct sema_type {
    SemaTypeKind kind;
    Token name;
    struct ast_node *struct_decl; /* AST_STRUCT canônico para SEMA_TYPE_NAMED */
    struct ast_node *enum_decl;   /* AST_ENUM canônico para SEMA_TYPE_ENUM */
    unsigned int pointer_level;
    size_t array_size;
    /* SEMA_TYPE_FUNCTION: AST_TYPE (is_function) ou AST_FUNC não pertencente */
    const struct ast_node *func_sig;
} SemaType;

struct ast_node {
    ASTKind kind;
    SourceSpan span;
    SemaType resolved_type;
    union {
        struct {
            Token name;
            struct ast_node *declared_type;
            struct ast_node *initializer;
            int infer_type;
            int is_const;
            const struct ast_node *resolved_struct; /* AST_STRUCT não pertencente */
            const struct ast_node *owner_struct;    /* AST_STRUCT não pertencente */
            const char *c_prefix;
            const DiagnosticSource *owner_source;
            struct sema_scope *owner_scope;
            int defined;
        } variable;
        struct { Token value; }                                                 literal;
        struct { Token name; const struct ast_node *resolved_decl; int emit_as_callback; } identifier;
        struct {
            Token symbol;
            struct ast_node *left;
            struct ast_node *right;
            const struct ast_node *resolved_func; /* AST_FUNC não pertencente (sobrecarga de operador) */
            int take_left_addr;                   /* 1 quando operador composto passa &left para T* */
            int assign_from_binary;               /* 1 quando op= usa fallback 'left = op(left, right)' */
        } operator;
        struct { struct ast_node *expression; }                                 group;
        struct { ASTList *statements; }                                         block;
        struct {
            struct ast_node *condition;
            struct ast_node *then_branch; /* AST_BLOCK */
            struct ast_node *else_branch; /* NULL, AST_BLOCK, AST_IF, ou AST_SWITCH */
        } if_stmt;
        struct {
            struct ast_node *subject;
            ASTList *cases; /* lista de AST_SWITCH_CASE */
        } switch_stmt;
        struct {
            ASTList *values;       /* NULL para 'case { }' (default) */
            struct ast_node *body; /* AST_BLOCK */
        } switch_case;
        struct {
            struct ast_node *condition;
            struct ast_node *body; /* AST_BLOCK */
        } while_stmt;
        struct {
            Token iter_name;
            int has_iter_name;
            char implicit_iter_name[24];
            struct ast_node *start;
            struct ast_node *end;
            struct ast_node *body; /* AST_BLOCK */
            SemaType iter_type;
        } for_stmt;
        struct {
            Token namespace_name;
            Token name;
            unsigned int pointer_level;
            struct ast_node *array_size_expr;
            int is_unsized_array;
            int is_function;                /* tipo ponteiro de função */
            ASTList *fn_params;             /* lista de AST_TYPE */
            struct ast_node *fn_return;     /* AST_TYPE */
        } type;
        struct {
            Token name;
            struct ast_node *declared_type; /* AST_TYPE */
            struct ast_node *default_value; /* NULL se obrigatório */
        } param;
        struct {
            Token name;
            ASTList *params;              /* lista de AST_PARAM */
            struct ast_node *return_type; /* NULL se omitido (void), ou AST_TYPE */
            struct ast_node *body;        /* AST_BLOCK */
            SemaType resolved_return_type;
            const struct ast_node *owner_struct; /* AST_STRUCT não pertencente */
            const char *c_prefix;
            const DiagnosticSource *owner_source;
            struct sema_scope *owner_scope;
            int defined;
            int needs_prototype;
            int duplicate;
            int is_extern;
            int is_operator;
            int is_mutating;
            unsigned int overload_id;
        } func_decl;
        struct {
            struct ast_node *value;       /* NULL para 'return' sem valor */
        } return_stmt;
        struct {
            struct ast_node *callee;
            ASTList *args;
            const struct ast_node *resolved_func;   /* AST_FUNC não pertencente */
            const struct ast_node *resolved_struct; /* AST_STRUCT não pertencente */
            const struct ast_node **resolved_args;  /* slots ordenados por parâmetro/campo; itens não pertencentes */
            size_t resolved_arg_count;
            int receiver_is_pointer;
            int receiver_needs_cast;
            int is_new;
        } call;
        struct {
            Token name;
            struct ast_node *declared_type; /* AST_TYPE */
            struct ast_node *default_value; /* NULL se sem valor inicial */
            const DiagnosticSource *owner_source;
            struct sema_scope *owner_scope;
        } field;
        struct {
            Token name;
            struct ast_node *base_type;          /* AST_TYPE ou NULL */
            const struct ast_node *base_struct;  /* AST_STRUCT não pertencente */
            ASTList *fields;    /* lista de AST_FIELD */
            ASTList *methods;   /* lista de AST_FUNC */
            ASTList *constants; /* lista de AST_VARIABLE */
            const char *c_prefix;
            struct sema_scope *owner_scope;
            int duplicate;
            int is_extern;
        } struct_decl;
        struct {
            Token name;
            struct ast_node *value;             /* NULL se implícito */
            const struct ast_node *owner_enum;  /* AST_ENUM não pertencente */
            const DiagnosticSource *owner_source;
            struct sema_scope *owner_scope;
            int defined;
        } enum_variant;
        struct {
            Token name;
            ASTList *variants; /* lista de AST_ENUM_VARIANT */
            const char *c_prefix;
            struct sema_scope *owner_scope;
            int duplicate;
        } enum_decl;
        struct {
            struct ast_node *object;
            Token op;     /* TOKEN_DOT */
            Token member; /* TOKEN_IDENTIFIER */
            const struct ast_node *resolved_decl;
            int emit_as_arrow;
            unsigned int base_depth;
        } member;
        struct {
            struct ast_node *target_type; /* AST_TYPE */
            struct ast_node *expression;
            int struct_value_cast;
        } cast;
        struct {
            Token namespace_name;
            Token target_name;
            ASTList *fields;    /* lista de AST_FIELD */
            ASTList *methods;   /* lista de AST_FUNC */
            ASTList *constants; /* lista de AST_VARIABLE */
            ASTList *variants;  /* lista de AST_ENUM_VARIANT */
        } extension_decl;
        struct {
            Token path;            /* TOKEN_STRING */
            Token alias;           /* TOKEN_IDENTIFIER quando has_alias == 1 */
            int has_alias;
            void *resolved_module; /* Module* não pertencente */
        } import_stmt;
        struct {
            struct ast_node *target_type; /* AST_TYPE ou NULL */
            struct ast_node *expr;        /* expressão ou NULL */
            SemaType resolved_target_type;
            int has_resolved_type;
        } sizeof_expr;
        struct {
            struct ast_node *target_type; /* AST_TYPE */
            struct ast_node *count;       /* expressão opcional (NULL => 1) */
            SemaType resolved_elem_type;
        } alloc_expr;
        struct {
            struct ast_node *object;
            struct ast_node *index;
        } index_expr;
        struct {
            ASTList *elements;
        } array_literal;
        struct {
            Token name;
            struct ast_node *value;
        } named_arg;
        struct {
            const NamedBlock *block;
            void *data;
        } custom;
    } as;
};

ASTNode *ast_node_create(ASTKind kind);
void     ast_node_init(ASTNode *node, ASTKind kind);
void     ast_node_clear(ASTNode *node);   /* Libera recursos, mantém o próprio nó */
void     ast_node_destroy(ASTNode *node); /* Libera recursos e nó alocado */
void     ast_node_show(const ASTNode *node, size_t depth);
void    *ast_node_get_custom_data(const ASTNode *node);
void     ast_node_set_custom_data(ASTNode *node, void *data);

struct ast_list {
    ASTNode **items; /* Ponteiros dos nós (a lista toma posse deles) */
    size_t size;     /* Quantidade atual */
    size_t capacity; /* Capacidade máxima */
};

void ast_list_init(ASTList *list);
int  ast_list_push(ASTList *list, ASTNode *node); /* 1 sucesso, 0 falha */
void ast_list_clear(ASTList *list);   /* Libera os nós e o buffer, mantém a lista */
void ast_list_destroy(ASTList *list); /* Clear + libera a estrutura alocada */
void ast_list_show(const ASTList *list, size_t depth);

/*================================ PARSER ===================================*/

typedef struct parser {
    const TokenList *token_list; /* Tokens de entrada; não pertence ao parser */
    const DiagnosticSource *source;
    DiagnosticList *diagnostics;
    NellAPI *api;
    size_t pos;
    unsigned int level;          /* 0 raiz */
    unsigned int group_depth;
    int panic_mode;
    int has_error;
} Parser;

void parser_init(Parser *parser, const TokenList *tokens,
                 const DiagnosticSource *source,
                 DiagnosticList *diagnostics,
                 NellAPI *api);

const Token *parser_peek(const Parser *parser);
const Token *parser_peek_offset(const Parser *parser, size_t offset);
const Token *parser_advance(Parser *parser);
int          parser_match(Parser *parser, TokenKind kind);
const Token *parser_expect(Parser *parser, TokenKind kind, const char *message);
int          parser_has_line_break(const Parser *parser);
void         parser_synchronize(Parser *parser);

/* Analisa os tokens restantes e acrescenta nós em uma ASTList inicializada.
   Retorna 1 em sucesso (ou apenas warnings) e 0 em erro sintático ou falta de memória. */
int  parser_parse(Parser *parser, ASTList *out);
void parser_report_error(Parser *parser, const Token *token,
                         const char *message);

/*================================= RULES ===================================*/

int      parse_statement(Parser *parser, ASTNode **out);
ASTNode *parse_block(Parser *parser);
ASTNode *parse_if(Parser *parser);
ASTNode *parse_while(Parser *parser);
ASTNode *parse_for(Parser *parser);
ASTNode *parse_func(Parser *parser);
ASTNode *parse_return(Parser *parser);
ASTNode *parse_struct(Parser *parser);
ASTNode *parse_enum(Parser *parser);
ASTNode *parse_extension(Parser *parser);
ASTNode *parse_import(Parser *parser);
ASTNode *parse_variable(Parser *parser);
ASTNode *parse_type(Parser *parser);
ASTNode *parse_expression(Parser *parser);
ASTNode *parse_rvalue(Parser *parser);
int      is_expression_operator(TokenKind kind);

#endif /* ifndef PARSER_H */
