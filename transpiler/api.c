#include "api.h"

#include <stdlib.h>
#include <string.h>

static char *copy_block_name(const char *name, size_t length) {
    if (length > (size_t)-1 - 1)
        return NULL;

    char *copy = malloc(length + 1);
    if (copy == NULL)
        return NULL;

    memcpy(copy, name, length);
    copy[length] = '\0';
    return copy;
}

static char *dup_config_cstr(const char *s) {
    if (s == NULL)
        return NULL;
    return copy_block_name(s, strlen(s));
}

static void free_config_string_list(char ***items, size_t *count, size_t *cap) {
    if (*items != NULL) {
        for (size_t i = 0; i < *count; i++)
            free((*items)[i]);
        free(*items);
    }
    *items = NULL;
    *count = 0;
    *cap = 0;
}

static int push_config_string(char ***items, size_t *count, size_t *cap,
                              const char *value) {
    if (value == NULL || value[0] == '\0')
        return 0;

    if (*count == *cap) {
        size_t new_cap = *cap == 0 ? 4 : *cap * 2;
        if (new_cap < *cap || new_cap > (size_t)-1 / sizeof **items)
            return 0;

        char **next = realloc(*items, new_cap * sizeof *next);
        if (next == NULL)
            return 0;

        *items = next;
        *cap = new_cap;
    }

    char *copy = dup_config_cstr(value);
    if (copy == NULL)
        return 0;

    (*items)[(*count)++] = copy;
    return 1;
}

void nell_init(NellAPI *api) {
    if (api == NULL)
        return;

    api->blocks = NULL;
    api->block_count = 0;
    api->block_capacity = 0;

    memset(&api->config, 0, sizeof api->config);
    api->config.c_compiler = dup_config_cstr("cc");
    push_config_string(&api->config.c_flags,
                       &api->config.c_flag_count,
                       &api->config.c_flag_capacity,
                       "-std=c11");
}

void nell_clear(NellAPI *api) {
    if (api == NULL)
        return;

    for (size_t i = api->block_count; i > 0; i--) {
        NamedBlock *block = api->blocks[i - 1];
        if (block == NULL)
            continue;
        if (block->free_user_data != NULL)
            block->free_user_data(block->user_data);
        free((void *)block->name);
        free(block);
    }

    free(api->blocks);
    api->blocks = NULL;
    api->block_count = 0;
    api->block_capacity = 0;

    free(api->config.c_compiler);
    api->config.c_compiler = NULL;
    free_config_string_list(&api->config.c_flags,
                            &api->config.c_flag_count,
                            &api->config.c_flag_capacity);
    free_config_string_list(&api->config.c_args,
                            &api->config.c_arg_count,
                            &api->config.c_arg_capacity);
    free(api->config.c_output_path);
    api->config.c_output_path = NULL;
    free(api->config.output_path);
    api->config.output_path = NULL;
    api->config.emit_c_only = 0;
    api->config.keep_c_file = 0;
}

TranslatorConfig *nell_get_config(NellAPI *api) {
    return api != NULL ? &api->config : NULL;
}

const TranslatorConfig *nell_get_config_const(const NellAPI *api) {
    return api != NULL ? &api->config : NULL;
}

int nell_config_set_compiler(NellAPI *api, const char *compiler) {
    if (api == NULL || compiler == NULL || compiler[0] == '\0')
        return 0;

    char *copy = dup_config_cstr(compiler);
    if (copy == NULL)
        return 0;

    free(api->config.c_compiler);
    api->config.c_compiler = copy;
    return 1;
}

const char *nell_config_get_compiler(const NellAPI *api) {
    if (api == NULL || api->config.c_compiler == NULL)
        return "cc";
    return api->config.c_compiler;
}

int nell_config_add_flag(NellAPI *api, const char *flag) {
    if (api == NULL)
        return 0;
    return push_config_string(&api->config.c_flags,
                              &api->config.c_flag_count,
                              &api->config.c_flag_capacity,
                              flag);
}

size_t nell_config_flag_count(const NellAPI *api) {
    return api != NULL ? api->config.c_flag_count : 0;
}

const char *nell_config_get_flag(const NellAPI *api, size_t index) {
    if (api == NULL || index >= api->config.c_flag_count)
        return NULL;
    return api->config.c_flags[index];
}

void nell_config_clear_flags(NellAPI *api) {
    if (api == NULL)
        return;
    free_config_string_list(&api->config.c_flags,
                            &api->config.c_flag_count,
                            &api->config.c_flag_capacity);
}

int nell_config_add_arg(NellAPI *api, const char *arg) {
    if (api == NULL)
        return 0;
    return push_config_string(&api->config.c_args,
                              &api->config.c_arg_count,
                              &api->config.c_arg_capacity,
                              arg);
}

size_t nell_config_arg_count(const NellAPI *api) {
    return api != NULL ? api->config.c_arg_count : 0;
}

const char *nell_config_get_arg(const NellAPI *api, size_t index) {
    if (api == NULL || index >= api->config.c_arg_count)
        return NULL;
    return api->config.c_args[index];
}

