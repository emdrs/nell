#include "lexer.h"
#include "api.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const Keyword keywords[] = {
    { "var",       TOKEN_KW_VAR },
    { "let",       TOKEN_KW_LET },
    { "if",        TOKEN_KW_IF },
    { "else",      TOKEN_KW_ELSE },
    { "while",     TOKEN_KW_WHILE },
    { "for",       TOKEN_KW_FOR },
    { "mutating",  TOKEN_KW_MUTATING },
    { "func",      TOKEN_KW_FUNC },
    { "return",    TOKEN_KW_RETURN },
    { "break",     TOKEN_KW_BREAK },
    { "continue",  TOKEN_KW_CONTINUE },
    { "struct",    TOKEN_KW_STRUCT },
    { "enum",      TOKEN_KW_ENUM },
    { "extension", TOKEN_KW_EXTENSION },
    { "import",    TOKEN_KW_IMPORT },
    { "as",        TOKEN_KW_AS },
    { "true",      TOKEN_KW_TRUE },
    { "false",     TOKEN_KW_FALSE },
    { "NULL",      TOKEN_KW_NULL },
    { "sizeof",    TOKEN_KW_SIZEOF },
    { "alloc",     TOKEN_KW_ALLOC },
    { "new",       TOKEN_KW_NEW },
    { "case",      TOKEN_KW_CASE },
};

/*================================== LEXER ==================================*/

static Token lex_named_block(Lexer *l, size_t start, unsigned line, unsigned col);

void lexer_init(Lexer *l, const DiagnosticSource *source,
                DiagnosticList *diagnostics, const NellAPI *api) {
    l->source = source->text;
    l->length = source->length;
    l->pos    = 0;
    l->line   = 1;
    l->column = 1;
    l->diagnostic_source = source;
    l->diagnostics = diagnostics;
    l->api = api;
}

int lexer_peek(const Lexer *l, size_t offset) {
    size_t i = l->pos + offset;
    if (i >= l->length) return -1;           // fim do source
    return (unsigned char)l->source[i];
}

void lexer_advance(Lexer *l) {
    int c = lexer_peek(l, 0);
    if (c == -1) return;                     // não passa do fim
    l->pos++;
    if (c == '\n') {
        l->line++;
        l->column = 1;
    } else {
        l->column++;
    }
}

