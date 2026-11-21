#include "sema.h"
#include "langb.h"
#include "lexer.h"
#include "parser.h"
#include "libs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

char * read_all_file(char *path);

int sema_is_void_pointer(ASTNode *node)
{
    return node->pointer_level > 0 && node->resolved_type != NULL &&
           strcmp(node->resolved_type, "void") == 0;
}

int sema_is_pointer(ASTNode *node)
{
    return node->pointer_level > 0 ||
           (node->resolved_type != NULL && strcmp(node->resolved_type, "str") == 0);
}

char * sema_cast_type(char *type_name, int pointer_level, int is_struct)
{
    char *base;
    if (type_name == NULL) {
        base = strdup("void");
    } else if (strcmp(type_name, "str") == 0) {
        base = strdup("char");
    } else if (is_struct) {
        asprintf(&base, "struct %s", type_name);
    } else {
        base = strdup(type_name);
    }

    int stars = pointer_level;
    if (type_name != NULL && strcmp(type_name, "str") == 0) stars++;

    char *result;
    if (stars == 0) {
        asprintf(&result, "%s", base);
    } else {
        asprintf(&result, "%s ", base);
        for (int i = 0; i < stars; i++) {
            char *old = result;
            asprintf(&result, "%s*", result);
            free(old);
        }
    }

    free(base);
    return result;
}

char * sema_type_to_c(ASTNode *type)
{
    return sema_cast_type(type->resolved_type, type->pointer_level, type->is_struct);
}

char * sema_node_to_c(SemanticAnalyzer *sema, ASTNode *node)
{
    int is_struct = node->is_struct;
    if (!is_struct && node->resolved_type != NULL) {
        Symbol *sym = sema_lookup(sema, node->resolved_type);
        is_struct = sym != NULL && sym->kind == SK_STRUCT;
    }

    return sema_cast_type(node->resolved_type, node->pointer_level, is_struct);
}

ASTNode * sema_lvalue_root(ASTNode *node)
{
    while (node != NULL && node->type == AST_GROUP) node = node->left;
    return node;
}

int sema_is_lvalue(SemanticAnalyzer *sema, ASTNode *node)
{
    if (node == NULL) return 0;

    if (node->type == AST_GROUP)
        return sema_is_lvalue(sema, node->left);

    if (node->type == AST_IDENTIFIER) {
        Symbol *symbol = sema_lookup(sema, node->token->text);
        return symbol != NULL && symbol->kind == SK_VARIABLE;
    }

    return node->type == AST_MEMBER || node->type == AST_DEREFERENCE;
}

int sema_is_imported(SemanticAnalyzer *sema, char *module)
{
    if (sema->imports == NULL) return 0;

    for (int i = 0; i < sema->imports->size; i++) {
        ImportEntry *entry = array_list_get(sema->imports, i);
        if (strcmp(entry->module, module) == 0) return 1;
    }

    return 0;
}

static int sema_path_is_imported(SemanticAnalyzer *sema, char *path)
{
    for (int i = 0; sema->imports != NULL && i < sema->imports->size; i++) {
        ImportEntry *entry = array_list_get(sema->imports, i);
        if (entry->path != NULL && strcmp(entry->path, path) == 0) return 1;
    }
    return 0;
}

ImportEntry * sema_find_import_by_qualifier(SemanticAnalyzer *sema, char *name)
{
    if (sema->imports == NULL) return NULL;

    for (int i = 0; i < sema->imports->size; i++) {
        ImportEntry *entry = array_list_get(sema->imports, i);
        char *qualifier = entry->alias != NULL ? entry->alias : entry->module;
        if (strcmp(qualifier, name) == 0) return entry;
    }

    return NULL;
}

static Symbol * sema_lookup_in_scope(SemanticAnalyzer *sema,
        SymbolTable *scope, char *name)
{
    (void)sema;
    if (scope == NULL) return NULL;
    Symbol *symbol = scope->buckets[hash(name)];
    while (symbol != NULL) {
        if (strcmp(symbol->name, name) == 0) return symbol;
        symbol = symbol->next;
    }
    return NULL;
}

static Symbol * sema_lookup_imported_file_function(SemanticAnalyzer *sema,
        char *name, ImportEntry *only_import, int *ambiguous)
{
    Symbol *found = NULL;
    *ambiguous = 0;
    for (int i = 0; sema->imports != NULL && i < sema->imports->size; i++) {
        ImportEntry *entry = array_list_get(sema->imports, i);
        if (entry->path == NULL || entry->scope == NULL) continue;
        if (only_import != NULL && entry != only_import) continue;
        Symbol *symbol = sema_lookup_in_scope(sema, entry->scope, name);
        if (symbol == NULL || symbol->kind != SK_FUNCTION) continue;
        if (found != NULL && found != symbol) {
            *ambiguous = 1;
            return NULL;
        }
        found = symbol;
    }
    return found;
}

LibFunction * sema_lookup_imported_function(SemanticAnalyzer *sema, char *name,
        char *qualifier)
{
    if (sema->imports == NULL) return NULL;

    for (int i = 0; i < sema->imports->size; i++) {
        ImportEntry *entry = array_list_get(sema->imports, i);

        if (qualifier != NULL) {
            char *q = entry->alias != NULL ? entry->alias : entry->module;
            if (strcmp(q, qualifier) != 0) continue;
        } else if (entry->alias != NULL) {
            continue; // com alias, só por nome qualificado
        }

        LibFunction *fn = libs_find_function(libs_find_module(entry->module), name);
        if (fn != NULL) return fn;
    }

    return NULL;
}

void sema_process_import(SemanticAnalyzer *sema, ASTNode *node)
{
    char *module_name = node->token->text;
    LibModule *module = libs_find_module(module_name);

    if (module != NULL) {
        if (sema_is_imported(sema, module_name)) return;

        ImportEntry entry;
        entry.module = strdup(module->name);
        entry.alias = node->right != NULL ? strdup(node->right->token->text) : NULL;
        entry.ast = NULL;
        entry.path = NULL;
        entry.scope = NULL;
        array_list_add(sema->imports, &entry);

        for (int i = 0; i < module->type_count; i++) {
            LibType *type = &module->types[i];
            if (sema_lookup(sema, type->name) == NULL)
                sema_define(sema, type->name, SK_BUILTIN, type->name, 0, node->token);
        }
        return;
    }

    char *path = NULL;
    char *current_dir = sema->file_name;
    if (current_dir != NULL) {
        char *slash = strrchr(current_dir, '/');
        if (slash != NULL) {
            size_t dir_len = slash - current_dir + 1;
            path = malloc(dir_len + strlen(module_name) + 1);
            memcpy(path, current_dir, dir_len);
            strcpy(path + dir_len, module_name);
        }
    }

    if (path == NULL) {
        path = strdup(module_name);
    }

    char *canonical_path = realpath(path, NULL);
    if (canonical_path != NULL) {
        free(path);
        path = canonical_path;
    }

    // The root file is already being emitted by the compiler. Stopping here
    // also closes cycles that return to the root through a different spelling.
    if (sema->root_file_name != NULL && strcmp(path, sema->root_file_name) == 0)
        return;
    if (sema_path_is_imported(sema, path)) {
        ImportEntry alias_entry = {0};
        alias_entry.module = strdup(module_name);
        alias_entry.alias = node->right != NULL ? strdup(node->right->token->text) : NULL;
        alias_entry.path = strdup(path);
        for (int i = 0; i < sema->imports->size; i++) {
            ImportEntry *existing = array_list_get(sema->imports, i);
            if (existing->path != NULL && strcmp(existing->path, path) == 0) {
                alias_entry.scope = existing->scope;
                break;
            }
        }
        array_list_add(sema->imports, &alias_entry);
        return;
    }

    char *source = read_all_file(path);
    if (source == NULL) {
        ImportEntry entry;
        entry.module = strdup(module_name);
        entry.alias = node->right != NULL ? strdup(node->right->token->text) : NULL;
        entry.ast = NULL;
        entry.path = path;
        entry.scope = NULL;
        array_list_add(sema->imports, &entry);

        char *msg = NULL;
        asprintf(&msg, "Unknown module '%s'", module_name);
        sema_report_error(sema, node->token, msg);
        free(msg);
        return;
    }

    ArrayList *tokens = tokenize(source);
    ASTNode *ast = parse(tokens, source, path);

    ImportEntry entry;
    entry.module = strdup(module_name);
    entry.alias = node->right != NULL ? strdup(node->right->token->text) : NULL;
    entry.ast = ast;
    entry.path = path;
    entry.scope = NULL;
    array_list_add(sema->imports, &entry);

    node->left = ast;

    if (ast != NULL && ast->type == AST_BLOCK) {
        char *old_file = sema->file_name;
        char *old_source = sema->source;
        SymbolTable *old_scope = sema->current_scope;
        sema->current_scope = sema->global_scope;
        char *scope_name = NULL;
        asprintf(&scope_name, "module:%s", path);
        sema_scope_push(sema, scope_name);
        free(scope_name);
        entry.scope = sema->current_scope;
        // array_list stores entries by value, so update the stored copy too.
        ImportEntry *stored_entry = array_list_get(sema->imports,
                sema->imports->size - 1);
        stored_entry->scope = sema->current_scope;

        unsigned int module_id = (unsigned int)sema->imports->size;
        for (int i = 0; i < ast->children->size; i++) {
            ASTNode *child = array_list_get(ast->children, i);
            if (child->type == AST_FUNCTION && child->method_owner == NULL) {
                asprintf(&child->c_name, "nell_module_%u_%s", module_id,
                        child->token->text);
                child->base_c_name = child->c_name;
            }
        }

        sema->file_name = path;
        sema->source = source;

        for (int i = 0; i < ast->children->size; i++) {
            ASTNode *child = array_list_get(ast->children, i);
            sema_analize_node(sema, child);
        }

        sema->file_name = old_file;
        sema->source = old_source;
        sema->current_scope = old_scope;
    }
}

