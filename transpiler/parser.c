#include "parser.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*=================================== SPAN ==================================*/

static SourceSpan span_merge(SourceSpan start, SourceSpan end) {
    if (end.offset + end.length >= start.offset)
        start.length = (end.offset + end.length) - start.offset;
    return start;
}

/*=================================== AST ===================================*/

void ast_node_init(ASTNode *node, ASTKind kind) {
    if (node == NULL)
        return;

    node->kind = kind;
    memset(&node->span, 0, sizeof node->span);
    memset(&node->resolved_type, 0, sizeof node->resolved_type);
    memset(&node->as, 0, sizeof node->as);
}

void ast_node_clear(ASTNode *node) {
    if (node == NULL)
        return;

    switch (node->kind) {
        case AST_VARIABLE:
            ast_node_destroy(node->as.variable.declared_type);
            ast_node_destroy(node->as.variable.initializer);
            node->as.variable.declared_type = NULL;
            node->as.variable.initializer = NULL;
            node->as.variable.resolved_struct = NULL;
            node->as.variable.owner_struct = NULL;
            break;
        case AST_OPERATOR:
            ast_node_destroy(node->as.operator.left);
            ast_node_destroy(node->as.operator.right);
            node->as.operator.left = NULL;
            node->as.operator.right = NULL;
            node->as.operator.resolved_func = NULL;
            node->as.operator.take_left_addr = 0;
            node->as.operator.assign_from_binary = 0;
            break;
        case AST_GROUP:
            ast_node_destroy(node->as.group.expression);
            node->as.group.expression = NULL;
            break;
        case AST_BLOCK:
            ast_list_destroy(node->as.block.statements);
            node->as.block.statements = NULL;
            break;
        case AST_IF:
            ast_node_destroy(node->as.if_stmt.condition);
            ast_node_destroy(node->as.if_stmt.then_branch);
            ast_node_destroy(node->as.if_stmt.else_branch);
            node->as.if_stmt.condition = NULL;
            node->as.if_stmt.then_branch = NULL;
            node->as.if_stmt.else_branch = NULL;
            break;
        case AST_SWITCH:
            ast_node_destroy(node->as.switch_stmt.subject);
            ast_list_destroy(node->as.switch_stmt.cases);
            node->as.switch_stmt.subject = NULL;
            node->as.switch_stmt.cases = NULL;
            break;
        case AST_SWITCH_CASE:
            ast_list_destroy(node->as.switch_case.values);
            ast_node_destroy(node->as.switch_case.body);
            node->as.switch_case.values = NULL;
            node->as.switch_case.body = NULL;
            break;
        case AST_WHILE:
            ast_node_destroy(node->as.while_stmt.condition);
            ast_node_destroy(node->as.while_stmt.body);
            node->as.while_stmt.condition = NULL;
            node->as.while_stmt.body = NULL;
            break;
        case AST_FOR:
            ast_node_destroy(node->as.for_stmt.start);
            ast_node_destroy(node->as.for_stmt.end);
            ast_node_destroy(node->as.for_stmt.body);
            node->as.for_stmt.start = NULL;
            node->as.for_stmt.end = NULL;
            node->as.for_stmt.body = NULL;
            break;
        case AST_PARAM:
            ast_node_destroy(node->as.param.declared_type);
            ast_node_destroy(node->as.param.default_value);
            node->as.param.declared_type = NULL;
            node->as.param.default_value = NULL;
            break;
        case AST_FUNC:
            ast_list_destroy(node->as.func_decl.params);
            ast_node_destroy(node->as.func_decl.return_type);
            ast_node_destroy(node->as.func_decl.body);
            node->as.func_decl.params = NULL;
            node->as.func_decl.return_type = NULL;
            node->as.func_decl.body = NULL;
            node->as.func_decl.owner_struct = NULL;
            break;
        case AST_RETURN:
            ast_node_destroy(node->as.return_stmt.value);
            node->as.return_stmt.value = NULL;
            break;
        case AST_CALL:
            ast_node_destroy(node->as.call.callee);
            ast_list_destroy(node->as.call.args);
            free((void *)node->as.call.resolved_args);
            node->as.call.callee = NULL;
            node->as.call.args = NULL;
            node->as.call.resolved_func = NULL;
            node->as.call.resolved_struct = NULL;
            node->as.call.resolved_args = NULL;
            node->as.call.resolved_arg_count = 0;
            break;
        case AST_NAMED_ARG:
            ast_node_destroy(node->as.named_arg.value);
            node->as.named_arg.value = NULL;
            break;
        case AST_FIELD:
            ast_node_destroy(node->as.field.declared_type);
            ast_node_destroy(node->as.field.default_value);
            node->as.field.declared_type = NULL;
            node->as.field.default_value = NULL;
            break;
        case AST_STRUCT:
            ast_node_destroy(node->as.struct_decl.base_type);
            ast_list_destroy(node->as.struct_decl.fields);
            ast_list_destroy(node->as.struct_decl.methods);
            ast_list_destroy(node->as.struct_decl.constants);
            node->as.struct_decl.base_type = NULL;
            node->as.struct_decl.base_struct = NULL;
            node->as.struct_decl.fields = NULL;
            node->as.struct_decl.methods = NULL;
            node->as.struct_decl.constants = NULL;
            break;
        case AST_ENUM:
            ast_list_destroy(node->as.enum_decl.variants);
            node->as.enum_decl.variants = NULL;
            break;
        case AST_ENUM_VARIANT:
            ast_node_destroy(node->as.enum_variant.value);
            node->as.enum_variant.value = NULL;
            node->as.enum_variant.owner_enum = NULL;
            break;
        case AST_MEMBER:
            ast_node_destroy(node->as.member.object);
            node->as.member.object = NULL;
            break;
        case AST_CAST:
            ast_node_destroy(node->as.cast.target_type);
            ast_node_destroy(node->as.cast.expression);
            node->as.cast.target_type = NULL;
            node->as.cast.expression = NULL;
            break;
        case AST_EXTENSION:
            ast_list_destroy(node->as.extension_decl.fields);
            ast_list_destroy(node->as.extension_decl.methods);
            ast_list_destroy(node->as.extension_decl.constants);
            ast_list_destroy(node->as.extension_decl.variants);
            node->as.extension_decl.fields = NULL;
            node->as.extension_decl.methods = NULL;
            node->as.extension_decl.constants = NULL;
            node->as.extension_decl.variants = NULL;
            break;
        case AST_SIZEOF:
            ast_node_destroy(node->as.sizeof_expr.target_type);
            ast_node_destroy(node->as.sizeof_expr.expr);
            node->as.sizeof_expr.target_type = NULL;
            node->as.sizeof_expr.expr = NULL;
            break;
        case AST_ALLOC:
            ast_node_destroy(node->as.alloc_expr.target_type);
            ast_node_destroy(node->as.alloc_expr.count);
            node->as.alloc_expr.target_type = NULL;
            node->as.alloc_expr.count = NULL;
            break;
        case AST_INDEX:
            ast_node_destroy(node->as.index_expr.object);
            ast_node_destroy(node->as.index_expr.index);
            node->as.index_expr.object = NULL;
            node->as.index_expr.index = NULL;
            break;
        case AST_ARRAY_LITERAL:
            ast_list_destroy(node->as.array_literal.elements);
            node->as.array_literal.elements = NULL;
            break;
        case AST_TYPE:
            ast_node_destroy(node->as.type.array_size_expr);
            node->as.type.array_size_expr = NULL;
            ast_list_destroy(node->as.type.fn_params);
            node->as.type.fn_params = NULL;
            ast_node_destroy(node->as.type.fn_return);
            node->as.type.fn_return = NULL;
            break;
        case AST_LITERAL:
        case AST_IDENTIFIER:
        case AST_BREAK:
        case AST_CONTINUE:
        case AST_IMPORT:
            break;
        case AST_CUSTOM:
        default:
            if (node->kind == AST_CUSTOM || node->kind >= AST_USER_BASE) {
                const NamedBlock *block = node->as.custom.block;
                if (block != NULL && block->clear_node != NULL)
                    block->clear_node(block, node);
                node->as.custom.data = NULL;
            }
            break;
    }
}

void ast_node_destroy(ASTNode *node) {
    if (node == NULL)
        return;

    ast_node_clear(node);
    free(node);
}

ASTNode *ast_node_create(ASTKind kind) {
    ASTNode *node = malloc(sizeof *node);
    if (node == NULL)
        return NULL;
    ast_node_init(node, kind);
    return node;
}

void *ast_node_get_custom_data(const ASTNode *node) {
    if (node == NULL || (node->kind != AST_CUSTOM && node->kind < AST_USER_BASE))
        return NULL;
    return node->as.custom.data;
}

void ast_node_set_custom_data(ASTNode *node, void *data) {
    if (node == NULL || (node->kind != AST_CUSTOM && node->kind < AST_USER_BASE))
        return;
    node->as.custom.data = data;
}

static void print_sema_type(SemaType type) {
    switch (type.kind) {
        case SEMA_TYPE_VOID:     fputs("void", stdout);   break;
        case SEMA_TYPE_BOOL:     fputs("bool", stdout);   break;
        case SEMA_TYPE_CHAR:     fputs("char", stdout);   break;
        case SEMA_TYPE_INT:      fputs("int", stdout);    break;
        case SEMA_TYPE_I8:       fputs("i8", stdout);     break;
        case SEMA_TYPE_I16:      fputs("i16", stdout);    break;
        case SEMA_TYPE_I32:      fputs("i32", stdout);    break;
        case SEMA_TYPE_I64:      fputs("i64", stdout);    break;
        case SEMA_TYPE_U8:       fputs("u8", stdout);     break;
        case SEMA_TYPE_U16:      fputs("u16", stdout);    break;
        case SEMA_TYPE_U32:      fputs("u32", stdout);    break;
        case SEMA_TYPE_U64:      fputs("u64", stdout);    break;
        case SEMA_TYPE_ISIZE:    fputs("isize", stdout);  break;
        case SEMA_TYPE_USIZE:    fputs("usize", stdout);  break;
        case SEMA_TYPE_FLOAT:    fputs("float", stdout);  break;
        case SEMA_TYPE_DOUBLE:   fputs("double", stdout); break;
        case SEMA_TYPE_CALLBACK: fputs("NellCallbackFn", stdout); break;
        case SEMA_TYPE_FUNCTION: fputs("fn", stdout); break;
        case SEMA_TYPE_NAMED:
        case SEMA_TYPE_ENUM:
            if (type.name.text != NULL && type.name.length > 0)
                printf("%.*s", (int)type.name.length, type.name.text);
            else
                fputs("<named>", stdout);
            break;
        case SEMA_TYPE_UNRESOLVED:
        case SEMA_TYPE_ERROR:
        default:
            return;
    }

    for (unsigned int i = 0; i < type.pointer_level; i++)
        fputc('*', stdout);
    if (type.array_size > 0)
        printf("[%zu]", type.array_size);
}