Token lexer_next(Lexer *l) {
    skip_trivia(l);

    size_t   start = l->pos;
    unsigned line  = l->line;
    unsigned col   = l->column;
    int c = lexer_peek(l, 0);

    if (c == -1)
        return make_token(l, TOKEN_EOF, start, line, col);

    if (is_digit(c))
        return lex_number(l, start, line, col);

    if (c == '"')
        return lex_string(l, start, line, col);

    if (c == '#')
        return lex_named_block(l, start, line, col);

    if (is_ident_start(c)) {
        while (is_ident_part(lexer_peek(l, 0)))
            lexer_advance(l);
        Token t = make_token(l, TOKEN_IDENTIFIER, start, line, col);
        t.kind = lookup_keyword(t.text, t.length);
        return t;
    }

    TokenKind operator_kind = TOKEN_ERROR;
    size_t operator_length = 1;
    switch (c) {
        case '+':
            if (lexer_peek(l, 1) == '+') {
                operator_kind = TOKEN_INCREMENT;
                operator_length = 2;
            } else if (lexer_peek(l, 1) == '=') {
                operator_kind = TOKEN_PLUS_ASSIGN;
                operator_length = 2;
            } else {
                operator_kind = TOKEN_PLUS;
            }
            break;
        case '-':
            if (lexer_peek(l, 1) == '-') {
                operator_kind = TOKEN_DECREMENT;
                operator_length = 2;
            } else if (lexer_peek(l, 1) == '=') {
                operator_kind = TOKEN_MINUS_ASSIGN;
                operator_length = 2;
            } else if (lexer_peek(l, 1) == '>') {
                operator_kind = TOKEN_ARROW;
                operator_length = 2;
            } else {
                operator_kind = TOKEN_MINUS;
            }
            break;
        case '*':
            if (lexer_peek(l, 1) == '=') {
                operator_kind = TOKEN_STAR_ASSIGN;
                operator_length = 2;
            } else {
                operator_kind = TOKEN_STAR;
            }
            break;
        case '/':
            if (lexer_peek(l, 1) == '=') {
                operator_kind = TOKEN_SLASH_ASSIGN;
                operator_length = 2;
            } else {
                operator_kind = TOKEN_SLASH;
            }
            break;
        case '%':
            if (lexer_peek(l, 1) == '=') {
                operator_kind = TOKEN_PERCENT_ASSIGN;
                operator_length = 2;
            } else {
                operator_kind = TOKEN_PERCENT;
            }
            break;
        case '=':
            if (lexer_peek(l, 1) == '=') { operator_kind = TOKEN_EQUALS; operator_length = 2; }
            else operator_kind = TOKEN_ASSIGN;
            break;
        case '>':
            if (lexer_peek(l, 1) == '=') { operator_kind = TOKEN_GREATER_EQUAL; operator_length = 2; }
            else operator_kind = TOKEN_GREATER;
            break;
        case '<':
            if (lexer_peek(l, 1) == '=') { operator_kind = TOKEN_LESS_EQUAL; operator_length = 2; }
            else operator_kind = TOKEN_LESS;
            break;
        case '!':
            if (lexer_peek(l, 1) == '=') { operator_kind = TOKEN_NOT_EQUAL; operator_length = 2; }
            else operator_kind = TOKEN_NOT;
            break;
        case ':':
            if (lexer_peek(l, 1) == '=') { operator_kind = TOKEN_COLON_ASSIGN; operator_length = 2; }
            else operator_kind = TOKEN_COLON;
            break;
        case '&':
            if (lexer_peek(l, 1) == '&') {
                operator_kind = TOKEN_AND_AND;
                operator_length = 2;
            } else {
                operator_kind = TOKEN_AMPERSAND;
            }
            break;
        case '|':
            if (lexer_peek(l, 1) == '|') {
                operator_kind = TOKEN_OR_OR;
                operator_length = 2;
            }
            break;
        case '.':
            if (lexer_peek(l, 1) == '.') {
                operator_kind = TOKEN_DOT_DOT;
                operator_length = 2;
            } else {
                operator_kind = TOKEN_DOT;
            }
            break;
    }

    if (operator_kind != TOKEN_ERROR) {
        for (size_t i = 0; i < operator_length; i++)
            lexer_advance(l);
        return make_token(l, operator_kind, start, line, col);
    }

    TokenKind symbol_kind = TOKEN_ERROR;
    switch (c) {
        case ';': symbol_kind = TOKEN_SEMICOLON; break;
        case '(': symbol_kind = TOKEN_LPAREN; break;
        case ')': symbol_kind = TOKEN_RPAREN; break;
        case '{': symbol_kind = TOKEN_LBRACE; break;
        case '}': symbol_kind = TOKEN_RBRACE; break;
        case '[': symbol_kind = TOKEN_LBRACKET; break;
        case ']': symbol_kind = TOKEN_RBRACKET; break;
        case ',': symbol_kind = TOKEN_COMMA; break;
    }

    lexer_advance(l);
    Token token = make_token(l, symbol_kind, start, line, col);
    if (symbol_kind == TOKEN_ERROR && l->diagnostics != NULL) {
        SourceSpan span = {
            .offset = token.offset,
            .length = token.length,
            .line = token.line,
            .column = token.column
        };
        diagnostics_add(l->diagnostics, l->diagnostic_source,
                        DIAGNOSTIC_LEXER, DIAGNOSTIC_ERROR, span,
                        "caractere inesperado '%.*s'", (int)token.length,
                        token.text);
    }
    return token;
}

int lexer_tokenize(Lexer *l, TokenList *out) {
    if (l == NULL || out == NULL)
        return 0;

    int has_error = 0;
    for (;;) {
        Token token = lexer_next(l);
        if (token.kind == TOKEN_ERROR)
            has_error = 1;
        if (!token_list_push(out, token))
            return 0;
        if (token.kind == TOKEN_EOF) {
            if (l->diagnostics != NULL && diagnostics_has_errors(l->diagnostics))
                has_error = 1;
            return !has_error;
        }
    }
}

/*================================== TOKEN ==================================*/

TokenList *token_list_create(void) {
    TokenList *list = malloc(sizeof *list);
    if (list == NULL)
        return NULL;
    token_list_init(list);
    return list;
}

void token_list_init(TokenList *list) {
    list->items = NULL;
    list->size = 0;
    list->capacity = 0;
}

Token *token_list_get(const TokenList *list, size_t index) {
    if (list == NULL || index >= list->size)
        return NULL;
    return &list->items[index];
}

