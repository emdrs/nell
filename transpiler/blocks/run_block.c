#define _POSIX_C_SOURCE 200809L

#include "run_block.h"
#include "../codegen.h"
#include "../module.h"
#include "../sema.h"

#include <dlfcn.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#ifdef __APPLE__
#define NELL_DYLIB_EXT "dylib"
#else
#define NELL_DYLIB_EXT "so"
#endif

typedef struct {
    NellAPI *host_api;
    char working_directory[4096];
    char argv0[4096];
    char transpiler_dir[4096];
    void **dl_handles;
    char **dl_paths;
    size_t dl_count;
    size_t dl_capacity;
} RunBlockState;

static unsigned int g_run_counter = 0;
static unsigned int g_run_depth = 0;

static char *run_dup_cstr(const char *s) {
    if (s == NULL)
        return NULL;
    size_t len = strlen(s);
    char *copy = malloc(len + 1);
    if (copy == NULL)
        return NULL;
    memcpy(copy, s, len + 1);
    return copy;
}

static int run_file_exists(const char *path) {
    if (path == NULL || path[0] == '\0')
        return 0;
    FILE *f = fopen(path, "rb");
    if (f == NULL)
        return 0;
    fclose(f);
    return 1;
}

static void detect_transpiler_dir(RunBlockState *state) {
    const char *candidates[3];
    size_t count = 0;
    char c0[4096];
    char c1[4096];
    char c2[4096];

    if (state->argv0[0] != '\0' && strchr(state->argv0, '/') != NULL) {
        char exe_path[4096];
        if (state->argv0[0] == '/')
            snprintf(exe_path, sizeof exe_path, "%s", state->argv0);
        else
        {
            size_t working_len = strlen(state->working_directory);
            size_t argv0_len = strlen(state->argv0);
            if (working_len + 1 + argv0_len < sizeof exe_path) {
                memcpy(exe_path, state->working_directory, working_len);
                exe_path[working_len] = '/';
                memcpy(exe_path + working_len + 1, state->argv0, argv0_len + 1);
            } else {
                exe_path[0] = '\0';
            }
        }

        char *slash = strrchr(exe_path, '/');
        if (slash != NULL) {
            *slash = '\0';
            if (snprintf(c0, sizeof c0, "%s/transpiler", exe_path) < (int)sizeof c0)
                candidates[count++] = c0;
            if (snprintf(c1, sizeof c1, "%s/../transpiler", exe_path) < (int)sizeof c1)
                candidates[count++] = c1;
        }
    }

    if (snprintf(c2, sizeof c2, "%s/transpiler", state->working_directory) < (int)sizeof c2)
        candidates[count++] = c2;

    for (size_t i = 0; i < count; i++) {
        char probe[4096];
        if (snprintf(probe, sizeof probe, "%s/api.h", candidates[i]) < (int)sizeof probe &&
            run_file_exists(probe)) {
            snprintf(state->transpiler_dir, sizeof state->transpiler_dir, "%s",
                     candidates[i]);
            return;
        }
    }

    if (count > 0)
        snprintf(state->transpiler_dir, sizeof state->transpiler_dir, "%s", candidates[0]);
    else
        snprintf(state->transpiler_dir, sizeof state->transpiler_dir, "transpiler");
}

static void run_block_free_user_data(void *user_data) {
    RunBlockState *state = user_data;
    if (state == NULL)
        return;

    for (size_t i = state->dl_count; i > 0; i--) {
        size_t idx = i - 1;
        if (state->dl_handles != NULL && state->dl_handles[idx] != NULL)
            dlclose(state->dl_handles[idx]);
        if (state->dl_paths != NULL && state->dl_paths[idx] != NULL) {
            remove(state->dl_paths[idx]);
            free(state->dl_paths[idx]);
        }
    }

    free(state->dl_handles);
    free(state->dl_paths);
    free(state);
}

