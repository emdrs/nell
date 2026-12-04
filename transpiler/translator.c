#include "blocks/c_block.h"
#include "codegen.h"
#include "module.h"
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

    DiagnosticList diagnostics;
    diagnostics_init(&diagnostics);

    NellAPI api;
    nell_init(&api);
    if (!nell_register_c_block(&api)) {
        fprintf(stderr, "Erro: não foi possível registrar o bloco nomeado '#C'.\n");
        diagnostics_clear(&diagnostics);
        nell_clear(&api);
        return 1;
    }

    ModuleLoader loader;
    module_loader_init(&loader, working_directory, program_name,
                       &diagnostics, &api);
    if (!module_loader_load_root(&loader, source_path) ||
        loader.emit_count == 0) {
        diagnostics_print(&diagnostics);
        if (loader.oom)
            fprintf(stderr, "Erro: falha de memória durante o carregamento dos módulos.\n");
        module_loader_clear(&loader);
        diagnostics_clear(&diagnostics);
        nell_clear(&api);
        return 1;
    }

    Module *root = loader.emit_order[loader.emit_count - 1];
    SemaModuleUnit *sema_units = calloc(loader.emit_count, sizeof *sema_units);
    CodegenModuleUnit *cg_units = calloc(loader.emit_count, sizeof *cg_units);
    if (sema_units == NULL || cg_units == NULL) {
        fprintf(stderr, "Erro: falha de memória ao preparar módulos.\n");
        free(sema_units);
        free(cg_units);
        module_loader_clear(&loader);
        diagnostics_clear(&diagnostics);
        nell_clear(&api);
        return 1;
    }

    for (size_t i = 0; i < loader.emit_count; i++) {
        Module *m = loader.emit_order[i];
        sema_units[i].module_key = m;
        sema_units[i].source = &m->source;
        sema_units[i].ast = &m->ast;
        sema_units[i].c_prefix = m->c_prefix;

        cg_units[i].source = &m->source;
        cg_units[i].ast = &m->ast;
    }

    Sema sema;
    if (!sema_init(&sema, &root->source, &diagnostics, &api) ||
        !sema_analyze_modules(&sema, sema_units, loader.emit_count)) {
        diagnostics_print(&diagnostics);
        if (!diagnostics_has_errors(&diagnostics))
            fprintf(stderr, "Erro: falha de memória durante a análise semântica.\n");
        sema_clear(&sema);
        free(sema_units);
        free(cg_units);
        module_loader_clear(&loader);
        diagnostics_clear(&diagnostics);
        nell_clear(&api);
        return 1;
    }

    Codegen codegen;
    codegen_init(&codegen, &root->source, &diagnostics, &api);
    if (!codegen_generate_modules(&codegen, cg_units, loader.emit_count)) {
        diagnostics_print(&diagnostics);
        if (!diagnostics_has_errors(&diagnostics))
            fprintf(stderr, "Erro: falha de memória durante a geração de código.\n");
        codegen_clear(&codegen);
        sema_clear(&sema);
        free(sema_units);
        free(cg_units);
        module_loader_clear(&loader);
        diagnostics_clear(&diagnostics);
        nell_clear(&api);
        return 1;
    }

    if (!codegen_write_file(&codegen, output_path)) {
        fprintf(stderr, "Erro ao escrever '%s': %s\n", output_path, strerror(errno));
        codegen_clear(&codegen);
        sema_clear(&sema);
        free(sema_units);
        free(cg_units);
        module_loader_clear(&loader);
        diagnostics_clear(&diagnostics);
        nell_clear(&api);
        return 1;
    }

    diagnostics_print(&diagnostics);

    codegen_clear(&codegen);
    sema_clear(&sema);
    free(sema_units);
    free(cg_units);
    module_loader_clear(&loader);
    diagnostics_clear(&diagnostics);
    nell_clear(&api);

    return 0;
}
