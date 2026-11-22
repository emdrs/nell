#ifndef LEXER_H
#define LEXER_H

typedef enum {
    TOKEN_IDENTIFIER,     /*NEEDED*/
    TOKEN_INT,            /*NEEDED*/
    TOKEN_FLOAT,          /*NEEDED*/
    TOKEN_STRING,         /*NEEDED*/
    TOKEN_EOF,            /*NEEDED*/
    TOKEN_SEMICOLON,      // ;
    TOKEN_COLON,          // :
    TOKEN_COLON_ASSIGN,   // :=
    TOKEN_ASSIGN,         // =
    TOKEN_EQUALS,         // ==
    TOKEN_NOT_EQUALS,     // !=
    TOKEN_BANG,           // !
    TOKEN_GREATER,        // >
    TOKEN_LESS,           // <
    TOKEN_GREATER_EQUALS, // >=
    TOKEN_LESS_EQUALS,    // <=
    TOKEN_PLUS_ASSIGN,    // +=
    TOKEN_MINUS_ASSIGN,   // -=
    TOKEN_STAR_ASSIGN,    // *=
    TOKEN_SLASH_ASSIGN,   // /=
    TOKEN_PLUS,           // +
    TOKEN_INCREMENT,      // ++
    TOKEN_MINUS,          // -
    TOKEN_DECREMENT,      // --
    TOKEN_ARROW,          // ->
    TOKEN_STAR,           // *
    TOKEN_SLASH,          // /
    TOKEN_LBRACE,         // {
    TOKEN_RBRACE,         // }
    TOKEN_LPAREN,         // (
    TOKEN_RPAREN,         // )
    TOKEN_VAR,            // var
    TOKEN_LET,            // let
    TOKEN_FUNC,           // func
    TOKEN_IF,             // if
    TOKEN_ELSE,           // else
    TOKEN_WHILE,          // while
    TOKEN_DO,             // do
    TOKEN_FOR,            // for
    TOKEN_SWITCH,         // switch
    TOKEN_BREAK,          // break
    TOKEN_CONTINUE,       // continue
    TOKEN_CASE,           // case
    TOKEN_DEFAULT,        // default
    TOKEN_RETURN,         // return
    TOKEN_STRUCT,         // struct
    TOKEN_EXTENSION,      // extension
    TOKEN_NEW,            // new
    TOKEN_TYPEDEF,        // typedef
    TOKEN_IMPORT,         // import
    TOKEN_AS,             // as
    TOKEN_COMMA,          // ,
    TOKEN_DOT,            // .
    TOKEN_DOUBLE_DOT,     // ..
    TOKEN_GREATER_DOT,    // >.
    TOKEN_DOT_LESS,       // .<
    TOKEN_GREATER_LESS,   // ><
    TOKEN_OR,             // ||
    TOKEN_AND,            // &&
    TOKEN_AMPERSAND,      // &
    TOKEN_NAMED_BLOCK,
} TokenType;

#endif
