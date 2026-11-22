#include "sema.h"
#include "lexer.h"
#include "parser.h"
#include "libs.h"
#include "named_block.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

char * generate_code(ASTNode *node, int level);

static int struct_member_count(ASTNode *struct_node)
{
    int count = struct_node == NULL || struct_node->children == NULL ? 0 :
            struct_node->children->size;
    for (int i = 0; struct_node != NULL && struct_node->extensions != NULL &&
            i < struct_node->extensions->size; i++) {
        ASTNode *extension = *(ASTNode **)array_list_get(struct_node->extensions, i);
        if (extension != NULL && extension->children != NULL)
            count += extension->children->size;
    }
    return count;
}

static ASTNode *struct_member_at(ASTNode *struct_node, int index)
{
    int base_count = struct_node == NULL || struct_node->children == NULL ? 0 :
            struct_node->children->size;
    if (index < base_count) return array_list_get(struct_node->children, index);
    index -= base_count;
    for (int i = 0; struct_node->extensions != NULL &&
            i < struct_node->extensions->size; i++) {
        ASTNode *extension = *(ASTNode **)array_list_get(struct_node->extensions, i);
        int count = extension == NULL || extension->children == NULL ? 0 :
                extension->children->size;
        if (index < count) return array_list_get(extension->children, index);
        index -= count;
    }
    return NULL;
}

static char *generate_struct_default_values(ASTNode *struct_node, int level)
{
    char *values = NULL;
    for (int i = 0; i < struct_member_count(struct_node); i++) {
        ASTNode *field = struct_member_at(struct_node, i);
        if (field->type != AST_FIELD || field->children == NULL ||
                field->children->size == 0)
            continue;
        char *value = generate_code(array_list_get(field->children, 0), level);
        char *old = values;
        if (values == NULL)
            asprintf(&values, ".%s = %s", field->right->token->text, value);
        else
            asprintf(&values, "%s, .%s = %s", values,
                    field->right->token->text, value);
        free(old);
        free(value);
    }
    return values;
}

char * read_all_file(char *path)
{
    FILE *f = fopen(path, "rb");

    if (!f) {
        return NULL;
    }

    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);

    char *content = (char*) malloc(size + 1);
    if (!content) return NULL;

    size_t bytes_read = fread(content, 1, size, f);
    
    content[bytes_read] = '\0'; 

    fclose(f);
    return content;
}

void write_file(char *path, char *content)
{
    FILE *f = fopen(path, "w");

    if (!f) {
        printf("Error opening file\n");
        return;
    }

    fprintf(f, "%s\n", content);

    fclose(f);
}

void compile_code(char *code_path)
{
    char *command;
    asprintf(&command, "gcc %s -lm", code_path);
    system(command);
    free(command);
}

char * generate_code(ASTNode *node, int level);

char * generate_print_call(ASTNode *node, int level)
{
    char *format = NULL;
    char *params = NULL;

    for (int i = 0; i < node->children->size; i++) {
        ASTNode *arg = array_list_get(node->children, i);
        char *spec = "%d";

        if (arg->right->resolved_type != NULL) {
            if (strcmp(arg->right->resolved_type, "float") == 0)
                spec = "%g";
            else if (strcmp(arg->right->resolved_type, "char") == 0)
                spec = "%c";
            else if (strcmp(arg->right->resolved_type, "str") == 0)
                spec = "%s";
        }

        char *old = format;
        if (format == NULL)
            asprintf(&format, "%s", spec);
        else {
            asprintf(&format, "%s%s", format, spec);
            free(old);
        }

        char *param = generate_code(arg, level);
        old = params;
        if (params == NULL)
            asprintf(&params, "%s", param);
        else {
            asprintf(&params, "%s, %s", params, param);
            free(old);
        }
        free(param);
    }

    char *old = format;
    if (format == NULL)
        asprintf(&format, "\\n");
    else {
        asprintf(&format, "%s\\n", format);
        free(old);
    }

    char *result;
    if (params == NULL)
        asprintf(&result, "printf(\"%s\")", format);
    else
        asprintf(&result, "printf(\"%s\", %s)", format, params);

    free(format);
    free(params);
    return result;
}

