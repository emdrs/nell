#include "module.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static char *dup_cstr(const char *s) {
    if (s == NULL)
        return NULL;
    size_t len = strlen(s);
    char *copy = malloc(len + 1);
    if (copy == NULL)
        return NULL;
    memcpy(copy, s, len + 1);
    return copy;
}

static int file_exists(const char *path) {
    if (path == NULL || path[0] == '\0')
        return 0;
    FILE *f = fopen(path, "rb");
    if (f == NULL)
        return 0;
    fclose(f);
    return 1;
}

static int has_nell_suffix(const char *path) {
    if (path == NULL)
        return 0;
    size_t len = strlen(path);
    const char *ext = ".nell";
    size_t ext_len = sizeof ".nell" - 1;
    if (len <= ext_len)
        return 0;
    return strcmp(path + (len - ext_len), ext) == 0;
}

static int normalize_path(const char *input, char *out, size_t out_size) {
    if (input == NULL || input[0] == '\0' || out == NULL || out_size == 0)
        return 0;

    int is_abs = (input[0] == '/');
    const char *seg_starts[256];
    size_t seg_lens[256];
    size_t seg_count = 0;

    const char *p = input;
    while (*p != '\0') {
        while (*p == '/')
            p++;
        if (*p == '\0')
            break;

        const char *seg = p;
        while (*p != '\0' && *p != '/')
            p++;
        size_t len = (size_t)(p - seg);

        if (len == 1 && seg[0] == '.') {
            continue;
        } else if (len == 2 && seg[0] == '.' && seg[1] == '.') {
            if (seg_count > 0 &&
                !(seg_lens[seg_count - 1] == 2 &&
                  seg_starts[seg_count - 1][0] == '.' &&
                  seg_starts[seg_count - 1][1] == '.')) {
                seg_count--;
            } else if (!is_abs) {
                if (seg_count >= 256)
                    return 0;
                seg_starts[seg_count] = seg;
                seg_lens[seg_count] = len;
                seg_count++;
            }
        } else {
            if (seg_count >= 256)
                return 0;
            seg_starts[seg_count] = seg;
            seg_lens[seg_count] = len;
            seg_count++;
        }
    }

    size_t pos = 0;
    if (is_abs) {
        if (pos + 1 >= out_size)
            return 0;
        out[pos++] = '/';
    }

    for (size_t i = 0; i < seg_count; i++) {
        if (i > 0) {
            if (pos + 1 >= out_size)
                return 0;
            out[pos++] = '/';
        }
        if (pos + seg_lens[i] >= out_size)
            return 0;
        memcpy(out + pos, seg_starts[i], seg_lens[i]);
        pos += seg_lens[i];
    }

    if (pos == 0) {
        if (out_size < 2)
            return 0;
        out[pos++] = '.';
    }
    out[pos] = '\0';
    return 1;
}

static void dirname_of(const char *path, char *out, size_t out_size) {
    if (path == NULL || out == NULL || out_size == 0)
        return;

    const char *slash = strrchr(path, '/');
    if (slash == NULL) {
        snprintf(out, out_size, ".");
        return;
    }
    if (slash == path) {
        snprintf(out, out_size, "/");
        return;
    }

    size_t len = (size_t)(slash - path);
    if (len >= out_size)
        len = out_size - 1;
    memcpy(out, path, len);
    out[len] = '\0';
}

static int join_and_normalize(const char *base_dir, const char *rel,
                              char *out, size_t out_size) {
    char combined[8192];
    int written;
    if (rel == NULL || rel[0] == '\0')
        return 0;

    if (rel[0] == '/')
        written = snprintf(combined, sizeof combined, "%s", rel);
    else
        written = snprintf(combined, sizeof combined, "%s/%s", base_dir, rel);

    if (written < 0 || (size_t)written >= sizeof combined)
        return 0;
    return normalize_path(combined, out, out_size);
}

static char *read_file_alloc(const char *path, size_t *out_length) {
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
    *out_length = bytes_read;
    return contents;
}

