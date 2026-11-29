#include "parser.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define SOURCE_FILE "examples/test.nell"

static char *read_source_file(const char *path, size_t *length) {
    FILE *file = fopen(path, "rb");
    if (file == NULL)
        return NULL;

    if (fseek(file, 0, SEEK_END) != 0) {
        fclose(file);
        return NULL;
    }
    long file_size = ftell(file);
    if (file_size < 0 || fseek(file, 0, SEEK_SET) != 0) {
        fclose(file);
        return NULL;
    }

    char *contents = malloc((size_t)file_size + 1);
    if (contents == NULL) {
        fclose(file);
        return NULL;
    }

    size_t bytes_read = fread(contents, 1, (size_t)file_size, file);
    if (bytes_read != (size_t)file_size || ferror(file)) {
        free(contents);
        fclose(file);
        return NULL;
    }
    fclose(file);

    contents[bytes_read] = '\0';
    *length = bytes_read;
    return contents;
}

int main(void) {
    char working_directory[4096];
    char source_path[8192];
    if (getcwd(working_directory, sizeof working_directory) == NULL) {
        fprintf(stderr, "Erro ao obter o diretório atual: %s\n", strerror(errno));
        return 1;
    }

    int path_length = snprintf(source_path, sizeof source_path,
                               "%s/%s", working_directory, SOURCE_FILE);
    if (path_length < 0 || (size_t)path_length >= sizeof source_path) {
        fprintf(stderr, "Erro: caminho do source excede o limite suportado.\n");
        return 1;
    }

    size_t code_length;
    char *code = read_source_file(source_path, &code_length);
    if (code == NULL) {
        fprintf(stderr, "Erro ao ler '%s': %s\n", source_path, strerror(errno));
        return 1;
    }

    DiagnosticSource source = {
        .path = source_path,
        .text = code,
        .length = code_length
    };
    DiagnosticList diagnostics;
    diagnostics_init(&diagnostics);

    Lexer lexer;
    lexer_init(&lexer, &source, &diagnostics);

    TokenList token_list;
    token_list_init(&token_list);
    if (!lexer_tokenize(&lexer, &token_list)) {
        fprintf(stderr, "Erro: não foi possível alocar a lista de tokens.\n");
        token_list_free(&token_list);
        diagnostics_clear(&diagnostics);
        free(code);
        return 1;
    }

    if (diagnostics_has_errors(&diagnostics)) {
        diagnostics_print(&diagnostics);
        token_list_free(&token_list);
        diagnostics_clear(&diagnostics);
        free(code);
        return 1;
    }

    Parser parser;
    parser_init(&parser, &token_list, &source, &diagnostics);

    ASTList ast;
    ast_list_init(&ast);
    if (!parser_parse(&parser, &ast)) {
        diagnostics_print(&diagnostics);
        ast_list_clear(&ast);
        token_list_free(&token_list);
        diagnostics_clear(&diagnostics);
        free(code);
        return 1;
    }

    diagnostics_print(&diagnostics);
    ast_list_show(&ast, 0);

    ast_list_clear(&ast);
    token_list_free(&token_list);
    diagnostics_clear(&diagnostics);
    free(code);

    return 0;
}