int token_list_push(TokenList *list, Token token) {
    if (list->size == list->capacity) {
        size_t new_capacity = list->capacity == 0 ? 8 : list->capacity * 2;
        if (new_capacity < list->capacity ||
            new_capacity > (size_t)-1 / sizeof *list->items)
            return 0;

        Token *items = realloc(list->items, new_capacity * sizeof *items);
        if (items == NULL)
            return 0;

        list->items = items;
        list->capacity = new_capacity;
    }

    list->items[list->size++] = token;
    return 1;
}

void token_list_free(TokenList *list) {
    if (list == NULL) return;

    for (size_t i = 0; i < list->size; i++) {
        if (list->items[i].token_list != NULL) {
            token_list_free(list->items[i].token_list);
            free(list->items[i].token_list);
            list->items[i].token_list = NULL;
        }
    }

    free(list->items);
    token_list_init(list);
}

Token make_token(const Lexer *l, TokenKind kind, size_t start, unsigned line,
                 unsigned column) {
    Token t;
    t.kind   = kind;
    t.text   = l->source + start;
    t.length = l->pos - start;
    t.offset = start;
    t.line   = line;
    t.column = column;
    t.block = NULL;
    t.token_list = NULL;
    return t;
}

SourceSpan span_from_token(const Token *token) {
    SourceSpan span = {0};
    if (token == NULL)
        return span;

    span.offset = token->offset;
    span.length = token->length;
    span.line   = token->line;
    span.column = token->column;
    return span;
}

const char *token_kind_name(TokenKind kind) {
    switch (kind) {
        case TOKEN_EOF:           return "EOF";
        case TOKEN_ERROR:         return "ERROR";
        case TOKEN_IDENTIFIER:    return "IDENTIFIER";
        case TOKEN_INT:           return "INT";
        case TOKEN_FLOAT:         return "FLOAT";
        case TOKEN_STRING:        return "STRING";
        case TOKEN_KW_VAR:        return "KW_VAR";
        case TOKEN_KW_LET:        return "KW_LET";
        case TOKEN_KW_IF:         return "KW_IF";
        case TOKEN_KW_ELSE:       return "KW_ELSE";
        case TOKEN_KW_WHILE:      return "KW_WHILE";
        case TOKEN_KW_FOR:        return "KW_FOR";
        case TOKEN_KW_MUTATING:   return "KW_MUTATING";
        case TOKEN_KW_FUNC:       return "KW_FUNC";
        case TOKEN_KW_RETURN:     return "KW_RETURN";
        case TOKEN_KW_BREAK:      return "KW_BREAK";
        case TOKEN_KW_CONTINUE:   return "KW_CONTINUE";
        case TOKEN_KW_STRUCT:     return "KW_STRUCT";
        case TOKEN_KW_ENUM:       return "KW_ENUM";
        case TOKEN_KW_EXTENSION:  return "KW_EXTENSION";
        case TOKEN_KW_IMPORT:     return "KW_IMPORT";
        case TOKEN_KW_AS:         return "KW_AS";
        case TOKEN_KW_TRUE:       return "KW_TRUE";
        case TOKEN_KW_FALSE:      return "KW_FALSE";
        case TOKEN_KW_NULL:       return "KW_NULL";
        case TOKEN_KW_SIZEOF:     return "KW_SIZEOF";
        case TOKEN_KW_ALLOC:      return "KW_ALLOC";
        case TOKEN_KW_NEW:        return "KW_NEW";
        case TOKEN_KW_CASE:       return "KW_CASE";
        case TOKEN_NAMED_BLOCK:   return "NAMED_BLOCK";
        case TOKEN_PLUS:          return "PLUS";
        case TOKEN_MINUS:         return "MINUS";
        case TOKEN_STAR:          return "STAR";
        case TOKEN_SLASH:         return "SLASH";
        case TOKEN_PERCENT:       return "PERCENT";
        case TOKEN_ASSIGN:        return "ASSIGN";
        case TOKEN_PLUS_ASSIGN:   return "PLUS_ASSIGN";
        case TOKEN_MINUS_ASSIGN:  return "MINUS_ASSIGN";
        case TOKEN_STAR_ASSIGN:   return "STAR_ASSIGN";
        case TOKEN_SLASH_ASSIGN:  return "SLASH_ASSIGN";
        case TOKEN_PERCENT_ASSIGN: return "PERCENT_ASSIGN";
        case TOKEN_SEMICOLON:     return "SEMICOLON";
        case TOKEN_GREATER:       return "GREATER";
        case TOKEN_GREATER_EQUAL: return "GREATER_EQUAL";
        case TOKEN_LESS:          return "LESS";
        case TOKEN_LESS_EQUAL:    return "LESS_EQUAL";
        case TOKEN_EQUALS:        return "EQUAL_EQUAL";
        case TOKEN_NOT:           return "BANG";
        case TOKEN_NOT_EQUAL:     return "BANG_EQUAL";
        case TOKEN_AND_AND:       return "AND_AND";
        case TOKEN_OR_OR:         return "OR_OR";
        case TOKEN_LPAREN:        return "LEFT_PAREN";
        case TOKEN_RPAREN:        return "RIGHT_PAREN";
        case TOKEN_LBRACE:        return "LEFT_BRACE";
        case TOKEN_RBRACE:        return "RIGHT_BRACE";
        case TOKEN_LBRACKET:      return "LBRACKET";
        case TOKEN_RBRACKET:      return "RBRACKET";
        case TOKEN_INCREMENT:     return "INCREMENT";
        case TOKEN_DECREMENT:     return "DECREMENT";
        case TOKEN_COLON:         return "COLON";
        case TOKEN_COLON_ASSIGN:  return "COLON_ASSIGN";
        case TOKEN_AMPERSAND:     return "AMPERSAND";
        case TOKEN_DOT:           return "DOT";
        case TOKEN_DOT_DOT:       return "DOT_DOT";
        case TOKEN_ARROW:         return "ARROW";
        case TOKEN_COMMA:         return "COMMA";
        default:                  return "CUSTOM";
    }
}