static void detect_libs_dir(ModuleLoader *loader, const char *argv0) {
    const char *candidates[3];
    size_t count = 0;
    char exe_abs[4096];
    char exe_dir[4096];
    char cand0[4096];
    char cand1[4096];
    char cand2[4096];

    if (argv0 != NULL && strchr(argv0, '/') != NULL &&
        join_and_normalize(loader->working_directory, argv0,
                           exe_abs, sizeof exe_abs)) {
        dirname_of(exe_abs, exe_dir, sizeof exe_dir);
        if (join_and_normalize(exe_dir, "libs", cand0, sizeof cand0))
            candidates[count++] = cand0;
        if (join_and_normalize(exe_dir, "../libs", cand1, sizeof cand1))
            candidates[count++] = cand1;
    }

    if (join_and_normalize(loader->working_directory, "libs",
                           cand2, sizeof cand2))
        candidates[count++] = cand2;

    for (size_t i = 0; i < count; i++) {
        char probe[4096];
        if (join_and_normalize(candidates[i], "stdio.nell", probe, sizeof probe) &&
            file_exists(probe)) {
            snprintf(loader->libs_dir, sizeof loader->libs_dir, "%s",
                     candidates[i]);
            return;
        }
    }

    if (count > 0)
        snprintf(loader->libs_dir, sizeof loader->libs_dir, "%s", candidates[0]);
    else
        loader->libs_dir[0] = '\0';
}

static int prefix_in_use(const ModuleLoader *loader, const char *prefix) {
    for (size_t i = 0; i < loader->module_count; i++) {
        const Module *mod = loader->modules[i];
        if (mod != NULL && mod->c_prefix != NULL &&
            strcmp(mod->c_prefix, prefix) == 0)
            return 1;
    }
    return 0;
}

static char *make_unique_c_prefix(const ModuleLoader *loader,
                                  const char *canonical_path) {
    const char *slash = strrchr(canonical_path, '/');
    const char *base = slash != NULL ? slash + 1 : canonical_path;
    size_t len = strlen(base);
    if (len > 5 && strcmp(base + len - 5, ".nell") == 0)
        len -= 5;

    char sanitized[128];
    size_t j = 0;
    if (len > 0 && base[0] >= '0' && base[0] <= '9')
        sanitized[j++] = '_';

    for (size_t i = 0; i < len && j + 1 < sizeof sanitized; i++) {
        char c = base[i];
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') || c == '_') {
            sanitized[j++] = c;
        } else {
            sanitized[j++] = '_';
        }
    }
    if (j == 0) {
        sanitized[j++] = 'm';
        sanitized[j++] = 'o';
        sanitized[j++] = 'd';
    }
    sanitized[j] = '\0';

    if (!prefix_in_use(loader, sanitized))
        return dup_cstr(sanitized);

    char numbered[160];
    for (unsigned int n = 2;; n++) {
        snprintf(numbered, sizeof numbered, "%s_%u", sanitized, n);
        if (!prefix_in_use(loader, numbered))
            return dup_cstr(numbered);
    }
}

static Module *find_module_by_path(const ModuleLoader *loader,
                                   const char *canonical_path) {
    for (size_t i = 0; i < loader->module_count; i++) {
        Module *mod = loader->modules[i];
        if (mod != NULL && mod->canonical_path != NULL &&
            strcmp(mod->canonical_path, canonical_path) == 0)
            return mod;
    }
    return NULL;
}

static int push_module_ptr(Module ***arr, size_t *count, size_t *cap, Module *mod) {
    if (*count == *cap) {
        size_t new_cap = *cap == 0 ? 8 : (*cap * 2);
        Module **next = realloc(*arr, new_cap * sizeof *next);
        if (next == NULL)
            return 0;
        *arr = next;
        *cap = new_cap;
    }
    (*arr)[(*count)++] = mod;
    return 1;
}

static void free_module(Module *mod) {
    if (mod == NULL)
        return;
    ast_list_clear(&mod->ast);
    token_list_free(&mod->tokens);
    free(mod->source_code);
    free(mod->c_prefix);
    free(mod->canonical_path);
    free(mod);
}

