#ifndef LEXER_H
#define LEXER_H

#include <stddef.h>
#include "diagnostics.h"

typedef enum {
    TOKEN_EOF,
    TOKEN_ERROR,
    TOKEN_IDENTIFIER,
    TOKEN_INT,
    TOKEN_FLOAT,
    TOKEN_STRING,
    TOKEN_NAMED_BLOCK,
    TOKEN_KW_VAR,
    TOKEN_PLUS,
    TOKEN_MINUS,
    TOKEN_STAR,
    TOKEN_SLASH,
    TOKEN_ASSIGN,
    TOKEN_PLUS_ASSIGN,
    TOKEN_MINUS_ASSIGN,
    TOKEN_STAR_ASSIGN,
    TOKEN_SLASH_ASSIGN,
    TOKEN_SEMICOLON,
    TOKEN_GREATER,
    TOKEN_GREATER_EQUAL,
    TOKEN_LESS,
    TOKEN_LESS_EQUAL,
    TOKEN_EQUALS,
    TOKEN_NOT,
    TOKEN_NOT_EQUAL,
    TOKEN_LPAREN,
    TOKEN_RPAREN,
    TOKEN_INCREMENT,
    TOKEN_DECREMENT,
    TOKEN_COLON,
    TOKEN_COLON_ASSIGN
} TokenType;

/*================================== LEXER ==================================*/

typedef struct lexer {
    const char *source;  /* Código */
    size_t length;       /* Tamanho do código */
    size_t pos;          /* Posição atual no código */
    unsigned int line;   /* Linha atual */
    unsigned int column; /* Coluna atual */
    const DiagnosticSource *diagnostic_source;
    DiagnosticList *diagnostics;
} Lexer;

typedef struct token Token;
typedef struct token_list TokenList;

void  lexer_init(Lexer *l, const DiagnosticSource *source,
                DiagnosticList *diagnostics);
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

void token_list_init(TokenList *list);
int  token_list_push(TokenList *list, Token token); /* 1 sucesso, 0 falha */
void token_list_free(TokenList *list);

struct token {
    TokenType kind;

    const char *text;      /* Ponteiro de início no source */
    size_t length;         /* Quantidade a partir do inicio */
    size_t offset;         /* Distância do início do source */
    unsigned int line;     /* Linha do código */
    unsigned int column;   /* Coluna do código */

    /* Named Block */
    TokenList *token_list; /* Lista dos tokens */
};

Token make_token(const Lexer *l, TokenType kind, size_t start, unsigned line,
                 unsigned column);
const char *token_kind_name(TokenType kind); /* "IDENTIFIER", "EOF"... para debug/printf */

/*================================ KEYWORDS =================================*/

typedef struct { const char *text; TokenType kind; } Keyword;
TokenType lookup_keyword(const char *text, size_t length);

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
