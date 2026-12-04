#include "blocks/c_block.h"
#include "codegen.h"
#include "sema.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define DEFAULT_OUTPUT_FILE "out.c"

static void print_usage(FILE *stream, const char *program_name) {
    fprintf(stream,
            "Uso: %s <arquivo.nell> [arquivo_saida.c]\n"
            "     %s <arquivo.nell> -o <arquivo_saida.c>\n"
            "Opções:\n"
            "  -o <arquivo>   Define o arquivo de saída (padrão: %s)\n"
            "  -h, --help     Mostra esta ajuda\n",
            program_name, program_name, DEFAULT_OUTPUT_FILE);
}

static int has_nell_extension(const char *path) {
    if (path == NULL)
        return 0;

    const char *slash = strrchr(path, '/');
    const char *base = slash != NULL ? slash + 1 : path;
    size_t base_len = strlen(base);
    const char *ext = ".nell";
    size_t ext_len = sizeof ".nell" - 1;
    if (base_len <= ext_len)
        return 0;

    return strcmp(base + (base_len - ext_len), ext) == 0;
}

static int resolve_path(const char *working_directory, const char *path,
                        char *out, size_t out_size) {
    if (path == NULL || path[0] == '\0' || out == NULL || out_size == 0)
        return 0;

    int written;
    if (path[0] == '/')
        written = snprintf(out, out_size, "%s", path);
    else
        written = snprintf(out, out_size, "%s/%s", working_directory, path);

    return written >= 0 && (size_t)written < out_size;
}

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

int main(int argc, char **argv) {
    const char *program_name = (argc > 0 && argv[0] != NULL) ? argv[0] : "nell";
    const char *input_arg = NULL;
    const char *output_arg = NULL;

    for (int i = 1; i < argc; i++) {
        const char *arg = argv[i];
        if (strcmp(arg, "-h") == 0 || strcmp(arg, "--help") == 0) {
            print_usage(stdout, program_name);
            return 0;
        }
        if (strcmp(arg, "-o") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "Erro: esperado um nome de arquivo depois de '-o'.\n");
                print_usage(stderr, program_name);
                return 1;
            }
            if (output_arg != NULL) {
                fprintf(stderr, "Erro: arquivo de saída informado mais de uma vez.\n");
                return 1;
            }
            output_arg = argv[++i];
            continue;
        }
        if (arg[0] == '-') {
            fprintf(stderr, "Erro: opção desconhecida '%s'.\n", arg);
            print_usage(stderr, program_name);
            return 1;
        }
        if (input_arg == NULL) {
            input_arg = arg;
        } else if (output_arg == NULL) {
            output_arg = arg;
        } else {
            fprintf(stderr, "Erro: argumento inesperado '%s'.\n", arg);
            print_usage(stderr, program_name);
            return 1;
        }
    }

    if (input_arg == NULL) {
        fprintf(stderr, "Erro: nenhum arquivo de entrada informado.\n");
        print_usage(stderr, program_name);
        return 1;
    }
    if (!has_nell_extension(input_arg)) {
        fprintf(stderr, "Erro: arquivo de entrada '%s' deve ter extensão '.nell'.\n",
                input_arg);
        return 1;
    }
    if (output_arg == NULL)
        output_arg = DEFAULT_OUTPUT_FILE;
    if (output_arg[0] == '\0') {
        fprintf(stderr, "Erro: nome de arquivo de saída inválido.\n");
        return 1;
    }

    char working_directory[4096];
    char source_path[8192];
    char output_path[8192];
    if (getcwd(working_directory, sizeof working_directory) == NULL) {
        fprintf(stderr, "Erro ao obter o diretório atual: %s\n", strerror(errno));
        return 1;
    }

    if (!resolve_path(working_directory, input_arg, source_path, sizeof source_path)) {
        fprintf(stderr, "Erro: caminho do source excede o limite suportado.\n");
        return 1;
    }

    if (!resolve_path(working_directory, output_arg, output_path, sizeof output_path)) {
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
    if (!nell_register_c_block(&api)) {
        fprintf(stderr, "Erro: não foi possível registrar o bloco nomeado '#C'.\n");
        diagnostics_clear(&diagnostics);
        nell_clear(&api);
        free(code);
        return 1;
    }

    Lexer lexer;
    lexer_init(&lexer, &source, &diagnostics, &api);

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