void module_loader_init(ModuleLoader *loader,
                        const char *working_directory,
                        const char *argv0,
                        DiagnosticList *diagnostics,
                        NellAPI *api) {
    if (loader == NULL)
        return;
    memset(loader, 0, sizeof *loader);
    if (working_directory != NULL) {
        snprintf(loader->working_directory, sizeof loader->working_directory,
                 "%s", working_directory);
    }
    loader->diagnostics = diagnostics;
    loader->api = api;
    detect_libs_dir(loader, argv0);
}

void module_loader_clear(ModuleLoader *loader) {
    if (loader == NULL)
        return;
    for (size_t i = 0; i < loader->module_count; i++)
        free_module(loader->modules[i]);
    free(loader->modules);
    free(loader->emit_order);
    memset(loader, 0, sizeof *loader);
}

static int resolve_import_path(const ModuleLoader *loader,
                               const char *importer_path,
                               const char *raw_path,
                               char *out_path,
                               size_t out_size) {
    char importer_dir[4096];
    if (importer_path != NULL && importer_path[0] != '\0')
        dirname_of(importer_path, importer_dir, sizeof importer_dir);
    else
        snprintf(importer_dir, sizeof importer_dir, "%s",
                 loader->working_directory[0] != '\0'
                     ? loader->working_directory
                     : ".");

    if (has_nell_suffix(raw_path) || strchr(raw_path, '/') != NULL) {
        if (has_nell_suffix(raw_path))
            return join_and_normalize(importer_dir, raw_path, out_path, out_size);

        char with_ext[4096];
        if (snprintf(with_ext, sizeof with_ext, "%s.nell", raw_path) <
            (int)sizeof with_ext &&
            join_and_normalize(importer_dir, with_ext, out_path, out_size) &&
            file_exists(out_path))
            return 1;
        return 0;
    }

    char with_ext[4096];
    if (snprintf(with_ext, sizeof with_ext, "%s.nell", raw_path) >=
        (int)sizeof with_ext)
        return 0;

    if (loader->libs_dir[0] != '\0' &&
        join_and_normalize(loader->libs_dir, with_ext, out_path, out_size) &&
        file_exists(out_path)) {
        return 1;
    }

    if (join_and_normalize(importer_dir, with_ext, out_path, out_size) &&
        file_exists(out_path)) {
        return 1;
    }

    return 0;
}

static int load_module_recursive(ModuleLoader *loader,
                                 const char *canonical_path,
                                 int is_root,
                                 Module **out_mod);

static void skip_leading_trivia(const char *code, size_t len, size_t *pos) {
    while (*pos < len) {
        char c = code[*pos];
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == ';') {
            (*pos)++;
            continue;
        }
        if (c == '/' && *pos + 1 < len && code[*pos + 1] == '/') {
            *pos += 2;
            while (*pos < len && code[*pos] != '\n')
                (*pos)++;
            continue;
        }
        if (c == '/' && *pos + 1 < len && code[*pos + 1] == '*') {
            *pos += 2;
            while (*pos + 1 < len &&
                   !(code[*pos] == '*' && code[*pos + 1] == '/'))
                (*pos)++;
            if (*pos + 1 < len)
                *pos += 2;
            else
                *pos = len;
            continue;
        }
        break;
    }
}

