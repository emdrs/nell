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

void nell_init(NellAPI *api) {
    if (api == NULL)
        return;

    api->blocks = NULL;
    api->block_count = 0;
    api->block_capacity = 0;
}

void nell_clear(NellAPI *api) {
    if (api == NULL)
        return;

    for (size_t i = 0; i < api->block_count; i++) {
        NamedBlock *block = api->blocks[i];
        if (block == NULL)
            continue;
        if (block->free_user_data != NULL)
            block->free_user_data(block->user_data);
        free((void *)block->name);
        free(block);
    }

    free(api->blocks);
    nell_init(api);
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