int sema_arg_accepts(char *param_type, ASTNode *arg)
{
    if (param_type == NULL) return 1;

    if (strcmp(param_type, "float") == 0)
        return arg->resolved_type != NULL &&
               (strcmp(arg->resolved_type, "float") == 0 ||
                strcmp(arg->resolved_type, "int") == 0);

    if (strcmp(param_type, "int") == 0)
        return arg->resolved_type != NULL &&
               strcmp(arg->resolved_type, "int") == 0;

    if (strcmp(param_type, "void*") == 0)
        return sema_is_pointer(arg);
    
    return arg->resolved_type != NULL && strcmp(param_type, arg->resolved_type) == 0;
}

ASTNode * sema_clone_ast(ASTNode *node)
{
    if (node == NULL) return NULL;

    ASTNode *copy = malloc(sizeof(ASTNode));
    memcpy(copy, node, sizeof(ASTNode));

    copy->left = sema_clone_ast(node->left);
    copy->right = sema_clone_ast(node->right);

    if (node->children != NULL) {
        copy->children = array_list_create(sizeof(ASTNode),
                node->children->size > 0 ? node->children->size : 1);
        for (int i = 0; i < node->children->size; i++) {
            ASTNode *child = array_list_get(node->children, i);
            array_list_add(copy->children, sema_clone_ast(child));
        }
    }

    return copy;
}

int sema_value_accepts_type(ASTNode *type, ASTNode *value)
{
    if (type == NULL || value == NULL) return 0;
    if (type->resolved_type == NULL || value->resolved_type == NULL) return 0;

    if (type->pointer_level == value->pointer_level &&
            strcmp(type->resolved_type, value->resolved_type) == 0)
        return 1;

    if (type->pointer_level == 0 && value->pointer_level == 0 &&
            strcmp(type->resolved_type, "float") == 0 &&
            strcmp(value->resolved_type, "int") == 0)
        return 1;

    return 0;
}

int sema_is_constant_value(ASTNode *node)
{
    if (node == NULL) return 0;

    if (node->type == AST_NUMBER || node->type == AST_STRING) return 1;

    if (node->type == AST_GROUP)
        return sema_is_constant_value(node->left);

    if (node->type == AST_EXPRESSION)
        return sema_is_constant_value(node->left) &&
               sema_is_constant_value(node->right);

    if (node->type == AST_CAST)
        return node->left != NULL && sema_is_constant_value(node->right);

    return 0;
}

int sema_check_default_value(SemanticAnalyzer *sema, ASTNode *parameter)
{
    if (!sema_is_constant_value(parameter->right)) {
        sema_report_error(sema, parameter->right->token,
                "Default value must be constant");
        return 0;
    }

    if (!sema_analize_node(sema, parameter->right)) return 0;

    if (!sema_value_accepts_type(parameter->left, parameter->right)) {
        char *msg = NULL;
        asprintf(&msg, "Incompatible default value for parameter '%s'",
                parameter->token->text);
        sema_report_error(sema, parameter->right->token, msg);
        free(msg);
        return 0;
    }

    return 1;
}

int sema_fill_default_arguments(SemanticAnalyzer *sema, ASTNode *call,
        ASTNode *function, Token *token)
{
    int provided = call->children == NULL ? 0 : call->children->size;
    int expected = function->children == NULL ? 0 : function->children->size;

    if (provided > expected) {
        char *msg = NULL;
        asprintf(&msg, "Too many arguments to '%s'", token->text);
        sema_report_error(sema, token, msg);
        free(msg);
        return 0;
    }

    if (call->children == NULL)
        call->children = array_list_create(sizeof(ASTNode),
                expected > 0 ? expected : 1);

    for (int i = provided; i < expected; i++) {
        ASTNode *parameter = array_list_get(function->children, i);

        if (parameter == NULL || parameter->right == NULL) {
            char *msg = NULL;
            asprintf(&msg, "Too few arguments to '%s'", token->text);
            sema_report_error(sema, token, msg);
            free(msg);
            return 0;
        }

        ASTNode *argument = calloc(1, sizeof(ASTNode));
        argument->type = AST_ARGUMENT;
        argument->token = parameter->token;
        argument->right = sema_clone_ast(parameter->right);
        array_list_add(call->children, argument);
    }

    return 1;
}

Symbol * sema_lookup_member(SymbolTable *scope, char *name);

ASTNode * sema_new_identifier(char *text, Token *like)
{
    ASTNode *node = calloc(1, sizeof(ASTNode));
    node->type = AST_IDENTIFIER;

    Token *token = malloc(sizeof(Token));
    token->type = TOKEN_IDENTIFIER;
    token->text = strdup(text);
    token->line = like != NULL ? like->line : 1;
    token->column = like != NULL ? like->column : 1;
    node->token = token;

    return node;
}

ASTNode * sema_new_method_call(char *receiver, char *method, Token *like)
{
    ASTNode *call = calloc(1, sizeof(ASTNode));
    call->type = AST_METHOD_CALL;
    call->left = sema_new_identifier(receiver, like);
    call->right = sema_new_identifier(method, like);

    Token *dot = malloc(sizeof(Token));
    dot->type = TOKEN_DOT;
    dot->text = strdup(".");
    dot->line = like != NULL ? like->line : 1;
    dot->column = like != NULL ? like->column : 1;
    call->token = dot;

    call->children = array_list_create(sizeof(ASTNode), 1);
    return call;
}

Symbol * sema_find_struct_method(SemanticAnalyzer *sema, char *struct_name,
        char *method_name)
{
    Symbol *struct_sym = sema_lookup(sema, struct_name);
    if (struct_sym == NULL || struct_sym->kind != SK_STRUCT ||
            struct_sym->nested_scope == NULL)
        return NULL;

    return sema_lookup_member(struct_sym->nested_scope, method_name);
}

int sema_add_auto_method_call(SemanticAnalyzer *sema, ASTNode *owner,
        char *receiver, char *method, Token *like)
{
    ASTNode *call = sema_new_method_call(receiver, method, like);
    if (!sema_analize_node(sema, call)) return 0;

    if (owner->children == NULL)
        owner->children = array_list_create(sizeof(ASTNode), 1);
    array_list_add(owner->children, call);
    return 1;
}

int sema_is_printable(ASTNode *arg)
{
    if (arg->pointer_level > 0 || arg->resolved_type == NULL) return 0;

    return strcmp(arg->resolved_type, "int") == 0 ||
           strcmp(arg->resolved_type, "float") == 0 ||
           strcmp(arg->resolved_type, "char") == 0 ||
           strcmp(arg->resolved_type, "str") == 0;
}

Token * sema_call_token(ASTNode *node)
{
    if (node->type == AST_METHOD_CALL && node->right != NULL)
        return node->right->token;

    return node->token;
}

int sema_check_builtin_call(SemanticAnalyzer *sema, ASTNode *node, LibFunction *fn)
{
    int count = node->children->size;
    Token *token = sema_call_token(node);

    if (fn->max_args != -1 && count > fn->max_args) {
        char *msg = NULL;
        asprintf(&msg, "Too many arguments to '%s'", fn->name);
        sema_report_error(sema, token, msg);
        free(msg);
        return 0;
    }

    if (count < fn->min_args) {
        char *msg = NULL;
        asprintf(&msg, "Too few arguments to '%s'", fn->name);
        sema_report_error(sema, token, msg);
        free(msg);
        return 0;
    }

    for (int i = 0; i < count; i++) {
        ASTNode *arg = array_list_get(node->children, i);
        ASTNode *expr = arg->right;

        if (fn->kind == LIB_FUNC_PRINT) {
            if (!sema_is_printable(expr)) {
                char *msg = NULL;
                asprintf(&msg, "Cannot print value of type '%s'",
                        expr->resolved_type == NULL ? "unknown" : expr->resolved_type);
                sema_report_error(sema, expr->token, msg);
                free(msg);
                return 0;
            }
            continue;
        }

        if (i < MAX_LIB_PARAMS && !sema_arg_accepts(fn->param_types[i], expr)) {
            char *msg = NULL;
            asprintf(&msg, "Incompatible argument type for '%s'", fn->name);
            sema_report_error(sema, expr->token, msg);
            free(msg);
            return 0;
        }
    }

    node->is_builtin = 1;
    node->builtin_c_name = fn->c_name;
    node->builtin_kind = fn->kind;
    node->resolved_type = fn->return_type;
    node->pointer_level = fn->return_pointer_level;

    return 1;
}

