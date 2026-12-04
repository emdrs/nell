#include "codegen.h"
#include "sema.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define SOURCE_FILE "examples/test.nell"
#define OUTPUT_FILE "out.c"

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
    char output_path[8192];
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

    int output_length = snprintf(output_path, sizeof output_path,
                                 "%s/%s", working_directory, OUTPUT_FILE);
    if (output_length < 0 || (size_t)output_length >= sizeof output_path) {
        fprintf(stderr, "Erro: caminho de saída excede o limite suportado.\n");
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

    NellAPI api;
    nell_init(&api);

    Lexer lexer;
    lexer_init(&lexer, &source, &diagnostics);

    TokenList token_list;
    token_list_init(&token_list);
    if (!lexer_tokenize(&lexer, &token_list)) {
        diagnostics_print(&diagnostics);
        if (!diagnostics_has_errors(&diagnostics))
            fprintf(stderr, "Erro: não foi possível alocar a lista de tokens.\n");
        token_list_free(&token_list);
        diagnostics_clear(&diagnostics);
        nell_clear(&api);
        free(code);
        return 1;
    }

    Parser parser;
    parser_init(&parser, &token_list, &source, &diagnostics, &api);

    ASTList ast;
    ast_list_init(&ast);
    if (!parser_parse(&parser, &ast)) {
        diagnostics_print(&diagnostics);
        if (!diagnostics_has_errors(&diagnostics))
            fprintf(stderr, "Erro: falha de memória durante o parsing.\n");
        ast_list_clear(&ast);
        token_list_free(&token_list);
        diagnostics_clear(&diagnostics);
        nell_clear(&api);
        free(code);
        return 1;
    }

    Sema sema;
    if (!sema_init(&sema, &source, &diagnostics, &api) ||
        !sema_analyze(&sema, &ast)) {
        diagnostics_print(&diagnostics);
        if (!diagnostics_has_errors(&diagnostics))
            fprintf(stderr, "Erro: falha de memória durante a análise semântica.\n");
        sema_clear(&sema);
        ast_list_clear(&ast);
        token_list_free(&token_list);
        diagnostics_clear(&diagnostics);
        nell_clear(&api);
        free(code);
        return 1;
    }

    Codegen codegen;
    codegen_init(&codegen, &source, &diagnostics, &api);
    if (!codegen_generate(&codegen, &ast)) {
        diagnostics_print(&diagnostics);
        if (!diagnostics_has_errors(&diagnostics))
            fprintf(stderr, "Erro: falha de memória durante a geração de código.\n");
        codegen_clear(&codegen);
        sema_clear(&sema);
        ast_list_clear(&ast);
        token_list_free(&token_list);
        diagnostics_clear(&diagnostics);
        nell_clear(&api);
        free(code);
        return 1;
    }

    if (!codegen_write_file(&codegen, output_path)) {
        fprintf(stderr, "Erro ao escrever '%s': %s\n", output_path, strerror(errno));
        codegen_clear(&codegen);
        sema_clear(&sema);
        ast_list_clear(&ast);
        token_list_free(&token_list);
        diagnostics_clear(&diagnostics);
        nell_clear(&api);
        free(code);
        return 1;
    }

    diagnostics_print(&diagnostics);

    codegen_clear(&codegen);
    sema_clear(&sema);
    ast_list_clear(&ast);
    token_list_free(&token_list);
    diagnostics_clear(&diagnostics);
    nell_clear(&api);
    free(code);

    return 0;
}
