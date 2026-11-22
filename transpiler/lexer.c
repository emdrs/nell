#include "lexer.h"
#include "langb.h"
#include "named_block.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void token_show(Token *token)
{
    switch (token->type) {
        case TOKEN_VAR:
            printf("VAR");
            break;
        case TOKEN_LET:
            printf("LET");
            break;
        case TOKEN_FUNC:
            printf("FUNC");
            break;
        case TOKEN_IDENTIFIER:
            printf("IDENTIFIER(%s)", token->text);
            break;
        case TOKEN_INT:
            printf("INT(%s)", token->text);
            break;
        case TOKEN_FLOAT:
            printf("FLOAT(%s)", token->text);
            break;
        case TOKEN_STRING:
            printf("STRING(%s)", token->text);
            break;
        case TOKEN_ASSIGN:
            printf("ASSIGN");
            break;
        case TOKEN_PLUS_ASSIGN:
            printf("PLUS_ASSIGN");
            break;
        case TOKEN_MINUS_ASSIGN:
            printf("MINUS_ASSIGN");
            break;
        case TOKEN_STAR_ASSIGN:
            printf("STAR_ASSIGN");
            break;
        case TOKEN_SLASH_ASSIGN:
            printf("SLASH_ASSIGN");
            break;
        case TOKEN_SEMICOLON:
            printf("SEMICOLON");
            break;
        case TOKEN_COLON:
            printf("COLON");
            break;
        case TOKEN_EOF:
            printf("EOF");
            break;
        case TOKEN_PLUS:
            printf("PLUS");
            break;
        case TOKEN_MINUS:
            printf("MINUS");
            break;
        case TOKEN_STAR:
            printf("STAR");
            break;
        case TOKEN_SLASH:
            printf("SLASH");
            break;
        case TOKEN_LBRACE:
            printf("LBRACE");
            break;
        case TOKEN_RBRACE:
            printf("RBRACE");
            break;
        case TOKEN_INCREMENT:
            printf("INCREMENT");
            break;
        case TOKEN_DECREMENT:
            printf("DECREMENT");
            break;
        case TOKEN_EQUALS:
            printf("EQUALS");
            break;
        case TOKEN_NOT_EQUALS:
            printf("NOT_EQUALS");
            break;
        case TOKEN_BANG:
            printf("BANG");
            break;
        case TOKEN_GREATER:
            printf("GREATER");
            break;
        case TOKEN_LESS:
            printf("LESS");
            break;
        case TOKEN_GREATER_EQUALS:
            printf("GREATER_EQUALS");
            break;
        case TOKEN_LESS_EQUALS:
            printf("LESS_EQUALS");
            break;
        case TOKEN_LPAREN:
            printf("LPAREN");
            break;
        case TOKEN_RPAREN:
            printf("RPAREN");
            break;
        case TOKEN_IF:
            printf("IF");
            break;
        case TOKEN_ELSE:
            printf("ELSE");
            break;
        case TOKEN_WHILE:
            printf("WHILE");
            break;
        case TOKEN_DO:
            printf("DO");
            break;
        case TOKEN_FOR:
            printf("FOR");
            break;
        case TOKEN_DOT:
            printf("DOT");
            break;
        case TOKEN_DOUBLE_DOT:
            printf("DOUBLE_DOT");
            break;
        case TOKEN_GREATER_DOT:
            printf("GREATER_DOT");
            break;
        case TOKEN_DOT_LESS:
            printf("DOT_LESS");
            break;
        case TOKEN_GREATER_LESS:
            printf("GREATER_LESS");
            break;
        case TOKEN_OR:
            printf("OR");
            break;
        case TOKEN_AND:
            printf("AND");
            break;
        case TOKEN_RETURN:
            printf("RETURN");
            break;
        case TOKEN_STRUCT:
            printf("STRUCT");
            break;
        case TOKEN_EXTENSION:
            printf("EXTENSION");
            break;
        case TOKEN_NEW:
            printf("NEW");
            break;
        case TOKEN_TYPEDEF:
            printf("TYPEDEF");
            break;
        case TOKEN_COMMA:
            printf("COMMA");
            break;
        case TOKEN_BREAK:
            printf("BREAK");
            break;
        case TOKEN_CASE:
            printf("CASE");
            break;
        case TOKEN_AMPERSAND:
            printf("AMPERSAND");
            break;
        case TOKEN_DEFAULT:
            printf("DEFAULT");
            break;
        case TOKEN_IMPORT:
            printf("IMPORT");
            break;
        case TOKEN_AS:
            printf("AS");
            break;
        }
}