Symbol * sema_lookup_member(SymbolTable *scope, char *name)
{
    if (scope == NULL) return NULL;
    unsigned int h = hash(name);
    for (Symbol *s = scope->buckets[h]; s != NULL; s = s->next)
        if (strcmp(s->name, name) == 0) return s;
    return NULL;
}

static Symbol *sema_struct_base(SemanticAnalyzer *sema, Symbol *type)
{
    if (type == NULL || type->base_type == NULL) return NULL;
    Symbol *base = sema_lookup(sema, type->base_type);
    return base != NULL && base->kind == SK_STRUCT ? base : NULL;
}

static Symbol *sema_lookup_inherited_member(SemanticAnalyzer *sema, Symbol *type,
        char *name, char **path)
{
    if (path != NULL) *path = NULL;
    Symbol *member = sema_lookup_member(type == NULL ? NULL : type->nested_scope,
            name);
    if (member != NULL) return member;
    Symbol *base = sema_struct_base(sema, type);
    if (base == NULL) return NULL;
    char *inner_path = NULL;
    member = sema_lookup_inherited_member(sema, base, name, &inner_path);
    if (member != NULL && path != NULL) {
        if (inner_path == NULL) asprintf(path, "base");
        else asprintf(path, "base.%s", inner_path);
    }
    free(inner_path);
    return member;
}

static int sema_inheritance_distance(SemanticAnalyzer *sema, char *derived,
        char *base, char **path)
{
    if (path != NULL) *path = NULL;
    Symbol *type = sema_lookup(sema, derived);
    char *parts = NULL;
    int distance = 0;
    while (type != NULL && type->kind == SK_STRUCT && type->base_type != NULL) {
        distance++;
        if (parts == NULL) asprintf(&parts, "base");
        else {
            char *next = NULL;
            asprintf(&next, "%s.base", parts);
            free(parts);
            parts = next;
        }
        if (strcmp(type->base_type, base) == 0) {
            if (path != NULL) *path = parts;
            else free(parts);
            return distance;
        }
        type = sema_lookup(sema, type->base_type);
    }
    free(parts);
    return 0;
}

static int sema_is_derived_from(SemanticAnalyzer *sema, char *derived,
        char *base, char **path)
{
    return sema_inheritance_distance(sema, derived, base, path) > 0;
}

static int sema_function_signatures_equal(ASTNode *a, ASTNode *b)
{
    int a_count = a->children == NULL ? 0 : a->children->size;
    int b_count = b->children == NULL ? 0 : b->children->size;
    if (a_count != b_count) return 0;
    for (int i = 0; i < a_count; i++) {
        ASTNode *a_param = array_list_get(a->children, i);
        ASTNode *b_param = array_list_get(b->children, i);
        if (a_param->left->pointer_level != b_param->left->pointer_level ||
                strcmp(a_param->left->resolved_type,
                    b_param->left->resolved_type) != 0)
            return 0;
    }
    return 1;
}

static void sema_refresh_overload_names(Symbol *group)
{
    int count = 0;
    for (Symbol *item = group; item != NULL; item = item->overload_next)
        count++;
    if (count < 2) return;

    int index = count;
    for (Symbol *item = group; item != NULL; item = item->overload_next) {
        ASTNode *function = item->function_node;
        if (function == NULL) continue;
        index--;
        if (function->base_c_name == NULL) {
            if (function->method_owner != NULL)
                asprintf(&function->base_c_name, "%s_%s",
                        function->method_owner, function->token->text);
            else
                function->base_c_name = function->token->text;
        }
        asprintf(&function->c_name, "%s_overload_%d",
                function->base_c_name, index + 1);
    }
}

static int sema_overload_candidate_score(SemanticAnalyzer *sema,
        ASTNode *function, ASTNode *call)
{
    int provided = call->children == NULL ? 0 : call->children->size;
    int expected = function->children == NULL ? 0 : function->children->size;
    if (provided > expected) return -1;

    int score = 0;
    for (int i = 0; i < expected; i++) {
        ASTNode *parameter = array_list_get(function->children, i);
        if (i >= provided) {
            if (parameter->right == NULL) return -1;
            continue;
        }
        ASTNode *argument = array_list_get(call->children, i);
        ASTNode *value = argument->right;
        ASTNode *type = parameter->left;
        if (value->resolved_type == NULL || type->resolved_type == NULL)
            return -1;
        if (strcmp(value->resolved_type, type->resolved_type) == 0 &&
                value->pointer_level == type->pointer_level)
            continue;
        if (type->pointer_level == 0 && value->pointer_level == 0 &&
                strcmp(type->resolved_type, "float") == 0 &&
                strcmp(value->resolved_type, "int") == 0) {
            score++;
            continue;
        }
        if (value->pointer_level == type->pointer_level) {
            int distance = sema_inheritance_distance(sema,
                    value->resolved_type, type->resolved_type, NULL);
            if (distance > 0) {
                score += distance;
                continue;
            }
        }
        return -1;
    }
    return score;
}

static Symbol * sema_select_overload(SemanticAnalyzer *sema, Symbol *group,
        ASTNode *call, Token *token)
{
    Symbol *best = NULL;
    int best_score = 0x7fffffff;
    int ambiguous = 0;
    for (Symbol *candidate = group; candidate != NULL;
            candidate = candidate->overload_next) {
        if (candidate->function_node == NULL) continue;
        int score = sema_overload_candidate_score(sema,
                candidate->function_node, call);
        if (score < 0) continue;
        if (score < best_score) {
            best = candidate;
            best_score = score;
            ambiguous = 0;
        } else if (score == best_score) {
            ambiguous = 1;
        }
    }
    if (best == NULL && group != NULL && group->overload_next == NULL &&
            group->function_node != NULL &&
            sema_fill_default_arguments(sema, call, group->function_node,
                token)) {
        best = group;
        best_score = sema_overload_candidate_score(sema,
                group->function_node, call);
        if (best_score < 0) best = NULL;
    }
    if (ambiguous || best == NULL) {
        char *msg = NULL;
        asprintf(&msg, ambiguous ? "Ambiguous overload for '%s'" :
                "No matching overload for '%s'", token->text);
        sema_report_error(sema, token, msg);
        free(msg);
        return NULL;
    }
    if (best->function_node != NULL) {
        int count = call->children == NULL ? 0 : call->children->size;
        int params = best->function_node->children == NULL ? 0 :
                best->function_node->children->size;
        for (int i = 0; i < count && i < params; i++) {
            ASTNode *arg = array_list_get(call->children, i);
            ASTNode *param = array_list_get(best->function_node->children, i);
            char *path = NULL;
            if (arg->right->resolved_type != NULL &&
                    param->left->resolved_type != NULL &&
                    arg->right->pointer_level == param->left->pointer_level &&
                    sema_is_derived_from(sema, arg->right->resolved_type,
                        param->left->resolved_type, &path))
                arg->right->base_member = path;
        }
    }
    return best;
}

static char * sema_operator_symbol_name(Token *token)
{
    switch (token->type) {
        case TOKEN_PLUS: return "__operator_add";
        case TOKEN_MINUS: return "__operator_sub";
        case TOKEN_STAR: return "__operator_mul";
        case TOKEN_SLASH: return "__operator_div";
        case TOKEN_EQUALS: return "__operator_eq";
        default: return NULL;
    }
}

static char * sema_unary_operator_symbol_name(Token *token)
{
    if (token->type == TOKEN_MINUS) return "__operator_negate";
    if (token->type == TOKEN_PLUS) return "__operator_positive";
    if (token->type == TOKEN_BANG) return "__operator_not";
    return NULL;
}

int resolve_pointer_level(SemanticAnalyzer *sema, ASTNode *node) {
    if (node->type == AST_IDENTIFIER) {
        Symbol *sym = sema_lookup(sema, node->token->text);
        return sym ? sym->pointer_level : 0;
    }
    if (node->type == AST_MEMBER) {
        Symbol *struct_sym = sema_lookup(sema, node->left->resolved_type);
        if (struct_sym == NULL || struct_sym->nested_scope == NULL) return 0;
        Symbol *field = sema_lookup_inherited_member(sema, struct_sym,
                node->right->token->text, NULL);
        return field ? field->pointer_level : 0;
    }
    return 0;
}