static int state_record_dl(RunBlockState *state, void *handle, const char *path) {
    if (state->dl_count == state->dl_capacity) {
        size_t new_cap = state->dl_capacity == 0 ? 4 : state->dl_capacity * 2;
        void **handles = realloc(state->dl_handles, new_cap * sizeof *handles);
        if (handles == NULL)
            return 0;
        state->dl_handles = handles;

        char **paths = realloc(state->dl_paths, new_cap * sizeof *paths);
        if (paths == NULL)
            return 0;
        state->dl_paths = paths;
        state->dl_capacity = new_cap;
    }

    char *path_copy = run_dup_cstr(path);
    if (path_copy == NULL)
        return 0;

    state->dl_handles[state->dl_count] = handle;
    state->dl_paths[state->dl_count] = path_copy;
    state->dl_count++;
    return 1;
}

static const char *const RUN_PRELUDE_CHUNKS[] = {
    "struct TranslatorConfig {\n"
    "    c_compiler: char *\n"
    "    c_flag_count: int\n"
    "    c_arg_count: int\n"
    "    emit_c_only: int\n"
    "    keep_c_file: int\n"
    "    c_output_path: char *\n"
    "    output_path: char *\n"
    "}\n"
    "struct NamedBlock {\n"
    "    name: char *\n"
    "}\n"
    "struct NellAPI {\n"
    "    block_count: int\n"
    "}\n"
    "struct SourceSpan {\n"
    "    offset: int\n"
    "    length: int\n"
    "    line: int\n"
    "    column: int\n"
    "}\n"
    "struct TokenList {\n"
    "    items: Token *\n"
    "    size: int\n"
    "    capacity: int\n"
    "}\n"
    "struct Token {\n"
    "    kind: int\n"
    "    text: char *\n"
    "    length: int\n"
    "    offset: int\n"
    "    line: int\n"
    "    column: int\n"
    "    block: NamedBlock *\n"
    "    token_list: TokenList *\n"
    "}\n"
    "struct Lexer {\n"
    "    source: char *\n"
    "    length: int\n"
    "    pos: int\n"
    "    line: int\n"
    "    column: int\n"
    "    api: NellAPI *\n"
    "}\n"
    "struct SemaType {\n"
    "    kind: int\n"
    "    pointer_level: int\n"
    "}\n"
    "struct ASTNode {\n"
    "    kind: int\n"
    "    span: SourceSpan\n"
    "    resolved_type: SemaType\n"
    "}\n"
    "struct ASTList {\n"
    "    items: ASTNode **\n"
    "    size: int\n"
    "    capacity: int\n"
    "}\n"
    "struct Parser {\n"
    "    pos: int\n"
    "    level: int\n"
    "    group_depth: int\n"
    "    panic_mode: int\n"
    "    has_error: int\n"
    "    api: NellAPI *\n"
    "}\n"
    "struct Sema {\n"
    "    has_error: int\n"
    "}\n"
    "struct Codegen {\n"
    "    indent: int\n"
    "    has_error: int\n"
    "}\n",

    "func nell_config_set_compiler(api: NellAPI *, compiler: char *) -> int { return 0 }\n"
    "func nell_config_get_compiler(api: NellAPI *) -> char * { return 0 }\n"
    "func nell_config_add_flag(api: NellAPI *, flag: char *) -> int { return 0 }\n"
    "func nell_config_flag_count(api: NellAPI *) -> int { return 0 }\n"
    "func nell_config_get_flag(api: NellAPI *, index: int) -> char * { return 0 }\n"
    "func nell_config_clear_flags(api: NellAPI *) { }\n"
    "func nell_config_add_arg(api: NellAPI *, arg: char *) -> int { return 0 }\n"
    "func nell_config_arg_count(api: NellAPI *) -> int { return 0 }\n"
    "func nell_config_get_arg(api: NellAPI *, index: int) -> char * { return 0 }\n"
    "func nell_config_clear_args(api: NellAPI *) { }\n"
    "func nell_config_set_emit_c_only(api: NellAPI *, emit_c_only: int) { }\n"
    "func nell_config_get_emit_c_only(api: NellAPI *) -> int { return 0 }\n"
    "func nell_config_set_keep_c(api: NellAPI *, keep_c: int) { }\n"
    "func nell_config_get_keep_c(api: NellAPI *) -> int { return 0 }\n"
    "func nell_config_set_c_output(api: NellAPI *, path: char *) -> int { return 0 }\n"
    "func nell_config_get_c_output(api: NellAPI *) -> char * { return 0 }\n"
    "func nell_config_set_output(api: NellAPI *, path: char *) -> int { return 0 }\n"
    "func nell_config_get_output(api: NellAPI *) -> char * { return 0 }\n"
    "func _nell_run_get_c_output(api: NellAPI *) -> char * { return 0 }\n"
    "func _nell_run_get_output(api: NellAPI *) -> char * { return 0 }\n"
    "func nell_add_named_block(api: NellAPI *, name: char *, lex: NellCallbackFn, parse: NellCallbackFn, sema: NellCallbackFn, emit: NellCallbackFn) -> int { return 0 }\n"
    "func nell_add_named_block_full(api: NellAPI *, name: char *, lex: NellCallbackFn, parse: NellCallbackFn, sema: NellCallbackFn, emit: NellCallbackFn, clear_node: NellCallbackFn, show_node: NellCallbackFn) -> int { return 0 }\n"
    "func nell_find_block(api: NellAPI *, name: char *, length: int) -> NamedBlock * { return 0 }\n"
    "func lexer_peek(l: Lexer *, offset: int) -> int { return 0 }\n"
    "func lexer_advance(l: Lexer *) { }\n"
    "func lexer_tokenize(l: Lexer *, out: TokenList *) -> int { return 0 }\n"
    "func token_list_create() -> TokenList * { return 0 }\n"
    "func token_list_init(list: TokenList *) { }\n"
    "func token_list_push(list: TokenList *, token: Token) -> int { return 0 }\n"
    "func token_list_get(list: TokenList *, index: int) -> Token * { return 0 }\n"
    "func token_list_free(list: TokenList *) { }\n"
    "func ast_node_create(kind: int) -> ASTNode * { return 0 }\n"
    "func ast_node_destroy(node: ASTNode *) { }\n"
    "func ast_node_get_custom_data(node: ASTNode *) -> void * { return 0 }\n"
    "func ast_node_set_custom_data(node: ASTNode *, data: void *) { }\n"
    "func parser_report_error(parser: Parser *, token: Token *, message: char *) { }\n"
    "func codegen_write(cg: Codegen *, text: char *) -> int { return 0 }\n"
    "func codegen_write_n(cg: Codegen *, text: char *, length: int) -> int { return 0 }\n"
    "func codegen_write_indent(cg: Codegen *) -> int { return 0 }\n"
    "func codegen_write_header(cg: Codegen *, text: char *) -> int { return 0 }\n"
    "func codegen_add_include(cg: Codegen *, header_name: char *) -> int { return 0 }\n"
    "func codegen_emit_statement(cg: Codegen *, node: ASTNode *) -> int { return 0 }\n"
    "func codegen_emit_expression(cg: Codegen *, node: ASTNode *) -> int { return 0 }\n",

    "extension NellAPI {\n"
    "    mutating func set_compiler(compiler: char *) -> int {\n"
    "        return nell_config_set_compiler(self, compiler)\n"
    "    }\n"
    "    mutating func add_flag(flag: char *) -> int {\n"
    "        return nell_config_add_flag(self, flag)\n"
    "    }\n"
    "    mutating func clear_flags() {\n"
    "        nell_config_clear_flags(self)\n"
    "    }\n"
    "    mutating func add_arg(arg: char *) -> int {\n"
    "        return nell_config_add_arg(self, arg)\n"
    "    }\n"
    "    mutating func clear_args() {\n"
    "        nell_config_clear_args(self)\n"
    "    }\n"
    "    mutating func set_emit_c_only(emit_c_only: int = 1) {\n"
    "        nell_config_set_emit_c_only(self, emit_c_only)\n"
    "    }\n"
    "    mutating func set_keep_c(keep_c: int) {\n"
    "        nell_config_set_keep_c(self, keep_c)\n"
    "    }\n"
    "    mutating func set_c_output(path: char *) -> int {\n"
    "        return nell_config_set_c_output(self, path)\n"
    "    }\n"
    "    mutating func get_c_output() -> char * {\n"
    "        return _nell_run_get_c_output(self)\n"
    "    }\n"
    "    mutating func set_output(path: char *) -> int {\n"
    "        return nell_config_set_output(self, path)\n"
    "    }\n"
    "    mutating func get_output() -> char * {\n"
    "        return _nell_run_get_output(self)\n"
    "    }\n"
    "    mutating func add_named_block(name: char *, lex: NellCallbackFn, parse: NellCallbackFn, sema: NellCallbackFn, emit: NellCallbackFn) -> int {\n"
    "        return nell_add_named_block(self, name, lex, parse, sema, emit)\n"
    "    }\n"
    "    mutating func add_named_block_full(name: char *, lex: NellCallbackFn, parse: NellCallbackFn, sema: NellCallbackFn, emit: NellCallbackFn, clear_node: NellCallbackFn, show_node: NellCallbackFn) -> int {\n"
    "        return nell_add_named_block_full(self, name, lex, parse, sema, emit, clear_node, show_node)\n"
    "    }\n"
    "}\n"
};

