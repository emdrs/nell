#include "parser.h"
#include <stdio.h>

int main(void) {
    const char *code = "var idade = 20; var nome = \"Opa\";";

    Lexer lexer;
    lexer_init(&lexer, code);

    TokenList token_list;
    token_list_init(&token_list);
    if (!lexer_tokenize(&lexer, &token_list)) {
        fprintf(stderr, "Erro: não foi possível alocar a lista de tokens.\n");
        token_list_free(&token_list);
        return 1;
    }

    Parser parser;
    parser_init(&parser, &token_list);

    ASTList ast;
    ast_list_init(&ast);
    if (!parser_parse(&parser, &ast)) {
        const Token *token = parser_peek(&parser);
        if (token != NULL) {
            fprintf(stderr, "Erro de parse na linha %u, coluna %u: %.*s\n",
                    token->line, token->column, (int)token->length,
                    token->text);
        } else {
            fprintf(stderr, "Erro de parse: fim inesperado dos tokens.\n");
        }
        ast_list_clear(&ast);
        token_list_free(&token_list);
        return 1;
    }

    ast_list_show(&ast, 0);

    ast_list_clear(&ast);
    token_list_free(&token_list);

    return 0;
}