static int is_mod_ident_start(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

static int is_mod_ident_part(char c) {
    return is_mod_ident_start(c) || (c >= '0' && c <= '9');
}

void module_loader_preload_imports(ModuleLoader *loader,
                                   const char *importer_path,
                                   const char *code,
                                   size_t code_len) {
    if (loader == NULL || code == NULL)
        return;

    size_t pos = 0;
    size_t brace_depth = 0;
    while (pos < code_len && !loader->has_error && !loader->oom) {
        skip_leading_trivia(code, code_len, &pos);
        if (pos >= code_len)
            break;

        char c = code[pos];
        if (c == '"' || c == '\'') {
            char q = c;
            pos++;
            while (pos < code_len && code[pos] != '\n') {
                if (code[pos] == '\\' && pos + 1 < code_len) {
                    pos += 2;
                    continue;
                }
                if (code[pos++] == q)
                    break;
            }
            continue;
        }
        if (c == '{') {
            brace_depth++;
            pos++;
            continue;
        }
        if (c == '}') {
            if (brace_depth > 0)
                brace_depth--;
            pos++;
            continue;
        }

        if (brace_depth == 0 && pos + 6 <= code_len &&
            memcmp(code + pos, "import", 6) == 0 &&
            (pos + 6 == code_len || !is_mod_ident_part(code[pos + 6])) &&
            (pos == 0 || !is_mod_ident_part(code[pos - 1]))) {
            pos += 6;
            skip_leading_trivia(code, code_len, &pos);
            if (pos >= code_len || code[pos] != '"')
                continue;

            pos++;
            size_t str_start = pos;
            while (pos < code_len && code[pos] != '"' && code[pos] != '\n') {
                if (code[pos] == '\\' && pos + 1 < code_len)
                    pos += 2;
                else
                    pos++;
            }
            if (pos >= code_len || code[pos] != '"')
                continue;

            size_t raw_len = pos - str_start;
            pos++;

            if (raw_len > 0 && raw_len < 4096) {
                char raw[4096];
                memcpy(raw, code + str_start, raw_len);
                raw[raw_len] = '\0';

                char target_path[4096];
                if (resolve_import_path(loader, importer_path, raw,
                                        target_path, sizeof target_path) &&
                    find_module_by_path(loader, target_path) == NULL) {
                    load_module_recursive(loader, target_path, 0, NULL);
                }
            }
            continue;
        }

        if (is_mod_ident_start(c)) {
            while (pos < code_len && is_mod_ident_part(code[pos]))
                pos++;
        } else {
            pos++;
        }
    }
}

int module_loader_load_imports_for_ast(ModuleLoader *loader,
                                       const char *importer_path,
                                       const DiagnosticSource *source,
                                       ASTList *ast) {
    if (loader == NULL || ast == NULL)
        return 0;

    for (size_t i = 0; i < ast->size && !loader->oom; i++) {
        ASTNode *stmt = ast->items[i];
        if (stmt == NULL || stmt->kind != AST_IMPORT)
            continue;

        Token pt = stmt->as.import_stmt.path;
        if (pt.text == NULL || pt.length < 2) {
            diagnostics_add(loader->diagnostics, source,
                            DIAGNOSTIC_SEMANTIC, DIAGNOSTIC_ERROR,
                            stmt->span, "caminho de import inválido");
            loader->has_error = 1;
            continue;
        }

        size_t raw_len = pt.length - 2;
        if (raw_len == 0 || raw_len >= 4096) {
            diagnostics_add(loader->diagnostics, source,
                            DIAGNOSTIC_SEMANTIC, DIAGNOSTIC_ERROR,
                            span_from_token(&pt),
                            "caminho de import vazio ou longo demais");
            loader->has_error = 1;
            continue;
        }

        char raw[4096];
        memcpy(raw, pt.text + 1, raw_len);
        raw[raw_len] = '\0';

        char target_path[4096];
        if (!resolve_import_path(loader, importer_path, raw, target_path,
                                 sizeof target_path)) {
            diagnostics_add(loader->diagnostics, source,
                            DIAGNOSTIC_SEMANTIC, DIAGNOSTIC_ERROR,
                            span_from_token(&pt),
                            has_nell_suffix(raw)
                                ? "não foi possível abrir o módulo '%s'"
                                : "módulo '%s' não encontrado",
                            raw);
            loader->has_error = 1;
            continue;
        }

        Module *dep = find_module_by_path(loader, target_path);
        if (dep == NULL) {
            if (!load_module_recursive(loader, target_path, 0, &dep) &&
                !loader->has_error && !loader->oom) {
                diagnostics_add(loader->diagnostics, source,
                                DIAGNOSTIC_SEMANTIC, DIAGNOSTIC_ERROR,
                                span_from_token(&pt),
                                "não foi possível abrir o módulo '%s'", raw);
                loader->has_error = 1;
            }
        }
        stmt->as.import_stmt.resolved_module = dep;
    }

    return !loader->has_error && !loader->oom;
}

static int load_module_recursive(ModuleLoader *loader,
                                 const char *canonical_path,
                                 int is_root,
                                 Module **out_mod) {
    Module *existing = find_module_by_path(loader, canonical_path);
    if (existing != NULL) {
        if (out_mod != NULL)
            *out_mod = existing;
        return 1;
    }

    size_t code_len = 0;
    char *code = read_file_alloc(canonical_path, &code_len);
    if (code == NULL)
        return 0;

    Module *mod = calloc(1, sizeof *mod);
    if (mod == NULL) {
        free(code);
        loader->oom = 1;
        return 0;
    }

    mod->canonical_path = dup_cstr(canonical_path);
    mod->c_prefix = is_root ? NULL : make_unique_c_prefix(loader, canonical_path);
    mod->source_code = code;
    mod->is_root = is_root;
    token_list_init(&mod->tokens);
    ast_list_init(&mod->ast);

    if (mod->canonical_path == NULL || (!is_root && mod->c_prefix == NULL)) {
        free_module(mod);
        loader->oom = 1;
        return 0;
    }

    mod->source.path = mod->canonical_path;
    mod->source.text = mod->source_code;
    mod->source.length = code_len;

    if (!push_module_ptr(&loader->modules, &loader->module_count,
                         &loader->module_capacity, mod)) {
        free_module(mod);
        loader->oom = 1;
        return 0;
    }

    if (out_mod != NULL)
        *out_mod = mod;

    module_loader_preload_imports(loader, mod->canonical_path,
                                  mod->source_code, code_len);
    if (loader->has_error || loader->oom)
        return 0;

    Lexer lexer;
    lexer_init(&lexer, &mod->source, loader->diagnostics, loader->api);
    clock_t lex_start = clock();
    if (!lexer_tokenize(&lexer, &mod->tokens)) {
        if (lex_start != (clock_t)-1 && clock() != (clock_t)-1)
            loader->lex_seconds += (double)(clock() - lex_start) / CLOCKS_PER_SEC;
        if (!diagnostics_has_errors(loader->diagnostics))
            loader->oom = 1;
        else
            loader->has_error = 1;
        return 0;
    }
    if (lex_start != (clock_t)-1) {
        clock_t lex_end = clock();
        if (lex_end != (clock_t)-1)
            loader->lex_seconds += (double)(lex_end - lex_start) / CLOCKS_PER_SEC;
    }

    Parser parser;
    parser_init(&parser, &mod->tokens, &mod->source,
                loader->diagnostics, loader->api);
    clock_t parser_start = clock();
    if (!parser_parse(&parser, &mod->ast)) {
        if (parser_start != (clock_t)-1) {
            clock_t parser_end = clock();
            if (parser_end != (clock_t)-1)
                loader->parser_seconds += (double)(parser_end - parser_start) / CLOCKS_PER_SEC;
        }
        if (!diagnostics_has_errors(loader->diagnostics))
            loader->oom = 1;
        else
            loader->has_error = 1;
        return 0;
    }
    if (parser_start != (clock_t)-1) {
        clock_t parser_end = clock();
        if (parser_end != (clock_t)-1)
            loader->parser_seconds += (double)(parser_end - parser_start) / CLOCKS_PER_SEC;
    }

    module_loader_load_imports_for_ast(loader, mod->canonical_path,
                                       &mod->source, &mod->ast);

    mod->loaded = 1;
    if (!push_module_ptr(&loader->emit_order, &loader->emit_count,
                         &loader->emit_capacity, mod)) {
        loader->oom = 1;
        return 0;
    }

    return !loader->has_error && !loader->oom;
}

int module_loader_load_root(ModuleLoader *loader, const char *root_path) {
    if (loader == NULL || root_path == NULL)
        return 0;

    char canonical[4096];
    if (!normalize_path(root_path, canonical, sizeof canonical)) {
        fprintf(stderr, "Erro: caminho do source inválido.\n");
        return 0;
    }

    if (!file_exists(canonical)) {
        fprintf(stderr, "Erro ao ler '%s': %s\n", canonical, strerror(errno));
        return 0;
    }

    return load_module_recursive(loader, canonical, 1, NULL) &&
           !loader->has_error && !loader->oom;
}