char * generate_builtin_call(ASTNode *node, int level)
{
    if (node->builtin_kind == LIB_FUNC_PRINT)
        return generate_print_call(node, level);

    char *params = NULL;

    for (int i = 0; i < node->children->size; i++) {
        char *param = generate_code(array_list_get(node->children, i), level);
        char *old = params;
        if (params == NULL)
            asprintf(&params, "%s", param);
        else {
            asprintf(&params, "%s, %s", params, param);
            free(old);
        }
        free(param);
    }

    char *result;
    asprintf(&result, "%s(%s)", node->builtin_c_name, params == NULL ? "" : params);
    free(params);
    return result;
}

char * generate_code(ASTNode *node, int level)
{
    if(node == NULL) return NULL;

    char *result = NULL;
    char *old = NULL;


    switch (node->type) {
        case AST_NUMBER: {
            asprintf(&result, "%s", node->token->text);
            break;
        }
        case AST_STRING: {
            asprintf(&result, "\"%s\"", node->token->text);
            break;
        }
        case AST_TYPE: {
            if (node->token == NULL) break; // Type inference

            int is_str = strcmp(node->token->text, "str") == 0;
            int pointer_level = node->explicit_pointer_level + (is_str ? 1 : 0);
            char *base = is_str ? "char" : node->token->text;

            char *pointers = malloc(pointer_level + 1);
            for (int i = 0; i < pointer_level; i++)
                pointers[i] = '*';
            pointers[pointer_level] = '\0';

            if (node->is_struct)
                asprintf(&result, "struct %s", base);
            else
                asprintf(&result, "%s", base);
            if (pointer_level > 0) {
                old = result;
                asprintf(&result, "%s %s", result, pointers);
                free(old);
            }
            free(pointers);
            break;
        }
        case AST_CAST: {
            char *type = generate_code(node->left, level);
            char *expr = generate_code(node->right, level);

            asprintf(&result, "(%s) %s", type, expr);

            free(type);
            free(expr);
            break;
        }
        case AST_DEREFERENCE: {
            char *factor = generate_code(node->right, level);
            asprintf(&result, "(*%s)", factor);
            free(factor);
            break;
        }
        case AST_ADDRESS_OF: {
            char *factor = generate_code(node->right, level);
            asprintf(&result, "&%s", factor);
            free(factor);
            break;
        }
        case AST_INCREMENT: {
            char *operand = generate_code(node->left, level);

            if (node->is_prefix)
                asprintf(&result, "%s%s", node->token->text, operand);
            else
                asprintf(&result, "%s%s", operand, node->token->text);

            free(operand);
            break;
        }
        case AST_IDENTIFIER: {
            asprintf(&result, "%s", node->token->text);
            break;
        }
        case AST_VARIABLE: {
            char *type = generate_code(node->left, level);
            char *name = node->token->text;
            char *value = generate_code(node->right, level);

            char *initializer = NULL;
            if (value == NULL && node->left->pointer_level == 0 &&
                    node->left->is_struct && node->left->struct_def != NULL) {
                ASTNode *struct_def = node->left->struct_def;
                for (int i = 0; i < struct_member_count(struct_def); i++) {
                    ASTNode *field = struct_member_at(struct_def, i);
                    if (field->type != AST_FIELD || field->children == NULL ||
                            field->children->size == 0)
                        continue;

                    char *default_code = generate_code(
                            array_list_get(field->children, 0), level);
                    char *old = initializer;
                    if (initializer == NULL)
                        asprintf(&initializer, ".%s = %s",
                                field->right->token->text, default_code);
                    else
                        asprintf(&initializer, "%s, .%s = %s", initializer,
                                field->right->token->text, default_code);
                    free(old);
                    free(default_code);
                }
            }

            if (value == NULL && initializer != NULL)
                asprintf(&result, "%s %s = { %s }", type, name, initializer);
            else if (value == NULL)
                asprintf(&result, "%s %s", type, name);
            else
                asprintf(&result, "%s %s = %s", type, name, value);

            if (node->children != NULL) {
                for (int i = 0; i < node->children->size; i++) {
                    char *call = generate_code(array_list_get(node->children, i),
                            level);
                    char *old = result;
                    asprintf(&result, "%s; %s", result, call);
                    free(old);
                    free(call);
                }
            }

            free(type);
            free(value);
            free(name);
            free(initializer);
            break;
        }
        case AST_CONSTANT: {
            char *type = generate_code(node->left, level);
            char *value = generate_code(node->right, level);

            asprintf(&result, "const %s %s = %s", type, node->token->text, value);

            free(type);
            free(value);
            break;
        }
        case AST_STATEMENT: {
            char *instruction = generate_code(node->left, level);
            asprintf(&result, "%s;", instruction);
            free(instruction);
            break;
        }
        case AST_IF: {
            char *condition = generate_code(node->left, level);
            char *block = generate_code(node->right, level);

            asprintf(&result, "if (%s) %s", condition, block);

            free(condition);
            free(block);

            break;
        }
        case AST_ELSE: {
            char *right = generate_code(node->right, level);
            asprintf(&result, "else %s", right);

            free(right);

            break;
        }
        case AST_WHILE: {
            char *condition = generate_code(node->left, level);
            char *block = generate_code(node->right, level);

            asprintf(&result, "while (%s) %s", condition, block);

            free(condition);
            free(block);

            break;
        }
        case AST_DO_WHILE: {
            char *condition = generate_code(node->left, level);
            char *block = generate_code(node->right, level);

            asprintf(&result, "do %s while (%s);", block, condition);

            free(condition);
            free(block);

            break;
        }
        case AST_FOR_RANGE: {
            char *start = generate_code(array_list_get(node->children, 0), level);
            char *end = generate_code(array_list_get(node->children, 1), level);
            char *block = generate_code(node->right, level);

            asprintf(&result, "for (int it = %s; it <= %s; ++it) %s",
                    start, end, block);

            free(start);
            free(end);
            free(block);

            break;
        }
        case AST_FIELD: {
            char *type = generate_code(node->left, level);
            char *name = generate_code(node->right, level);

            asprintf(&result, "%s %s;", type, name);

            free(type);
            free(name);
            break;
        }
        case AST_STRUCT: {
            char *name = node->left->token == NULL ? "" : node->left->token->text;

            char *fields = NULL;
            char *methods = NULL;
            if (node->base_type != NULL)
                asprintf(&fields, "struct %s base;", node->base_type);
            for (int i = 0; i < struct_member_count(node); i++) {
                ASTNode *child = struct_member_at(node, i);
                char *code = generate_code(child, level);
                char **target = child->type == AST_FUNCTION ? &methods : &fields;

                if (*target == NULL)
                    asprintf(target, "%s", code);
                else {
                    char *old = *target;
                    asprintf(target, "%s %s", *target, code);
                    free(old);
                }
                free(code);
            }

            for (int i = 0; i < struct_member_count(node); i++) {
                ASTNode *initializer = struct_member_at(node, i);
                if (initializer->type != AST_FUNCTION ||
                        strcmp(initializer->token->text, "init") != 0)
                    continue;

                char *method_name = initializer->c_name;
                int owns_method_name = method_name == NULL;
                if (owns_method_name)
                    asprintf(&method_name, "%s_init", name);
                char *constructor_name = NULL;
                asprintf(&constructor_name, "nell_construct_%s_%s", name,
                        method_name);
                char *params = NULL;
                char *arguments = NULL;
                for (int p = 0; initializer->children != NULL &&
                        p < initializer->children->size; p++) {
                    ASTNode *parameter = array_list_get(initializer->children, p);
                    char *param_code = generate_code(parameter, level);
                    char *param_old = params;
                    if (params == NULL) asprintf(&params, "%s", param_code);
                    else asprintf(&params, "%s, %s", params, param_code);
                    free(param_old);
                    free(param_code);

                    char *arg_old = arguments;
                    if (arguments == NULL)
                        asprintf(&arguments, "%s", parameter->token->text);
                    else asprintf(&arguments, "%s, %s", arguments,
                            parameter->token->text);
                    free(arg_old);
                }
                char *defaults = generate_struct_default_values(node, level);
                char *call = NULL;
                if (arguments == NULL)
                    asprintf(&call, "%s(&value)", method_name);
                else
                    asprintf(&call, "%s(&value, %s)", method_name, arguments);
                char *helper = NULL;
                asprintf(&helper,
                        "struct %s %s(%s) { struct %s value = { %s }; %s; return value; }",
                        name, constructor_name,
                        params == NULL ? "void" : params, name,
                        defaults == NULL ? "0" : defaults, call);
                char *old_methods = methods;
                if (methods == NULL) asprintf(&methods, "%s", helper);
                else asprintf(&methods, "%s %s", methods, helper);
                free(old_methods);

                if (node->has_heap_constructor) {
                    char *heap_name = NULL;
                    asprintf(&heap_name, "nell_new_%s_%s", name, method_name);
                    char *heap_call = NULL;
                    if (arguments == NULL)
                        asprintf(&heap_call, "%s(value)", method_name);
                    else
                        asprintf(&heap_call, "%s(value, %s)", method_name,
                                arguments);
                    char *heap_helper = NULL;
                    asprintf(&heap_helper,
                            "struct %s * %s(%s) { struct %s * value = malloc(sizeof(struct %s)); if (value == NULL) return NULL; *value = (struct %s){ %s }; %s; return value; }",
                            name, heap_name, params == NULL ? "void" : params,
                            name, name, name, defaults == NULL ? "0" : defaults,
                            heap_call);
                    old_methods = methods;
                    asprintf(&methods, "%s %s", methods, heap_helper);
                    free(old_methods);
                    free(heap_name);
                    free(heap_call);
                    free(heap_helper);
                }
                if (owns_method_name) free(method_name);
                free(constructor_name);
                free(params);
                free(arguments);
                free(defaults);
                free(call);
                free(helper);
            }

            int has_initializer = 0;
            for (int i = 0; i < struct_member_count(node); i++) {
                ASTNode *member = struct_member_at(node, i);
                if (member->type == AST_FUNCTION &&
                        strcmp(member->token->text, "init") == 0) {
                    has_initializer = 1;
                    break;
                }
            }
            if (node->has_heap_constructor && !has_initializer) {
                char *helper = NULL;
                asprintf(&helper,
                        "struct %s * nell_new_%s_default(void) { return malloc(sizeof(struct %s)); }",
                        name, name, name);
                char *old_methods = methods;
                if (methods == NULL) asprintf(&methods, "%s", helper);
                else asprintf(&methods, "%s %s", methods, helper);
                free(old_methods);
                free(helper);
            }
            if (node->has_value_constructor && !has_initializer) {
                char *helper = NULL;
                asprintf(&helper,
                        "struct %s nell_construct_%s_default(void) { struct %s value; return value; }",
                        name, name, name);
                char *old_methods = methods;
                if (methods == NULL) asprintf(&methods, "%s", helper);
                else asprintf(&methods, "%s %s", methods, helper);
                free(old_methods);
                free(helper);
            }

            if (methods == NULL)
                asprintf(&result, "struct %s { %s };",
                         name, fields == NULL ? "" : fields);
            else
                asprintf(&result, "struct %s { %s }; %s",
                         name, fields == NULL ? "" : fields, methods);

            free(name);
            free(fields);
            free(methods);

            break;
        }
        case AST_TYPEDEF: {
            char *left = generate_code(node->left, level);
            char *right = generate_code(node->right, level);

            asprintf(&result, "typedef %s %s", left, right);

            free(left);
            free(right);
            break;
        }
        case AST_MEMBER: {
            char *base = generate_code(node->left, level);
            char *member = generate_code(node->right, level);
            char *sep = node->auto_arrow ? "->" : node->token->text;

            if (node->base_member != NULL)
                asprintf(&result, "%s%s%s.%s", base, sep,
                        node->base_member, member);
            else
                asprintf(&result, "%s%s%s", base, sep, member);

            free(base);
            free(member);

            break;
        }
        case AST_BLOCK: {
            for (int i = 0; i < node->children->size; i++) {
                char *statement =
                    generate_code(array_list_get(node->children, i), level+1);
                if (statement == NULL || statement[0] == '\0') {
                    free(statement);
                    continue;
                }
                if (((ASTNode *)array_list_get(node->children, i))->type == AST_METHOD_CALL) {
                    char *old_statement = statement;
                    asprintf(&statement, "%s;", statement);
                    free(old_statement);
                }
                if (result == NULL)
                    asprintf(&result, "%s", statement);
                else {
                    old = result;
                    asprintf(&result, "%s %s", result, statement);
                    free(old);
                }

                free(statement);
            }

            if (result == NULL) asprintf(&result, "");

            if (level > 0) {
                if (node->children->size == 0) {
                    asprintf(&result, "{ }");
                    break;
                }

                old = result;
                asprintf(&result, "{ %s }", result);
                free(old);
            }
            break;
        }
        case AST_GROUP: {
            char *expr = generate_code(node->left, level);

            asprintf(&result, "(%s)", expr);

            free(expr);
            break;
        }
        case AST_EXPRESSION: {
            result = generate_code(node->left, level);
            if (node->token != NULL) {
                if (node->right == NULL) {
                    if (node->c_name != NULL) {
                        asprintf(&result, "%s(%s)", node->c_name, result);
                    } else {
                        asprintf(&result, "%s%s", node->token->text, result);
                    }
                    break;
                }
                char *right = generate_code(node->right, level);
                if (node->c_name != NULL) {
                    char *call = NULL;
                    asprintf(&call, "%s(%s, %s)", node->c_name, result, right);
                    free(result);
                    free(right);
                    result = call;
                    break;
                }
                asprintf(&result, "%s %s %s", result, node->token->text, right);
                free(right);
            }
            break;
        }
        case AST_ASSIGNMENT: {
            char *left = generate_code(node->left, level);
            char *right = generate_code(node->right, level);

            asprintf(&result, "%s %s %s", left, node->token->text, right);
            free(left);
            free(right);
            break;
        }
        case AST_PARAMETER: {
            char *type = generate_code(node->left, level);
            asprintf(&result, "%s %s", type, node->token->text);
            free(type);
            break;
        }
        case AST_FUNCTION: {
            char *type = generate_code(node->left, level);
            char *params = NULL;

            if (node->method_owner != NULL)
                asprintf(&params, "struct %s * self", node->method_owner);

            for (int i = 0; i < node->children->size; i++) {
                char *param = generate_code(array_list_get(node->children, i), level);
                old = params;
                if (params == NULL)
                    asprintf(&params, "%s", param);
                else
                    asprintf(&params, "%s, %s", params, param);
                free(param);
                free(old);
            }

            char *block = generate_code(node->right, level);

            char *name = node->c_name != NULL ? node->c_name : node->token->text;
            if (node->method_owner != NULL && node->c_name == NULL)
                asprintf(&name, "%s_%s", node->method_owner, node->token->text);

            asprintf(&result, "%s %s(%s) %s", type, name,
                    params == NULL ? "" : params, block);

            if (node->method_owner != NULL && node->c_name == NULL)
                free(name);
            free(type);
            free(params);
            free(block);

            break;
        }

        case AST_METHOD_CALL: {
            if (node->is_builtin) {
                result = generate_builtin_call(node, level);
                break;
            }

            char *receiver = generate_code(node->left, level);
            if (node->base_member != NULL) {
                char *converted = NULL;
                asprintf(&converted, "(%s%s%s)", receiver,
                        node->left->pointer_level > 0 ? "->" : ".",
                        node->base_member);
                free(receiver);
                receiver = converted;
            }
            char *params = NULL;

            if (node->take_address) {
                char *addr = NULL;
                asprintf(&addr, "&%s", receiver);
                free(receiver);
                receiver = addr;
            }

            for (int i = 0; i < node->children->size; i++) {
                char *param = generate_code(array_list_get(node->children, i), level);
                old = params;
                if (params == NULL)
                    asprintf(&params, "%s", param);
                else
                    asprintf(&params, "%s, %s", params, param);
                free(param);
                free(old);
            }

            char *name = node->c_name;
            if (name == NULL)
                asprintf(&name, "%s_%s", node->method_owner,
                        node->right->token->text);

            if (params == NULL)
                asprintf(&result, "%s(%s)", name, receiver);
            else
                asprintf(&result, "%s(%s, %s)", name, receiver, params);

            if (node->c_name == NULL) free(name);
            free(receiver);
            free(params);

            break;
        }
        case AST_ARGUMENT: {
            char *code = generate_code(node->right, level);
            if (node->right->base_member != NULL) {
                char *converted = NULL;
                char *separator = node->right->pointer_level > 0 ? "->" : ".";
                asprintf(&converted, "(%s%s%s)", code, separator,
                        node->right->base_member);
                result = converted;
            } else {
                asprintf(&result, "%s", code);
            }
            free(code);
            break;
        }
        case AST_CALL: {
            if (node->is_constructor && node->c_name == NULL) {
                char *defaults = generate_struct_default_values(
                        node->struct_def, level);
                asprintf(&result, "((struct %s){ %s })", node->resolved_type,
                        defaults == NULL ? "0" : defaults);
                free(defaults);
                break;
            }
            if (node->is_builtin) {
                result = generate_builtin_call(node, level);
                break;
            }

            char *params = NULL;
            for (int i = 0; i < node->children->size; i++) {
                char *param = generate_code(array_list_get(node->children, i), level);
                old = params;
                if (params == NULL)
                    asprintf(&params, "%s", param);
                else
                    asprintf(&params, "%s, %s", params, param);
                free(param);
                free(old);
            }

            asprintf(&result, "%s(%s)",
                    node->c_name != NULL ? node->c_name : node->token->text,
                    params == NULL ? "" : params);
            break;
        }
        case AST_NEW: {
            result = generate_code(node->left, level);
            break;
        }
        case AST_BREAK: {
            asprintf(&result, "break");
            break;
        }
        case AST_CONTINUE: {
            asprintf(&result, "continue");
            break;
        }
        case AST_RETURN: {
            char *expression = generate_code(node->right, level);
            asprintf(&result, "return %s", expression);
            free(expression);
            break;
        }

        case AST_EMPTY: {
            asprintf(&result, "");
            break;
        }
        case AST_IMPORT: {
            if (node->left != NULL) {
                result = generate_code(node->left, 0);
            } else {
                asprintf(&result, "");
            }
            break;
        }
        case AST_EXTENSION: {
            asprintf(&result, "");
            break;
        }
        case AST_NAMED_BLOCK: {
            NellNamedCodegen callback = nell_named_block_codegen(node->token->text);
            char *body = callback == NULL ? strdup("") :
                    callback(node, level, nell_translator_api());
            if (node->is_named_function_body) {
                asprintf(&result, "{ %s }", body);
                free(body);
            } else {
                result = body;
            }
            break;
        }
        default: {
            printf("NOT IMPLEMENTED TRANSLATION.\n");
        }
    }

    if (result != NULL && node->auto_cast_type != NULL) {
        old = result;
        asprintf(&result, "(%s) %s", node->auto_cast_type, old);
        free(old);
    }

    return result;
}