void ast_node_show(const ASTNode *node, size_t depth) {
    if (node == NULL)
        return;

    if ((node->kind == AST_CUSTOM || node->kind >= AST_USER_BASE) &&
        node->as.custom.block != NULL &&
        node->as.custom.block->show_node != NULL) {
        node->as.custom.block->show_node(node->as.custom.block, node, depth);
        return;
    }

    for (size_t i = 0; i < depth; i++)
        fputs("  ", stdout);

    switch (node->kind) {
        case AST_VARIABLE:   fputs("AST_VARIABLE", stdout);   break;
        case AST_BLOCK:      fputs("AST_BLOCK", stdout);      break;
        case AST_IF:         fputs("AST_IF", stdout);         break;
        case AST_SWITCH:     fputs("AST_SWITCH", stdout);     break;
        case AST_SWITCH_CASE: fputs("AST_SWITCH_CASE", stdout); break;
        case AST_WHILE:      fputs("AST_WHILE", stdout);      break;
        case AST_FOR:        fputs("AST_FOR", stdout);        break;
        case AST_LITERAL:    fputs("AST_LITERAL", stdout);    break;
        case AST_IDENTIFIER: fputs("AST_IDENTIFIER", stdout); break;
        case AST_OPERATOR:   fputs("AST_OPERATOR", stdout);   break;
        case AST_GROUP:      fputs("AST_GROUP", stdout);      break;
        case AST_TYPE:       fputs("AST_TYPE", stdout);       break;
        case AST_FUNC:       fputs("AST_FUNC", stdout);       break;
        case AST_PARAM:      fputs("AST_PARAM", stdout);      break;
        case AST_RETURN:     fputs("AST_RETURN", stdout);     break;
        case AST_BREAK:      fputs("AST_BREAK", stdout);      break;
        case AST_CONTINUE:   fputs("AST_CONTINUE", stdout);   break;
        case AST_CALL:       fputs("AST_CALL", stdout);       break;
        case AST_STRUCT:     fputs("AST_STRUCT", stdout);     break;
        case AST_ENUM:       fputs("AST_ENUM", stdout);       break;
        case AST_ENUM_VARIANT: fputs("AST_ENUM_VARIANT", stdout); break;
        case AST_FIELD:      fputs("AST_FIELD", stdout);      break;
        case AST_MEMBER:     fputs("AST_MEMBER", stdout);     break;
        case AST_CAST:       fputs("AST_CAST", stdout);       break;
        case AST_EXTENSION:  fputs("AST_EXTENSION", stdout);  break;
        case AST_IMPORT:     fputs("AST_IMPORT", stdout);     break;
        case AST_SIZEOF:     fputs("AST_SIZEOF", stdout);     break;
        case AST_ALLOC:      fputs("AST_ALLOC", stdout);      break;
        case AST_INDEX:      fputs("AST_INDEX", stdout);      break;
        case AST_ARRAY_LITERAL: fputs("AST_ARRAY_LITERAL", stdout); break;
        case AST_NAMED_ARG:  fputs("AST_NAMED_ARG", stdout);  break;
        case AST_CUSTOM:     fputs("AST_CUSTOM", stdout);     break;
        default:
            if (node->kind >= AST_USER_BASE)
                printf("AST_USER(%u)", node->kind);
            else
                fputs("AST_UNKNOWN", stdout);
            break;
    }

    Token token = {0};
    switch (node->kind) {
        case AST_VARIABLE:   token = node->as.variable.name;   break;
        case AST_LITERAL:    token = node->as.literal.value;   break;
        case AST_IDENTIFIER: token = node->as.identifier.name; break;
        case AST_OPERATOR:   token = node->as.operator.symbol; break;
        case AST_TYPE:       token = node->as.type.name;       break;
        case AST_FUNC:       token = node->as.func_decl.name;  break;
        case AST_PARAM:      token = node->as.param.name;      break;
        case AST_STRUCT:     token = node->as.struct_decl.name;       break;
        case AST_ENUM:       token = node->as.enum_decl.name;         break;
        case AST_ENUM_VARIANT: token = node->as.enum_variant.name;    break;
        case AST_EXTENSION:  token = node->as.extension_decl.target_name; break;
        case AST_IMPORT:     token = node->as.import_stmt.path;       break;
        case AST_FIELD:      token = node->as.field.name;             break;
        case AST_MEMBER:     token = node->as.member.member;   break;
        case AST_NAMED_ARG:  token = node->as.named_arg.name;  break;
        case AST_FOR:
            if (node->as.for_stmt.has_iter_name)
                token = node->as.for_stmt.iter_name;
            break;
        default: break;
    }
    if (token.text != NULL) {
        fputs(" [", stdout);
        if (node->kind == AST_TYPE &&
            node->as.type.namespace_name.text != NULL) {
            printf("%.*s.", (int)node->as.type.namespace_name.length,
                   node->as.type.namespace_name.text);
        } else if (node->kind == AST_EXTENSION &&
                   node->as.extension_decl.namespace_name.text != NULL) {
            printf("%.*s.",
                   (int)node->as.extension_decl.namespace_name.length,
                   node->as.extension_decl.namespace_name.text);
        }
        printf("%.*s", (int)token.length, token.text);
        if (node->kind == AST_VARIABLE && node->as.variable.is_const)
            fputs(": const", stdout);
        if (node->kind == AST_VARIABLE && node->as.variable.infer_type)
            fputs(": inferred", stdout);
        if (node->kind == AST_IMPORT && node->as.import_stmt.has_alias &&
            node->as.import_stmt.alias.text != NULL) {
            printf(" as %.*s", (int)node->as.import_stmt.alias.length,
                   node->as.import_stmt.alias.text);
        }
        if (node->kind == AST_TYPE) {
            for (unsigned int i = 0; i < node->as.type.pointer_level; i++)
                fputc('*', stdout);
            if (node->as.type.is_unsized_array)
                fputs("[]", stdout);
        }
        fputc(']', stdout);
    } else if (node->kind == AST_CALL && node->as.call.is_new) {
        fputs(" [new]", stdout);
    } else if (node->kind == AST_TYPE && node->as.type.is_function) {
        fputs(" [fn]", stdout);
    } else if (node->kind == AST_CUSTOM || node->kind >= AST_USER_BASE) {
        if (node->as.custom.block != NULL && node->as.custom.block->name != NULL)
            printf(" [#%s]", node->as.custom.block->name);
    }
    if (node->kind != AST_TYPE && node->kind != AST_BLOCK &&
        node->kind != AST_IF && node->kind != AST_SWITCH &&
        node->kind != AST_SWITCH_CASE && node->kind != AST_WHILE &&
        node->kind != AST_FOR && node->kind != AST_FUNC &&
        node->kind != AST_RETURN && node->kind != AST_BREAK &&
        node->kind != AST_CONTINUE && node->kind != AST_STRUCT &&
        node->kind != AST_ENUM && node->kind != AST_EXTENSION &&
        node->kind != AST_IMPORT &&
        node->resolved_type.kind != SEMA_TYPE_UNRESOLVED &&
        node->resolved_type.kind != SEMA_TYPE_ERROR) {
        fputs(" : ", stdout);
        print_sema_type(node->resolved_type);
    }
    fputc('\n', stdout);

    switch (node->kind) {
        case AST_VARIABLE:
            ast_node_show(node->as.variable.declared_type, depth + 1);
            ast_node_show(node->as.variable.initializer, depth + 1);
            break;
        case AST_OPERATOR:
            ast_node_show(node->as.operator.left, depth + 1);
            ast_node_show(node->as.operator.right, depth + 1);
            break;
        case AST_GROUP:
            ast_node_show(node->as.group.expression, depth + 1);
            break;
        case AST_BLOCK:
            ast_list_show(node->as.block.statements, depth + 1);
            break;
        case AST_IF:
            ast_node_show(node->as.if_stmt.condition, depth + 1);
            ast_node_show(node->as.if_stmt.then_branch, depth + 1);
            ast_node_show(node->as.if_stmt.else_branch, depth + 1);
            break;
        case AST_SWITCH:
            ast_node_show(node->as.switch_stmt.subject, depth + 1);
            ast_list_show(node->as.switch_stmt.cases, depth + 1);
            break;
        case AST_SWITCH_CASE:
            ast_list_show(node->as.switch_case.values, depth + 1);
            ast_node_show(node->as.switch_case.body, depth + 1);
            break;
        case AST_WHILE:
            ast_node_show(node->as.while_stmt.condition, depth + 1);
            ast_node_show(node->as.while_stmt.body, depth + 1);
            break;
        case AST_FOR:
            ast_node_show(node->as.for_stmt.start, depth + 1);
            ast_node_show(node->as.for_stmt.end, depth + 1);
            ast_node_show(node->as.for_stmt.body, depth + 1);
            break;
        case AST_PARAM:
            ast_node_show(node->as.param.declared_type, depth + 1);
            ast_node_show(node->as.param.default_value, depth + 1);
            break;
        case AST_FUNC:
            ast_list_show(node->as.func_decl.params, depth + 1);
            ast_node_show(node->as.func_decl.return_type, depth + 1);
            ast_node_show(node->as.func_decl.body, depth + 1);
            break;
        case AST_RETURN:
            ast_node_show(node->as.return_stmt.value, depth + 1);
            break;
        case AST_CALL:
            ast_node_show(node->as.call.callee, depth + 1);
            ast_list_show(node->as.call.args, depth + 1);
            break;
        case AST_NAMED_ARG:
            ast_node_show(node->as.named_arg.value, depth + 1);
            break;
        case AST_FIELD:
            ast_node_show(node->as.field.declared_type, depth + 1);
            ast_node_show(node->as.field.default_value, depth + 1);
            break;
        case AST_STRUCT:
            ast_node_show(node->as.struct_decl.base_type, depth + 1);
            ast_list_show(node->as.struct_decl.fields, depth + 1);
            ast_list_show(node->as.struct_decl.constants, depth + 1);
            ast_list_show(node->as.struct_decl.methods, depth + 1);
            break;
        case AST_ENUM:
            ast_list_show(node->as.enum_decl.variants, depth + 1);
            break;
        case AST_ENUM_VARIANT:
            ast_node_show(node->as.enum_variant.value, depth + 1);
            break;
        case AST_MEMBER:
            ast_node_show(node->as.member.object, depth + 1);
            break;
        case AST_CAST:
            ast_node_show(node->as.cast.target_type, depth + 1);
            ast_node_show(node->as.cast.expression, depth + 1);
            break;
        case AST_EXTENSION:
            ast_list_show(node->as.extension_decl.fields, depth + 1);
            ast_list_show(node->as.extension_decl.constants, depth + 1);
            ast_list_show(node->as.extension_decl.methods, depth + 1);
            ast_list_show(node->as.extension_decl.variants, depth + 1);
            break;
        case AST_SIZEOF:
            ast_node_show(node->as.sizeof_expr.target_type, depth + 1);
            ast_node_show(node->as.sizeof_expr.expr, depth + 1);
            break;
        case AST_ALLOC:
            ast_node_show(node->as.alloc_expr.target_type, depth + 1);
            ast_node_show(node->as.alloc_expr.count, depth + 1);
            break;
        case AST_TYPE:
            ast_node_show(node->as.type.array_size_expr, depth + 1);
            ast_list_show(node->as.type.fn_params, depth + 1);
            ast_node_show(node->as.type.fn_return, depth + 1);
            break;
        case AST_INDEX:
            ast_node_show(node->as.index_expr.object, depth + 1);
            ast_node_show(node->as.index_expr.index, depth + 1);
            break;
        case AST_ARRAY_LITERAL:
            ast_list_show(node->as.array_literal.elements, depth + 1);
            break;
        default:
            break;
    }
}

void ast_list_init(ASTList *list) {
    if (list == NULL)
        return;

    list->items = NULL;
    list->size = 0;
    list->capacity = 0;
}

int ast_list_push(ASTList *list, ASTNode *node) {
    if (list == NULL || node == NULL)
        return 0;

    if (list->size == list->capacity) {
        size_t new_capacity = list->capacity == 0 ? 8 : list->capacity * 2;
        if (new_capacity < list->capacity ||
            new_capacity > (size_t)-1 / sizeof *list->items)
            return 0;

        ASTNode **items = realloc(list->items, new_capacity * sizeof *items);
        if (items == NULL)
            return 0;

        list->items = items;
        list->capacity = new_capacity;
    }

    list->items[list->size++] = node;
    return 1;
}

void ast_list_clear(ASTList *list) {
    if (list == NULL)
        return;

    for (size_t i = 0; i < list->size; i++)
        ast_node_destroy(list->items[i]);

    free(list->items);
    ast_list_init(list);
}

void ast_list_destroy(ASTList *list) {
    if (list == NULL)
        return;

    ast_list_clear(list);
    free(list);
}

void ast_list_show(const ASTList *list, size_t depth) {
    if (list == NULL)
        return;

    for (size_t i = 0; i < list->size; i++)
        ast_node_show(list->items[i], depth);
}

/*================================= PARSER ==================================*/

void parser_init(Parser *parser, const TokenList *tokens,
                 const DiagnosticSource *source,
                 DiagnosticList *diagnostics,
                 NellAPI *api) {
    if (parser == NULL)
        return;

    parser->token_list = tokens;
    parser->source = source;
    parser->diagnostics = diagnostics;
    parser->api = api;
    parser->pos = 0;
    parser->level = 0;
    parser->group_depth = 0;
    parser->panic_mode = 0;
    parser->has_error = 0;
}

void parser_report_error(Parser *parser, const Token *token,
                         const char *message) {
    if (parser == NULL || message == NULL)
        return;

    parser->has_error = 1;
    if (parser->panic_mode)
        return;
    parser->panic_mode = 1;

    if (parser->diagnostics == NULL)
        return;

    if (token == NULL)
        token = parser_peek(parser);

    SourceSpan span = {0};
    if (token != NULL) {
        span = span_from_token(token);
    } else if (parser->source != NULL) {
        span.offset = parser->source->length;
        span.line = 1;
        span.column = 1;
        for (size_t i = 0; i < parser->source->length; i++) {
            if (parser->source->text[i] == '\n') {
                span.line++;
                span.column = 1;
            } else {
                span.column++;
            }
        }
    }

    diagnostics_add(parser->diagnostics, parser->source, DIAGNOSTIC_PARSER,
                    DIAGNOSTIC_ERROR, span, "%s", message);
}

const Token *parser_peek_offset(const Parser *parser, size_t offset) {
    if (parser == NULL || parser->token_list == NULL ||
        parser->pos >= parser->token_list->size ||
        offset >= parser->token_list->size - parser->pos)
        return NULL;

    return &parser->token_list->items[parser->pos + offset];
}

const Token *parser_peek(const Parser *parser) {
    return parser_peek_offset(parser, 0);
}

const Token *parser_advance(Parser *parser) {
    const Token *token = parser_peek(parser);
    if (token != NULL && token->kind != TOKEN_EOF)
        parser->pos++;
    return token;
}

int parser_match(Parser *parser, TokenKind kind) {
    const Token *token = parser_peek(parser);
    if (token == NULL || token->kind != kind)
        return 0;

    parser_advance(parser);
    return 1;
}

const Token *parser_expect(Parser *parser, TokenKind kind,
                           const char *message) {
    const Token *token = parser_peek(parser);
    if (token != NULL && token->kind == kind)
        return parser_advance(parser);

    parser_report_error(parser, token, message);
    return NULL;
}

int parser_has_line_break(const Parser *parser) {
    if (parser == NULL || parser->token_list == NULL || parser->pos == 0)
        return 0;

    const Token *cur = parser_peek(parser);
    if (cur == NULL)
        return 0;

    const Token *prev = &parser->token_list->items[parser->pos - 1];
    return cur->line > prev->line;
}

void parser_synchronize(Parser *parser) {
    if (parser == NULL || parser->token_list == NULL)
        return;

    const Token *cur = parser_peek(parser);
    if (cur == NULL || cur->kind == TOKEN_EOF || parser_has_line_break(parser)) {
        parser->panic_mode = 0;
        return;
    }

    unsigned int error_line = cur->line;
    for (;;) {
        cur = parser_peek(parser);
        if (cur == NULL || cur->kind == TOKEN_EOF || cur->line > error_line ||
            cur->kind == TOKEN_RBRACE)
            break;
        if (parser_match(parser, TOKEN_SEMICOLON))
            break;
        parser_advance(parser);
    }

    parser->panic_mode = 0;
}

static int match_statement_end(Parser *parser) {
    if (parser_match(parser, TOKEN_SEMICOLON))
        return 1;

    const Token *token = parser_peek(parser);
    if (token == NULL || token->kind == TOKEN_EOF)
        return 1;

    if (token->kind == TOKEN_RBRACE && parser->level > 0)
        return 1;

    if (parser_has_line_break(parser))
        return 1;

    parser_report_error(parser, token,
                        "esperado ';' ou quebra de linha após a instrução");
    return 0;
}

