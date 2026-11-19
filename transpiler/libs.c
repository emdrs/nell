#include "libs.h"
#include <string.h>
#include <stddef.h>

static LibFunction stdio_funcs[] = {
    { "print", "void", 0, 0, -1, { NULL }, "printf", LIB_FUNC_PRINT },
};

static LibFunction math_funcs[] = {
    { "sqrt", "float", 0, 1, 1, { "float" }, "sqrt", LIB_FUNC_NORMAL },
    { "pow", "float", 0, 2, 2, { "float", "float" }, "pow", LIB_FUNC_NORMAL },
};

static LibFunction stdlib_funcs[] = {
    { "malloc", "void", 1, 1, 1, { "int" }, "malloc", LIB_FUNC_NORMAL },
    { "free", "void", 0, 1, 1, { "void*" }, "free", LIB_FUNC_NORMAL },
};

static LibType string_types[] = {
    { "str", "char", 1 },
};

static LibModule modules[] = {
    { "stdio", "stdio.h", stdio_funcs, 1, NULL, 0 },
    { "math", "math.h", math_funcs, 2, NULL, 0 },
    { "stdlib", "stdlib.h", stdlib_funcs, 2, NULL, 0 },
    { "string", NULL, NULL, 0, string_types, 1 },
};

static int modules_count = sizeof(modules) / sizeof(modules[0]);

LibModule * libs_find_module(char *name)
{
    for (int i = 0; i < modules_count; i++)
        if (strcmp(modules[i].name, name) == 0) return &modules[i];

    return NULL;
}

LibFunction * libs_find_function(LibModule *module, char *name)
{
    if (module == NULL) return NULL;

    for (int i = 0; i < module->func_count; i++)
        if (strcmp(module->funcs[i].name, name) == 0) return &module->funcs[i];

    return NULL;
}

LibType * libs_find_type(LibModule *module, char *name)
{
    if (module == NULL) return NULL;

    for (int i = 0; i < module->type_count; i++)
        if (strcmp(module->types[i].name, name) == 0) return &module->types[i];

    return NULL;
}
