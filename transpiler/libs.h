#ifndef LIBS_H
#define LIBS_H

#define MAX_LIB_PARAMS 6

enum {
    LIB_FUNC_NORMAL,
    LIB_FUNC_PRINT
};

typedef struct {
    char *name;
    char *return_type;
    int return_pointer_level;
    int min_args;
    int max_args; // -1 = variádica
    char *param_types[MAX_LIB_PARAMS];
    char *c_name;
    int kind;
} LibFunction;

typedef struct {
    char *name;
    char *c_type;
    int pointer_level;
} LibType;

typedef struct {
    char *name;
    char *include; // NULL = sem include
    LibFunction *funcs;
    int func_count;
    LibType *types;
    int type_count;
} LibModule;

LibModule * libs_find_module(char *name);
LibFunction * libs_find_function(LibModule *module, char *name);
LibType * libs_find_type(LibModule *module, char *name);

#endif // LIBS_H