int parser_parse(Parser *parser, ASTList *out) {
    if (parser == NULL || parser->token_list == NULL || out == NULL)
        return 0;

    for (;;) {
        const Token *token = parser_peek(parser);
        if (token == NULL) {
            parser_report_error(parser, NULL,
                                "fim inesperado da lista de tokens");
            return 0;
        }
        if (token->kind == TOKEN_EOF)
            return !parser->has_error;

        if (token->kind == TOKEN_ERROR) {
            parser_report_error(parser, token,
                                "token inválido recebido pelo parser");
            parser_advance(parser);
            parser_synchronize(parser);
            continue;
        }

        size_t start_pos = parser->pos;
        ASTNode *node = NULL;
        if (!parse_statement(parser, &node)) {
            if (parser->pos == start_pos)
                parser_advance(parser);
            parser_synchronize(parser);
            continue;
        }

        if (node != NULL && !ast_list_push(out, node)) {
            ast_node_destroy(node);
            return 0;
        }
    }
}

/*================================= RULES ===================================*/

static ASTNode *new_ast_node(ASTKind kind, SourceSpan span) {
    ASTNode *node = malloc(sizeof *node);
    if (node == NULL)
        return NULL;
    ast_node_init(node, kind);
    node->span = span;
    return node;
}

static int is_assignable_node(const ASTNode *node) {
    if (node == NULL)
        return 0;
    if (node->kind == AST_GROUP)
        return is_assignable_node(node->as.group.expression);
    if (node->kind == AST_OPERATOR &&
        node->as.operator.symbol.kind == TOKEN_STAR &&
        node->as.operator.left == NULL &&
        node->as.operator.right != NULL)
        return 1;
    if (node->kind == AST_MEMBER)
        return node->as.member.object != NULL;
    return node->kind == AST_IDENTIFIER || node->kind == AST_INDEX;
}

static int type_add_pointer(Parser *parser, ASTNode *type,
                            const Token *star_tok, size_t star_length) {
    if (type->as.type.pointer_level == UINT_MAX) {
        Token err_tok = *star_tok;
        err_tok.kind = TOKEN_STAR;
        if (star_length > 0 && err_tok.length > star_length)
            err_tok.length = star_length;
        parser_report_error(parser, &err_tok,
                            "nível de ponteiro excede o limite suportado");
        return 0;
    }

    type->as.type.pointer_level++;
    SourceSpan star_span = span_from_token(star_tok);
    if (star_length > 0 && star_span.length > star_length)
        star_span.length = star_length;
    type->span = span_merge(type->span, star_span);
    return 1;
}

static int parse_qualified_name(Parser *parser, const char *first_msg,
                                Token *out_ns, Token *out_name,
                                SourceSpan *out_span) {
    const Token *first = parser_expect(parser, TOKEN_IDENTIFIER, first_msg);
    if (first == NULL)
        return 0;

    Token ns = {0};
    Token name = *first;
    SourceSpan span = span_from_token(first);

    if (!parser_has_line_break(parser) && parser_match(parser, TOKEN_DOT)) {
        const Token *member = parser_expect(parser, TOKEN_IDENTIFIER,
                                            "esperado nome do tipo após '.'");
        if (member == NULL)
            return 0;
        ns = *first;
        name = *member;
        span = span_merge(span_from_token(first), span_from_token(member));
    }

    *out_ns = ns;
    *out_name = name;
    *out_span = span;
    return 1;
}

static ASTNode *parse_function_type(Parser *parser) {
    const Token *lparen = parser_expect(parser, TOKEN_LPAREN,
                                        "esperado '(' no tipo função");
    if (lparen == NULL)
        return NULL;
    SourceSpan start_span = span_from_token(lparen);

    ASTList *params = malloc(sizeof *params);
    if (params == NULL)
        return NULL;
    ast_list_init(params);

    parser->group_depth++;
    const Token *next = parser_peek(parser);
    if (next != NULL && next->kind != TOKEN_RPAREN) {
        for (;;) {
            ASTNode *param = parse_type(parser);
            if (param == NULL || !ast_list_push(params, param)) {
                ast_node_destroy(param);
                ast_list_destroy(params);
                parser->group_depth--;
                return NULL;
            }
            if (!parser_match(parser, TOKEN_COMMA))
                break;
        }
    }
    const Token *rparen = parser_expect(
        parser, TOKEN_RPAREN,
        "esperado ')' após os parâmetros do tipo função");
    parser->group_depth--;
    if (rparen == NULL) {
        ast_list_destroy(params);
        return NULL;
    }

    if (!parser_match(parser, TOKEN_ARROW)) {
        parser_report_error(parser, parser_peek(parser),
                            "tipo função exige tipo de retorno explícito com '->'");
        ast_list_destroy(params);
        return NULL;
    }

    ASTNode *ret = parse_type(parser);
    if (ret == NULL) {
        ast_list_destroy(params);
        return NULL;
    }

    ASTNode *type = new_ast_node(AST_TYPE, span_merge(start_span, ret->span));
    if (type == NULL) {
        ast_node_destroy(ret);
        ast_list_destroy(params);
        return NULL;
    }
    type->as.type.is_function = 1;
    type->as.type.fn_params = params;
    type->as.type.fn_return = ret;
    return type;
}

ASTNode *parse_type(Parser *parser) {
    if (parser == NULL)
        return NULL;

    {
        const Token *first = parser_peek(parser);
        if (first != NULL && first->kind == TOKEN_LPAREN)
            return parse_function_type(parser);
    }

    Token ns = {0};
    Token name = {0};
    SourceSpan span = {0};
    if (!parse_qualified_name(parser, "esperado um tipo", &ns, &name, &span))
        return NULL;

    ASTNode *type = new_ast_node(AST_TYPE, span);
    if (type == NULL)
        return NULL;
    type->as.type.namespace_name = ns;
    type->as.type.name = name;

    while (!parser_has_line_break(parser) && parser_match(parser, TOKEN_STAR)) {
        const Token *star_tok = &parser->token_list->items[parser->pos - 1];
        if (!type_add_pointer(parser, type, star_tok, star_tok->length)) {
            ast_node_destroy(type);
            return NULL;
        }
    }

    if (!parser_has_line_break(parser) && parser_match(parser, TOKEN_LBRACKET)) {
        parser->group_depth++;
        const Token *next = parser_peek(parser);
        if (next != NULL && next->kind == TOKEN_RBRACKET) {
            const Token *rbracket = parser_advance(parser);
            parser->group_depth--;
            type->as.type.is_unsized_array = 1;
            type->span = span_merge(type->span, span_from_token(rbracket));
        } else {
            ASTNode *size_expr = parse_expression(parser);
            if (size_expr == NULL) {
                parser->group_depth--;
                ast_node_destroy(type);
                return NULL;
            }
            const Token *rbracket = parser_expect(parser, TOKEN_RBRACKET,
                                                  "esperado ']' após o tamanho do array");
            parser->group_depth--;
            if (rbracket == NULL) {
                ast_node_destroy(size_expr);
                ast_node_destroy(type);
                return NULL;
            }
            type->as.type.array_size_expr = size_expr;
            type->span = span_merge(type->span, span_from_token(rbracket));
        }
    }

    return type;
}

ASTNode *parse_variable(Parser *parser) {
    if (parser == NULL)
        return NULL;

    int is_const = parser_match(parser, TOKEN_KW_LET);
    if (!is_const && !parser_match(parser, TOKEN_KW_VAR))
        return NULL;

    const Token *kw_tok = &parser->token_list->items[parser->pos - 1];
    const Token *name_tok = parser_expect(
        parser, TOKEN_IDENTIFIER,
        is_const ? "esperado um identificador depois de 'let'"
                 : "esperado um identificador depois de 'var'");
    if (name_tok == NULL)
        return NULL;

    ASTNode *variable = new_ast_node(AST_VARIABLE, span_from_token(kw_tok));
    if (variable == NULL)
        return NULL;
    variable->as.variable.name = *name_tok;
    variable->as.variable.is_const = is_const;

    if (parser_match(parser, TOKEN_COLON_ASSIGN)) {
        const Token *op_tok = &parser->token_list->items[parser->pos - 1];
        variable->as.variable.infer_type = 1;
        if (parser_has_line_break(parser)) {
            parser_report_error(parser, op_tok,
                                "esperado um valor depois de ':='");
            ast_node_destroy(variable);
            return NULL;
        }
        variable->as.variable.initializer = parse_rvalue(parser);
        if (variable->as.variable.initializer == NULL) {
            ast_node_destroy(variable);
            return NULL;
        }
    } else if (parser_match(parser, TOKEN_COLON)) {
        ASTNode *type = parse_type(parser);
        if (type == NULL) {
            ast_node_destroy(variable);
            return NULL;
        }
        variable->as.variable.declared_type = type;

        int has_initializer = 0;
        Token eq_tok = {0};
        if (parser_match(parser, TOKEN_ASSIGN)) {
            eq_tok = parser->token_list->items[parser->pos - 1];
            has_initializer = 1;
        } else if (type->as.type.array_size_expr == NULL &&
                   !type->as.type.is_unsized_array &&
                   !parser_has_line_break(parser) &&
                   parser_match(parser, TOKEN_STAR_ASSIGN)) {
            const Token *op_tok = &parser->token_list->items[parser->pos - 1];
            if (!type_add_pointer(parser, type, op_tok, 1)) {
                ast_node_destroy(variable);
                return NULL;
            }
            eq_tok = *op_tok;
            eq_tok.kind = TOKEN_ASSIGN;
            if (eq_tok.length > 1) {
                if (eq_tok.text != NULL)
                    eq_tok.text += 1;
                eq_tok.length -= 1;
                eq_tok.offset += 1;
                eq_tok.column += 1;
            }
            has_initializer = 1;
        }

        if (is_const && !has_initializer) {
            parser_report_error(parser, parser_peek(parser),
                                "constante exige inicialização com '='");
            ast_node_destroy(variable);
            return NULL;
        }

        if (has_initializer) {
            if (parser_has_line_break(parser)) {
                parser_report_error(parser, &eq_tok,
                                    "esperado um valor depois de '='");
                ast_node_destroy(variable);
                return NULL;
            }
            variable->as.variable.initializer = parse_rvalue(parser);
            if (variable->as.variable.initializer == NULL) {
                ast_node_destroy(variable);
                return NULL;
            }
        }
    } else {
        parser_report_error(
            parser, parser_peek(parser),
            is_const ? "esperado ':' ou ':=' depois do nome da constante"
                     : "esperado ':' ou ':=' depois do nome da variável");
        ast_node_destroy(variable);
        return NULL;
    }

    if (!match_statement_end(parser)) {
        ast_node_destroy(variable);
        return NULL;
    }

    variable->span = span_merge(variable->span,
                                span_from_token(&parser->token_list->items[parser->pos - 1]));
    return variable;
}

ASTNode *parse_block(Parser *parser) {
    if (parser == NULL)
        return NULL;

    const Token *lbrace = parser_expect(parser, TOKEN_LBRACE,
                                        "esperado '{' para abrir o bloco");
    if (lbrace == NULL)
        return NULL;

    ASTList *stmts = malloc(sizeof *stmts);
    if (stmts == NULL)
        return NULL;
    ast_list_init(stmts);

    parser->level++;
    for (;;) {
        const Token *tok = parser_peek(parser);
        if (tok == NULL || tok->kind == TOKEN_EOF || tok->kind == TOKEN_RBRACE)
            break;

        if (tok->kind == TOKEN_ERROR) {
            parser_report_error(parser, tok,
                                "token inválido recebido pelo parser");
            parser_advance(parser);
            parser_synchronize(parser);
            continue;
        }

        size_t start_pos = parser->pos;
        ASTNode *stmt = NULL;
        if (!parse_statement(parser, &stmt)) {
            if (parser->pos == start_pos) {
                const Token *cur = parser_peek(parser);
                if (cur == NULL || cur->kind == TOKEN_EOF ||
                    cur->kind == TOKEN_RBRACE)
                    break;
                parser_advance(parser);
            }
            parser_synchronize(parser);
            continue;
        }

        if (stmt != NULL && !ast_list_push(stmts, stmt)) {
            ast_node_destroy(stmt);
            ast_list_destroy(stmts);
            parser->level--;
            return NULL;
        }
    }
    parser->level--;

    const Token *rbrace = parser_expect(parser, TOKEN_RBRACE,
                                        "esperado '}' para fechar o bloco");
    if (rbrace == NULL) {
        ast_list_destroy(stmts);
        return NULL;
    }

    ASTNode *block = new_ast_node(AST_BLOCK,
                                  span_merge(span_from_token(lbrace),
                                             span_from_token(rbrace)));
    if (block == NULL) {
        ast_list_destroy(stmts);
        return NULL;
    }
    block->as.block.statements = stmts;
    return block;
}

static ASTNode *parse_block_or_named_block(Parser *parser,
                                           const char *missing_msg);
static ASTNode *parse_expression_prec(Parser *parser, int min_prec);
static ASTNode *parse_expression_prec_continue(Parser *parser, ASTNode *left,
                                               int min_prec);