void token_show(const Token *token, size_t depth) {
    if (token == NULL)
        return;

    if (token->kind == TOKEN_NAMED_BLOCK) {
        for (size_t i = 0; i < depth; i++)
            fputs("  ", stdout);
        fputs("NAMED_BLOCK", stdout);
        if (token->block != NULL && token->block->name != NULL)
            printf(" [#%s]", token->block->name);
        fputc('\n', stdout);

        if (token->token_list != NULL) {
            for (size_t i = 0; i < token->token_list->size; i++) {
                const Token *sub = &token->token_list->items[i];
                if (token->block != NULL && token->block->show_token != NULL)
                    token->block->show_token(token->block, sub, depth + 1);
                else
                    token_show(sub, depth + 1);
            }
        }
        return;
    }

    if (token->block != NULL && token->block->show_token != NULL) {
        token->block->show_token(token->block, token, depth);
        return;
    }

    for (size_t i = 0; i < depth; i++)
        fputs("  ", stdout);
    fputs(token_kind_name(token->kind), stdout);
    if (token->text != NULL && token->length > 0)
        printf(" [%.*s]", (int)token->length, token->text);
    fputc('\n', stdout);
}

void token_list_show(const TokenList *list, size_t depth) {
    if (list == NULL)
        return;

    for (size_t i = 0; i < list->size; i++)
        token_show(&list->items[i], depth);
}

/*================================ KEYWORDS =================================*/

TokenKind lookup_keyword(const char *text, size_t length) {
    for (size_t i = 0; i < sizeof keywords / sizeof keywords[0]; i++) {
        if (strlen(keywords[i].text) == length &&
            memcmp(keywords[i].text, text, length) == 0)
            return keywords[i].kind;
    }
    return TOKEN_IDENTIFIER;
}

/*================================== TOOLS ==================================*/

int is_digit(int c) { return c >= '0' && c <= '9'; }
int is_space(int c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }

int is_ident_start(int c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}
int is_ident_part(int c)  { return is_ident_start(c) || is_digit(c); }

void skip_trivia(Lexer *l) {
    while (1) {
        int c = lexer_peek(l, 0);

        if (is_space(c)) { // Pula espaços em branco
            lexer_advance(l); // ' '
        }
        else if (c == '/' && lexer_peek(l, 1) == '/') {/* até o fim da linha */
            while (lexer_peek(l, 0) != -1 && lexer_peek(l, 0) != '\n')
                lexer_advance(l);
        }
        else if (c == '/' && lexer_peek(l, 1) == '*') { /* ... */
            size_t start = l->pos;
            unsigned line = l->line;
            unsigned column = l->column;
            lexer_advance(l); // '/'
            lexer_advance(l); // '*'
            while (lexer_peek(l, 0) != -1 &&
                   !(lexer_peek(l, 0) == '*' && lexer_peek(l, 1) == '/'))
                lexer_advance(l);
            if (lexer_peek(l, 0) != -1) { // consome */ final
                lexer_advance(l); // '*'
                lexer_advance(l); // '/'
            } else if (l->diagnostics != NULL) {
                SourceSpan span = {
                    .offset = start,
                    .length = l->pos - start,
                    .line = line,
                    .column = column
                };
                diagnostics_add(l->diagnostics, l->diagnostic_source,
                                DIAGNOSTIC_LEXER, DIAGNOSTIC_ERROR, span,
                                "comentario de bloco sem fechamento");
            }
        }
        else {
            break;
        }
    }
}