static char *build_prelude_text(size_t *out_len) {
    size_t count = sizeof RUN_PRELUDE_CHUNKS / sizeof RUN_PRELUDE_CHUNKS[0];
    size_t total = 0;
    for (size_t i = 0; i < count; i++)
        total += strlen(RUN_PRELUDE_CHUNKS[i]);

    char *buf = malloc(total + 1);
    if (buf == NULL)
        return NULL;

    size_t pos = 0;
    for (size_t i = 0; i < count; i++) {
        size_t len = strlen(RUN_PRELUDE_CHUNKS[i]);
        memcpy(buf + pos, RUN_PRELUDE_CHUNKS[i], len);
        pos += len;
    }
    buf[pos] = '\0';
    *out_len = pos;
    return buf;
}

static ASTNode *synthesize_run_entry(ASTList *body_stmts, SourceSpan span) {
    static const char param_name[] = "api";
    static const char param_type_name[] = "NellAPI";
    static const char entry_name[] = "_nell_run_entry";

    ASTNode *param_type = ast_node_create(AST_TYPE);
    ASTNode *param = ast_node_create(AST_PARAM);
    ASTList *params = malloc(sizeof *params);
    ASTNode *body = ast_node_create(AST_BLOCK);
    ASTNode *fn = ast_node_create(AST_FUNC);
    if (param_type == NULL || param == NULL || params == NULL ||
        body == NULL || fn == NULL) {
        ast_node_destroy(param_type);
        ast_node_destroy(param);
        free(params);
        ast_node_destroy(body);
        ast_node_destroy(fn);
        return NULL;
    }

    param_type->span = span;
    param_type->as.type.name.kind = TOKEN_IDENTIFIER;
    param_type->as.type.name.text = param_type_name;
    param_type->as.type.name.length = sizeof param_type_name - 1;
    param_type->as.type.pointer_level = 1;

    param->span = span;
    param->as.param.name.kind = TOKEN_IDENTIFIER;
    param->as.param.name.text = param_name;
    param->as.param.name.length = sizeof param_name - 1;
    param->as.param.declared_type = param_type;

    ast_list_init(params);
    if (!ast_list_push(params, param)) {
        ast_node_destroy(param);
        ast_list_destroy(params);
        ast_node_destroy(body);
        ast_node_destroy(fn);
        return NULL;
    }

    body->span = span;
    body->as.block.statements = body_stmts;

    fn->span = span;
    fn->as.func_decl.name.kind = TOKEN_IDENTIFIER;
    fn->as.func_decl.name.text = entry_name;
    fn->as.func_decl.name.length = sizeof entry_name - 1;
    fn->as.func_decl.params = params;
    fn->as.func_decl.body = body;
    return fn;
}