static ASTNode *parse_switch_body(Parser *parser, const Token *if_tok,
                                  ASTNode *subject) {
    if (parser_expect(parser, TOKEN_LBRACE,
                      "esperado '{' após '==' no 'if'") == NULL) {
        ast_node_destroy(subject);
        return NULL;
    }

    ASTList *cases = malloc(sizeof *cases);
    if (cases == NULL) {
        ast_node_destroy(subject);
        return NULL;
    }
    ast_list_init(cases);

    parser->level++;
    for (;;) {
        while (parser_match(parser, TOKEN_SEMICOLON)) { }

        const Token *tok = parser_peek(parser);
        if (tok == NULL || tok->kind == TOKEN_EOF || tok->kind == TOKEN_RBRACE)
            break;

        const Token *case_tok = parser_expect(
            parser, TOKEN_KW_CASE, "esperado 'case' ou '}' no bloco 'if ... =='");
        if (case_tok == NULL) {
            parser->level--;
            ast_list_destroy(cases);
            ast_node_destroy(subject);
            return NULL;
        }

        ASTList *values = NULL;
        const Token *next = parser_peek(parser);
        if (next == NULL ||
            (next->kind != TOKEN_LBRACE && next->kind != TOKEN_NAMED_BLOCK)) {
            values = malloc(sizeof *values);
            if (values == NULL) {
                parser->level--;
                ast_list_destroy(cases);
                ast_node_destroy(subject);
                return NULL;
            }
            ast_list_init(values);

            for (;;) {
                const Token *vtok = parser_peek(parser);
                if (vtok == NULL || vtok->kind == TOKEN_EOF ||
                    vtok->kind == TOKEN_COMMA || vtok->kind == TOKEN_LBRACE ||
                    vtok->kind == TOKEN_NAMED_BLOCK) {
                    parser_report_error(parser, vtok != NULL ? vtok : case_tok,
                                        "esperada uma expressão de valor após 'case'");
                    parser->level--;
                    ast_list_destroy(values);
                    ast_list_destroy(cases);
                    ast_node_destroy(subject);
                    return NULL;
                }

                ASTNode *val = parse_expression(parser);
                if (val == NULL || !ast_list_push(values, val)) {
                    ast_node_destroy(val);
                    parser->level--;
                    ast_list_destroy(values);
                    ast_list_destroy(cases);
                    ast_node_destroy(subject);
                    return NULL;
                }

                if (!parser_match(parser, TOKEN_COMMA))
                    break;
            }
        }

        const char *missing_body_msg = values == NULL
            ? "esperado '{' ou bloco nomeado após 'case'"
            : "esperado '{' ou bloco nomeado após os valores de 'case'";
        ASTNode *body = parse_block_or_named_block(parser, missing_body_msg);
        if (body == NULL) {
            parser->level--;
            ast_list_destroy(values);
            ast_list_destroy(cases);
            ast_node_destroy(subject);
            return NULL;
        }

        ASTNode *case_node = new_ast_node(
            AST_SWITCH_CASE, span_merge(span_from_token(case_tok), body->span));
        if (case_node == NULL) {
            parser->level--;
            ast_node_destroy(body);
            ast_list_destroy(values);
            ast_list_destroy(cases);
            ast_node_destroy(subject);
            return NULL;
        }
        case_node->as.switch_case.values = values;
        case_node->as.switch_case.body = body;

        if (!ast_list_push(cases, case_node)) {
            parser->level--;
            ast_node_destroy(case_node);
            ast_list_destroy(cases);
            ast_node_destroy(subject);
            return NULL;
        }
    }
    parser->level--;

    const Token *rbrace = parser_expect(parser, TOKEN_RBRACE,
                                        "esperado '}' para fechar o bloco 'if ... =='");
    if (rbrace == NULL) {
        ast_list_destroy(cases);
        ast_node_destroy(subject);
        return NULL;
    }

    ASTNode *sw = new_ast_node(
        AST_SWITCH, span_merge(span_from_token(if_tok), span_from_token(rbrace)));
    if (sw == NULL) {
        ast_list_destroy(cases);
        ast_node_destroy(subject);
        return NULL;
    }
    sw->as.switch_stmt.subject = subject;
    sw->as.switch_stmt.cases = cases;
    return sw;
}

ASTNode *parse_if(Parser *parser) {
    if (parser == NULL || !parser_match(parser, TOKEN_KW_IF))
        return NULL;

    const Token *if_tok = &parser->token_list->items[parser->pos - 1];
    const Token *next = parser_peek(parser);
    if (next == NULL || next->kind == TOKEN_EOF ||
        next->kind == TOKEN_LBRACE || next->kind == TOKEN_NAMED_BLOCK) {
        parser_report_error(parser, next,
                            "esperada uma condição depois de 'if'");
        return NULL;
    }

    ASTNode *lhs = parse_expression_prec(parser, 21);
    if (lhs == NULL)
        return NULL;

    const Token *after_lhs = parser_peek(parser);
    const Token *after_eq = parser_peek_offset(parser, 1);
    if (after_lhs != NULL && after_lhs->kind == TOKEN_EQUALS &&
        after_eq != NULL && after_eq->kind == TOKEN_LBRACE) {
        parser_advance(parser); /* '==' */
        return parse_switch_body(parser, if_tok, lhs);
    }

    ASTNode *condition = parse_expression_prec_continue(parser, lhs, 1);
    if (condition == NULL)
        return NULL;

    ASTNode *then_branch = parse_block_or_named_block(
        parser, "esperado '{' ou bloco nomeado após a condição do 'if'");
    if (then_branch == NULL) {
        ast_node_destroy(condition);
        return NULL;
    }

    ASTNode *else_branch = NULL;
    if (parser_match(parser, TOKEN_KW_ELSE)) {
        const Token *after_else = parser_peek(parser);
        if (after_else != NULL && after_else->kind == TOKEN_KW_IF) {
            else_branch = parse_if(parser);
        } else if (after_else != NULL &&
                   (after_else->kind == TOKEN_LBRACE ||
                    after_else->kind == TOKEN_NAMED_BLOCK)) {
            else_branch = parse_block_or_named_block(
                parser, "esperado '{', bloco nomeado ou 'if' após 'else'");
        } else {
            parser_report_error(parser, after_else,
                                "esperado '{', bloco nomeado ou 'if' após 'else'");
            ast_node_destroy(condition);
            ast_node_destroy(then_branch);
            return NULL;
        }

        if (else_branch == NULL) {
            ast_node_destroy(condition);
            ast_node_destroy(then_branch);
            return NULL;
        }
    }

    SourceSpan end_span = else_branch != NULL ? else_branch->span
                                              : then_branch->span;
    ASTNode *if_node = new_ast_node(AST_IF,
                                    span_merge(span_from_token(if_tok),
                                               end_span));
    if (if_node == NULL) {
        ast_node_destroy(condition);
        ast_node_destroy(then_branch);
        ast_node_destroy(else_branch);
        return NULL;
    }

    if_node->as.if_stmt.condition = condition;
    if_node->as.if_stmt.then_branch = then_branch;
    if_node->as.if_stmt.else_branch = else_branch;
    return if_node;
}

ASTNode *parse_while(Parser *parser) {
    if (parser == NULL || !parser_match(parser, TOKEN_KW_WHILE))
        return NULL;

    const Token *while_tok = &parser->token_list->items[parser->pos - 1];
    const Token *next = parser_peek(parser);
    if (next == NULL || next->kind == TOKEN_EOF ||
        next->kind == TOKEN_LBRACE || next->kind == TOKEN_NAMED_BLOCK) {
        parser_report_error(parser, next,
                            "esperada uma condição depois de 'while'");
        return NULL;
    }

    ASTNode *condition = parse_expression(parser);
    if (condition == NULL)
        return NULL;

    ASTNode *body = parse_block_or_named_block(
        parser, "esperado '{' ou bloco nomeado após a condição do 'while'");
    if (body == NULL) {
        ast_node_destroy(condition);
        return NULL;
    }

    ASTNode *while_node = new_ast_node(AST_WHILE,
                                       span_merge(span_from_token(while_tok),
                                                  body->span));
    if (while_node == NULL) {
        ast_node_destroy(condition);
        ast_node_destroy(body);
        return NULL;
    }

    while_node->as.while_stmt.condition = condition;
    while_node->as.while_stmt.body = body;
    return while_node;
}

static int parse_named_block_node(Parser *parser, ASTNode **out) {
    const Token *nb_tok = parser_advance(parser);
    const NamedBlock *block = nb_tok->block;
    if (block == NULL) {
        parser_report_error(parser, nb_tok, "bloco nomeado não registrado");
        return 0;
    }

    *out = NULL;
    if (block->parse != NULL) {
        ASTNode *custom_node = NULL;
        if (!block->parse(block, nb_tok->token_list, parser,
                          &custom_node)) {
            ast_node_destroy(custom_node);
            parser->has_error = 1;
            return 0;
        }
        if (custom_node != NULL) {
            if (custom_node->span.length == 0)
                custom_node->span = span_from_token(nb_tok);
            if ((custom_node->kind == AST_CUSTOM ||
                 custom_node->kind >= AST_USER_BASE) &&
                custom_node->as.custom.block == NULL)
                custom_node->as.custom.block = block;
        }
        *out = custom_node;
    } else if (block->sema != NULL || block->emit != NULL) {
        ASTNode *custom_node = new_ast_node(AST_CUSTOM,
                                            span_from_token(nb_tok));
        if (custom_node == NULL)
            return 0;
        custom_node->as.custom.block = block;
        custom_node->as.custom.data = NULL;
        *out = custom_node;
    }
    return 1;
}

static ASTNode *parse_block_or_named_block(Parser *parser,
                                           const char *missing_msg) {
    const Token *next = parser_peek(parser);
    if (next != NULL && next->kind == TOKEN_LBRACE)
        return parse_block(parser);

    if (next != NULL && next->kind == TOKEN_NAMED_BLOCK) {
        SourceSpan nb_span = span_from_token(next);
        ASTNode *custom_node = NULL;
        if (!parse_named_block_node(parser, &custom_node))
            return NULL;

        ASTList *stmts = malloc(sizeof *stmts);
        if (stmts == NULL) {
            ast_node_destroy(custom_node);
            return NULL;
        }
        ast_list_init(stmts);
        if (custom_node != NULL && !ast_list_push(stmts, custom_node)) {
            ast_node_destroy(custom_node);
            ast_list_destroy(stmts);
            return NULL;
        }

        ASTNode *block = new_ast_node(
            AST_BLOCK, custom_node != NULL ? custom_node->span : nb_span);
        if (block == NULL) {
            ast_list_destroy(stmts);
            return NULL;
        }
        block->as.block.statements = stmts;
        return block;
    }

    parser_report_error(parser, next, missing_msg);
    return NULL;
}

ASTNode *parse_for(Parser *parser) {
    if (parser == NULL || !parser_match(parser, TOKEN_KW_FOR))
        return NULL;

    const Token *for_tok = &parser->token_list->items[parser->pos - 1];
    Token iter_name = {0};
    int has_iter_name = 0;

    const Token *next = parser_peek(parser);
    if (next != NULL && next->kind == TOKEN_COMMA) {
        parser_report_error(parser, next,
                            "esperado identificador antes de ',' no 'for'");
        return NULL;
    }

    const Token *after = parser_peek_offset(parser, 1);
    if (next != NULL && next->kind == TOKEN_IDENTIFIER &&
        after != NULL && after->kind == TOKEN_COMMA) {
        iter_name = *parser_advance(parser);
        has_iter_name = 1;
        parser_advance(parser); /* ',' */

        next = parser_peek(parser);
        if (next == NULL || next->kind == TOKEN_EOF ||
            next->kind == TOKEN_DOT_DOT || next->kind == TOKEN_LBRACE ||
            next->kind == TOKEN_NAMED_BLOCK || next->kind == TOKEN_COMMA) {
            parser_report_error(parser, next,
                                "esperada uma expressão inicial depois de ',' no 'for'");
            return NULL;
        }
    } else if (next == NULL || next->kind == TOKEN_EOF ||
               next->kind == TOKEN_DOT_DOT || next->kind == TOKEN_LBRACE ||
               next->kind == TOKEN_NAMED_BLOCK) {
        parser_report_error(parser, next,
                            "esperada uma expressão inicial depois de 'for'");
        return NULL;
    }

    ASTNode *start = parse_expression(parser);
    if (start == NULL)
        return NULL;

    if (parser_expect(parser, TOKEN_DOT_DOT,
                      "esperado '..' no intervalo do 'for'") == NULL) {
        ast_node_destroy(start);
        return NULL;
    }

    next = parser_peek(parser);
    if (next == NULL || next->kind == TOKEN_EOF ||
        next->kind == TOKEN_LBRACE || next->kind == TOKEN_NAMED_BLOCK) {
        parser_report_error(parser, next,
                            "esperada uma expressão final depois de '..'");
        ast_node_destroy(start);
        return NULL;
    }

    ASTNode *end = parse_expression(parser);
    if (end == NULL) {
        ast_node_destroy(start);
        return NULL;
    }

    ASTNode *body = parse_block_or_named_block(
        parser, "esperado '{' após o intervalo do 'for'");
    if (body == NULL) {
        ast_node_destroy(start);
        ast_node_destroy(end);
        return NULL;
    }

    ASTNode *for_node = new_ast_node(AST_FOR,
                                     span_merge(span_from_token(for_tok),
                                                body->span));
    if (for_node == NULL) {
        ast_node_destroy(start);
        ast_node_destroy(end);
        ast_node_destroy(body);
        return NULL;
    }

    for_node->as.for_stmt.iter_name = iter_name;
    for_node->as.for_stmt.has_iter_name = has_iter_name;
    for_node->as.for_stmt.start = start;
    for_node->as.for_stmt.end = end;
    for_node->as.for_stmt.body = body;
    return for_node;
}

static int is_overloadable_operator_token(TokenKind kind) {
    switch (kind) {
        case TOKEN_PLUS:
        case TOKEN_MINUS:
        case TOKEN_STAR:
        case TOKEN_SLASH:
        case TOKEN_PERCENT:
        case TOKEN_EQUALS:
        case TOKEN_NOT_EQUAL:
        case TOKEN_LESS:
        case TOKEN_LESS_EQUAL:
        case TOKEN_GREATER:
        case TOKEN_GREATER_EQUAL:
        case TOKEN_PLUS_ASSIGN:
        case TOKEN_MINUS_ASSIGN:
        case TOKEN_STAR_ASSIGN:
        case TOKEN_SLASH_ASSIGN:
        case TOKEN_PERCENT_ASSIGN:
        case TOKEN_NOT:
            return 1;
        default:
            return 0;
    }
}