Symbol * sema_check_type(SemanticAnalyzer *sema, Token *token)
{
    Symbol *symbol = sema_lookup(sema, token->text);

    if (symbol == NULL) {
        Symbol *imported = NULL;
        for (int i = 0; sema->imports != NULL && i < sema->imports->size; i++) {
            ImportEntry *entry = array_list_get(sema->imports, i);
            if (entry->path == NULL || entry->scope == NULL) continue;
            Symbol *candidate = sema_lookup_member(entry->scope, token->text);
            if (candidate == NULL || (candidate->kind != SK_STRUCT &&
                        candidate->kind != SK_TYPEDEF)) continue;
            if (imported != NULL && imported != candidate) {
                char *msg = NULL;
                asprintf(&msg, "Ambiguous imported type '%s'; use an import alias",
                        token->text);
                sema_report_error(sema, token, msg);
                free(msg);
                return NULL;
            }
            imported = candidate;
        }

        if (imported != NULL) {
            SymbolTable *saved_scope = sema->current_scope;
            sema->current_scope = sema->global_scope;
            symbol = sema_define(sema, imported->name, imported->kind,
                    imported->type_name, imported->pointer_level, token);
            sema->current_scope = saved_scope;
            if (symbol != NULL) {
                symbol->nested_scope = imported->nested_scope;
                symbol->struct_node = imported->struct_node;
                symbol->function_node = imported->function_node;
            }
            if (symbol != NULL) return symbol;
        }
    }

    if (symbol == NULL) {
        char *msg = NULL;
        asprintf(&msg, "Undefined type: %s", token->text);
        sema_report_error(sema, token, msg);
        free(msg);
    }

    return symbol;
}

int compare_nodes_types(ASTNode *node1, ASTNode *node2)
{
    if (node1->resolved_type == NULL || node2->resolved_type == NULL) return 0;
    return strcmp(node1->resolved_type, node2->resolved_type) == 0 &&
           node1->pointer_level == node2->pointer_level;
}

