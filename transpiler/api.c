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
        NamedBlock *block = &api->blocks[i];
        if (block->free_user_data != NULL)
            block->free_user_data(block->user_data);
        free((void *)block->name);
    }

    free(api->blocks);
    nell_init(api);
}

int nell_find_block(const NellAPI *api, const char *name, size_t length,
                    size_t *out_id) {
    if (api == NULL || name == NULL)
        return 0;

    for (size_t i = 0; i < api->block_count; i++) {
        const NamedBlock *block = &api->blocks[i];
        if (block->name != NULL && strlen(block->name) == length &&
            memcmp(block->name, name, length) == 0) {
            if (out_id != NULL)
                *out_id = i;
            return 1;
        }
    }

    return 0;
}

const NamedBlock *nell_get_block(const NellAPI *api, size_t block_id) {
    if (api == NULL || block_id >= api->block_count)
        return NULL;

    return &api->blocks[block_id];
}

int nell_register_block(NellAPI *api, const NamedBlock *block) {
    if (api == NULL || block == NULL || block->name == NULL ||
        block->name[0] == '\0')
        return 0;

    size_t name_len = strlen(block->name);
    if (nell_find_block(api, block->name, name_len, NULL))
        return 0;

    if (api->block_count == api->block_capacity) {
        size_t new_capacity = api->block_capacity == 0 ? 8 : api->block_capacity * 2;
        if (new_capacity < api->block_capacity ||
            new_capacity > (size_t)-1 / sizeof *api->blocks)
            return 0;

        NamedBlock *items = realloc(api->blocks, new_capacity * sizeof *items);
        if (items == NULL)
            return 0;

        api->blocks = items;
        api->block_capacity = new_capacity;
    }

    char *name_copy = copy_block_name(block->name, name_len);
    if (name_copy == NULL)
        return 0;

    NamedBlock entry = *block;
    entry.name = name_copy;
    api->blocks[api->block_count++] = entry;
    return 1;
}