ASTNode *parse_func(Parser *parser) {
    if (parser == NULL)
        return NULL;

    int is_mutating = 0;
    const Token *start_tok = NULL;
    if (parser_match(parser, TOKEN_KW_MUTATING)) {
        is_mutating = 1;
        start_tok = &parser->token_list->items[parser->pos - 1];
        if (parser_expect(parser, TOKEN_KW_FUNC,
                          "esperado 'func' depois de 'mutating'") == NULL)
            return NULL;
    } else if (parser_match(parser, TOKEN_KW_FUNC)) {
        start_tok = &parser->token_list->items[parser->pos - 1];
    } else {
        return NULL;
    }

    const Token *name_tok = parser_peek(parser);
    int is_operator = 0;
    if (name_tok != NULL && name_tok->kind == TOKEN_IDENTIFIER) {
        name_tok = parser_advance(parser);
    } else if (name_tok != NULL &&
               is_overloadable_operator_token(name_tok->kind)) {
        name_tok = parser_advance(parser);
        is_operator = 1;
    } else {
        parser_report_error(parser, name_tok,
                            "esperado um nome de função depois de 'func'");
        return NULL;
    }

    if (parser_expect(parser, TOKEN_LPAREN,
                      "esperado '(' após o nome da função") == NULL)
        return NULL;

    ASTList *params = malloc(sizeof *params);
    if (params == NULL)
        return NULL;
    ast_list_init(params);

    const Token *next = parser_peek(parser);
    if (next != NULL && next->kind != TOKEN_RPAREN) {
        for (;;) {
            const Token *param_name = parser_expect(parser, TOKEN_IDENTIFIER,
                                                    "esperado nome do parâmetro");
            if (param_name == NULL) {
                ast_list_destroy(params);
                return NULL;
            }

            if (parser_expect(parser, TOKEN_COLON,
                              "esperado ':' após o nome do parâmetro") == NULL) {
                ast_list_destroy(params);
                return NULL;
            }

            ASTNode *param_type = parse_type(parser);
            if (param_type == NULL) {
                ast_list_destroy(params);
                return NULL;
            }

            int has_default = 0;
            if (parser_match(parser, TOKEN_ASSIGN)) {
                has_default = 1;
            } else if (!parser_has_line_break(parser) &&
                       parser_match(parser, TOKEN_STAR_ASSIGN)) {
                const Token *op_tok = &parser->token_list->items[parser->pos - 1];
                if (!type_add_pointer(parser, param_type, op_tok, 1)) {
                    ast_node_destroy(param_type);
                    ast_list_destroy(params);
                    return NULL;
                }
                has_default = 1;
            }

            ASTNode *default_value = NULL;
            if (has_default) {
                parser->group_depth++;
                default_value = parse_expression(parser);
                parser->group_depth--;
                if (default_value == NULL) {
                    ast_node_destroy(param_type);
                    ast_list_destroy(params);
                    return NULL;
                }
            }

            SourceSpan end_span = default_value != NULL
                ? default_value->span
                : param_type->span;
            ASTNode *param = new_ast_node(AST_PARAM,
                                          span_merge(span_from_token(param_name),
                                                     end_span));
            if (param == NULL) {
                ast_node_destroy(default_value);
                ast_node_destroy(param_type);
                ast_list_destroy(params);
                return NULL;
            }
            param->as.param.name = *param_name;
            param->as.param.declared_type = param_type;
            param->as.param.default_value = default_value;

            if (!ast_list_push(params, param)) {
                ast_node_destroy(param);
                ast_list_destroy(params);
                return NULL;
            }

            if (!parser_match(parser, TOKEN_COMMA))
                break;
        }
    }

    if (parser_expect(parser, TOKEN_RPAREN,
                      "esperado ')' após os parâmetros da função") == NULL) {
        ast_list_destroy(params);
        return NULL;
    }

    ASTNode *return_type = NULL;
    if (parser_match(parser, TOKEN_ARROW)) {
        return_type = parse_type(parser);
        if (return_type == NULL) {
            ast_list_destroy(params);
            return NULL;
        }
    }

    ASTNode *body = parse_block_or_named_block(
        parser, "esperado '{' para abrir o corpo da função");
    if (body == NULL) {
        ast_node_destroy(return_type);
        ast_list_destroy(params);
        return NULL;
    }

    ASTNode *func_node = new_ast_node(AST_FUNC,
                                      span_merge(span_from_token(start_tok),
                                                 body->span));
    if (func_node == NULL) {
        ast_node_destroy(return_type);
        ast_node_destroy(body);
        ast_list_destroy(params);
        return NULL;
    }

    func_node->as.func_decl.name = *name_tok;
    func_node->as.func_decl.params = params;
    func_node->as.func_decl.return_type = return_type;
    func_node->as.func_decl.body = body;
    func_node->as.func_decl.is_operator = is_operator;
    func_node->as.func_decl.is_mutating = is_mutating;
    return func_node;
}

ASTNode *parse_return(Parser *parser) {
    if (parser == NULL || !parser_match(parser, TOKEN_KW_RETURN))
        return NULL;

    const Token *ret_tok = &parser->token_list->items[parser->pos - 1];
    ASTNode *value = NULL;
    const Token *next = parser_peek(parser);
    if (next != NULL && next->kind != TOKEN_EOF &&
        next->kind != TOKEN_SEMICOLON && next->kind != TOKEN_RBRACE &&
        !parser_has_line_break(parser)) {
        value = parse_expression(parser);
        if (value == NULL)
            return NULL;
    }

    if (!match_statement_end(parser)) {
        ast_node_destroy(value);
        return NULL;
    }

    SourceSpan span = value != NULL
        ? span_merge(span_from_token(ret_tok), value->span)
        : span_from_token(ret_tok);
    ASTNode *ret_node = new_ast_node(AST_RETURN, span);
    if (ret_node == NULL) {
        ast_node_destroy(value);
        return NULL;
    }

    ret_node->as.return_stmt.value = value;
    return ret_node;
}

static void destroy_member_lists(ASTList *fields, ASTList *methods,
                                 ASTList *constants, ASTList *variants) {
    ast_list_destroy(fields);
    ast_list_destroy(methods);
    ast_list_destroy(constants);
    ast_list_destroy(variants);
}

static ASTNode *parse_enum_variant(Parser *parser) {
    const Token *vname = parser_expect(parser, TOKEN_IDENTIFIER,
                                       "esperado nome do valor do enum");
    ASTNode *val = NULL;
    int variant_ok = 0;

    if (vname != NULL) {
        if (parser_match(parser, TOKEN_ASSIGN)) {
            const Token *eq_tok = &parser->token_list->items[parser->pos - 1];
            if (parser_has_line_break(parser)) {
                parser_report_error(parser, eq_tok,
                                    "esperado um valor depois de '='");
            } else {
                val = parse_expression(parser);
                if (val != NULL)
                    variant_ok = 1;
            }
        } else {
            variant_ok = 1;
        }
    }

    if (variant_ok) {
        if (!parser_match(parser, TOKEN_SEMICOLON) &&
            !parser_match(parser, TOKEN_COMMA)) {
            const Token *next = parser_peek(parser);
            if (next != NULL && next->kind != TOKEN_EOF &&
                next->kind != TOKEN_RBRACE &&
                !parser_has_line_break(parser)) {
                parser_report_error(parser, next,
                                    "esperado ';', ',' ou quebra de linha após o valor do enum");
                variant_ok = 0;
            }
        }
    }

    if (!variant_ok) {
        ast_node_destroy(val);
        return NULL;
    }

    SourceSpan end_span = val != NULL ? val->span : span_from_token(vname);
    ASTNode *variant = new_ast_node(AST_ENUM_VARIANT,
                                    span_merge(span_from_token(vname),
                                               end_span));
    if (variant == NULL) {
        ast_node_destroy(val);
        return NULL;
    }
    variant->as.enum_variant.name = *vname;
    variant->as.enum_variant.value = val;
    return variant;
}

static int parse_struct_members(Parser *parser,
                                const char *open_message,
                                const char *close_message,
                                ASTList **out_fields,
                                ASTList **out_methods,
                                ASTList **out_constants,
                                ASTList **out_variants,
                                const Token **out_rbrace) {
    if (parser_expect(parser, TOKEN_LBRACE, open_message) == NULL)
        return 0;

    ASTList *fields = malloc(sizeof *fields);
    if (fields == NULL)
        return 0;
    ast_list_init(fields);

    ASTList *methods = malloc(sizeof *methods);
    if (methods == NULL) {
        ast_list_destroy(fields);
        return 0;
    }
    ast_list_init(methods);

    ASTList *constants = malloc(sizeof *constants);
    if (constants == NULL) {
        destroy_member_lists(fields, methods, NULL, NULL);
        return 0;
    }
    ast_list_init(constants);

    ASTList *variants = NULL;
    if (out_variants != NULL) {
        variants = malloc(sizeof *variants);
        if (variants == NULL) {
            destroy_member_lists(fields, methods, constants, NULL);
            return 0;
        }
        ast_list_init(variants);
    }

    parser->level++;
    for (;;) {
        const Token *tok = parser_peek(parser);
        if (tok == NULL || tok->kind == TOKEN_EOF || tok->kind == TOKEN_RBRACE)
            break;

        if (tok->kind == TOKEN_ERROR) {
            parser_report_error(parser, tok,
                                "token inválido recebido pelo parser");
            parser_advance(parser);
            parser_synchronize(parser);
            continue;
        }

        size_t start_pos = parser->pos;
        if (tok->kind == TOKEN_KW_FUNC || tok->kind == TOKEN_KW_MUTATING) {
            ASTNode *method = parse_func(parser);
            if (method != NULL && !match_statement_end(parser)) {
                ast_node_destroy(method);
                method = NULL;
            }
            if (method == NULL) {
                if (parser->pos == start_pos) {
                    const Token *cur = parser_peek(parser);
                    if (cur == NULL || cur->kind == TOKEN_EOF ||
                        cur->kind == TOKEN_RBRACE)
                        break;
                    parser_advance(parser);
                }
                parser_synchronize(parser);
                continue;
            }
            if (!ast_list_push(methods, method)) {
                ast_node_destroy(method);
                destroy_member_lists(fields, methods, constants, variants);
                parser->level--;
                return 0;
            }
            continue;
        }

        if (tok->kind == TOKEN_KW_LET) {
            ASTNode *cvar = parse_variable(parser);
            if (cvar == NULL) {
                if (parser->pos == start_pos) {
                    const Token *cur = parser_peek(parser);
                    if (cur == NULL || cur->kind == TOKEN_EOF ||
                        cur->kind == TOKEN_RBRACE)
                        break;
                    parser_advance(parser);
                }
                parser_synchronize(parser);
                continue;
            }
            if (!ast_list_push(constants, cvar)) {
                ast_node_destroy(cvar);
                destroy_member_lists(fields, methods, constants, variants);
                parser->level--;
                return 0;
            }
            continue;
        }

        if (out_variants != NULL && tok->kind == TOKEN_IDENTIFIER) {
            const Token *next = parser_peek_offset(parser, 1);
            if (next == NULL || next->kind == TOKEN_EOF ||
                next->kind == TOKEN_RBRACE || next->kind == TOKEN_ASSIGN ||
                next->kind == TOKEN_COMMA || next->kind == TOKEN_SEMICOLON ||
                next->line > tok->line) {
                ASTNode *variant = parse_enum_variant(parser);
                if (variant == NULL) {
                    if (parser->pos == start_pos) {
                        const Token *cur = parser_peek(parser);
                        if (cur == NULL || cur->kind == TOKEN_EOF ||
                            cur->kind == TOKEN_RBRACE)
                            break;
                        parser_advance(parser);
                    }
                    parser_synchronize(parser);
                    continue;
                }
                if (!ast_list_push(variants, variant)) {
                    ast_node_destroy(variant);
                    destroy_member_lists(fields, methods, constants, variants);
                    parser->level--;
                    return 0;
                }
                continue;
            }
        }

        const Token *field_name = parser_expect(parser, TOKEN_IDENTIFIER,
                                                "esperado nome do campo da struct");
        ASTNode *field_type = NULL;
        ASTNode *default_value = NULL;
        int field_ok = 0;

        if (field_name != NULL &&
            parser_expect(parser, TOKEN_COLON,
                          "esperado ':' após o nome do campo") != NULL) {
            field_type = parse_type(parser);
            if (field_type != NULL) {
                int has_default = 0;
                Token eq_tok = {0};
                if (parser_match(parser, TOKEN_ASSIGN)) {
                    eq_tok = parser->token_list->items[parser->pos - 1];
                    has_default = 1;
                } else if (field_type->as.type.array_size_expr == NULL &&
                           !field_type->as.type.is_unsized_array &&
                           !parser_has_line_break(parser) &&
                           parser_match(parser, TOKEN_STAR_ASSIGN)) {
                    const Token *op_tok =
                        &parser->token_list->items[parser->pos - 1];
                    if (type_add_pointer(parser, field_type, op_tok, 1)) {
                        eq_tok = *op_tok;
                        eq_tok.kind = TOKEN_ASSIGN;
                        if (eq_tok.length > 1) {
                            if (eq_tok.text != NULL)
                                eq_tok.text += 1;
                            eq_tok.length -= 1;
                            eq_tok.offset += 1;
                            eq_tok.column += 1;
                        }
                        has_default = 1;
                    } else {
                        ast_node_destroy(field_type);
                        field_type = NULL;
                    }
                }

                if (field_type != NULL) {
                    if (has_default) {
                        if (parser_has_line_break(parser)) {
                            parser_report_error(parser, &eq_tok,
                                                "esperado um valor depois de '='");
                        } else {
                            default_value = parse_expression(parser);
                            if (default_value != NULL &&
                                match_statement_end(parser)) {
                                field_ok = 1;
                            }
                        }
                    } else if (match_statement_end(parser)) {
                        field_ok = 1;
                    }
                }
            }
        }

        if (!field_ok) {
            ast_node_destroy(default_value);
            ast_node_destroy(field_type);
            if (parser->pos == start_pos) {
                const Token *cur = parser_peek(parser);
                if (cur == NULL || cur->kind == TOKEN_EOF ||
                    cur->kind == TOKEN_RBRACE)
                    break;
                parser_advance(parser);
            }
            parser_synchronize(parser);
            continue;
        }

        SourceSpan end_span = default_value != NULL
            ? default_value->span
            : field_type->span;
        ASTNode *field = new_ast_node(AST_FIELD,
                                      span_merge(span_from_token(field_name),
                                                 end_span));
        if (field == NULL) {
            ast_node_destroy(default_value);
            ast_node_destroy(field_type);
            destroy_member_lists(fields, methods, constants, variants);
            parser->level--;
            return 0;
        }
        field->as.field.name = *field_name;
        field->as.field.declared_type = field_type;
        field->as.field.default_value = default_value;

        if (!ast_list_push(fields, field)) {
            ast_node_destroy(field);
            destroy_member_lists(fields, methods, constants, variants);
            parser->level--;
            return 0;
        }
    }
    parser->level--;

    const Token *rbrace = parser_expect(parser, TOKEN_RBRACE, close_message);
    if (rbrace == NULL) {
        destroy_member_lists(fields, methods, constants, variants);
        return 0;
    }

    *out_fields = fields;
    *out_methods = methods;
    *out_constants = constants;
    if (out_variants != NULL)
        *out_variants = variants;
    *out_rbrace = rbrace;
    return 1;
}