/*=================================== LEX ===================================*/

static int is_hex_digit(int c) {
    return is_digit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

Token lex_number(Lexer *l, size_t start, unsigned line, unsigned col) {
    if (lexer_peek(l, 0) == '0' &&
        (lexer_peek(l, 1) == 'x' || lexer_peek(l, 1) == 'X')) {
        lexer_advance(l); /* '0' */
        lexer_advance(l); /* 'x' / 'X' */
        if (!is_hex_digit(lexer_peek(l, 0))) {
            Token tok = make_token(l, TOKEN_ERROR, start, line, col);
            if (l->diagnostics != NULL) {
                SourceSpan span = {
                    .offset = tok.offset,
                    .length = tok.length,
                    .line = tok.line,
                    .column = tok.column
                };
                diagnostics_add(l->diagnostics, l->diagnostic_source,
                                DIAGNOSTIC_LEXER, DIAGNOSTIC_ERROR, span,
                                "esperado dígito hexadecimal após '0x'");
            }
            return tok;
        }
        while (is_hex_digit(lexer_peek(l, 0)))
            lexer_advance(l);
        return make_token(l, TOKEN_INT, start, line, col);
    }

    TokenKind kind = TOKEN_INT;

    while (is_digit(lexer_peek(l, 0)))
        lexer_advance(l);

    // só é float se o '.' for seguido de dígito (evita "1.foo" ou "1..2")
    if (lexer_peek(l, 0) == '.' && is_digit(lexer_peek(l, 1))) {
        kind = TOKEN_FLOAT;
        lexer_advance(l); // .
        while (is_digit(lexer_peek(l, 0)))
            lexer_advance(l);
    }

    // expoente opcional: e10, E-3, e+5
    int e = lexer_peek(l, 0);
    if (e == 'e' || e == 'E') {
        int n = lexer_peek(l, 1);
        int has_sign = (n == '+' || n == '-');
        if (is_digit(has_sign ? lexer_peek(l, 2) : n)) {
            kind = TOKEN_FLOAT;
            lexer_advance(l); // e
            if (has_sign) lexer_advance(l); // + ou -
            while (is_digit(lexer_peek(l, 0)))
                lexer_advance(l);
        }
    }

    return make_token(l, kind, start, line, col);
}

Token lex_string(Lexer *l, size_t start, unsigned line, unsigned col) {
    lexer_advance(l); // "

    while (1) {
        int c = lexer_peek(l, 0);

        if (c == -1 || c == '\n') // não fechou
        {
            Token token = make_token(l, TOKEN_ERROR, start, line, col);
            if (l->diagnostics != NULL) {
                SourceSpan span = {
                    .offset = token.offset,
                    .length = token.length,
                    .line = token.line,
                    .column = token.column
                };
                diagnostics_add(l->diagnostics, l->diagnostic_source,
                                DIAGNOSTIC_LEXER, DIAGNOSTIC_ERROR, span,
                                "string sem aspas de fechamento");
            }
            return token;
        }

        if (c == '\\') { // pula o próximo char
            lexer_advance(l);
            if (lexer_peek(l, 0) != -1)
                lexer_advance(l);
            continue;
        }

        lexer_advance(l);
        if (c == '"') break;
    }

    return make_token(l, TOKEN_STRING, start, line, col);
}

static void lexer_report_error(Lexer *l, SourceSpan span,
                               const char *format, ...) {
    if (l == NULL || l->diagnostics == NULL || format == NULL)
        return;

    char message[160];
    va_list args;
    va_start(args, format);
    int result = vsnprintf(message, sizeof message, format, args);
    va_end(args);
    if (result < 0)
        return;

    diagnostics_add(l->diagnostics, l->diagnostic_source, DIAGNOSTIC_LEXER,
                    DIAGNOSTIC_ERROR, span, "%s", message);
}

static Token lex_named_block(Lexer *l, size_t start, unsigned line, unsigned col) {
    lexer_advance(l); /* '#' */

    if (!is_ident_start(lexer_peek(l, 0))) {
        SourceSpan span = {
            .offset = start,
            .length = l->pos - start,
            .line = line,
            .column = col
        };
        lexer_report_error(l, span, "esperado nome de bloco após '#'");
        return make_token(l, TOKEN_ERROR, start, line, col);
    }

    size_t name_start = l->pos;
    while (is_ident_part(lexer_peek(l, 0)))
        lexer_advance(l);
    size_t name_len = l->pos - name_start;
    const char *name = l->source + name_start;

    const NamedBlock *block = nell_find_block(l->api, name, name_len);
    if (block == NULL) {
        SourceSpan span = {
            .offset = start,
            .length = l->pos - start,
            .line = line,
            .column = col
        };
        lexer_report_error(l, span, "bloco nomeado '#%.*s' não registrado",
                           (int)name_len, name);
        return make_token(l, TOKEN_ERROR, start, line, col);
    }

    skip_trivia(l);
    if (lexer_peek(l, 0) != '{') {
        SourceSpan span = {
            .offset = l->pos,
            .length = lexer_peek(l, 0) == -1 ? 0 : 1,
            .line = l->line,
            .column = l->column
        };
        lexer_report_error(l, span,
                "esperado '{' após o nome de um bloco nomeado '#%.*s'",
                (int)name_len, name);
        return make_token(l, TOKEN_ERROR, start, line, col);
    }

    size_t brace_offset = l->pos;
    unsigned int brace_line = l->line;
    unsigned int brace_col = l->column;
    lexer_advance(l); /* '{' */

    size_t body_start = l->pos;
    unsigned int body_line = l->line;
    unsigned int body_col = l->column;
    size_t body_end = body_start;
    size_t depth = 1;

    while (depth > 0) {
        int ch = lexer_peek(l, 0);
        if (ch == -1)
            break;

        if (ch == '/' && lexer_peek(l, 1) == '/') {
            lexer_advance(l);
            lexer_advance(l);
            while (lexer_peek(l, 0) != -1 && lexer_peek(l, 0) != '\n')
                lexer_advance(l);
            continue;
        }

        if (ch == '/' && lexer_peek(l, 1) == '*') {
            lexer_advance(l);
            lexer_advance(l);
            while (lexer_peek(l, 0) != -1 &&
                   !(lexer_peek(l, 0) == '*' && lexer_peek(l, 1) == '/'))
                lexer_advance(l);
            if (lexer_peek(l, 0) != -1) {
                lexer_advance(l);
                lexer_advance(l);
            }
            continue;
        }

        if (ch == '"' || ch == '\'') {
            int quote = ch;
            lexer_advance(l);
            while ((ch = lexer_peek(l, 0)) != -1 && ch != '\n') {
                if (ch == '\\') {
                    lexer_advance(l);
                    if (lexer_peek(l, 0) != -1)
                        lexer_advance(l);
                    continue;
                }
                lexer_advance(l);
                if (ch == quote)
                    break;
            }
            continue;
        }

        if (ch == '{') {
            depth++;
            lexer_advance(l);
            continue;
        }

        if (ch == '}') {
            depth--;
            if (depth == 0)
                body_end = l->pos;
            lexer_advance(l);
            continue;
        }

        lexer_advance(l);
    }

    if (depth > 0) {
        SourceSpan span = {
            .offset = brace_offset,
            .length = 1,
            .line = brace_line,
            .column = brace_col
        };
        lexer_report_error(l, span,
                           "bloco nomeado '#%.*s' sem '}' de fechamento",
                           (int)name_len, name);
        return make_token(l, TOKEN_ERROR, start, line, col);
    }

    Lexer sub_lexer = {
        .source = l->source,
        .length = body_end,
        .pos = body_start,
        .line = body_line,
        .column = body_col,
        .diagnostic_source = l->diagnostic_source,
        .diagnostics = l->diagnostics,
        .api = l->api
    };

    TokenList *sub_tokens = NULL;
    if (block->lex != NULL && !block->lex(block, &sub_lexer, &sub_tokens)) {
        if (sub_tokens != NULL) {
            token_list_free(sub_tokens);
            free(sub_tokens);
        }
        return make_token(l, TOKEN_ERROR, start, line, col);
    }

    Token token = make_token(l, TOKEN_NAMED_BLOCK, start, line, col);
    token.block = block;
    token.token_list = sub_tokens;
    return token;
}
