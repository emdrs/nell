#ifndef LEXER_H
#define LEXER_H

#include <stddef.h>
#include "diagnostics.h"

typedef unsigned int TokenKind;

enum {
    TOKEN_EOF = 0,
    TOKEN_ERROR,
    TOKEN_IDENTIFIER,
    TOKEN_INT,
    TOKEN_FLOAT,
    TOKEN_STRING,
    TOKEN_NAMED_BLOCK,
    TOKEN_KW_VAR,
    TOKEN_KW_LET,
    TOKEN_KW_IF,
    TOKEN_KW_ELSE,
    TOKEN_KW_WHILE,
    TOKEN_KW_FOR,
    TOKEN_KW_MUTATING,
    TOKEN_KW_FUNC,
    TOKEN_KW_RETURN,
    TOKEN_KW_BREAK,
    TOKEN_KW_CONTINUE,
    TOKEN_KW_STRUCT,
    TOKEN_KW_ENUM,
    TOKEN_KW_EXTENSION,
    TOKEN_KW_IMPORT,
    TOKEN_KW_AS,
    TOKEN_KW_TRUE,
    TOKEN_KW_FALSE,
    TOKEN_KW_NULL,
    TOKEN_KW_SIZEOF,
    TOKEN_KW_ALLOC,
    TOKEN_KW_NEW,
    TOKEN_KW_CASE,
    TOKEN_PLUS,
    TOKEN_MINUS,
    TOKEN_STAR,
    TOKEN_SLASH,
    TOKEN_PERCENT,
    TOKEN_ASSIGN,
    TOKEN_PLUS_ASSIGN,
    TOKEN_MINUS_ASSIGN,
    TOKEN_STAR_ASSIGN,
    TOKEN_SLASH_ASSIGN,
    TOKEN_PERCENT_ASSIGN,
    TOKEN_SEMICOLON,
    TOKEN_GREATER,
    TOKEN_GREATER_EQUAL,
    TOKEN_LESS,
    TOKEN_LESS_EQUAL,
    TOKEN_EQUALS,
    TOKEN_NOT,
    TOKEN_NOT_EQUAL,
    TOKEN_AND_AND,
    TOKEN_OR_OR,
    TOKEN_LPAREN,
    TOKEN_RPAREN,
    TOKEN_LBRACE,
    TOKEN_RBRACE,
    TOKEN_LBRACKET,
    TOKEN_RBRACKET,
    TOKEN_INCREMENT,
    TOKEN_DECREMENT,
    TOKEN_COLON,
    TOKEN_COLON_ASSIGN,
    TOKEN_AMPERSAND,
    TOKEN_DOT,
    TOKEN_DOT_DOT,
    TOKEN_ARROW,
    TOKEN_COMMA,
    TOKEN_USER_BASE = 256
};

/*================================== LEXER ==================================*/

typedef struct token Token;
typedef struct token_list TokenList;
typedef struct named_block NamedBlock;
typedef struct nell_api NellAPI;

typedef struct lexer {
    const char *source;  /* Código */
    size_t length;       /* Tamanho do código */
    size_t pos;          /* Posição atual no código */
    unsigned int line;   /* Linha atual */
    unsigned int column; /* Coluna atual */
    const DiagnosticSource *diagnostic_source;
    DiagnosticList *diagnostics;
    const NellAPI *api;
} Lexer;

void  lexer_init(Lexer *l, const DiagnosticSource *source,
                DiagnosticList *diagnostics, const NellAPI *api);
Token lexer_next(Lexer *l);                    /* Captura o próximo Token */
/* Coleta tokens até TOKEN_EOF. Retorna 1 em sucesso (ou apenas warnings)
   e 0 em erro léxico ou falta de memória. */
int   lexer_tokenize(Lexer *l, TokenList *out);
int   lexer_peek(const Lexer *l, size_t offset); /* Captura o próximo caractere do source */
void  lexer_advance(Lexer *l);                  /* Avança para o próximo caractere */

/*================================== TOKEN ==================================*/

struct token_list {
    Token *items;    /* Valores */
    size_t size;     /* Quantidade atual */
    size_t capacity; /* Capacidade máxima */
};

TokenList *token_list_create(void);
void       token_list_init(TokenList *list);
int        token_list_push(TokenList *list, Token token); /* 1 sucesso, 0 falha */
Token     *token_list_get(const TokenList *list, size_t index);
void       token_list_free(TokenList *list);

struct token {
    TokenKind kind;

    const char *text;      /* Ponteiro de início no source */
    size_t length;         /* Quantidade a partir do inicio */
    size_t offset;         /* Distância do início do source */
    unsigned int line;     /* Linha do código */
    unsigned int column;   /* Coluna do código */

    /* Named Block */
    const NamedBlock *block;
    TokenList *token_list; /* Lista dos tokens */
};

Token make_token(const Lexer *l, TokenKind kind, size_t start, unsigned line,
                 unsigned column);
SourceSpan span_from_token(const Token *token); /* Span do token (zerado se NULL) */
const char *token_kind_name(TokenKind kind); /* "IDENTIFIER", "EOF"... para debug/printf */
void token_show(const Token *token, size_t depth);
void token_list_show(const TokenList *list, size_t depth);

/*================================ KEYWORDS =================================*/

typedef struct { const char *text; TokenKind kind; } Keyword;
TokenKind lookup_keyword(const char *text, size_t length);

/*================================== TOOLS ==================================*/

int is_digit(int c);        /* 0-9 */
int is_space(int c);        /* ' ' '\t' '\n' '\r' */
int is_ident_start(int c);  /* Início do identifier: a-z A-Z _ */
int is_ident_part(int c);   /* Meio do identifier: a-z A-Z _ 0-9 */

void skip_trivia(Lexer *l); /* Ignora espaços e comentários */

/*=================================== LEX ===================================*/

Token lex_number(Lexer *l, size_t start, unsigned line, unsigned col);
Token lex_string(Lexer *l, size_t start, unsigned line, unsigned col);

#endif