ASTNode *parse_struct(Parser *parser) {
    if (parser == NULL || !parser_match(parser, TOKEN_KW_STRUCT))
        return NULL;

    const Token *struct_tok = &parser->token_list->items[parser->pos - 1];
    const Token *name_tok = parser_expect(parser, TOKEN_IDENTIFIER,
                                          "esperado um nome de struct depois de 'struct'");
    if (name_tok == NULL)
        return NULL;

    ASTNode *base_type = NULL;
    if (parser_match(parser, TOKEN_COLON)) {
        Token ns = {0};
        Token bname = {0};
        SourceSpan bspan = {0};
        if (!parse_qualified_name(parser,
                                  "esperado nome da struct base após ':'",
                                  &ns, &bname, &bspan))
            return NULL;
        base_type = new_ast_node(AST_TYPE, bspan);
        if (base_type == NULL)
            return NULL;
        base_type->as.type.namespace_name = ns;
        base_type->as.type.name = bname;
    }

    ASTList *fields = NULL;
    ASTList *methods = NULL;
    ASTList *constants = NULL;
    const Token *rbrace = NULL;
    if (!parse_struct_members(parser,
                              "esperado '{' para abrir o corpo da struct",
                              "esperado '}' para fechar a struct",
                              &fields, &methods, &constants, NULL, &rbrace)) {
        ast_node_destroy(base_type);
        return NULL;
    }

    ASTNode *struct_node = new_ast_node(AST_STRUCT,
                                        span_merge(span_from_token(struct_tok),
                                                   span_from_token(rbrace)));
    if (struct_node == NULL) {
        ast_node_destroy(base_type);
        ast_list_destroy(fields);
        ast_list_destroy(methods);
        ast_list_destroy(constants);
        return NULL;
    }
    struct_node->as.struct_decl.name = *name_tok;
    struct_node->as.struct_decl.base_type = base_type;
    struct_node->as.struct_decl.fields = fields;
    struct_node->as.struct_decl.methods = methods;
    struct_node->as.struct_decl.constants = constants;
    return struct_node;
}

ASTNode *parse_enum(Parser *parser) {
    if (parser == NULL || !parser_match(parser, TOKEN_KW_ENUM))
        return NULL;

    const Token *enum_tok = &parser->token_list->items[parser->pos - 1];
    const Token *name_tok = parser_expect(parser, TOKEN_IDENTIFIER,
                                          "esperado um nome de enum depois de 'enum'");
    if (name_tok == NULL)
        return NULL;

    if (parser_expect(parser, TOKEN_LBRACE,
                      "esperado '{' para abrir o corpo do enum") == NULL)
        return NULL;

    ASTList *variants = malloc(sizeof *variants);
    if (variants == NULL)
        return NULL;
    ast_list_init(variants);

    parser->level++;
    for (;;) {
        const Token *tok = parser_peek(parser);
        if (tok == NULL || tok->kind == TOKEN_EOF || tok->kind == TOKEN_RBRACE)
            break;

        if (tok->kind == TOKEN_ERROR) {
            parser_report_error(parser, tok,
                                "token inválido recebido pelo parser");
            parser_advance(parser);
            parser_synchronize(parser);
            continue;
        }

        size_t start_pos = parser->pos;
        ASTNode *variant = parse_enum_variant(parser);
        if (variant == NULL) {
            if (parser->pos == start_pos) {
                const Token *cur = parser_peek(parser);
                if (cur == NULL || cur->kind == TOKEN_EOF ||
                    cur->kind == TOKEN_RBRACE)
                    break;
                parser_advance(parser);
            }
            parser_synchronize(parser);
            continue;
        }

        if (!ast_list_push(variants, variant)) {
            ast_node_destroy(variant);
            ast_list_destroy(variants);
            parser->level--;
            return NULL;
        }
    }
    parser->level--;

    const Token *rbrace = parser_expect(parser, TOKEN_RBRACE,
                                        "esperado '}' para fechar o enum");
    if (rbrace == NULL) {
        ast_list_destroy(variants);
        return NULL;
    }

    ASTNode *enum_node = new_ast_node(AST_ENUM,
                                      span_merge(span_from_token(enum_tok),
                                                 span_from_token(rbrace)));
    if (enum_node == NULL) {
        ast_list_destroy(variants);
        return NULL;
    }
    enum_node->as.enum_decl.name = *name_tok;
    enum_node->as.enum_decl.variants = variants;
    return enum_node;
}

ASTNode *parse_extension(Parser *parser) {
    if (parser == NULL || !parser_match(parser, TOKEN_KW_EXTENSION))
        return NULL;

    const Token *ext_tok = &parser->token_list->items[parser->pos - 1];
    Token ns = {0};
    Token target_name = {0};
    SourceSpan target_span = {0};
    if (!parse_qualified_name(parser,
                              "esperado um nome de struct ou enum depois de 'extension'",
                              &ns, &target_name, &target_span))
        return NULL;

    ASTList *fields = NULL;
    ASTList *methods = NULL;
    ASTList *constants = NULL;
    ASTList *variants = NULL;
    const Token *rbrace = NULL;
    if (!parse_struct_members(parser,
                              "esperado '{' para abrir o corpo da extension",
                              "esperado '}' para fechar a extension",
                              &fields, &methods, &constants, &variants,
                              &rbrace)) {
        return NULL;
    }

    ASTNode *ext_node = new_ast_node(AST_EXTENSION,
                                     span_merge(span_from_token(ext_tok),
                                                span_from_token(rbrace)));
    if (ext_node == NULL) {
        destroy_member_lists(fields, methods, constants, variants);
        return NULL;
    }
    ext_node->as.extension_decl.namespace_name = ns;
    ext_node->as.extension_decl.target_name = target_name;
    ext_node->as.extension_decl.fields = fields;
    ext_node->as.extension_decl.methods = methods;
    ext_node->as.extension_decl.constants = constants;
    ext_node->as.extension_decl.variants = variants;
    return ext_node;
}

ASTNode *parse_import(Parser *parser) {
    if (parser == NULL || !parser_match(parser, TOKEN_KW_IMPORT))
        return NULL;

    const Token *import_tok = &parser->token_list->items[parser->pos - 1];
    const Token *path_tok = parser_expect(parser, TOKEN_STRING,
                                          "esperado caminho do módulo entre aspas após 'import'");
    if (path_tok == NULL)
        return NULL;

    Token alias = {0};
    int has_alias = 0;
    SourceSpan end_span = span_from_token(path_tok);
    if (!parser_has_line_break(parser) && parser_match(parser, TOKEN_KW_AS)) {
        const Token *alias_tok = parser_expect(parser, TOKEN_IDENTIFIER,
                                               "esperado nome do namespace após 'as'");
        if (alias_tok == NULL)
            return NULL;
        alias = *alias_tok;
        has_alias = 1;
        end_span = span_from_token(alias_tok);
    }

    ASTNode *node = new_ast_node(AST_IMPORT,
                                 span_merge(span_from_token(import_tok),
                                            end_span));
    if (node == NULL)
        return NULL;
    node->as.import_stmt.path = *path_tok;
    node->as.import_stmt.alias = alias;
    node->as.import_stmt.has_alias = has_alias;
    return node;
}

int parse_statement(Parser *parser, ASTNode **out) {
    if (parser == NULL || out == NULL)
        return 0;

    *out = NULL;
    const Token *token = parser_peek(parser);
    if (token == NULL)
        return 0;

    if (token->kind == TOKEN_NAMED_BLOCK) {
        if (!parse_named_block_node(parser, out))
            return 0;

        /* MARK: proibe #nome { ... } var a: tipo */
        if (!match_statement_end(parser)) {
            ast_node_destroy(*out);
            *out = NULL;
            return 0;
        }
        return 1;
    }

    if (token->kind == TOKEN_KW_VAR || token->kind == TOKEN_KW_LET) {
        ASTNode *var_node = parse_variable(parser);
        if (var_node == NULL)
            return 0;
        *out = var_node;
        return 1;
    }

    if (token->kind == TOKEN_KW_IF) {
        ASTNode *if_node = parse_if(parser);
        if (if_node == NULL)
            return 0;
        if (!match_statement_end(parser)) {
            ast_node_destroy(if_node);
            return 0;
        }
        *out = if_node;
        return 1;
    }

    if (token->kind == TOKEN_KW_WHILE) {
        ASTNode *while_node = parse_while(parser);
        if (while_node == NULL)
            return 0;
        if (!match_statement_end(parser)) {
            ast_node_destroy(while_node);
            return 0;
        }
        *out = while_node;
        return 1;
    }

    if (token->kind == TOKEN_KW_FOR) {
        ASTNode *for_node = parse_for(parser);
        if (for_node == NULL)
            return 0;
        if (!match_statement_end(parser)) {
            ast_node_destroy(for_node);
            return 0;
        }
        *out = for_node;
        return 1;
    }

    if (token->kind == TOKEN_KW_FUNC || token->kind == TOKEN_KW_MUTATING) {
        ASTNode *func_node = parse_func(parser);
        if (func_node == NULL)
            return 0;
        if (!match_statement_end(parser)) {
            ast_node_destroy(func_node);
            return 0;
        }
        *out = func_node;
        return 1;
    }

    if (token->kind == TOKEN_KW_STRUCT || token->kind == TOKEN_KW_ENUM ||
        token->kind == TOKEN_KW_EXTENSION || token->kind == TOKEN_KW_IMPORT) {
        ASTNode *decl = NULL;
        if (token->kind == TOKEN_KW_STRUCT)
            decl = parse_struct(parser);
        else if (token->kind == TOKEN_KW_ENUM)
            decl = parse_enum(parser);
        else if (token->kind == TOKEN_KW_EXTENSION)
            decl = parse_extension(parser);
        else
            decl = parse_import(parser);
        if (decl == NULL)
            return 0;
        if (!match_statement_end(parser)) {
            ast_node_destroy(decl);
            return 0;
        }
        *out = decl;
        return 1;
    }

    if (token->kind == TOKEN_KW_RETURN) {
        ASTNode *ret_node = parse_return(parser);
        if (ret_node == NULL)
            return 0;
        *out = ret_node;
        return 1;
    }

    if (token->kind == TOKEN_KW_BREAK || token->kind == TOKEN_KW_CONTINUE) {
        const Token *kw_tok = parser_advance(parser);
        if (!match_statement_end(parser))
            return 0;
        ASTKind kind = kw_tok->kind == TOKEN_KW_BREAK ? AST_BREAK : AST_CONTINUE;
        ASTNode *node = new_ast_node(kind, span_from_token(kw_tok));
        if (node == NULL)
            return 0;
        *out = node;
        return 1;
    }

    if (token->kind == TOKEN_KW_ELSE) {
        parser_report_error(parser, token, "'else' sem 'if' correspondente");
        return 0;
    }

    if (token->kind == TOKEN_LBRACE) {
        ASTNode *block_node = parse_block(parser);
        if (block_node == NULL)
            return 0;
        if (!match_statement_end(parser)) {
            ast_node_destroy(block_node);
            return 0;
        }
        *out = block_node;
        return 1;
    }

    ASTNode *expr = parse_expression(parser);
    if (expr == NULL)
        return 0;

    if (!match_statement_end(parser)) {
        ast_node_destroy(expr);
        return 0;
    }

    *out = expr;
    return 1;
}

/*============================== EXPRESSIONS ================================*/

static int is_assignment_operator(TokenKind kind) {
    switch (kind) {
        case TOKEN_ASSIGN:
        case TOKEN_PLUS_ASSIGN:
        case TOKEN_MINUS_ASSIGN:
        case TOKEN_STAR_ASSIGN:
        case TOKEN_SLASH_ASSIGN:
        case TOKEN_PERCENT_ASSIGN:
            return 1;
        default:
            return 0;
    }
}