static int compile_run_shared_lib(const char *transpiler_dir,
                                  const char *c_path,
                                  const char *lib_path) {
    char inc_flag[4100];
    snprintf(inc_flag, sizeof inc_flag, "-I%s", transpiler_dir);

    const char *argv[12];
    size_t pos = 0;
    argv[pos++] = "cc";
    argv[pos++] = "-std=c11";
    argv[pos++] = "-shared";
    argv[pos++] = "-fPIC";
#ifdef __APPLE__
    argv[pos++] = "-undefined";
    argv[pos++] = "dynamic_lookup";
#endif
    argv[pos++] = inc_flag;
    argv[pos++] = c_path;
    argv[pos++] = "-o";
    argv[pos++] = lib_path;
    argv[pos++] = NULL;

    fflush(stdout);
    fflush(stderr);
    pid_t pid = fork();
    if (pid < 0)
        return 0;
    if (pid == 0) {
        execvp("cc", (char *const *)argv);
        _exit(127);
    }

    int status = 0;
    while (waitpid(pid, &status, 0) < 0) {
        if (errno != EINTR)
            return 0;
    }
    return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

static void report_run_error(Lexer *l, SourceSpan span, const char *message) {
    if (l == NULL || l->diagnostics == NULL)
        return;
    diagnostics_add(l->diagnostics, l->diagnostic_source,
                    DIAGNOSTIC_SEMANTIC, DIAGNOSTIC_ERROR, span, "%s", message);
}

static int run_block_lex(const NamedBlock *self, Lexer *sub_lexer,
                         TokenList **out) {
    if (self == NULL || sub_lexer == NULL || out == NULL)
        return 0;
    *out = NULL;

    RunBlockState *state = self->user_data;
    if (state == NULL || state->host_api == NULL)
        return 0;

    if (g_run_depth >= 16) {
        SourceSpan depth_span = {
            .offset = sub_lexer->pos,
            .length = 0,
            .line = sub_lexer->line,
            .column = sub_lexer->column
        };
        report_run_error(sub_lexer, depth_span,
                         "profundidade máxima de blocos '#run' aninhados excedida");
        return 0;
    }
    g_run_depth++;

    int ok = 0;
    NellAPI run_api;
    nell_init(&run_api);

    TokenList run_tokens;
    token_list_init(&run_tokens);
    ASTList run_ast;
    ast_list_init(&run_ast);
    ModuleLoader loader;
    int loader_inited = 0;
    char *prelude_text = NULL;
    TokenList prelude_tokens;
    token_list_init(&prelude_tokens);
    ASTList prelude_ast;
    ast_list_init(&prelude_ast);
    ASTList combined_ast;
    ast_list_init(&combined_ast);
    SemaModuleUnit *sema_units = NULL;
    CodegenModuleUnit *cg_units = NULL;
    Sema sema;
    int sema_inited = 0;
    Codegen codegen;
    int cg_inited = 0;

    if (!nell_register_run_block(&run_api, state->working_directory, state->argv0))
        goto cleanup;

    for (size_t i = 0; i < state->host_api->block_count; i++) {
        const NamedBlock *b = state->host_api->blocks[i];
        if (b == NULL || b->name == NULL || strcmp(b->name, "run") == 0)
            continue;
        if (nell_find_block(&run_api, b->name, strlen(b->name)) != NULL)
            continue;
        NamedBlock borrowed = *b;
        borrowed.free_user_data = NULL;
        if (!nell_register_block(&run_api, &borrowed))
            goto cleanup;
    }

    const char *importer_path = sub_lexer->diagnostic_source != NULL
        ? sub_lexer->diagnostic_source->path
        : NULL;
    module_loader_init(&loader, state->working_directory, state->argv0,
                       sub_lexer->diagnostics, &run_api);
    loader_inited = 1;
    module_loader_preload_imports(&loader, importer_path,
                                  sub_lexer->source + sub_lexer->pos,
                                  sub_lexer->length - sub_lexer->pos);
    if (loader.has_error || loader.oom)
        goto cleanup;

    Lexer body_lexer = *sub_lexer;
    body_lexer.api = &run_api;

    if (!lexer_tokenize(&body_lexer, &run_tokens))
        goto cleanup;

    Parser body_parser;
    parser_init(&body_parser, &run_tokens, sub_lexer->diagnostic_source,
                sub_lexer->diagnostics, &run_api);

    if (!parser_parse(&body_parser, &run_ast))
        goto cleanup;

    if (run_ast.size == 0) {
        ok = 1;
        goto cleanup;
    }

    size_t prelude_len = 0;
    prelude_text = build_prelude_text(&prelude_len);
    if (prelude_text == NULL)
        goto cleanup;

    DiagnosticSource prelude_source = {
        .path = "<run-prelude>",
        .text = prelude_text,
        .length = prelude_len
    };
    DiagnosticList prelude_diags;
    diagnostics_init(&prelude_diags);

    Lexer prelude_lexer;
    lexer_init(&prelude_lexer, &prelude_source, &prelude_diags, &run_api);
    Parser prelude_parser;

    int prelude_ok = lexer_tokenize(&prelude_lexer, &prelude_tokens);
    if (prelude_ok) {
        parser_init(&prelude_parser, &prelude_tokens, &prelude_source,
                    &prelude_diags, &run_api);
        prelude_ok = parser_parse(&prelude_parser, &prelude_ast);
    }
    if (!prelude_ok || diagnostics_has_errors(&prelude_diags)) {
        diagnostics_print(&prelude_diags);
        diagnostics_clear(&prelude_diags);
        goto cleanup;
    }
    diagnostics_clear(&prelude_diags);

    for (size_t i = 0; i < prelude_ast.size; i++) {
        ASTNode *item = prelude_ast.items[i];
        if (item == NULL)
            continue;
        if (item->kind == AST_STRUCT)
            item->as.struct_decl.is_extern = 1;
        else if (item->kind == AST_FUNC)
            item->as.func_decl.is_extern = 1;
    }

    ASTList *body_stmts = malloc(sizeof *body_stmts);
    if (body_stmts == NULL)
        goto cleanup;
    ast_list_init(body_stmts);

    ok = 1;
    for (size_t i = 0; i < prelude_ast.size && ok; i++) {
        if (!ast_list_push(&combined_ast, prelude_ast.items[i]))
            ok = 0;
        else
            prelude_ast.items[i] = NULL;
    }

    for (size_t i = 0; i < run_ast.size && ok; i++) {
        ASTNode *item = run_ast.items[i];
        if (item == NULL)
            continue;
        if (item->kind == AST_IMPORT || item->kind == AST_STRUCT ||
            item->kind == AST_ENUM || item->kind == AST_EXTENSION ||
            item->kind == AST_FUNC || item->kind == AST_CUSTOM ||
            item->kind >= AST_USER_BASE) {
            if (!ast_list_push(&combined_ast, item))
                ok = 0;
            else
                run_ast.items[i] = NULL;
        } else {
            if (!ast_list_push(body_stmts, item))
                ok = 0;
            else
                run_ast.items[i] = NULL;
        }
    }

    SourceSpan entry_span = {
        .offset = sub_lexer->pos,
        .length = 0,
        .line = sub_lexer->line,
        .column = sub_lexer->column
    };
    ASTNode *entry_fn = ok ? synthesize_run_entry(body_stmts, entry_span) : NULL;
    if (entry_fn == NULL) {
        ok = 0;
        ast_list_destroy(body_stmts);
    } else if (!ast_list_push(&combined_ast, entry_fn)) {
        ok = 0;
        ast_node_destroy(entry_fn);
    }

    ast_list_clear(&prelude_ast);
    ast_list_clear(&run_ast);

    if (ok && !module_loader_load_imports_for_ast(&loader, importer_path,
                                                  sub_lexer->diagnostic_source,
                                                  &combined_ast))
        ok = 0;

    size_t unit_count = loader.emit_count + 1;
    sema_units = ok ? calloc(unit_count, sizeof *sema_units) : NULL;
    cg_units = ok ? calloc(unit_count, sizeof *cg_units) : NULL;
    if (ok && (sema_units == NULL || cg_units == NULL))
        ok = 0;

    if (ok) {
        for (size_t i = 0; i < loader.emit_count; i++) {
            Module *m = loader.emit_order[i];
            sema_units[i].module_key = m;
            sema_units[i].source = &m->source;
            sema_units[i].ast = &m->ast;
            sema_units[i].c_prefix = m->c_prefix;

            cg_units[i].source = &m->source;
            cg_units[i].ast = &m->ast;
        }
        sema_units[loader.emit_count].module_key = NULL;
        sema_units[loader.emit_count].source = sub_lexer->diagnostic_source;
        sema_units[loader.emit_count].ast = &combined_ast;
        sema_units[loader.emit_count].c_prefix = NULL;

        cg_units[loader.emit_count].source = sub_lexer->diagnostic_source;
        cg_units[loader.emit_count].ast = &combined_ast;
    }

    if (ok) {
        sema_inited = sema_init(&sema, sub_lexer->diagnostic_source,
                                sub_lexer->diagnostics, &run_api);
        if (!sema_inited || !sema_analyze_modules(&sema, sema_units, unit_count))
            ok = 0;
    }

    if (ok) {
        codegen_init(&codegen, sub_lexer->diagnostic_source,
                     sub_lexer->diagnostics, &run_api);
        cg_inited = 1;
        if (!codegen_generate_modules(&codegen, cg_units, unit_count))
            ok = 0;
    }

    unsigned int run_id = g_run_counter++;
    char c_path[256];
    char lib_path[256];
    snprintf(c_path, sizeof c_path, "/tmp/nell_run_%ld_%u.c",
             (long)getpid(), run_id);
    snprintf(lib_path, sizeof lib_path, "/tmp/nell_run_%ld_%u.%s",
             (long)getpid(), run_id, NELL_DYLIB_EXT);

    if (ok) {
        FILE *f = fopen(c_path, "wb");
        if (f == NULL) {
            report_run_error(sub_lexer, entry_span,
                             "não foi possível criar arquivo C temporário para '#run'");
            ok = 0;
        } else {
            fputs("#include \"api.h\"\n"
                  "#include \"lexer.h\"\n"
                  "#include \"parser.h\"\n"
                  "#include \"sema.h\"\n"
                  "#include \"codegen.h\"\n\n"
                  "static inline char *_nell_run_get_output(NellAPI *api) {\n"
                  "    return (char *)nell_config_get_output(api);\n"
                  "}\n"
                  "static inline char *_nell_run_get_c_output(NellAPI *api) {\n"
                  "    return (char *)nell_config_get_c_output(api);\n"
                  "}\n\n",
                  f);
            const char *gen = codegen_output(&codegen);
            if (gen != NULL)
                fputs(gen, f);
            if (ferror(f))
                ok = 0;
            fclose(f);
        }
    }

    if (ok) {
        if (!compile_run_shared_lib(state->transpiler_dir, c_path, lib_path)) {
            report_run_error(sub_lexer, entry_span,
                             "falha ao compilar biblioteca dinâmica do bloco '#run'");
            ok = 0;
        }
        remove(c_path);
    }

    if (ok) {
        void *handle = dlopen(lib_path, RTLD_NOW);
        if (handle == NULL) {
            report_run_error(sub_lexer, entry_span,
                             "falha ao carregar biblioteca dinâmica do bloco '#run'");
            remove(lib_path);
            ok = 0;
        } else {
            union {
                void *obj;
                void (*fn)(NellAPI *);
            } sym_cast;
            sym_cast.obj = dlsym(handle, "_nell_run_entry");
            if (sym_cast.fn == NULL) {
                dlclose(handle);
                remove(lib_path);
                report_run_error(sub_lexer, entry_span,
                                 "ponto de entrada '_nell_run_entry' não encontrado em '#run'");
                ok = 0;
            } else if (!state_record_dl(state, handle, lib_path)) {
                dlclose(handle);
                remove(lib_path);
                ok = 0;
            } else {
                sym_cast.fn(state->host_api);
                fflush(stdout);
            }
        }
    }

cleanup:
    if (cg_inited)
        codegen_clear(&codegen);
    if (sema_inited)
        sema_clear(&sema);
    free(sema_units);
    free(cg_units);
    if (loader_inited)
        module_loader_clear(&loader);
    ast_list_clear(&combined_ast);
    ast_list_clear(&prelude_ast);
    ast_list_clear(&run_ast);
    token_list_free(&prelude_tokens);
    free(prelude_text);
    token_list_free(&run_tokens);
    nell_clear(&run_api);
    g_run_depth--;

    return ok;
}

int nell_register_run_block(NellAPI *api, const char *working_directory,
                            const char *argv0) {
    if (api == NULL)
        return 0;

    RunBlockState *state = calloc(1, sizeof *state);
    if (state == NULL)
        return 0;

    state->host_api = api;
    if (working_directory != NULL) {
        snprintf(state->working_directory, sizeof state->working_directory,
                 "%s", working_directory);
    }
    if (argv0 != NULL) {
        snprintf(state->argv0, sizeof state->argv0, "%s", argv0);
    }
    detect_transpiler_dir(state);

    NamedBlock block = {
        .name = "run",
        .user_data = state,
        .free_user_data = run_block_free_user_data,
        .lex = run_block_lex,
        .parse = NULL,
        .sema = NULL,
        .emit = NULL,
        .show_token = NULL,
        .clear_node = NULL,
        .show_node = NULL
    };
    if (!nell_register_block(api, &block)) {
        free(state);
        return 0;
    }
    return 1;
}
