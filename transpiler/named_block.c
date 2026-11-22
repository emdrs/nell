#define _GNU_SOURCE
#include "named_block.h"
#include "parser.h"
#include "sema.h"
#include <ctype.h>
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

typedef struct {
    char *name;
    NellNamedLexer lexer;
    NellNamedParser parser;
    NellNamedSema sema;
    NellNamedCodegen codegen;
} NamedBlockEntry;

static ArrayList *named_blocks;
static ArrayList *plugin_handles;
static NellTranslatorAPI api;

static NamedBlockEntry *find_block(const char *name)
{
    for (int i = 0; named_blocks != NULL && i < named_blocks->size; i++) {
        NamedBlockEntry *entry = array_list_get(named_blocks, i);
        if (strcmp(entry->name, name) == 0) return entry;
    }
    return NULL;
}

static int register_block(void *context, const char *name,
        NellNamedLexer lexer, NellNamedParser parser,
        NellNamedSema sema, NellNamedCodegen codegen)
{
    (void)context;
    if (name == NULL || lexer == NULL || parser == NULL || sema == NULL ||
            codegen == NULL || find_block(name) != NULL)
        return 0;
    NamedBlockEntry entry = { strdup(name), lexer, parser, sema, codegen };
    array_list_add(named_blocks, &entry);
    return 1;
}

void nell_named_blocks_init(void)
{
    if (named_blocks == NULL)
        named_blocks = array_list_create(sizeof(NamedBlockEntry), 4);
    if (plugin_handles == NULL)
        plugin_handles = array_list_create(sizeof(void *), 2);
    api.context = NULL;
    api.register_named_block = register_block;
    api.lex_raw_block = nell_lex_raw_block;
    api.parser_peek = parser_peek;
    api.parser_advance = parser_advance;
    api.create_ast_node = create_ast_node;
}

NellTranslatorAPI *nell_translator_api(void) { return &api; }
int nell_named_block_has(const char *name) { return find_block(name) != NULL; }
NellNamedLexer nell_named_block_lexer(const char *name)
{ NamedBlockEntry *e = find_block(name); return e == NULL ? NULL : e->lexer; }
NellNamedParser nell_named_block_parser(const char *name)
{ NamedBlockEntry *e = find_block(name); return e == NULL ? NULL : e->parser; }
NellNamedSema nell_named_block_sema(const char *name)
{ NamedBlockEntry *e = find_block(name); return e == NULL ? NULL : e->sema; }
NellNamedCodegen nell_named_block_codegen(const char *name)
{ NamedBlockEntry *e = find_block(name); return e == NULL ? NULL : e->codegen; }

static int identifier_char(char c) { return isalnum((unsigned char)c) || c == '_'; }

int nell_named_block_try_lex(Lexer *lexer, Token *token)
{
    if (lexer == NULL || token == NULL ||
            (!isalpha((unsigned char)lexer->ch) && lexer->ch != '_')) return 0;
    unsigned int start = lexer->pos;
    unsigned int end = start;
    while (identifier_char(lexer->source[end])) end++;
    size_t length = end - start;
    if (length == 0) return 0;
    char *name = strndup(lexer->source + start, length);
    NamedBlockEntry *entry = find_block(name);
    if (entry == NULL) { free(name); return 0; }
    unsigned int after = end;
    while (lexer->source[after] == ' ' || lexer->source[after] == '\t' ||
            lexer->source[after] == '\r' || lexer->source[after] == '\n') after++;
    if (lexer->source[after] != '{') { free(name); return 0; }
    *token = entry->lexer(lexer, &api);
    free(name);
    return 1;
}

Token nell_lex_raw_block(Lexer *lexer, const char *name)
{
    Token token = {0};
    token.type = TOKEN_NAMED_BLOCK;
    token.line = lexer->line;
    token.column = lexer->column;
    token.text = strdup(name);
    unsigned int i = lexer->pos;
    while (identifier_char(lexer->source[i])) i++;
    while (lexer->source[i] == ' ' || lexer->source[i] == '\t' ||
            lexer->source[i] == '\r' || lexer->source[i] == '\n') i++;
    if (lexer->source[i] != '{') return token;
    unsigned int body_start = ++i;
    int depth = 1, line_comment = 0, block_comment = 0, quote = 0, escape = 0;
    for (; lexer->source[i] != '\0'; i++) {
        char c = lexer->source[i], n = lexer->source[i + 1];
        if (line_comment) { if (c == '\n') line_comment = 0; continue; }
        if (block_comment) { if (c == '*' && n == '/') { block_comment = 0; i++; } continue; }
        if (quote) {
            if (escape) escape = 0;
            else if (c == '\\') escape = 1;
            else if (c == quote) quote = 0;
            continue;
        }
        if (c == '/' && n == '/') { line_comment = 1; i++; continue; }
        if (c == '/' && n == '*') { block_comment = 1; i++; continue; }
        if (c == '"' || c == '\'') { quote = c; continue; }
        if (c == '{') depth++;
        if (c == '}') {
            depth--;
            if (depth == 0) break;
        }
    }
    if (depth != 0) {
        token.payload = strdup("");
        return token;
    }
    token.payload = strndup(lexer->source + body_start, i - body_start);
    while (lexer->pos < i) lexer_advance(lexer);
    return token;
}