static int get_infix_op(TokenKind kind, int *prec, int *right_assoc) {
    switch (kind) {
        /* Lembrar resolver warning em c de a += a += 1 
         * multiple unsequenced modifications to a */
        case TOKEN_ASSIGN:
        case TOKEN_PLUS_ASSIGN:
        case TOKEN_MINUS_ASSIGN:
        case TOKEN_STAR_ASSIGN:
        case TOKEN_SLASH_ASSIGN:
        case TOKEN_PERCENT_ASSIGN:
            *prec = 10;
            *right_assoc = 1;
            return 1;
        case TOKEN_OR_OR:
            *prec = 12;
            *right_assoc = 0;
            return 1;
        case TOKEN_AND_AND:
            *prec = 15;
            *right_assoc = 0;
            return 1;
        case TOKEN_EQUALS:
        case TOKEN_NOT_EQUAL:
            *prec = 20;
            *right_assoc = 0;
            return 1;
        case TOKEN_LESS:
        case TOKEN_LESS_EQUAL:
        case TOKEN_GREATER:
        case TOKEN_GREATER_EQUAL:
            *prec = 30;
            *right_assoc = 0;
            return 1;
        case TOKEN_PLUS:
        case TOKEN_MINUS:
            *prec = 40;
            *right_assoc = 0;
            return 1;
        case TOKEN_STAR:
        case TOKEN_SLASH:
        case TOKEN_PERCENT:
            *prec = 50;
            *right_assoc = 0;
            return 1;
        default:
            return 0;
    }
}

static int is_prefix_operator(TokenKind kind) {
    return kind == TOKEN_NOT || kind == TOKEN_PLUS || kind == TOKEN_MINUS ||
           kind == TOKEN_STAR || kind == TOKEN_AMPERSAND ||
           kind == TOKEN_INCREMENT || kind == TOKEN_DECREMENT;
}

int is_expression_operator(TokenKind kind) {
    int prec = 0;
    int right_assoc = 0;
    return is_prefix_operator(kind) || get_infix_op(kind, &prec, &right_assoc);
}

static ASTNode *parse_expression_prec(Parser *parser, int min_prec);

static ASTNode *parse_group(Parser *parser) {
    if (parser == NULL || !parser_match(parser, TOKEN_LPAREN))
        return NULL;

    const Token *lparen = &parser->token_list->items[parser->pos - 1];
    parser->group_depth++;
    ASTNode *expression = parse_expression(parser);
    if (expression == NULL) {
        parser->group_depth--;
        return NULL;
    }

    const Token *rparen = parser_expect(parser, TOKEN_RPAREN,
                                        "esperado ')' na expressão");
    parser->group_depth--;
    if (rparen == NULL) {
        ast_node_destroy(expression);
        return NULL;
    }

    ASTNode *group = new_ast_node(AST_GROUP,
                                  span_merge(span_from_token(lparen),
                                             span_from_token(rparen)));
    if (group == NULL) {
        ast_node_destroy(expression);
        return NULL;
    }
    group->as.group.expression = expression;
    return group;
}

static int is_builtin_type_token(const Token *tok) {
    if (tok == NULL || tok->kind != TOKEN_IDENTIFIER || tok->text == NULL)
        return 0;

    static const char *const builtins[] = {
        "void", "bool", "char", "int", "float", "double",
        "i8", "i16", "i32", "i64",
        "u8", "u16", "u32", "u64",
        "isize", "usize"
    };
    for (size_t i = 0; i < sizeof builtins / sizeof builtins[0]; i++) {
        size_t len = strlen(builtins[i]);
        if (tok->length == len && memcmp(tok->text, builtins[i], len) == 0)
            return 1;
    }
    return 0;
}

static int is_cast_ahead(const Parser *parser) {
    const Token *lparen = parser_peek_offset(parser, 0);
    if (lparen == NULL || lparen->kind != TOKEN_LPAREN)
        return 0;

    const Token *t1 = parser_peek_offset(parser, 1);
    if (t1 == NULL || t1->kind != TOKEN_IDENTIFIER)
        return 0;

    size_t offset = 2;
    int is_qualified = 0;
    const Token *t2 = parser_peek_offset(parser, 2);
    const Token *t3 = parser_peek_offset(parser, 3);
    if (t2 != NULL && t2->kind == TOKEN_DOT &&
        t3 != NULL && t3->kind == TOKEN_IDENTIFIER) {
        is_qualified = 1;
        offset = 4;
    }

    size_t star_count = 0;
    for (;;) {
        const Token *tok = parser_peek_offset(parser, offset);
        if (tok == NULL || tok->kind != TOKEN_STAR)
            break;
        star_count++;
        offset++;
    }

    const Token *rparen = parser_peek_offset(parser, offset);
    if (rparen == NULL || rparen->kind != TOKEN_RPAREN)
        return 0;

    const Token *after = parser_peek_offset(parser, offset + 1);
    if (after == NULL || after->kind == TOKEN_EOF)
        return 0;
    if (parser->group_depth == 0 && after->line > rparen->line)
        return 0;

    int starts_prefix =
        after->kind == TOKEN_IDENTIFIER ||
        after->kind == TOKEN_INT ||
        after->kind == TOKEN_FLOAT ||
        after->kind == TOKEN_STRING ||
        after->kind == TOKEN_KW_TRUE ||
        after->kind == TOKEN_KW_FALSE ||
        after->kind == TOKEN_KW_NULL ||
        after->kind == TOKEN_KW_SIZEOF ||
        after->kind == TOKEN_KW_ALLOC ||
        after->kind == TOKEN_KW_NEW ||
        after->kind == TOKEN_LPAREN ||
        after->kind == TOKEN_NOT ||
        after->kind == TOKEN_AMPERSAND ||
        after->kind == TOKEN_PLUS ||
        after->kind == TOKEN_MINUS ||
        after->kind == TOKEN_STAR ||
        after->kind == TOKEN_INCREMENT ||
        after->kind == TOKEN_DECREMENT;
    if (!starts_prefix)
        return 0;

    if (star_count > 0 || (!is_qualified && is_builtin_type_token(t1)))
        return 1;

    return after->kind == TOKEN_IDENTIFIER ||
           after->kind == TOKEN_INT ||
           after->kind == TOKEN_FLOAT ||
           after->kind == TOKEN_STRING ||
           after->kind == TOKEN_KW_TRUE ||
           after->kind == TOKEN_KW_FALSE ||
           after->kind == TOKEN_KW_NULL ||
           after->kind == TOKEN_KW_SIZEOF ||
           after->kind == TOKEN_KW_ALLOC ||
           after->kind == TOKEN_KW_NEW ||
           after->kind == TOKEN_LPAREN ||
           after->kind == TOKEN_NOT ||
           after->kind == TOKEN_AMPERSAND;
}

static ASTNode *parse_cast(Parser *parser) {
    if (parser == NULL || !parser_match(parser, TOKEN_LPAREN))
        return NULL;

    const Token *lparen = &parser->token_list->items[parser->pos - 1];
    parser->group_depth++;
    ASTNode *target_type = parse_type(parser);
    if (target_type == NULL) {
        parser->group_depth--;
        return NULL;
    }

    const Token *rparen = parser_expect(parser, TOKEN_RPAREN,
                                        "esperado ')' no cast");
    parser->group_depth--;
    if (rparen == NULL) {
        ast_node_destroy(target_type);
        return NULL;
    }

    ASTNode *expr = parse_expression_prec(parser, 60);
    if (expr == NULL) {
        ast_node_destroy(target_type);
        return NULL;
    }

    ASTNode *cast = new_ast_node(AST_CAST,
                                 span_merge(span_from_token(lparen),
                                            expr->span));
    if (cast == NULL) {
        ast_node_destroy(target_type);
        ast_node_destroy(expr);
        return NULL;
    }
    cast->as.cast.target_type = target_type;
    cast->as.cast.expression = expr;
    return cast;
}

static int is_sizeof_type_ahead(const Parser *parser) {
    const Token *t0 = parser_peek_offset(parser, 0);
    if (t0 == NULL)
        return 0;
    if (t0->kind == TOKEN_LPAREN) {
        size_t offset = 0;
        size_t depth = 0;
        for (;;) {
            const Token *tok = parser_peek_offset(parser, offset);
            if (tok == NULL || tok->kind == TOKEN_EOF)
                return 0;
            if (tok->kind == TOKEN_LPAREN)
                depth++;
            else if (tok->kind == TOKEN_RPAREN) {
                if (depth > 0)
                    depth--;
                if (depth == 0) {
                    offset++;
                    break;
                }
            }
            offset++;
        }
        const Token *after = parser_peek_offset(parser, offset);
        return after != NULL && after->kind == TOKEN_ARROW;
    }
    if (t0->kind != TOKEN_IDENTIFIER)
        return 0;

    size_t offset = 1;
    int is_qualified = 0;
    const Token *t1 = parser_peek_offset(parser, 1);
    const Token *t2 = parser_peek_offset(parser, 2);
    if (t1 != NULL && t1->kind == TOKEN_DOT &&
        t2 != NULL && t2->kind == TOKEN_IDENTIFIER) {
        is_qualified = 1;
        offset = 3;
    }

    size_t star_count = 0;
    for (;;) {
        const Token *tok = parser_peek_offset(parser, offset);
        if (tok == NULL || tok->kind != TOKEN_STAR)
            break;
        star_count++;
        offset++;
    }

    int is_type_name = star_count > 0 || (!is_qualified && is_builtin_type_token(t0));
    const Token *maybe_lbracket = parser_peek_offset(parser, offset);
    if (is_type_name && maybe_lbracket != NULL &&
        maybe_lbracket->kind == TOKEN_LBRACKET) {
        size_t bracket_depth = 0;
        for (;;) {
            const Token *tok = parser_peek_offset(parser, offset);
            if (tok == NULL || tok->kind == TOKEN_EOF)
                return 0;
            offset++;
            if (tok->kind == TOKEN_LBRACKET)
                bracket_depth++;
            else if (tok->kind == TOKEN_RBRACKET) {
                if (bracket_depth > 0)
                    bracket_depth--;
                if (bracket_depth == 0)
                    break;
            }
        }
    }

    const Token *rparen = parser_peek_offset(parser, offset);
    if (rparen == NULL || rparen->kind != TOKEN_RPAREN)
        return 0;

    return is_type_name;
}

static ASTNode *parse_sizeof(Parser *parser) {
    if (parser == NULL || !parser_match(parser, TOKEN_KW_SIZEOF))
        return NULL;

    const Token *kw_tok = &parser->token_list->items[parser->pos - 1];
    if (parser_expect(parser, TOKEN_LPAREN,
                      "esperado '(' após 'sizeof'") == NULL)
        return NULL;

    parser->group_depth++;
    ASTNode *target_type = NULL;
    ASTNode *expr = NULL;
    if (is_sizeof_type_ahead(parser)) {
        target_type = parse_type(parser);
        if (target_type == NULL) {
            parser->group_depth--;
            return NULL;
        }
    } else {
        expr = parse_expression(parser);
        if (expr == NULL) {
            parser->group_depth--;
            return NULL;
        }
    }

    const Token *rparen = parser_expect(parser, TOKEN_RPAREN,
                                        "esperado ')' após o argumento de 'sizeof'");
    parser->group_depth--;
    if (rparen == NULL) {
        ast_node_destroy(target_type);
        ast_node_destroy(expr);
        return NULL;
    }

    ASTNode *node = new_ast_node(AST_SIZEOF,
                                 span_merge(span_from_token(kw_tok),
                                            span_from_token(rparen)));
    if (node == NULL) {
        ast_node_destroy(target_type);
        ast_node_destroy(expr);
        return NULL;
    }
    node->as.sizeof_expr.target_type = target_type;
    node->as.sizeof_expr.expr = expr;
    return node;
}

static ASTNode *parse_alloc(Parser *parser) {
    if (parser == NULL || !parser_match(parser, TOKEN_KW_ALLOC))
        return NULL;

    const Token *kw_tok = &parser->token_list->items[parser->pos - 1];
    if (parser_expect(parser, TOKEN_LPAREN,
                      "esperado '(' após 'alloc'") == NULL)
        return NULL;

    parser->group_depth++;
    ASTNode *target_type = parse_type(parser);
    if (target_type == NULL) {
        parser->group_depth--;
        return NULL;
    }

    ASTNode *count = NULL;
    if (parser_match(parser, TOKEN_COMMA)) {
        count = parse_expression(parser);
        if (count == NULL) {
            ast_node_destroy(target_type);
            parser->group_depth--;
            return NULL;
        }
    }

    const Token *rparen = parser_expect(parser, TOKEN_RPAREN,
                                        "esperado ')' após os argumentos de 'alloc'");
    parser->group_depth--;
    if (rparen == NULL) {
        ast_node_destroy(count);
        ast_node_destroy(target_type);
        return NULL;
    }

    ASTNode *node = new_ast_node(AST_ALLOC,
                                 span_merge(span_from_token(kw_tok),
                                            span_from_token(rparen)));
    if (node == NULL) {
        ast_node_destroy(count);
        ast_node_destroy(target_type);
        return NULL;
    }
    node->as.alloc_expr.target_type = target_type;
    node->as.alloc_expr.count = count;
    return node;
}

static ASTNode *parse_array_literal(Parser *parser) {
    if (parser == NULL || !parser_match(parser, TOKEN_LBRACKET))
        return NULL;

    const Token *lbracket = &parser->token_list->items[parser->pos - 1];
    ASTList *elements = malloc(sizeof *elements);
    if (elements == NULL)
        return NULL;
    ast_list_init(elements);

    parser->group_depth++;
    for (;;) {
        const Token *tok = parser_peek(parser);
        if (tok == NULL || tok->kind == TOKEN_EOF ||
            tok->kind == TOKEN_RBRACKET)
            break;

        ASTNode *elem = parse_expression(parser);
        if (elem == NULL || !ast_list_push(elements, elem)) {
            ast_node_destroy(elem);
            ast_list_destroy(elements);
            parser->group_depth--;
            return NULL;
        }
        if (!parser_match(parser, TOKEN_COMMA))
            break;
    }

    const Token *rbracket = parser_expect(parser, TOKEN_RBRACKET,
                                          "esperado ']' para fechar o literal de array");
    parser->group_depth--;
    if (rbracket == NULL) {
        ast_list_destroy(elements);
        return NULL;
    }

    ASTNode *arr = new_ast_node(AST_ARRAY_LITERAL,
                                span_merge(span_from_token(lbracket),
                                           span_from_token(rbracket)));
    if (arr == NULL) {
        ast_list_destroy(elements);
        return NULL;
    }
    arr->as.array_literal.elements = elements;
    return arr;
}

