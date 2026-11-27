#include "lexer.h"
#include <stdio.h>

int main(void) {
    const char *code = "abcd 1 0.1 \"Opa\" var + - * / = += -= *= /=";

    Lexer lexer;
    lexer_init(&lexer, code);

    TokenList token_list;
    token_list_init(&token_list);
    if (!lexer_tokenize(&lexer, &token_list)) {
        fprintf(stderr, "Erro: não foi possível alocar a lista de tokens.\n");
        token_list_free(&token_list);
        return 1;
    }

    for (size_t i = 0; i < token_list.size; i++) {
        Token token = token_list.items[i];
        if (token.kind == TOKEN_EOF)
            break;

        printf("%s: %.*s\n", token_kind_name(token.kind),
               (int)token.length, token.text);
    }

    token_list_free(&token_list);

    return 0;
}
