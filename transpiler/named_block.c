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
static int registration_error;
static char *compiler_path;

static NamedBlockEntry *find_block(const char *name)
{
    for (int i = 0; named_blocks != NULL && i < named_blocks->size; i++) {
        NamedBlockEntry *entry = array_list_get(named_blocks, i);
        if (strcmp(entry->name, name) == 0) return entry;
    }
    return NULL;
}

static int is_directive_name(const char *name)
{
    return name != NULL && strcmp(name, "run") == 0;
}

static int register_block(void *context, const char *name,
        NellNamedLexer lexer, NellNamedParser parser,
        NellNamedSema sema, NellNamedCodegen codegen)
{
    (void)context;
    if (name == NULL || lexer == NULL || parser == NULL || sema == NULL ||
            codegen == NULL || is_directive_name(name) ||
            (name != NULL && find_block(name) != NULL)) {
        registration_error = 1;
        if (is_directive_name(name))
            fprintf(stderr, "Cannot register named block '#%s': directive already exists\n",
                    name);
        else if (name != NULL && find_block(name) != NULL)
            fprintf(stderr, "Named block '#%s' is already registered\n", name);
        else
            fprintf(stderr, "Invalid named block registration\n");
        return 0;
    }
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
void nell_named_blocks_set_compiler(const char *path)
{
    free(compiler_path);
    compiler_path = path == NULL ? NULL : realpath(path, NULL);
    if (compiler_path == NULL && path != NULL) compiler_path = strdup(path);
}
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
    if (lexer == NULL || token == NULL || lexer->ch != '#') return 0;
    unsigned int start = lexer->pos + 1;
    if (!isalpha((unsigned char)lexer->source[start]) &&
            lexer->source[start] != '_') return 0;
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
    if (lexer->source[i] == '#') i++;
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
    if (compiler_path == NULL) {
        fprintf(stderr, "Cannot locate Nell compiler for #run\n");
        free(resolved_include_dir); free(clean); free(code); return 0;
    }
    char dir_template[] = "/tmp/nell-run-XXXXXX";
    char *dir = mkdtemp(dir_template);
    if (dir == NULL) { perror("mkdtemp"); free(clean); free(code); return 0; }
    char source_path[1024], generated_path[1024], adapter_path[1024];
    char header_path[1024], library_path[1024];
    snprintf(source_path, sizeof(source_path), "%s/plugin.nell", dir);
    snprintf(generated_path, sizeof(generated_path), "%s/out.c", dir);
    snprintf(adapter_path, sizeof(adapter_path), "%s/adapter.c", dir);
    snprintf(header_path, sizeof(header_path), "%s/nell_plugin_api.h", dir);
#ifdef __APPLE__
    snprintf(library_path, sizeof(library_path), "%s/run.dylib", dir);
#else
    snprintf(library_path, sizeof(library_path), "%s/run.so", dir);
#endif
    FILE *file = fopen(source_path, "w");
    if (file == NULL) { perror("fopen"); free(clean); free(code); return 0; }
    fprintf(file, "import \"translator\"\nimport \"string\"\n%s\n", code);
    fclose(file);

    file = fopen(header_path, "w");
    if (file == NULL) { perror("fopen"); free(resolved_include_dir); free(clean); free(code); return 0; }
    fprintf(file,
            "#ifndef NELL_PLUGIN_API_H\n#define NELL_PLUGIN_API_H\n"
            "int nell_plugin_register_named_block(char*, char*, char*, char*, char*);\n"
            "void *nell_plugin_lex_raw_block(void*, char*);\n"
            "void *nell_plugin_parser_peek(void*, int);\n"
            "void nell_plugin_parser_advance(void*, int);\n"
            "void *nell_plugin_create_named_block_node(void*);\n"
            "void *nell_plugin_ast_node_token(void*);\n"
            "char *nell_plugin_token_payload(void*);\n#endif\n");
    fclose(file);

    file = fopen(adapter_path, "w");
    if (file == NULL) { perror("fopen"); free(resolved_include_dir); free(clean); free(code); return 0; }
    fprintf(file,
            "#define _GNU_SOURCE\n#include \"named_block.h\"\n"
            "#include \"parser.h\"\n#include \"sema.h\"\n"
            "#include <dlfcn.h>\n#include <stdlib.h>\n#include <string.h>\n"
            "extern void run_translator(void);\n"
            "typedef struct { char *name,*lex,*parse,*sema,*gen; } PluginBlock;\n"
            "static PluginBlock blocks[128]; static int block_count;\n"
            "static NellTranslatorAPI *host_api; static void *plugin_handle;\n"
            "void nell_plugin_set_handle(void*h){plugin_handle=h;}\n"
            "int nell_plugin_register_named_block(char*n,char*l,char*p,char*s,char*g){"
            "if(!n||!l||!p||!s||!g||block_count>=128)return 0;"
            "PluginBlock*b=&blocks[block_count++]; b->name=strdup(n); b->lex=strdup(l);"
            "b->parse=strdup(p); b->sema=strdup(s); b->gen=strdup(g); return 1;}\n"
            "void *nell_plugin_lex_raw_block(void*l,char*n){Token*t=malloc(sizeof(Token));"
            "if(!t)return NULL; *t=host_api->lex_raw_block((Lexer*)l,n); return t;}\n"
            "void *nell_plugin_parser_peek(void*p,int o){return host_api->parser_peek((Parser*)p,o); }\n"
            "void nell_plugin_parser_advance(void*p,int n){host_api->parser_advance((Parser*)p,n);}\n"
            "void *nell_plugin_create_named_block_node(void*p){Parser*q=p; Token*t=host_api->parser_peek(q,0);"
            "ASTNode*n=host_api->create_ast_node(AST_NAMED_BLOCK); n->token=t;"
            "host_api->parser_advance(q,1); return n;}\n"
            "void *nell_plugin_ast_node_token(void*n){return ((ASTNode*)n)->token;}\n"
            "char *nell_plugin_token_payload(void*t){return ((Token*)t)->payload;}\n"
            "static PluginBlock *by_name(const char*n){for(int i=0;i<block_count;i++)"
            "if(strcmp(blocks[i].name,n)==0)return &blocks[i]; return NULL;}\n"
            "static char *lexer_name(Lexer*l){unsigned i=l->pos; if(l->source[i]=='#')i++;"
            "unsigned s=i; while((l->source[i]>='a'&&l->source[i]<='z')||"
            "(l->source[i]>='A'&&l->source[i]<='Z')||(l->source[i]>='0'&&l->source[i]<='9')||"
            "l->source[i]=='_')i++; return strndup(l->source+s,i-s);}\n"
            "static Token plugin_lexer(Lexer*l,NellTranslatorAPI*a){(void)a; char*n=lexer_name(l);"
            "PluginBlock*b=by_name(n); free(n); if(!b)return (Token){0};"
            "void*(*f)(void*,void*)=dlsym(plugin_handle,b->lex); if(!f)return (Token){0}; Token*t=f(l,host_api);"
            "if(!t)return (Token){0}; Token v=*t; free(t); return v;}\n"
            "static ASTNode *plugin_parser(Parser*p,NellTranslatorAPI*a){(void)a; Token*t="
            "host_api->parser_peek(p,0); PluginBlock*b=by_name(t->text); if(!b)return NULL;"
            "void*(*f)(void*,void*)=dlsym(plugin_handle,b->parse); if(!f)return NULL; return f(p,host_api);}\n"
            "static int plugin_sema(SemanticAnalyzer*s,ASTNode*n,NellTranslatorAPI*a){(void)a;"
            "PluginBlock*b=by_name(n->token->text); if(!b)return 0;"
            "int(*f)(void*,void*,void*)=dlsym(plugin_handle,b->sema); if(!f)return 0; return f(s,n,host_api);}\n"
            "static char *plugin_codegen(ASTNode*n,int level,NellTranslatorAPI*a){(void)a;"
            "PluginBlock*b=by_name(n->token->text); if(!b)return strdup(\"\");"
            "char*(*f)(void*,int,void*)=dlsym(plugin_handle,b->gen); if(!f)return strdup(\"\"); return f(n,level,host_api);}\n"
            "void nell_run(NellTranslatorAPI*a){host_api=a; run_translator();"
            "for(int i=0;i<block_count;i++)a->register_named_block(a->context,blocks[i].name,"
            "plugin_lexer,plugin_parser,plugin_sema,plugin_codegen); }\n");
    fclose(file);

    pid_t pid = fork();
    if (pid == 0) {
        if (chdir(dir) != 0) _exit(126);
        execlp(compiler_path, compiler_path, source_path, (char *)NULL);
        _exit(127);
    }
    int status = 0;
    if (pid < 0 || waitpid(pid, &status, 0) < 0 || !WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        fprintf(stderr, "Failed to compile #run Nell block\n");
        free(resolved_include_dir); free(clean); free(code); return 0;
    }
    pid = fork();
    if (pid == 0) {
#ifdef __APPLE__
        execlp("gcc", "gcc", "-dynamiclib", "-fPIC", "-I", resolved_include_dir,
                "-I", dir, "-include", header_path, generated_path, adapter_path,
                "-o", library_path, "-lm", (char *)NULL);
#else
        execlp("gcc", "gcc", "-shared", "-fPIC", "-I", resolved_include_dir,
                "-I", dir, "-include", header_path, generated_path, adapter_path,
                "-o", library_path, "-lm", (char *)NULL);
#endif
        _exit(127);
    }
    status = 0;
    if (pid < 0 || waitpid(pid, &status, 0) < 0 || !WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        fprintf(stderr, "Failed to compile #run Nell shared library\n"); free(resolved_include_dir); free(clean); free(code); return 0;
    }
    void *handle = dlopen(library_path, RTLD_NOW | RTLD_LOCAL);
    if (handle == NULL) {
        fprintf(stderr, "Cannot load #run library: %s\n", dlerror());
        unlink(source_path); unlink(generated_path); unlink(adapter_path); unlink(header_path); unlink(library_path); rmdir(dir);
        free(resolved_include_dir); free(clean); free(code); return 0;
    }
    void (*run)(NellTranslatorAPI *) = (void (*)(NellTranslatorAPI *))dlsym(handle, "nell_run");
    if (run == NULL) {
        fprintf(stderr, "#run Nell plugin entrypoint missing\n");
        dlclose(handle); unlink(source_path); unlink(generated_path); unlink(adapter_path); unlink(header_path); unlink(library_path); rmdir(dir);
        free(resolved_include_dir); free(clean); free(code); return 0;
    }
    array_list_add(plugin_handles, &handle);
    int previous_block_count = named_blocks->size;
    registration_error = 0;
    void (*set_handle)(void *) = (void (*)(void *))dlsym(handle,
            "nell_plugin_set_handle");
    if (set_handle != NULL) set_handle(handle);
    run(&api);
    if (registration_error) {
        while (named_blocks->size > previous_block_count) {
            NamedBlockEntry *entry = array_list_get(named_blocks,
                    named_blocks->size - 1);
            free(entry->name);
            named_blocks->size--;
        }
        free(resolved_include_dir); free(clean); free(code); return 0;
    }
    unlink(source_path);
    unlink(generated_path);
    unlink(adapter_path);
    unlink(header_path);
    unlink(library_path);
    rmdir(dir);
    memcpy(source, clean, length + 1);
    free(resolved_include_dir);
    free(clean); free(code);
    return 1;
}