static int parse_call_args_list(Parser *parser, ASTList **out_args,
                                const Token **out_rparen) {
    if (parser == NULL || out_args == NULL || out_rparen == NULL)
        return 0;

    ASTList *args = malloc(sizeof *args);
    if (args == NULL)
        return 0;
    ast_list_init(args);

    parser->group_depth++;
    const Token *next = parser_peek(parser);
    if (next != NULL && next->kind != TOKEN_RPAREN) {
        for (;;) {
            const Token *arg_tok = parser_peek(parser);
            const Token *after = parser_peek_offset(parser, 1);
            ASTNode *arg = NULL;
            if (arg_tok != NULL && arg_tok->kind == TOKEN_COLON) {
                parser_report_error(parser, arg_tok,
                                    "esperado nome do parâmetro antes de ':'");
                ast_list_destroy(args);
                parser->group_depth--;
                return 0;
            }
            if (arg_tok != NULL && arg_tok->kind == TOKEN_IDENTIFIER &&
                after != NULL && after->kind == TOKEN_COLON) {
                Token label = *parser_advance(parser);
                parser_advance(parser); /* ':' */
                const Token *val_tok = parser_peek(parser);
                if (val_tok == NULL || val_tok->kind == TOKEN_EOF ||
                    val_tok->kind == TOKEN_RPAREN ||
                    val_tok->kind == TOKEN_COMMA) {
                    parser_report_error(
                        parser, val_tok != NULL ? val_tok : &label,
                        "esperada uma expressão após ':' no argumento nomeado");
                    ast_list_destroy(args);
                    parser->group_depth--;
                    return 0;
                }
                ASTNode *val = parse_expression(parser);
                if (val == NULL) {
                    ast_list_destroy(args);
                    parser->group_depth--;
                    return 0;
                }
                arg = new_ast_node(AST_NAMED_ARG,
                                   span_merge(span_from_token(&label),
                                              val->span));
                if (arg == NULL) {
                    ast_node_destroy(val);
                    ast_list_destroy(args);
                    parser->group_depth--;
                    return 0;
                }
                arg->as.named_arg.name = label;
                arg->as.named_arg.value = val;
            } else {
                arg = parse_expression(parser);
            }
            if (arg == NULL || !ast_list_push(args, arg)) {
                ast_node_destroy(arg);
                ast_list_destroy(args);
                parser->group_depth--;
                return 0;
            }
            if (!parser_match(parser, TOKEN_COMMA))
                break;
        }
    }

    const Token *rparen = parser_expect(parser, TOKEN_RPAREN,
                                        "esperado ')' após os argumentos da chamada");
    parser->group_depth--;
    if (rparen == NULL) {
        ast_list_destroy(args);
        return 0;
    }

    *out_args = args;
    *out_rparen = rparen;
    return 1;
}

static ASTNode *parse_new(Parser *parser) {
    if (parser == NULL || !parser_match(parser, TOKEN_KW_NEW))
        return NULL;

    const Token *new_tok = &parser->token_list->items[parser->pos - 1];
    const Token *first_tok = parser_expect(parser, TOKEN_IDENTIFIER,
                                           "esperado nome da struct após 'new'");
    if (first_tok == NULL)
        return NULL;

    ASTNode *callee = new_ast_node(AST_IDENTIFIER, span_from_token(first_tok));
    if (callee == NULL)
        return NULL;
    callee->as.identifier.name = *first_tok;

    const Token *dot_tok = parser_peek(parser);
    if (dot_tok != NULL && dot_tok->kind == TOKEN_DOT) {
        parser_advance(parser); /* '.' */
        const Token *member_tok = parser_expect(parser, TOKEN_IDENTIFIER,
                                                "esperado nome da struct após '.'");
        if (member_tok == NULL) {
            ast_node_destroy(callee);
            return NULL;
        }
        ASTNode *member = new_ast_node(
            AST_MEMBER, span_merge(callee->span, span_from_token(member_tok)));
        if (member == NULL) {
            ast_node_destroy(callee);
            return NULL;
        }
        member->as.member.object = callee;
        member->as.member.op = *dot_tok;
        member->as.member.member = *member_tok;
        callee = member;
    }

    if (parser_expect(parser, TOKEN_LPAREN,
                      "esperado '(' após o nome da struct em 'new'") == NULL) {
        ast_node_destroy(callee);
        return NULL;
    }

    ASTList *args = NULL;
    const Token *rparen = NULL;
    if (!parse_call_args_list(parser, &args, &rparen)) {
        ast_node_destroy(callee);
        return NULL;
    }

    ASTNode *call = new_ast_node(
        AST_CALL, span_merge(span_from_token(new_tok), span_from_token(rparen)));
    if (call == NULL) {
        ast_list_destroy(args);
        ast_node_destroy(callee);
        return NULL;
    }
    call->as.call.callee = callee;
    call->as.call.args = args;
    call->as.call.is_new = 1;
    return call;
}

static ASTNode *parse_prefix(Parser *parser) {
    const Token *token = parser_peek(parser);
    if (token == NULL) {
        parser_report_error(parser, NULL, "esperada uma expressão");
        return NULL;
    }

    if (token->kind == TOKEN_LBRACKET)
        return parse_array_literal(parser);

    if (token->kind == TOKEN_KW_SIZEOF)
        return parse_sizeof(parser);

    if (token->kind == TOKEN_KW_ALLOC)
        return parse_alloc(parser);

    if (token->kind == TOKEN_KW_NEW)
        return parse_new(parser);

    if (token->kind == TOKEN_LPAREN) {
        if (is_cast_ahead(parser))
            return parse_cast(parser);
        return parse_group(parser);
    }

    if (is_prefix_operator(token->kind)) {
        const Token *op_tok = parser_advance(parser);
        ASTNode *right = parse_expression_prec(parser, 60);
        if (right == NULL)
            return NULL;

        if ((op_tok->kind == TOKEN_INCREMENT ||
             op_tok->kind == TOKEN_DECREMENT) &&
            !is_assignable_node(right)) {
            parser_report_error(parser, op_tok,
                                "'++' e '--' prefixos exigem um operando atribuível");
            ast_node_destroy(right);
            return NULL;
        }
        if (op_tok->kind == TOKEN_AMPERSAND && !is_assignable_node(right)) {
            parser_report_error(parser, op_tok,
                                "'&' exige um operando endereçável");
            ast_node_destroy(right);
            return NULL;
        }

        ASTNode *node = new_ast_node(AST_OPERATOR,
                                     span_merge(span_from_token(op_tok),
                                                right->span));
        if (node == NULL) {
            ast_node_destroy(right);
            return NULL;
        }
        node->as.operator.symbol = *op_tok;
        node->as.operator.right = right;
        return node;
    }

    if (token->kind == TOKEN_INT || token->kind == TOKEN_FLOAT ||
        token->kind == TOKEN_STRING || token->kind == TOKEN_KW_TRUE ||
        token->kind == TOKEN_KW_FALSE || token->kind == TOKEN_KW_NULL) {
        const Token *lit_tok = parser_advance(parser);
        ASTNode *literal = new_ast_node(AST_LITERAL, span_from_token(lit_tok));
        if (literal == NULL)
            return NULL;
        literal->as.literal.value = *lit_tok;
        return literal;
    }

    if (token->kind == TOKEN_IDENTIFIER) {
        const Token *id_tok = parser_advance(parser);
        ASTNode *ident = new_ast_node(AST_IDENTIFIER, span_from_token(id_tok));
        if (ident == NULL)
            return NULL;
        ident->as.identifier.name = *id_tok;
        return ident;
    }

    if (token->kind == TOKEN_DOT) {
        const Token *dot_tok = parser_advance(parser);
        const Token *member_tok = parser_expect(parser, TOKEN_IDENTIFIER,
                                                "esperado nome do valor após '.'");
        if (member_tok == NULL)
            return NULL;
        ASTNode *member = new_ast_node(AST_MEMBER,
                                       span_merge(span_from_token(dot_tok),
                                                  span_from_token(member_tok)));
        if (member == NULL)
            return NULL;
        member->as.member.object = NULL;
        member->as.member.op = *dot_tok;
        member->as.member.member = *member_tok;
        return member;
    }

    parser_report_error(parser, token, "esperada uma expressão");
    return NULL;
}

static ASTNode *parse_expression_prec_continue(Parser *parser, ASTNode *left,
                                               int min_prec) {
    if (left == NULL)
        return NULL;

    for (;;) {
        const Token *tok = parser_peek(parser);
        if (tok == NULL)
            break;
        if (parser->group_depth == 0 && parser_has_line_break(parser))
            break;

        if (tok->kind == TOKEN_INCREMENT || tok->kind == TOKEN_DECREMENT) {
            if (!is_assignable_node(left)) {
                parser_report_error(parser, tok,
                                    "'++' e '--' pós-fixos exigem um operando atribuível");
                ast_node_destroy(left);
                return NULL;
            }
            const Token *op_tok = parser_advance(parser);
            ASTNode *node = new_ast_node(AST_OPERATOR,
                                         span_merge(left->span,
                                                    span_from_token(op_tok)));
            if (node == NULL) {
                ast_node_destroy(left);
                return NULL;
            }
            node->as.operator.symbol = *op_tok;
            node->as.operator.left = left;
            left = node;
            continue;
        }

        if (tok->kind == TOKEN_LPAREN) {
            parser_advance(parser); /* '(' */
            ASTList *args = NULL;
            const Token *rparen = NULL;
            if (!parse_call_args_list(parser, &args, &rparen)) {
                ast_node_destroy(left);
                return NULL;
            }

            ASTNode *call = new_ast_node(AST_CALL,
                                         span_merge(left->span,
                                                    span_from_token(rparen)));
            if (call == NULL) {
                ast_list_destroy(args);
                ast_node_destroy(left);
                return NULL;
            }
            call->as.call.callee = left;
            call->as.call.args = args;
            left = call;
            continue;
        }

        if (tok->kind == TOKEN_ARROW) {
            parser_report_error(parser, tok,
                                "operador '->' não é suportado; use '.' para acessar membros");
            ast_node_destroy(left);
            return NULL;
        }

        if (tok->kind == TOKEN_DOT) {
            const Token *op_tok = parser_advance(parser);
            const Token *member_tok = parser_expect(parser, TOKEN_IDENTIFIER,
                                                    "esperado nome do campo");
            if (member_tok == NULL) {
                ast_node_destroy(left);
                return NULL;
            }
            ASTNode *member = new_ast_node(AST_MEMBER,
                                           span_merge(left->span,
                                                      span_from_token(member_tok)));
            if (member == NULL) {
                ast_node_destroy(left);
                return NULL;
            }
            member->as.member.object = left;
            member->as.member.op = *op_tok;
            member->as.member.member = *member_tok;
            left = member;
            continue;
        }

        if (tok->kind == TOKEN_LBRACKET) {
            parser_advance(parser); /* '[' */
            parser->group_depth++;
            ASTNode *index = parse_expression(parser);
            if (index == NULL) {
                parser->group_depth--;
                ast_node_destroy(left);
                return NULL;
            }
            const Token *rbracket = parser_expect(parser, TOKEN_RBRACKET,
                                                  "esperado ']' após o índice");
            parser->group_depth--;
            if (rbracket == NULL) {
                ast_node_destroy(index);
                ast_node_destroy(left);
                return NULL;
            }

            ASTNode *idx_node = new_ast_node(AST_INDEX,
                                             span_merge(left->span,
                                                        span_from_token(rbracket)));
            if (idx_node == NULL) {
                ast_node_destroy(index);
                ast_node_destroy(left);
                return NULL;
            }
            idx_node->as.index_expr.object = left;
            idx_node->as.index_expr.index = index;
            left = idx_node;
            continue;
        }

        int prec = 0;
        int right_assoc = 0;

        if (!get_infix_op(tok->kind, &prec, &right_assoc) || prec < min_prec)
            break;

        if (is_assignment_operator(tok->kind) && !is_assignable_node(left)) {
            parser_report_error(parser, tok,
                                "lado esquerdo da atribuição deve ser atribuível");
            ast_node_destroy(left);
            return NULL;
        }

        const Token *op_tok = parser_advance(parser);
        int next_min_prec = right_assoc ? prec : prec + 1;
        ASTNode *right = parse_expression_prec(parser, next_min_prec);
        if (right == NULL) {
            ast_node_destroy(left);
            return NULL;
        }

        ASTNode *node = new_ast_node(AST_OPERATOR,
                                     span_merge(left->span, right->span));
        if (node == NULL) {
            ast_node_destroy(left);
            ast_node_destroy(right);
            return NULL;
        }
        node->as.operator.symbol = *op_tok;
        node->as.operator.left = left;
        node->as.operator.right = right;
        left = node;
    }

    return left;
}

static ASTNode *parse_expression_prec(Parser *parser, int min_prec) {
    ASTNode *left = parse_prefix(parser);
    if (left == NULL)
        return NULL;
    return parse_expression_prec_continue(parser, left, min_prec);
}

ASTNode *parse_expression(Parser *parser) {
    if (parser == NULL)
        return NULL;

    return parse_expression_prec(parser, 1);
}

ASTNode *parse_rvalue(Parser *parser) {
    return parse_expression(parser);
}
