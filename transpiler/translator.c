#if defined(__linux__)
#ifndef _XOPEN_SOURCE
#define _XOPEN_SOURCE 700
#endif
#endif

#include "blocks/run_block.h"
#include "codegen.h"
#include "module.h"
#include "sema.h"
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#ifndef PATH_MAX
#define PATH_MAX 4096
#endif

#ifdef __APPLE__
#include <mach-o/dyld.h>
#include <stdint.h>
#endif

#define DEFAULT_BIN_OUTPUT_FILE "a.out"
#define DEFAULT_C_OUTPUT_FILE   "out.c"

static void print_usage(FILE *stream, const char *program_name) {
    fprintf(stream,
            "Uso: %s <arquivo.nell> [arquivo_saida]\n"
            "     %s <arquivo.nell> -o <arquivo_saida>\n"
            "Opções:\n"
            "  -o <arquivo>     Define o arquivo de saída (padrão: %s; se terminar em '.c', só gera C)\n"
            "  --emit-c         Gera apenas o arquivo C (padrão: %s), sem compilar\n"
            "  --keep-c         Mantém o arquivo C intermediário após compilar\n"
            "  --c-out <arq.c>  Define o caminho do arquivo C intermediário (implica --keep-c)\n"
            "  --cc <comp>      Define o compilador C (padrão: cc)\n"
            "  --cflag <flag>   Adiciona uma flag antes do arquivo .c\n"
            "  --carg <arg>     Adiciona um argumento extra após '-o <saida>' (ex: -lm)\n"
            "  -h, --help       Mostra esta ajuda\n",
            program_name, program_name, DEFAULT_BIN_OUTPUT_FILE,
            DEFAULT_C_OUTPUT_FILE);
}

static int has_extension(const char *path, const char *ext) {
    if (path == NULL || ext == NULL)
        return 0;

    const char *slash = strrchr(path, '/');
    const char *base = slash != NULL ? slash + 1 : path;
    size_t base_len = strlen(base);
    size_t ext_len = strlen(ext);
    if (base_len <= ext_len)
        return 0;

    return strcmp(base + (base_len - ext_len), ext) == 0;
}

static char *dup_arg_cstr(const char *s) {
    if (s == NULL)
        return NULL;
    size_t len = strlen(s);
    char *copy = malloc(len + 1);
    if (copy == NULL)
        return NULL;
    memcpy(copy, s, len + 1);
    return copy;
}