int verbose = 0;

static void collect_includes(ASTNode *block, char **includes)
{
    if (block == NULL || block->type != AST_BLOCK) return;

    for (int i = 0; i < block->children->size; i++) {
        ASTNode *child = array_list_get(block->children, i);
        if (child->type != AST_IMPORT) continue;

        LibModule *module = libs_find_module(child->token->text);

        if (module != NULL) {
            if (module->include == NULL) continue;

            char *include_line = NULL;
            asprintf(&include_line, "#include <%s>\n", module->include);

            if (*includes != NULL && strstr(*includes, include_line) != NULL) {
                free(include_line);
                continue;
            }

            char *old = *includes;
            if (*includes == NULL)
                asprintf(includes, "%s", include_line);
            else
                asprintf(includes, "%s%s", *includes, include_line);
            free(old);
            free(include_line);
            continue;
        }

        collect_includes(child->left, includes);
    }
}

static int ast_contains_new(ASTNode *node)
{
    if (node == NULL) return 0;
    if (node->type == AST_NEW) return 1;
    if (ast_contains_new(node->left) || ast_contains_new(node->right)) return 1;
    for (int i = 0; node->children != NULL && i < node->children->size; i++)
        if (ast_contains_new(array_list_get(node->children, i))) return 1;
    for (int i = 0; node->extensions != NULL && i < node->extensions->size; i++)
        if (ast_contains_new(*(ASTNode **)array_list_get(node->extensions, i)))
            return 1;
    return 0;
}