static char *extract_run(char *source, char **code_out)
{
    size_t length = strlen(source);
    char *clean = strdup(source);
    char *code = NULL;
    for (size_t p = 0; p + 4 < length; p++) {
        if (source[p] != '#' || strncmp(source + p, "#run", 4) != 0 ||
                (p > 0 && identifier_char(source[p - 1])) ||
                (p + 4 < length && identifier_char(source[p + 4]))) continue;
        size_t open = p + 4;
        while (source[open] == ' ' || source[open] == '\t' ||
                source[open] == '\r' || source[open] == '\n') open++;
        if (source[open] != '{') continue;
        size_t body = ++open, i = open;
        int depth = 1, line_comment = 0, block_comment = 0, quote = 0, escape = 0;
        for (; i < length; i++) {
            char c = source[i], n = i + 1 < length ? source[i + 1] : 0;
            if (line_comment) { if (c == '\n') line_comment = 0; continue; }
            if (block_comment) { if (c == '*' && n == '/') { block_comment = 0; i++; } continue; }
            if (quote) { if (escape) escape = 0; else if (c == '\\') escape = 1; else if (c == quote) quote = 0; continue; }
            if (c == '/' && n == '/') { line_comment = 1; i++; continue; }
            if (c == '/' && n == '*') { block_comment = 1; i++; continue; }
            if (c == '"' || c == '\'') { quote = c; continue; }
            if (c == '{') depth++;
            if (c == '}') { depth--; if (depth == 0) break; }
        }
        if (depth != 0) { fprintf(stderr, "Unclosed #run block\n"); free(clean); free(code); return NULL; }
        char *fragment = strndup(source + body, i - body);
        char *old = code;
        if (code == NULL) asprintf(&code, "%s\n", fragment);
        else asprintf(&code, "%s\n%s\n", code, fragment);
        free(old); free(fragment);
        for (size_t j = p; j <= i; j++) if (clean[j] != '\n') clean[j] = ' ';
        p = i;
    }
    *code_out = code;
    return clean;
}

int nell_named_blocks_prepare_source(char *source, const char *include_dir)
{
    nell_named_blocks_init();
    size_t length = strlen(source);
    char *code = NULL;
    char *clean = extract_run(source, &code);
    if (clean == NULL) return 0;
    if (code == NULL) { free(clean); return 1; }
    char *resolved_include_dir = include_dir == NULL ? realpath("transpiler", NULL) :
            realpath(include_dir, NULL);
    if (resolved_include_dir == NULL) {
        fprintf(stderr, "Cannot locate transpiler headers for #run\n");
        free(clean); free(code); return 0;
    }
    char dir_template[] = "/tmp/nell-run-XXXXXX";
    char *dir = mkdtemp(dir_template);
    if (dir == NULL) { perror("mkdtemp"); free(clean); free(code); return 0; }
    char source_path[1024], library_path[1024];
    snprintf(source_path, sizeof(source_path), "%s/run.c", dir);
#ifdef __APPLE__
    snprintf(library_path, sizeof(library_path), "%s/run.dylib", dir);
#else
    snprintf(library_path, sizeof(library_path), "%s/run.so", dir);
#endif
    FILE *file = fopen(source_path, "w");
    if (file == NULL) { perror("fopen"); free(clean); free(code); return 0; }
    fprintf(file, "#include \"named_block.h\"\n#include \"parser.h\"\n#include \"sema.h\"\n#include <string.h>\n%s\n", code);
    fclose(file);
    pid_t pid = fork();
    if (pid == 0) {
#ifdef __APPLE__
        execlp("gcc", "gcc", "-dynamiclib", "-fPIC", "-I", resolved_include_dir,
                source_path, "-o", library_path, "-lm", (char *)NULL);
#else
        execlp("gcc", "gcc", "-shared", "-fPIC", "-I", resolved_include_dir,
                source_path, "-o", library_path, "-lm", (char *)NULL);
#endif
        _exit(127);
    }
    int status = 0;
    if (pid < 0 || waitpid(pid, &status, 0) < 0 || !WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        fprintf(stderr, "Failed to compile #run C block\n"); free(resolved_include_dir); free(clean); free(code); return 0;
    }
    void *handle = dlopen(library_path, RTLD_NOW | RTLD_LOCAL);
    if (handle == NULL) {
        fprintf(stderr, "Cannot load #run library: %s\n", dlerror());
        unlink(source_path); unlink(library_path); rmdir(dir);
        free(resolved_include_dir); free(clean); free(code); return 0;
    }
    void (*run)(NellTranslatorAPI *) = (void (*)(NellTranslatorAPI *))dlsym(handle, "nell_run");
    if (run == NULL) {
        fprintf(stderr, "#run C block must define nell_run(NellTranslatorAPI *)\n");
        dlclose(handle); unlink(source_path); unlink(library_path); rmdir(dir);
        free(resolved_include_dir); free(clean); free(code); return 0;
    }
    array_list_add(plugin_handles, &handle);
    run(&api);
    unlink(source_path);
    unlink(library_path);
    rmdir(dir);
    memcpy(source, clean, length + 1);
    free(resolved_include_dir);
    free(clean); free(code);
    return 1;
}