void skip_whitespaces(Lexer *l)
{
    while (l->ch == ' ' || l->ch == '\n' || l->ch == '\t') lexer_advance(l);
}

void skip_comment(Lexer *l)
{
    if (l->ch == '/' && l->next_ch == '/') {
        while (l->ch != '\n' && l->ch != '\0') lexer_advance(l);
        skip_whitespaces(l);
    }
    if (l->ch == '/' && l->next_ch == '*') {
        while (l->ch != '*' || l->next_ch != '/') lexer_advance(l);
        lexer_advance(l); // *
        lexer_advance(l); // /
        skip_whitespaces(l);
    }
}

Token get_token(Lexer *l)
{
    skip_whitespaces(l);
    skip_comment(l);

    Token named;
    if (nell_named_block_try_lex(l, &named)) return named;

    switch (l->ch) {
        case ',':  return (Token) { TOKEN_COMMA,     "," };
        case ';':  return (Token) { TOKEN_SEMICOLON, ";" };
        case '{':  return (Token) { TOKEN_LBRACE,    "{" };
        case '}':  return (Token) { TOKEN_RBRACE,    "}" };
        case '(':  return (Token) { TOKEN_LPAREN,    "(" };
        case ')':  return (Token) { TOKEN_RPAREN,    ")" };
        case '\0': return (Token) { TOKEN_EOF,        "" };
    }

    if (l->ch == '|' && l->next_ch == '|') {
        lexer_advance(l);
        return (Token){ TOKEN_OR, "||" };
    }
    if (l->ch == '&') {
        if (l->next_ch == '&') {
            lexer_advance(l);
            return (Token){ TOKEN_AND, "&&" };
        }
        return (Token){ TOKEN_AMPERSAND, "&" };
    }

    if(l->ch == ':') {
        if (l->next_ch == '=') {
            lexer_advance(l);
            return (Token){ TOKEN_COLON_ASSIGN, ":=" };
        }

        return (Token) { TOKEN_COLON, ":" };
    }

    if (l->ch == '+') {
        if (l->next_ch == '+') {
            lexer_advance(l);
            return (Token){ TOKEN_INCREMENT, "++" };
        }
        if (l->next_ch == '=') {
            lexer_advance(l);
            return (Token){ TOKEN_PLUS_ASSIGN, "+=" };
        }
        return (Token){ TOKEN_PLUS, "+" };
    }

    if (l->ch == '-') {
        if (l->next_ch == '-') {
            lexer_advance(l);
            return (Token){ TOKEN_DECREMENT, "--" };
        }
        if (l->next_ch == '=') {
            lexer_advance(l);
            return (Token){ TOKEN_MINUS_ASSIGN, "-=" };
        }
        if (l->next_ch == '>') {
            lexer_advance(l);
            return (Token){ TOKEN_ARROW, "->" };
        }
        return (Token){ TOKEN_MINUS, "-" };
    }

    if (l->ch == '*') {
        if (l->next_ch == '=') {
            lexer_advance(l);
            return (Token){ TOKEN_STAR_ASSIGN, "*=" };
        }
        return (Token){ TOKEN_STAR, "*" };
    }

    if (l->ch == '/') {
        if (l->next_ch == '=') {
            lexer_advance(l);
            return (Token){ TOKEN_SLASH_ASSIGN, "/=" };
        }
        return (Token){ TOKEN_SLASH, "/" };
    }

    if (l->ch == '"') return get_string(l);

    if (l->ch == '>') {
        if (l->next_ch == '=') {
            lexer_advance(l);
            return (Token){ TOKEN_GREATER_EQUALS, ">=" };
        }
        if (l->next_ch == '.') {
            lexer_advance(l);
            return (Token){ TOKEN_GREATER_DOT, ">." };
        }
        if (l->next_ch == '<') {
            lexer_advance(l);
            return (Token){ TOKEN_GREATER_LESS, "><" };
        }
        return (Token){ TOKEN_GREATER, ">" };
    }
    
    if (l->ch == '<') {
        if (l->next_ch == '=') {
            lexer_advance(l);
            return (Token){ TOKEN_LESS_EQUALS, "<=" };
        }
        return (Token){ TOKEN_LESS, "<" };
    }

    if (l->ch == '=') {
        if (l->next_ch == '=') {
            lexer_advance(l);
            return (Token){ TOKEN_EQUALS, "==" };
        }
        return (Token){ TOKEN_ASSIGN, "=" };
    }

    if (l->ch == '!') {
        if (l->next_ch == '=') {
            lexer_advance(l);
            return (Token){ TOKEN_NOT_EQUALS, "!=" };
        }
        return (Token){ TOKEN_BANG, "!" };
    }

    if (l->ch == '.') {
        if (l->next_ch == '.') {
            lexer_advance(l);
            return (Token){ TOKEN_DOUBLE_DOT, ".." };
        }
        if (l->next_ch == '<') {
            lexer_advance(l);
            return (Token){ TOKEN_DOT_LESS, ".<" };
        }
        return (Token){ TOKEN_DOT, "." };
    }

    if (is_keyword(l, "var"))      return (Token){ TOKEN_VAR,           "var" };
    if (is_keyword(l, "let"))      return (Token){ TOKEN_LET,           "let" };
    if (is_keyword(l, "func"))     return (Token){ TOKEN_FUNC,         "func" };
    if (is_keyword(l, "if"))       return (Token){ TOKEN_IF,             "if" };
    if (is_keyword(l, "else"))     return (Token){ TOKEN_ELSE,         "else" };
    if (is_keyword(l, "while"))    return (Token){ TOKEN_WHILE,       "while" };
    if (is_keyword(l, "do"))       return (Token){ TOKEN_DO,             "do" };
    if (is_keyword(l, "for"))      return (Token){ TOKEN_FOR,           "for" };
    if (is_keyword(l, "case"))     return (Token){ TOKEN_CASE,         "case" };
    if (is_keyword(l, "default"))  return (Token){ TOKEN_DEFAULT,   "default" };
    if (is_keyword(l, "return"))   return (Token){ TOKEN_RETURN,     "return" };
    if (is_keyword(l, "break"))    return (Token){ TOKEN_BREAK,       "break" };
    if (is_keyword(l, "continue")) return (Token){ TOKEN_CONTINUE, "continue" };
    if (is_keyword(l, "struct"))   return (Token){ TOKEN_STRUCT,     "struct" };
    if (is_keyword(l, "extension")) return (Token){ TOKEN_EXTENSION, "extension" };
    if (is_keyword(l, "new"))       return (Token){ TOKEN_NEW,       "new" };
    if (is_keyword(l, "typedef"))  return (Token){ TOKEN_TYPEDEF,   "typedef" };
    if (is_keyword(l, "import"))   return (Token){ TOKEN_IMPORT,     "import" };
    if (is_keyword(l, "as"))       return (Token){ TOKEN_AS,             "as" };

    if (is_digit(l->ch)) return get_number(l);
    if (is_char(l->ch)) return get_identifier(l);

    printf("Unexpected character: '%c'", l->ch);
    exit(1);
}