int main(int argc, char *argv[])
{
    if (argc < 2) {
        printf("./transpiler file.nell");
        return 1;
    }

    for (int i = 1 ; i < argc; i++) {
        if(strcmp(argv[i], "--verbose") == 0) verbose = 1;
    }

    char *source = read_all_file(argv[1]);

    if (source == NULL) return 1;

    nell_named_blocks_init();
    nell_named_blocks_set_compiler(argv[0]);
    if (!nell_named_blocks_prepare_source(source, "transpiler")) return 1;

    ArrayList *tokens = tokenize(source);

    if (verbose) {
        token_list_show(tokens);
        printf("\n");
    }

    ASTNode *ast = parse(tokens, source, argv[1]);

    if (verbose) {
        show_ast_node(ast, 0);
        printf("\n");
    }

    sema_analize(argv[1], source, ast);
    
    char *code = generate_code(ast, 0);

    char *includes = NULL;
    collect_includes(ast, &includes);

    if (ast_contains_new(ast) &&
            (includes == NULL || strstr(includes, "#include <stdlib.h>") == NULL)) {
        char *old_includes = includes;
        if (includes == NULL) asprintf(&includes, "#include <stdlib.h>\n");
        else asprintf(&includes, "%s#include <stdlib.h>\n", includes);
        free(old_includes);
    }

    if (includes != NULL) {
        char *full_code = NULL;
        asprintf(&full_code, "%s\n%s", includes, code);
        free(code);
        free(includes);
        code = full_code;
    }

    printf("\n");

    if (verbose) {
        printf("source:\n%s\n", source);
        printf("Ccode:\n%s\n", code);
    }

    write_file("out.c", code);

    return 0;
}

/*
 * Switch case
 * Strings
 * Char
 * Include
 * Struct
 * Enum
 * Arrays
 * Typedef
 * Break
 */

#define LANGB_IMPLEMENTATION
#include "langb.h"