int sema_analize_node(SemanticAnalyzer *sema, ASTNode *node)
{
    if (node == NULL) return 0;

    switch (node->type) {
        case AST_NUMBER: {
            node->resolved_type = node->token->type == TOKEN_INT ? "int" : "float";
            break;
        }
        case AST_TYPE: {
            if (node->token == NULL) break;
            Symbol *sym = sema_check_type(sema, node->token);
            if (sym == NULL) return 0;

            if (sym->kind == SK_TYPEDEF) {
                node->pointer_level += sym->pointer_level;
                node->resolved_type = sym->type_name;
                break;
            }

            node->is_struct = sym->kind == SK_STRUCT;
            if (node->is_struct)
                node->struct_def = sym->struct_node;
            node->resolved_type = node->token->text;
            break;
        }
        case AST_CAST: {
            if (!sema_analize_node(sema, node->left))  return 0;
            if (!sema_analize_node(sema, node->right)) return 0;

            node->pointer_level = node->left->pointer_level;
            node->resolved_type = node->left->resolved_type;
            break;
        }
        case AST_DEREFERENCE: {
            if (!sema_analize_node(sema, node->right)) return 0;
            if (node->right->pointer_level == 0) {
                sema_report_error(sema, node->token, "Cannot dereference non-pointer");
                return 0;
            }

            node->pointer_level = node->right->pointer_level - 1;
            node->resolved_type = node->right->resolved_type;

            break;
        }
        case AST_ADDRESS_OF: {
            if (!sema_analize_node(sema, node->right)) return 0;
            node->pointer_level = node->right->pointer_level + 1;
            node->resolved_type = node->right->resolved_type;

            break;
        }
        case AST_INCREMENT: {
            if (!sema_analize_node(sema, node->left)) return 0;

            int is_increment = node->token->type == TOKEN_INCREMENT;
            char *word = is_increment ? "increment" : "decrement";
            ASTNode *operand = sema_lvalue_root(node->left);

            if (operand->type == AST_IDENTIFIER) {
                Symbol *symbol = sema_lookup(sema, operand->token->text);
                if (symbol != NULL && symbol->kind == SK_CONSTANT) {
                    char *msg = NULL;
                    asprintf(&msg, "Cannot %s a constant", word);
                    sema_report_error(sema, node->token, msg);
                    free(msg);
                    return 0;
                }
            }

            if (!sema_is_lvalue(sema, node->left)) {
                char *msg = NULL;
                asprintf(&msg, "Cannot %s a non-lvalue", word);
                sema_report_error(sema, node->token, msg);
                free(msg);
                return 0;
            }

            char *type = operand->resolved_type;
            int valid = type != NULL && operand->pointer_level == 0 &&
                        (strcmp(type, "int") == 0 ||
                         strcmp(type, "float") == 0 ||
                         strcmp(type, "char") == 0);

            if (!valid) {
                char *msg = NULL;
                asprintf(&msg, "Cannot %s value of type '%s'", word,
                        type == NULL ? "unknown" : type);
                sema_report_error(sema, node->token, msg);
                free(msg);
                return 0;
            }

            node->resolved_type = type;
            node->pointer_level = operand->pointer_level;
            break;
        }
        case AST_STRING: {
            if (sema_lookup(sema, "str") == NULL) {
                sema_report_error(sema, node->token,
                        "Undefined type 'str' (did you forget import string?)");
                return 0;
            }

            node->resolved_type = "str";
            break;
        }
        case AST_IDENTIFIER: {
            Symbol *symbol = sema_lookup(sema, node->token->text);

            if (symbol == NULL) {
                sema_report_error(sema, node->token, "Undefined symbol");
                return 0;
            }

            node->pointer_level = symbol->pointer_level;
            node->resolved_type = symbol->type_name;
            break;
        }
        case AST_STATEMENT: {
            sema_analize_node(sema, node->left);
            break;
        }
        case AST_IF: {
            sema_analize_node(sema, node->left);
            sema_analize_node(sema, node->right);
            break;
        }
        case AST_ELSE: {
            sema_analize_node(sema, node->right);
            break;
        }
        case AST_WHILE: {
            sema->loop_depth++;
            sema_analize_node(sema, node->left);
            sema_analize_node(sema, node->right);
            sema->loop_depth--;
            break;
        }
        case AST_DO_WHILE: {
            sema->loop_depth++;
            sema_analize_node(sema, node->right);
            sema_analize_node(sema, node->left);
            sema->loop_depth--;
            break;
        }
        case AST_FOR_RANGE: {
            ASTNode *start = array_list_get(node->children, 0);
            ASTNode *end = array_list_get(node->children, 1);

            if (!sema_analize_node(sema, start)) return 0;
            if (!sema_analize_node(sema, end)) return 0;

            if (start->resolved_type == NULL ||
                    strcmp(start->resolved_type, "int") != 0 ||
                    start->pointer_level != 0) {
                sema_report_error(sema, start->token, "Range bounds must be int");
                return 0;
            }

            if (end->resolved_type == NULL ||
                    strcmp(end->resolved_type, "int") != 0 ||
                    end->pointer_level != 0) {
                sema_report_error(sema, end->token, "Range bounds must be int");
                return 0;
            }

            sema->loop_depth++;
            sema_scope_push(sema, "for");
            sema_define(sema, "it", SK_VARIABLE, "int", 0, node->token);
            sema_analize_node(sema, node->right);
            sema_scope_pop(sema);
            sema->loop_depth--;
            break;
        }
        case AST_FIELD: {
            if(!sema_analize_node(sema, node->left)) return 0; // Undefined type

            if (node->children != NULL && node->children->size > 0) {
                ASTNode *default_val = array_list_get(node->children, 0);

                if (!sema_is_constant_value(default_val)) {
                    sema_report_error(sema, default_val->token,
                            "Default value must be constant");
                    return 0;
                }

                if (!sema_analize_node(sema, default_val)) return 0;

                if (!sema_value_accepts_type(node->left, default_val)) {
                    char *msg = NULL;
                    asprintf(&msg, "Incompatible default value for field '%s'",
                            node->right->token->text);
                    sema_report_error(sema, default_val->token, msg);
                    free(msg);
                    return 0;
                }
            }

            sema_define(sema, node->right->token->text, SK_VARIABLE,
                        node->left->token->text, node->left->pointer_level,
                        node->right->token);
            break;
        }
        case AST_STRUCT: {
            char *scope_name;
            asprintf(&scope_name, "%s", node->left->token->text);

            if (sema->current_scope == sema->global_scope ||
                    sema->current_scope->parent == sema->global_scope) {
                for (int i = 0; sema->imports != NULL &&
                        i < sema->imports->size; i++) {
                    ImportEntry *entry = array_list_get(sema->imports, i);
                    if (entry->path == NULL || entry->scope == NULL) continue;
                    Symbol *imported_type = sema_lookup_member(entry->scope,
                            scope_name);
                    if (imported_type == NULL ||
                            imported_type->kind != SK_STRUCT) continue;

                    char *msg = NULL;
                    asprintf(&msg, "Redefinition of imported type '%s'",
                            scope_name);
                    sema_report_error(sema, node->left->token, msg);
                    free(msg);
                    free(scope_name);
                    return 0;
                }
            }

            Symbol *struct_symbol = sema_define(sema, scope_name, SK_STRUCT,
                                                scope_name, 0, node->left->token);
            if (node->base_type != NULL) {
                Symbol *base = sema_lookup(sema, node->base_type);
                if (base == NULL || base->kind != SK_STRUCT) {
                    char *msg = NULL;
                    asprintf(&msg, "Undefined base struct '%s'",
                            node->base_type);
                    sema_report_error(sema, node->left->token, msg);
                    free(msg);
                    free(scope_name);
                    return 0;
                }
                if (strcmp(scope_name, node->base_type) == 0 ||
                        sema_is_derived_from(sema, node->base_type, scope_name,
                            NULL)) {
                    sema_report_error(sema, node->left->token,
                            "Circular struct inheritance");
                    free(scope_name);
                    return 0;
                }
                if (struct_symbol != NULL)
                    struct_symbol->base_type = node->base_type;
            }
            sema_scope_push(sema, scope_name);
            if (struct_symbol != NULL) {
                struct_symbol->nested_scope = sema->current_scope;
                struct_symbol->struct_node = node;
            }

            // fields and method signatures
            for (int i = 0; i < node->children->size; i++) {
                ASTNode *child = array_list_get(node->children, i);

                if (child->type == AST_FUNCTION) {
                    if (!sema_analize_node(sema, child->left)) {
                        sema_scope_pop(sema);
                        free(scope_name);
                        return 0;
                    }

                        for (int p = 0; child->children != NULL &&
                                p < child->children->size; p++) {
                            ASTNode *parameter = array_list_get(child->children, p);
                            if (!sema_analize_node(sema, parameter->left)) {
                                sema_scope_pop(sema);
                                free(scope_name);
                                return 0;
                            }
                        }

                    Symbol *method_symbol = sema_define(sema, child->token->text,
                                SK_METHOD, child->left->resolved_type,
                                child->left->pointer_level, child->token);
                    if (method_symbol != NULL) {
                        method_symbol->function_node = child;
                        for (Symbol *other = method_symbol->overload_next;
                                other != NULL; other = other->overload_next) {
                            if (other->function_node != NULL &&
                                    sema_function_signatures_equal(child,
                                        other->function_node)) {
                                sema_report_error(sema, child->token,
                                        "Duplicate method overload signature");
                                sema_scope_pop(sema);
                                free(scope_name);
                                return 0;
                            }
                        }
                        sema_refresh_overload_names(method_symbol);
                    }
                } else {
                    if (!sema_analize_node(sema, child)) {
                        sema_scope_pop(sema);
                        free(scope_name);
                        return 0;
                    }
                }
            }

            // method bodies
            for (int i = 0; i < node->children->size; i++) {
                ASTNode *child = array_list_get(node->children, i);

                if (child->type == AST_FUNCTION)
                    sema_analize_node(sema, child);
            }

            sema_scope_pop(sema);
            free(scope_name);
            break;
        }
        case AST_EXTENSION: {
            ASTNode target_type = {0};
            target_type.type = AST_TYPE;
            target_type.token = node->left->token;
            Symbol *target = sema_check_type(sema, target_type.token);
            if (target == NULL) return 0;
            if (target->kind != SK_STRUCT || target->nested_scope == NULL ||
                    target->struct_node == NULL) {
                sema_report_error(sema, target_type.token,
                        "Extension target must be a defined struct");
                return 0;
            }

            ASTNode *struct_node = target->struct_node;
            SymbolTable *saved_scope = sema->current_scope;
            sema->current_scope = target->nested_scope;

            // Make all extension members available to later method bodies.
            for (int i = 0; i < node->children->size; i++) {
                ASTNode *child = array_list_get(node->children, i);
                if (child->type == AST_FUNCTION)
                    child->method_owner = strdup(target->name);
            }

            for (int i = 0; i < node->children->size; i++) {
                ASTNode *child = array_list_get(node->children, i);
                if (child->type == AST_FUNCTION) {
                    if (!sema_analize_node(sema, child->left)) {
                        sema->current_scope = saved_scope;
                        return 0;
                    }
                    for (int p = 0; child->children != NULL &&
                            p < child->children->size; p++) {
                        ASTNode *parameter = array_list_get(child->children, p);
                        if (!sema_analize_node(sema, parameter->left)) {
                            sema->current_scope = saved_scope;
                            return 0;
                        }
                    }
                    Symbol *method = sema_define(sema, child->token->text,
                            SK_METHOD, child->left->resolved_type,
                            child->left->pointer_level, child->token);
                    if (method == NULL) {
                        sema->current_scope = saved_scope;
                        return 0;
                    }
                    method->function_node = child;
                    for (Symbol *other = method->overload_next; other != NULL;
                            other = other->overload_next) {
                        if (other->function_node != NULL &&
                                sema_function_signatures_equal(child,
                                    other->function_node)) {
                            sema_report_error(sema, child->token,
                                    "Duplicate method overload signature");
                            sema->current_scope = saved_scope;
                            return 0;
                        }
                    }
                    sema_refresh_overload_names(method);
                } else if (!sema_analize_node(sema, child)) {
                    sema->current_scope = saved_scope;
                    return 0;
                }
            }

            for (int i = 0; i < node->children->size; i++) {
                ASTNode *child = array_list_get(node->children, i);
                if (child->type == AST_FUNCTION &&
                        !sema_analize_node(sema, child)) {
                    sema->current_scope = saved_scope;
                    return 0;
                }
            }
            if (struct_node->extensions == NULL)
                struct_node->extensions = array_list_create(sizeof(ASTNode *), 2);
            ASTNode *extension = node;
            array_list_add(struct_node->extensions, &extension);
            sema->current_scope = saved_scope;
            break;
        }
        case AST_TYPEDEF: {
            if(!sema_analize_node(sema, node->left)) return 0; // Undefined type
            
            Symbol *symbol = sema_define(sema, node->right->token->text, SK_TYPEDEF,
                                         node->left->resolved_type,
                                         node->left->pointer_level,
                                         node->right->token);

            if (symbol == NULL) return 0;

            Symbol *type_symbol = sema_lookup(sema, node->left->resolved_type);
            symbol->nested_scope = type_symbol->nested_scope;

            break;
        }
        case AST_MEMBER: {
            if (!sema_analize_node(sema, node->left)) return 0;
            Symbol *struct_sym = sema_lookup(sema, node->left->resolved_type);

            if (struct_sym == NULL || struct_sym->kind != SK_STRUCT) {
                sema_report_error(sema, node->right->token,
                        "Member access on non-struct value");
                return 0;
            }

            char *base_path = NULL;
            Symbol *field = sema_lookup_inherited_member(sema, struct_sym,
                    node->right->token->text, &base_path);

            if (field == NULL) {
                char *msg = NULL;
                asprintf(&msg, "Undefined member '%s' in %s",
                        node->right->token->text, struct_sym->name);
                sema_report_error(sema, node->right->token, msg);
                free(msg);
                return 0;
            }

            if (field->kind == SK_METHOD) {
                char *msg = NULL;
                asprintf(&msg, "Cannot take reference of method '%s'",
                        node->right->token->text);
                sema_report_error(sema, node->right->token, msg);
                free(msg);
                return 0;
            }

            int base_pl = resolve_pointer_level(sema, node->left);
            int is_arrow = node->token->type == TOKEN_ARROW;
            int is_self = node->left->type == AST_IDENTIFIER &&
                          strcmp(node->left->token->text, "self") == 0 &&
                          base_pl > 0;

            if (is_self) {
                node->auto_arrow = 1;
            } else {
                if (is_arrow && base_pl == 0) {
                    sema_report_error(sema, node->token, "Use '.' for non-pointer values");
                    return 0;
                }
                if (!is_arrow && base_pl > 0) {
                    sema_report_error(sema, node->token, "Use '->' for pointer values");
                    return 0;
                }
            }

            node->pointer_level = field->pointer_level;
            node->resolved_type = field->type_name;
            node->base_member = base_path;
            break;
        }
        case AST_BLOCK: {
            char *scope_name;
            if (node->token == NULL)
                asprintf(&scope_name, "%d", sema->anonymous_block_count++);
            else
                scope_name = node->token->text;

            sema_scope_push(sema, scope_name);
            for (int i = 0; i < node->children->size; i++)
                if (!sema_analize_node(sema, array_list_get(node->children, i))) {
                    sema_scope_pop(sema);
                    free(scope_name);
                    return 0;
                }

            int child_end = node->children->size;
            int return_index = -1;
            if (child_end > 0) {
                ASTNode *last = array_list_get(node->children, child_end - 1);
                if (last != NULL && last->type == AST_STATEMENT &&
                        last->left != NULL && last->left->type == AST_RETURN)
                    return_index = child_end - 1;
            }

            ASTNode *pending = calloc(1, sizeof(ASTNode));
            pending->children = array_list_create(sizeof(ASTNode), 1);

            for (int i = 0; i < child_end; i++) {
                ASTNode *statement = array_list_get(node->children, i);
                ASTNode *variable = statement->type == AST_STATEMENT ?
                        statement->left : statement;

                if (variable == NULL || variable->type != AST_VARIABLE ||
                        variable->left == NULL || variable->left->pointer_level != 0 ||
                        !variable->left->is_struct || sema->current_return_type == NULL)
                    continue;

                Symbol *destructor = sema_find_struct_method(sema,
                        variable->left->resolved_type, "destruir");
                if (destructor != NULL &&
                        !sema_add_auto_method_call(sema, pending,
                            variable->token->text, destructor->name,
                            variable->token)) {
                    sema_scope_pop(sema);
                    free(scope_name);
                    return 0;
                }
            }

            if (pending->children->size > 0) {
                if (return_index >= 0) {
                    ArrayList *merged = array_list_create(sizeof(ASTNode),
                            node->children->size + pending->children->size);
                    for (int i = 0; i < return_index; i++)
                        array_list_add(merged, array_list_get(node->children, i));
                    for (int i = 0; i < pending->children->size; i++)
                        array_list_add(merged, array_list_get(pending->children, i));
                    for (int i = return_index; i < child_end; i++)
                        array_list_add(merged, array_list_get(node->children, i));

                    free(node->children);
                    node->children = merged;
                } else {
                    for (int i = 0; i < pending->children->size; i++)
                        array_list_add(node->children,
                                array_list_get(pending->children, i));
                }
            }

            free(pending->children);
            free(pending);

            sema_scope_pop(sema);
            free(scope_name);
            break;
        }
        case AST_GROUP: {
            if (!sema_analize_node(sema, node->left)) return 0; // Undefined

            node->pointer_level = node->left->pointer_level;
            node->resolved_type = node->left->resolved_type;
            break;
        }
        case AST_EXPRESSION: {
            if (!sema_analize_node(sema, node->left)) return 0;

            if (node->right == NULL) {
                char *operator_name = sema_unary_operator_symbol_name(node->token);
                Symbol *operand_type = sema_lookup(sema,
                        node->left->resolved_type);
                int has_struct_operand = operand_type != NULL &&
                        operand_type->kind == SK_STRUCT;
                Symbol *operator_group = NULL;
                if (operator_name != NULL && has_struct_operand) {
                    operator_group = sema_lookup(sema, operator_name);
                    if (operator_group == NULL) {
                        int ambiguous = 0;
                        operator_group = sema_lookup_imported_file_function(sema,
                                operator_name, NULL, &ambiguous);
                        if (ambiguous) {
                            sema_report_error(sema, node->token,
                                    "Ambiguous imported unary operator overload");
                            return 0;
                        }
                    }
                }

                if (operator_group != NULL &&
                        operator_group->kind == SK_FUNCTION) {
                    ASTNode argument = {0};
                    ASTNode call = {0};
                    argument.type = AST_ARGUMENT;
                    argument.right = node->left;
                    call.token = node->token;
                    call.children = array_list_create(sizeof(ASTNode), 1);
                    array_list_add(call.children, &argument);
                    Symbol *selected = sema_select_overload(sema,
                            operator_group, &call, node->token);
                    free(call.children->data);
                    free(call.children);
                    if (selected == NULL) return 0;
                    node->c_name = selected->function_node->c_name != NULL ?
                            selected->function_node->c_name :
                            selected->function_node->token->text;
                    node->resolved_type = selected->type_name;
                    node->pointer_level = selected->pointer_level;
                    break;
                }

                if (has_struct_operand) {
                    char *msg = NULL;
                    asprintf(&msg, "Undefined unary operator '%s'",
                            node->token->text);
                    sema_report_error(sema, node->token, msg);
                    free(msg);
                    return 0;
                }

                if ((node->token->type == TOKEN_MINUS ||
                            node->token->type == TOKEN_PLUS) &&
                        node->left->pointer_level == 0 &&
                        (strcmp(node->left->resolved_type, "int") == 0 ||
                         strcmp(node->left->resolved_type, "float") == 0)) {
                    node->resolved_type = node->left->resolved_type;
                    break;
                }
                if (node->token->type == TOKEN_BANG &&
                        node->left->pointer_level == 0 &&
                        (strcmp(node->left->resolved_type, "int") == 0 ||
                         strcmp(node->left->resolved_type, "float") == 0)) {
                    node->resolved_type = "int";
                    break;
                }
                sema_report_error(sema, node->token,
                        "Invalid unary operator operand");
                return 0;
            }

            if (node->right != NULL) {
                if (!sema_analize_node(sema, node->right)) return 0;

                char *operator_name = sema_operator_symbol_name(node->token);
                Symbol *left_type = sema_lookup(sema,
                        node->left->resolved_type);
                Symbol *right_type = sema_lookup(sema,
                        node->right->resolved_type);
                int has_struct_operand =
                        (left_type != NULL && left_type->kind == SK_STRUCT) ||
                        (right_type != NULL && right_type->kind == SK_STRUCT);
                Symbol *operator_group = NULL;
                if (has_struct_operand && operator_name != NULL) {
                    operator_group = sema_lookup(sema, operator_name);
                    if (operator_group == NULL) {
                        int ambiguous = 0;
                        operator_group = sema_lookup_imported_file_function(sema,
                                operator_name, NULL, &ambiguous);
                        if (ambiguous) {
                            sema_report_error(sema, node->token,
                                    "Ambiguous imported operator overload");
                            return 0;
                        }
                    }
                }

                if (operator_group != NULL &&
                        operator_group->kind == SK_FUNCTION) {
                    ASTNode left_arg = {0};
                    ASTNode right_arg = {0};
                    ASTNode call = {0};
                    left_arg.type = AST_ARGUMENT;
                    left_arg.right = node->left;
                    right_arg.type = AST_ARGUMENT;
                    right_arg.right = node->right;
                    call.token = node->token;
                    call.children = array_list_create(sizeof(ASTNode), 2);
                    array_list_add(call.children, &left_arg);
                    array_list_add(call.children, &right_arg);
                    Symbol *selected = sema_select_overload(sema,
                            operator_group, &call, node->token);
                    free(call.children->data);
                    free(call.children);
                    if (selected == NULL) return 0;
                    node->c_name = selected->function_node->c_name != NULL ?
                            selected->function_node->c_name :
                            selected->function_node->token->text;
                    node->resolved_type = selected->type_name;
                    node->pointer_level = selected->pointer_level;
                    break;
                }

                if (has_struct_operand) {
                    char *msg = NULL;
                    asprintf(&msg, "Undefined operator '%s'", node->token->text);
                    sema_report_error(sema, node->token, msg);
                    free(msg);
                    return 0;
                }

                int arithmetic = node->token->type == TOKEN_PLUS ||
                        node->token->type == TOKEN_MINUS ||
                        node->token->type == TOKEN_STAR ||
                        node->token->type == TOKEN_SLASH;
                if (arithmetic && node->left->pointer_level == 0 &&
                        node->right->pointer_level == 0 &&
                        ((strcmp(node->left->resolved_type, "int") == 0 &&
                          strcmp(node->right->resolved_type, "float") == 0) ||
                         (strcmp(node->left->resolved_type, "float") == 0 &&
                          strcmp(node->right->resolved_type, "int") == 0))) {
                    node->resolved_type = "float";
                    break;
                }

                if (!compare_nodes_types(node->left, node->right)) {
                    sema_report_error(sema, node->left->token, "Incompatible types");
                    return 0;
                }
            }

            node->resolved_type = node->left->resolved_type;
            break;
        }
        case AST_VARIABLE: {
            if(!sema_analize_node(sema, node->left)) return 0; // Undefined type

            if (node->right != NULL) {
                if (!sema_analize_node(sema, node->right)) return 0; // Undefined type

                if (node->left->resolved_type == NULL) { // Type inference
                    if (node->right->resolved_type == NULL) {
                        sema_report_error(sema, node->right->token, "Cant infer type");
                        return 0;
                    }
                    node->left->resolved_type = node->right->resolved_type;
                    node->left->pointer_level = node->right->pointer_level;
                    node->left->explicit_pointer_level = node->right->pointer_level;

                    Symbol *type_sym = sema_lookup(sema, node->left->resolved_type);
                    node->left->is_struct = type_sym != NULL && type_sym->kind == SK_STRUCT;
                    if (node->left->is_struct)
                        node->left->struct_def = type_sym->struct_node;

                    Token *t = malloc(sizeof(Token));                  // token sintético p/ o codegen
                    t->type = TOKEN_IDENTIFIER;
                    t->text = node->left->resolved_type;
                    t->line = node->token->line;
                    t->column = node->token->column;
                    node->left->token = t;
                } else if (!compare_nodes_types(node->left, node->right)) {
                    if (sema_is_void_pointer(node->right) && node->left->pointer_level > 0) {
                        node->right->auto_cast_type = sema_type_to_c(node->left);
                    } else {
                        sema_report_error(sema, node->right->token, "Incompatible types");
                        return 0;
                    }
                }
            }

            sema_define(sema, node->token->text, SK_VARIABLE,
                        node->left->resolved_type, node->left->pointer_level,
                        node->token);

            break;
        }
        case AST_ASSIGNMENT: {
            int operator_type = -1;
            if (node->token->type == TOKEN_PLUS_ASSIGN) operator_type = TOKEN_PLUS;
            if (node->token->type == TOKEN_MINUS_ASSIGN) operator_type = TOKEN_MINUS;
            if (node->token->type == TOKEN_STAR_ASSIGN) operator_type = TOKEN_STAR;
            if (node->token->type == TOKEN_SLASH_ASSIGN) operator_type = TOKEN_SLASH;
            if (operator_type >= 0) {
                Token operator_token = *node->token;
                operator_token.type = operator_type;
                switch (operator_type) {
                    case TOKEN_PLUS: operator_token.text = "+"; break;
                    case TOKEN_MINUS: operator_token.text = "-"; break;
                    case TOKEN_STAR: operator_token.text = "*"; break;
                    case TOKEN_SLASH: operator_token.text = "/"; break;
                }
                Symbol *operator_group = sema_lookup(sema,
                        sema_operator_symbol_name(&operator_token));
                if (operator_group == NULL) {
                    int ambiguous = 0;
                    operator_group = sema_lookup_imported_file_function(sema,
                            sema_operator_symbol_name(&operator_token), NULL,
                            &ambiguous);
                    if (ambiguous) {
                        sema_report_error(sema, node->token,
                                "Ambiguous imported operator overload");
                        return 0;
                    }
                }
                if (operator_group != NULL && operator_group->kind == SK_FUNCTION) {
                    ASTNode *expression = create_ast_node(AST_EXPRESSION);
                    expression->token = malloc(sizeof(Token));
                    *expression->token = operator_token;
                    expression->left = sema_clone_ast(node->left);
                    expression->right = node->right;
                    node->right = expression;
                    node->token = malloc(sizeof(Token));
                    *node->token = operator_token;
                    node->token->type = TOKEN_ASSIGN;
                    node->token->text = "=";
                }
            }

            if(!sema_analize_node(sema, node->left)) return 0; // Undefined type
            if(!sema_analize_node(sema, node->right)) return 0; // Undefined type

            if (!compare_nodes_types(node->left, node->right)) {
                if (sema_is_void_pointer(node->right) && node->left->pointer_level > 0) {
                    node->right->auto_cast_type = sema_node_to_c(sema, node->left);
                } else {
                    sema_report_error(sema, node->token,
                            "Incompatible types on assignment");
                    return 0;
                }
            }

            break;
        }
        case AST_CONSTANT: {
            if(!sema_analize_node(sema, node->left)) return 0; // Undefined type

            if (node->right != NULL) {
                if(!sema_analize_node(sema, node->right)) return 0;

                if (node->left->resolved_type == NULL) { // Type inference
                    if (node->right->resolved_type == NULL) {
                        sema_report_error(sema, node->right->token, "Cant infer type");
                        return 0;
                    }
                    node->left->resolved_type = node->right->resolved_type;
                    node->left->pointer_level = node->right->pointer_level;
                    node->left->explicit_pointer_level = node->right->pointer_level;

                    Symbol *type_sym = sema_lookup(sema, node->left->resolved_type);
                    node->left->is_struct = type_sym != NULL && type_sym->kind == SK_STRUCT;
                    if (node->left->is_struct)
                        node->left->struct_def = type_sym->struct_node;

                    Token *t = malloc(sizeof(Token));                  // token sintético p/ o codegen
                    t->type = TOKEN_IDENTIFIER;
                    t->text = node->left->resolved_type;
                    t->line = node->token->line;
                    t->column = node->token->column;
                    node->left->token = t;
                } else if (!compare_nodes_types(node->left, node->right)) {
                    if (sema_is_void_pointer(node->right) && node->left->pointer_level > 0) {
                        node->right->auto_cast_type = sema_type_to_c(node->left);
                    } else {
                        sema_report_error(sema, node->right->token, "Incompatible types");
                        return 0;
                    }
                }
            }

            sema_define(sema, node->token->text, SK_CONSTANT,
                        node->left->resolved_type, node->left->pointer_level,
                        node->token);

            break;
        }
        case AST_PARAMETER: {
            if(!sema_analize_node(sema, node->left)) return 0; // Undefined return type

            if (node->right != NULL && !sema_check_default_value(sema, node)) return 0;

            sema_define(sema, node->token->text, SK_VARIABLE,
                        node->left->resolved_type, node->left->pointer_level,
                        node->token);
            break;
        }
        case AST_FUNCTION: {
            Symbol *function_symbol = NULL;

            if (node->is_operator_overload) {
                int arity = node->children == NULL ? 0 : node->children->size;
                int unary = strcmp(node->token->text, "__operator_negate") == 0 ||
                        strcmp(node->token->text, "__operator_positive") == 0 ||
                        strcmp(node->token->text, "__operator_not") == 0;
                if ((unary && arity != 1) || (!unary && arity != 2)) {
                    sema_report_error(sema, node->token,
                            unary ? "Unary operator overload must have one parameter" :
                            "Binary operator overload must have two parameters");
                    return 0;
                }
            }

            if (node->method_owner == NULL) {
                if(!sema_analize_node(sema, node->left)) return 0; // Undefined type

                function_symbol = sema_define(sema, node->token->text, SK_FUNCTION,
                        node->left->resolved_type, node->left->pointer_level,
                        node->token);
                if (function_symbol == NULL) return 0;
                function_symbol->function_node = node;
            }

            int seen_default = 0;
            for (int i = 0; i < node->children->size; i++) {
                ASTNode *parameter = array_list_get(node->children, i);


                if (parameter->right != NULL) {
                    seen_default = 1;
                } else if (seen_default) {
                    char *msg = NULL;
                    asprintf(&msg, "Parameter '%s' must have a default value",
                            parameter->token->text);
                    sema_report_error(sema, parameter->token, msg);
                    free(msg);
                    return 0;
                }
            }

            sema_scope_push(sema, node->token->text);

            if (node->method_owner != NULL)
                sema_define(sema, "self", SK_VARIABLE, node->method_owner, 1,
                            node->token);

            for (int i = 0; i < node->children->size; i++)
                if (!sema_analize_node(sema, array_list_get(node->children, i))) {
                    sema_scope_pop(sema);
                    return 0;
                }

            if (function_symbol != NULL) {
                for (Symbol *other = function_symbol->overload_next;
                        other != NULL; other = other->overload_next) {
                    if (other->function_node != NULL &&
                            sema_function_signatures_equal(node,
                                other->function_node)) {
                        sema_report_error(sema, node->token,
                                "Duplicate function overload signature");
                        sema_scope_pop(sema);
                        return 0;
                    }
                }
                sema_refresh_overload_names(function_symbol);
            }

            sema->current_return_type = node->left->resolved_type;
            sema->current_return_pointer_level = node->left->pointer_level;
            sema_analize_node(sema, node->right);
            sema->current_return_type = NULL;
            sema->current_return_pointer_level = 0;

            sema_scope_pop(sema);

            break;
        }
        case AST_BREAK: {
            if (sema->loop_depth == 0) {
                sema_report_error(sema, node->token, "break outside loop and switch");
                return 0;
            }
            break;
        }
        case AST_CONTINUE: {
            if (sema->loop_depth == 0) {
                sema_report_error(sema, node->token, "continue outside loop");
                return 0;
            }
            break;
        }
        case AST_RETURN: {
            char *return_type = sema->current_return_type;

            if (return_type == NULL) {
                sema_report_error(sema, node->token, "return outside function");
                return 0;
            }

            int is_void = strcmp(return_type, "void") == 0;

            if(is_void && node->right != NULL) {
                sema_report_error(sema, node->right->token,
                        "Void function cannot return expression");
                return 0;
            }

            if(!is_void && node->right == NULL) {
                sema_report_error(sema, node->token,
                        "Non void function needs return expression");
                return 0;
            }

            if (node->right != NULL) {
                if (!sema_analize_node(sema, node->right)) return 0;
                if (strcmp(return_type, node->right->resolved_type) != 0) {
                    if (sema_is_void_pointer(node->right) &&
                            sema->current_return_pointer_level > 0) {
                        Symbol *type_sym = sema_lookup(sema, return_type);
                        int is_struct = type_sym != NULL && type_sym->kind == SK_STRUCT;
                        node->right->auto_cast_type = sema_cast_type(return_type,
                                sema->current_return_pointer_level, is_struct);
                    } else {
                        sema_report_error(sema, node->token, "Incompatible return type");
                        return 0;
                    }
                }
            }
            break;
        }
        case AST_ARGUMENT: {
            if(!sema_analize_node(sema, node->right)) return 0; // Undefined return type
            break;
        }
        case AST_CALL: {
            Symbol *symbol = sema_lookup(sema, node->token->text);

            if (symbol == NULL) {
                Symbol *imported_type = NULL;
                for (int i = 0; sema->imports != NULL &&
                        i < sema->imports->size; i++) {
                    ImportEntry *entry = array_list_get(sema->imports, i);
                    if (entry->path == NULL || entry->scope == NULL) continue;
                    Symbol *candidate = sema_lookup_member(entry->scope,
                            node->token->text);
                    if (candidate == NULL || candidate->kind != SK_STRUCT)
                        continue;
                    if (imported_type != NULL && imported_type != candidate) {
                        sema_report_error(sema, node->token,
                                "Ambiguous imported type; use an import alias");
                        return 0;
                    }
                    imported_type = candidate;
                }
                if (imported_type != NULL) {
                    SymbolTable *saved_scope = sema->current_scope;
                    sema->current_scope = sema->global_scope;
                    symbol = sema_define(sema, imported_type->name, SK_STRUCT,
                            imported_type->type_name, imported_type->pointer_level,
                            node->token);
                    sema->current_scope = saved_scope;
                    if (symbol != NULL) {
                        symbol->nested_scope = imported_type->nested_scope;
                        symbol->struct_node = imported_type->struct_node;
                        symbol->base_type = imported_type->base_type;
                    }
                }
            }

            if (symbol != NULL && symbol->kind == SK_STRUCT) {
                for (int i = 0; i < node->children->size; i++)
                    if (!sema_analize_node(sema,
                                array_list_get(node->children, i)))
                        return 0;

                Symbol *initializer = sema_lookup_member(symbol->nested_scope,
                        "init");
                if (initializer == NULL) {
                    if (node->children->size > 0) {
                        sema_report_error(sema, node->token,
                                "Struct has no matching init constructor");
                        return 0;
                    }
                    node->is_constructor = 1;
                    node->is_struct = 1;
                    node->struct_def = symbol->struct_node;
                    node->resolved_type = symbol->name;
                    node->pointer_level = 0;
                    break;
                }

                initializer = sema_select_overload(sema, initializer, node,
                        node->token);
                if (initializer == NULL) return 0;
                if (initializer->function_node == NULL ||
                        initializer->function_node->left->resolved_type == NULL ||
                        strcmp(initializer->function_node->left->resolved_type,
                            "void") != 0 ||
                        initializer->function_node->left->pointer_level != 0) {
                    sema_report_error(sema, node->token,
                            "init constructor must return void");
                    return 0;
                }

                if (!sema_fill_default_arguments(sema, node,
                            initializer->function_node, node->token))
                    return 0;
                for (int i = 0; i < node->children->size; i++) {
                    ASTNode *argument = array_list_get(node->children, i);
                    if (argument->right->resolved_type == NULL &&
                            !sema_analize_node(sema, argument))
                        return 0;
                }

                ASTNode *init_function = initializer->function_node;
                char *method_name = init_function->c_name;
                if (method_name == NULL)
                    asprintf(&method_name, "%s_init", init_function->method_owner);
                asprintf(&node->c_name, "nell_construct_%s_%s", symbol->name,
                        method_name);
                if (init_function->c_name == NULL) free(method_name);
                node->is_constructor = 1;
                node->is_struct = 1;
                node->struct_def = symbol->struct_node;
                node->resolved_type = symbol->name;
                node->pointer_level = 0;
                break;
            }

            if (symbol == NULL) {
                int ambiguous = 0;
                symbol = sema_lookup_imported_file_function(sema,
                        node->token->text, NULL, &ambiguous);
                if (ambiguous) {
                    char *msg = NULL;
                    asprintf(&msg, "Ambiguous imported function '%s'; use an import alias",
                            node->token->text);
                    sema_report_error(sema, node->token, msg);
                    free(msg);
                    return 0;
                }
            }

            if (symbol == NULL) {
                LibFunction *fn = sema_lookup_imported_function(sema,
                        node->token->text, NULL);

                if (fn == NULL) {
                    sema_report_error(sema, node->token, "Undefined symbol");
                    return 0;
                }

                for (int i = 0; i < node->children->size; i++)
                    if (!sema_analize_node(sema, array_list_get(node->children, i)))
                        return 0;

                if (!sema_check_builtin_call(sema, node, fn)) return 0;
                break;
            }

            if (symbol->kind != SK_FUNCTION) {
                sema_report_error(sema, node->token, "Symbol is not callable");
                return 0;
            }

            for (int i = 0; i < node->children->size; i++)
                if (!sema_analize_node(sema,
                            array_list_get(node->children, i)))
                    return 0;

            int provided = node->children->size;
            symbol = sema_select_overload(sema, symbol, node, node->token);
            if (symbol == NULL) return 0;

            node->pointer_level = symbol->pointer_level;
            node->resolved_type = symbol->type_name;
            if (symbol->kind == SK_FUNCTION && symbol->function_node != NULL)
                node->c_name = symbol->function_node->c_name;

            if (symbol->kind == SK_FUNCTION && symbol->function_node != NULL &&
                    !sema_fill_default_arguments(sema, node,
                        symbol->function_node, node->token))
                return 0;

            for (int i = provided; i < node->children->size; i++)
                if (!sema_analize_node(sema,
                            array_list_get(node->children, i)))
                    return 0;

            break;
        }

        case AST_METHOD_CALL: {
            if (node->left->type == AST_IDENTIFIER) {
                ImportEntry *import = sema_find_import_by_qualifier(sema,
                        node->left->token->text);

                if (import != NULL) {
                    LibModule *module = libs_find_module(import->module);
                    LibFunction *fn = libs_find_function(module,
                            node->right->token->text);

                    if (import->path != NULL) {
                        int ambiguous = 0;
                        Symbol *symbol = sema_lookup_imported_file_function(sema,
                                node->right->token->text, import, &ambiguous);
                        if (symbol == NULL || ambiguous) {
                            char *msg = NULL;
                            asprintf(&msg, "Undefined function '%s' in module '%s'",
                                    node->right->token->text, import->module);
                            sema_report_error(sema, node->right->token, msg);
                            free(msg);
                            return 0;
                        }
                        Token *function_token = node->right->token;
                        node->type = AST_CALL;
                        node->token = function_token;
                        node->left = NULL;
                        node->right = NULL;
                        for (int i = 0; i < node->children->size; i++)
                            if (!sema_analize_node(sema,
                                        array_list_get(node->children, i)))
                                return 0;
                        int provided = node->children->size;
                        symbol = sema_select_overload(sema, symbol, node,
                                function_token);
                        if (symbol == NULL) return 0;
                        node->c_name = symbol->function_node->c_name;
                        node->resolved_type = symbol->type_name;
                        node->pointer_level = symbol->pointer_level;
                        if (!sema_fill_default_arguments(sema, node,
                                    symbol->function_node, function_token))
                            return 0;
                        for (int i = provided; i < node->children->size; i++)
                            if (!sema_analize_node(sema,
                                        array_list_get(node->children, i)))
                                return 0;
                        break;
                    }

                    if (fn == NULL) {
                        char *msg = NULL;
                        asprintf(&msg, "Undefined function '%s' in module '%s'",
                                node->right->token->text, import->module);
                        sema_report_error(sema, node->right->token, msg);
                        free(msg);
                        return 0;
                    }

                    for (int i = 0; i < node->children->size; i++)
                        if (!sema_analize_node(sema, array_list_get(node->children, i)))
                            return 0;

                    if (!sema_check_builtin_call(sema, node, fn)) return 0;
                    break;
                }
            }

            if (!sema_analize_node(sema, node->left)) return 0; // Receiver

            int base_pl = resolve_pointer_level(sema, node->left);
            int is_arrow = node->token->type == TOKEN_ARROW;
            int is_self = node->left->type == AST_IDENTIFIER &&
                          strcmp(node->left->token->text, "self") == 0 &&
                          base_pl > 0;

            Symbol *struct_sym = sema_lookup(sema, node->left->resolved_type);

            if (struct_sym == NULL || struct_sym->kind != SK_STRUCT) {
                sema_report_error(sema, node->right->token,
                        "Method call on non-struct value");
                return 0;
            }

            char *base_path = NULL;
            Symbol *method = sema_lookup_inherited_member(sema, struct_sym,
                    node->right->token->text, &base_path);

            if (method == NULL) {
                char *msg = NULL;
                asprintf(&msg, "Undefined method '%s' in %s",
                        node->right->token->text, struct_sym->name);
                sema_report_error(sema, node->right->token, msg);
                free(msg);
                return 0;
            }

            if (method->kind != SK_METHOD) {
                char *msg = NULL;
                asprintf(&msg, "Member '%s' in %s is not a method",
                        node->right->token->text, struct_sym->name);
                sema_report_error(sema, node->right->token, msg);
                free(msg);
                return 0;
            }

            if (!is_self) {
                if (is_arrow && base_pl == 0) {
                    sema_report_error(sema, node->token, "Use '.' for non-pointer values");
                    return 0;
                }
                if (!is_arrow && base_pl > 0) {
                    sema_report_error(sema, node->token, "Use '->' for pointer values");
                    return 0;
                }
            }

            for (int i = 0; i < node->children->size; i++)
                if (!sema_analize_node(sema,
                            array_list_get(node->children, i)))
                    return 0;
            int provided = node->children->size;
            method = sema_select_overload(sema, method, node,
                    node->right->token);
            if (method == NULL) return 0;

            node->take_address = base_pl == 0;
            node->method_owner = strdup(method->function_node != NULL &&
                    method->function_node->method_owner != NULL ?
                    method->function_node->method_owner : struct_sym->name);
            node->base_member = base_path;
            node->resolved_type = method->type_name;
            node->pointer_level = method->pointer_level;
            if (method->function_node != NULL)
                node->c_name = method->function_node->c_name;

            if (method->function_node != NULL &&
                    !sema_fill_default_arguments(sema, node,
                        method->function_node, node->right->token))
                return 0;

            for (int i = provided; i < node->children->size; i++)
                if (!sema_analize_node(sema,
                            array_list_get(node->children, i)))
                    return 0;

            break;
        }

        case AST_EMPTY: {
            break;
        }
        case AST_IMPORT: {
            sema_process_import(sema, node);
            break;
        }
        default: {
            printf("NOT IMPLEMENTED SEMA AST.\n");
            show_ast_node(node, 0);
        }
    }

    return 1;
}