static int compile_c_file(const NellAPI *api, const char *c_path,
                          const char *bin_path) {
    const char *compiler = nell_config_get_compiler(api);
    size_t flag_count = nell_config_flag_count(api);
    size_t arg_count = nell_config_arg_count(api);
    size_t total = 1 + flag_count + 3 + arg_count + 1;

    char **argv = calloc(total, sizeof *argv);
    if (argv == NULL) {
        fprintf(stderr, "Erro: falha de memória ao preparar compilação C.\n");
        return 0;
    }

    size_t pos = 0;
    int alloc_ok = 1;
    argv[pos++] = dup_arg_cstr(compiler);
    if (argv[pos - 1] == NULL)
        alloc_ok = 0;

    for (size_t i = 0; i < flag_count && alloc_ok; i++) {
        argv[pos++] = dup_arg_cstr(nell_config_get_flag(api, i));
        if (argv[pos - 1] == NULL)
            alloc_ok = 0;
    }
    if (alloc_ok) {
        argv[pos++] = dup_arg_cstr(c_path);
        if (argv[pos - 1] == NULL) alloc_ok = 0;
    }
    if (alloc_ok) {
        argv[pos++] = dup_arg_cstr("-o");
        if (argv[pos - 1] == NULL) alloc_ok = 0;
    }
    if (alloc_ok) {
        argv[pos++] = dup_arg_cstr(bin_path);
        if (argv[pos - 1] == NULL) alloc_ok = 0;
    }
    for (size_t i = 0; i < arg_count && alloc_ok; i++) {
        argv[pos++] = dup_arg_cstr(nell_config_get_arg(api, i));
        if (argv[pos - 1] == NULL)
            alloc_ok = 0;
    }
    argv[pos] = NULL;

    if (!alloc_ok) {
        fprintf(stderr, "Erro: falha de memória ao preparar compilação C.\n");
        for (size_t i = 0; i < pos; i++)
            free(argv[i]);
        free(argv);
        return 0;
    }

    fflush(stdout);
    fflush(stderr);
    pid_t pid = fork();
    if (pid < 0) {
        fprintf(stderr, "Erro ao iniciar compilador C '%s': %s\n",
                compiler, strerror(errno));
        for (size_t i = 0; i < pos; i++)
            free(argv[i]);
        free(argv);
        return 0;
    }

    if (pid == 0) {
        execvp(argv[0], argv);
        fprintf(stderr, "Erro ao executar compilador C '%s': %s\n",
                argv[0], strerror(errno));
        _exit(127);
    }

    int status = 0;
    while (waitpid(pid, &status, 0) < 0) {
        if (errno != EINTR) {
            fprintf(stderr, "Erro ao aguardar compilador C '%s': %s\n",
                    compiler, strerror(errno));
            for (size_t i = 0; i < pos; i++)
                free(argv[i]);
            free(argv);
            return 0;
        }
    }

    for (size_t i = 0; i < pos; i++)
        free(argv[i]);
    free(argv);

    if (WIFEXITED(status) && WEXITSTATUS(status) == 0)
        return 1;

    if (WIFEXITED(status)) {
        fprintf(stderr, "Erro: compilação C falhou (código %d).\n",
                WEXITSTATUS(status));
    } else if (WIFSIGNALED(status)) {
        fprintf(stderr, "Erro: compilador C encerrado por sinal %d.\n",
                WTERMSIG(status));
    } else {
        fprintf(stderr, "Erro: compilação C falhou.\n");
    }
    return 0;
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

static void resolve_executable_path(const char *argv0, char *out,
                                    size_t out_size) {
    if (out == NULL || out_size == 0)
        return;

    out[0] = '\0';

#ifdef __APPLE__
    char raw_buf[PATH_MAX];
    char *raw = raw_buf;
    uint32_t raw_size = (uint32_t)sizeof raw_buf;
    int got_raw = (_NSGetExecutablePath(raw, &raw_size) == 0);
    if (!got_raw && raw_size > sizeof raw_buf) {
        char *dyn = malloc(raw_size);
        if (dyn != NULL) {
            if (_NSGetExecutablePath(dyn, &raw_size) == 0) {
                raw = dyn;
                got_raw = 1;
            } else {
                free(dyn);
            }
        }
    }
    if (got_raw) {
        char resolved[PATH_MAX];
        const char *best = realpath(raw, resolved) != NULL ? resolved : raw;
        snprintf(out, out_size, "%s", best);
        if (raw != raw_buf)
            free(raw);
        if (out[0] != '\0')
            return;
    } else if (raw != raw_buf) {
        free(raw);
    }
#elif defined(__linux__)
    char raw[PATH_MAX];
    ssize_t len = readlink("/proc/self/exe", raw, sizeof raw - 1);
    if (len > 0) {
        raw[len] = '\0';
        char resolved[PATH_MAX];
        const char *best = realpath(raw, resolved) != NULL ? resolved : raw;
        snprintf(out, out_size, "%s", best);
        if (out[0] != '\0')
            return;
    }
#endif

    if (argv0 != NULL && strchr(argv0, '/') != NULL) {
        char resolved[PATH_MAX];
        const char *best = realpath(argv0, resolved) != NULL ? resolved : argv0;
        snprintf(out, out_size, "%s", best);
        if (out[0] != '\0')
            return;
    }

    snprintf(out, out_size, "%s", argv0 != NULL ? argv0 : "nell");
}

int main(int argc, char **argv) {
    const char *program_name = (argc > 0 && argv[0] != NULL) ? argv[0] : "nell";
    const char *input_arg = NULL;
    const char *output_arg = NULL;
    int has_c_out_arg = 0;
    int exit_code = 1;

    char working_directory[4096];
    if (getcwd(working_directory, sizeof working_directory) == NULL) {
        fprintf(stderr, "Erro ao obter o diretório atual: %s\n", strerror(errno));
        return 1;
    }

    char executable_path[4096];
    resolve_executable_path(program_name, executable_path, sizeof executable_path);

    DiagnosticList diagnostics;
    diagnostics_init(&diagnostics);

    NellAPI api;
    nell_init(&api);
    if (!nell_register_run_block(&api, working_directory, executable_path)) {
        fprintf(stderr, "Erro: não foi possível registrar o bloco nomeado '#run'.\n");
        diagnostics_clear(&diagnostics);
        nell_clear(&api);
        return 1;
    }

    for (int i = 1; i < argc; i++) {
        const char *arg = argv[i];
        if (strcmp(arg, "-h") == 0 || strcmp(arg, "--help") == 0) {
            print_usage(stdout, program_name);
            diagnostics_clear(&diagnostics);
            nell_clear(&api);
            return 0;
        }
        if (strcmp(arg, "-o") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "Erro: esperado um nome de arquivo depois de '-o'.\n");
                print_usage(stderr, program_name);
                goto cleanup_early;
            }
            if (output_arg != NULL) {
                fprintf(stderr, "Erro: arquivo de saída informado mais de uma vez.\n");
                goto cleanup_early;
            }
            output_arg = argv[++i];
            continue;
        }
        if (strcmp(arg, "--emit-c") == 0) {
            nell_config_set_emit_c_only(&api, 1);
            continue;
        }
        if (strcmp(arg, "--keep-c") == 0) {
            nell_config_set_keep_c(&api, 1);
            continue;
        }
        if (strcmp(arg, "--c-out") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "Erro: esperado um caminho depois de '--c-out'.\n");
                goto cleanup_early;
            }
            if (!nell_config_set_c_output(&api, argv[++i])) {
                fprintf(stderr, "Erro: caminho inválido para '--c-out'.\n");
                goto cleanup_early;
            }
            has_c_out_arg = 1;
            nell_config_set_keep_c(&api, 1);
            continue;
        }
        if (strcmp(arg, "--cc") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "Erro: esperado um compilador depois de '--cc'.\n");
                goto cleanup_early;
            }
            if (!nell_config_set_compiler(&api, argv[++i])) {
                fprintf(stderr, "Erro: nome de compilador inválido para '--cc'.\n");
                goto cleanup_early;
            }
            continue;
        }
        if (strcmp(arg, "--cflag") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "Erro: esperada uma flag depois de '--cflag'.\n");
                goto cleanup_early;
            }
            if (!nell_config_add_flag(&api, argv[++i])) {
                fprintf(stderr, "Erro: flag inválida para '--cflag'.\n");
                goto cleanup_early;
            }
            continue;
        }
        if (strcmp(arg, "--carg") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "Erro: esperado um argumento depois de '--carg'.\n");
                goto cleanup_early;
            }
            if (!nell_config_add_arg(&api, argv[++i])) {
                fprintf(stderr, "Erro: argumento inválido para '--carg'.\n");
                goto cleanup_early;
            }
            continue;
        }
        if (arg[0] == '-') {
            fprintf(stderr, "Erro: opção desconhecida '%s'.\n", arg);
            print_usage(stderr, program_name);
            goto cleanup_early;
        }
        if (input_arg == NULL) {
            input_arg = arg;
        } else if (output_arg == NULL) {
            output_arg = arg;
        } else {
            fprintf(stderr, "Erro: argumento inesperado '%s'.\n", arg);
            print_usage(stderr, program_name);
            goto cleanup_early;
        }
    }

    if (input_arg == NULL) {
        fprintf(stderr, "Erro: nenhum arquivo de entrada informado.\n");
        print_usage(stderr, program_name);
        goto cleanup_early;
    }
    if (!has_extension(input_arg, ".nell")) {
        fprintf(stderr, "Erro: arquivo de entrada '%s' deve ter extensão '.nell'.\n",
                input_arg);
        goto cleanup_early;
    }
    if (output_arg != NULL) {
        if (!nell_config_set_output(&api, output_arg)) {
            fprintf(stderr, "Erro: nome de arquivo de saída inválido.\n");
            goto cleanup_early;
        }
        if (has_extension(output_arg, ".c")) {
            if (!has_c_out_arg)
                nell_config_set_c_output(&api, output_arg);
            nell_config_set_emit_c_only(&api, 1);
        }
    }

    char source_path[8192];

    if (!resolve_path(working_directory, input_arg, source_path, sizeof source_path)) {
        fprintf(stderr, "Erro: caminho do source excede o limite suportado.\n");
        goto cleanup_early;
    }

    ModuleLoader loader;
    module_loader_init(&loader, working_directory, executable_path,
                       &diagnostics, &api);
    if (!module_loader_load_root(&loader, source_path) ||
        loader.emit_count == 0) {
        diagnostics_print(&diagnostics);
        if (loader.oom)
            fprintf(stderr, "Erro: falha de memória durante o carregamento dos módulos.\n");
        module_loader_clear(&loader);
        goto cleanup_early;
    }

    Module *root = loader.emit_order[loader.emit_count - 1];
    SemaModuleUnit *sema_units = calloc(loader.emit_count, sizeof *sema_units);
    CodegenModuleUnit *cg_units = calloc(loader.emit_count, sizeof *cg_units);
    if (sema_units == NULL || cg_units == NULL) {
        fprintf(stderr, "Erro: falha de memória ao preparar módulos.\n");
        free(sema_units);
        free(cg_units);
        module_loader_clear(&loader);
        goto cleanup_early;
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
    clock_t sema_start = clock();
    if (!sema_init(&sema, &root->source, &diagnostics, &api) ||
        !sema_analyze_modules(&sema, sema_units, loader.emit_count)) {
        diagnostics_print(&diagnostics);
        if (!diagnostics_has_errors(&diagnostics))
            fprintf(stderr, "Erro: falha de memória durante a análise semântica.\n");
        sema_clear(&sema);
        free(sema_units);
        free(cg_units);
        module_loader_clear(&loader);
        goto cleanup_early;
    }
    clock_t sema_end = clock();

    Codegen codegen;
    codegen_init(&codegen, &root->source, &diagnostics, &api);
    clock_t codegen_start = clock();
    if (!codegen_generate_modules(&codegen, cg_units, loader.emit_count)) {
        diagnostics_print(&diagnostics);
        if (!diagnostics_has_errors(&diagnostics))
            fprintf(stderr, "Erro: falha de memória durante a geração de código.\n");
        codegen_clear(&codegen);
        sema_clear(&sema);
        free(sema_units);
        free(cg_units);
        module_loader_clear(&loader);
        goto cleanup_early;
    }
    clock_t codegen_end = clock();

    fprintf(stderr,
            "Tempo das etapas (CPU): lex %.3f s | parser %.3f s | sema %.3f s | codegen %.3f s\n",
            loader.lex_seconds, loader.parser_seconds,
            sema_start != (clock_t)-1 && sema_end != (clock_t)-1
                ? (double)(sema_end - sema_start) / CLOCKS_PER_SEC : 0.0,
            codegen_start != (clock_t)-1 && codegen_end != (clock_t)-1
                ? (double)(codegen_end - codegen_start) / CLOCKS_PER_SEC : 0.0);

    diagnostics_print(&diagnostics);

    const char *cfg_c_out = nell_config_get_c_output(&api);

    if (nell_config_get_emit_c_only(&api)) {
        const char *c_only_target = cfg_c_out != NULL
            ? cfg_c_out
            : DEFAULT_C_OUTPUT_FILE;

        char c_only_path[8192];
        if (!resolve_path(working_directory, c_only_target, c_only_path,
                          sizeof c_only_path)) {
            fprintf(stderr, "Erro: caminho do arquivo C excede o limite suportado.\n");
            goto cleanup_all;
        }
        if (!codegen_write_file(&codegen, c_only_path)) {
            fprintf(stderr, "Erro ao escrever '%s': %s\n",
                    c_only_path, strerror(errno));
            goto cleanup_all;
        }
        exit_code = 0;
        goto cleanup_all;
    }

    const char *final_output = nell_config_get_output(&api);
    if (final_output == NULL)
        final_output = DEFAULT_BIN_OUTPUT_FILE;

    char output_path[8192];
    if (!resolve_path(working_directory, final_output, output_path, sizeof output_path)) {
        fprintf(stderr, "Erro: caminho de saída excede o limite suportado.\n");
        goto cleanup_all;
    }

    char c_path[8256];
    int is_temp_c = 0;
    if (cfg_c_out != NULL) {
        if (!resolve_path(working_directory, cfg_c_out, c_path, sizeof c_path)) {
            fprintf(stderr, "Erro: caminho do arquivo C excede o limite suportado.\n");
            goto cleanup_all;
        }
    } else if (nell_config_get_keep_c(&api)) {
        if (snprintf(c_path, sizeof c_path, "%s.c", output_path) >=
            (int)sizeof c_path) {
            fprintf(stderr, "Erro: caminho do arquivo C excede o limite suportado.\n");
            goto cleanup_all;
        }
    } else {
        if (snprintf(c_path, sizeof c_path, "%s.nell_tmp_%ld.c",
                     output_path, (long)getpid()) >= (int)sizeof c_path) {
            fprintf(stderr, "Erro: caminho temporário C excede o limite suportado.\n");
            goto cleanup_all;
        }
        is_temp_c = 1;
    }

    if (!codegen_write_file(&codegen, c_path)) {
        fprintf(stderr, "Erro ao escrever '%s': %s\n", c_path, strerror(errno));
        goto cleanup_all;
    }

    int compile_ok = compile_c_file(&api, c_path, output_path);
    if (is_temp_c)
        remove(c_path);

    if (compile_ok)
        exit_code = 0;

cleanup_all:
    codegen_clear(&codegen);
    sema_clear(&sema);
    free(sema_units);
    free(cg_units);
    module_loader_clear(&loader);

cleanup_early:
    diagnostics_clear(&diagnostics);
    nell_clear(&api);
    return exit_code;
}