void nell_config_clear_args(NellAPI *api) {
    if (api == NULL)
        return;
    free_config_string_list(&api->config.c_args,
                            &api->config.c_arg_count,
                            &api->config.c_arg_capacity);
}

void nell_config_set_emit_c_only(NellAPI *api, int emit_c_only) {
    if (api == NULL)
        return;
    api->config.emit_c_only = emit_c_only ? 1 : 0;
    if (api->config.emit_c_only && api->config.c_output_path == NULL)
        nell_config_set_c_output(api, "out.c");
}

int nell_config_get_emit_c_only(const NellAPI *api) {
    return api != NULL ? api->config.emit_c_only : 0;
}

void nell_config_set_keep_c(NellAPI *api, int keep_c) {
    if (api == NULL)
        return;
    api->config.keep_c_file = keep_c ? 1 : 0;
}

int nell_config_get_keep_c(const NellAPI *api) {
    return api != NULL ? api->config.keep_c_file : 0;
}

static int set_optional_config_cstr(char **slot, const char *path) {
    if (path == NULL) {
        free(*slot);
        *slot = NULL;
        return 1;
    }
    if (path[0] == '\0')
        return 0;

    char *copy = dup_config_cstr(path);
    if (copy == NULL)
        return 0;

    free(*slot);
    *slot = copy;
    return 1;
}

int nell_config_set_c_output(NellAPI *api, const char *path) {
    if (api == NULL)
        return 0;
    return set_optional_config_cstr(&api->config.c_output_path, path);
}

const char *nell_config_get_c_output(const NellAPI *api) {
    return api != NULL ? api->config.c_output_path : NULL;
}

int nell_config_set_output(NellAPI *api, const char *path) {
    if (api == NULL)
        return 0;
    return set_optional_config_cstr(&api->config.output_path, path);
}

const char *nell_config_get_output(const NellAPI *api) {
    return api != NULL ? api->config.output_path : NULL;
}

const NamedBlock *nell_find_block(const NellAPI *api, const char *name,
                                  size_t length) {
    if (api == NULL || name == NULL)
        return NULL;

    for (size_t i = 0; i < api->block_count; i++) {
        const NamedBlock *block = api->blocks[i];
        if (block != NULL && block->name != NULL &&
            strlen(block->name) == length &&
            memcmp(block->name, name, length) == 0) {
            return block;
        }
    }

    return NULL;
}

int nell_register_block(NellAPI *api, const NamedBlock *block) {
    if (api == NULL || block == NULL || block->name == NULL ||
        block->name[0] == '\0')
        return 0;

    size_t name_len = strlen(block->name);
    if (nell_find_block(api, block->name, name_len) != NULL)
        return 0;

    if (api->block_count == api->block_capacity) {
        size_t new_capacity = api->block_capacity == 0 ? 8 : api->block_capacity * 2;
        if (new_capacity < api->block_capacity ||
            new_capacity > (size_t)-1 / sizeof *api->blocks)
            return 0;

        NamedBlock **items = realloc(api->blocks, new_capacity * sizeof *items);
        if (items == NULL)
            return 0;

        api->blocks = items;
        api->block_capacity = new_capacity;
    }

    NamedBlock *entry = malloc(sizeof *entry);
    if (entry == NULL)
        return 0;

    char *name_copy = copy_block_name(block->name, name_len);
    if (name_copy == NULL) {
        free(entry);
        return 0;
    }

    *entry = *block;
    entry->name = name_copy;
    api->blocks[api->block_count++] = entry;
    return 1;
}

typedef int  (*NellLexFn)(const NamedBlock *, Lexer *, TokenList **);
typedef int  (*NellParseFn)(const NamedBlock *, const TokenList *, Parser *, ASTNode **);
typedef int  (*NellSemaFn)(const NamedBlock *, Sema *, ASTNode *);
typedef int  (*NellEmitFn)(const NamedBlock *, Codegen *, const ASTNode *);
typedef void (*NellClearNodeFn)(const NamedBlock *, ASTNode *);
typedef void (*NellShowNodeFn)(const NamedBlock *, const ASTNode *, size_t);

int nell_add_named_block_full(NellAPI *api, const char *name,
                              NellCallbackFn lex,
                              NellCallbackFn parse,
                              NellCallbackFn sema,
                              NellCallbackFn emit,
                              NellCallbackFn clear_node,
                              NellCallbackFn show_node) {
    NamedBlock block = {
        .name = name,
        .user_data = NULL,
        .free_user_data = NULL,
        .lex = (NellLexFn)lex,
        .parse = (NellParseFn)parse,
        .sema = (NellSemaFn)sema,
        .emit = (NellEmitFn)emit,
        .show_token = NULL,
        .clear_node = (NellClearNodeFn)clear_node,
        .show_node = (NellShowNodeFn)show_node
    };
    return nell_register_block(api, &block);
}

int nell_add_named_block(NellAPI *api, const char *name,
                         NellCallbackFn lex,
                         NellCallbackFn parse,
                         NellCallbackFn sema,
                         NellCallbackFn emit) {
    return nell_add_named_block_full(api, name, lex, parse, sema, emit, NULL, NULL);
}
