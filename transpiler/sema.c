#include "sema.h"

#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*=================================== TYPES =================================*/

static SemaType sema_type_make(SemaTypeKind kind, unsigned int pointer_level) {
    SemaType type = {0};
    type.kind = kind;
    type.pointer_level = pointer_level;
    return type;
}

static SemaType sema_type_error(void) {
    return sema_type_make(SEMA_TYPE_ERROR, 0);
}

static int type_is_error(SemaType type) {
    return type.kind == SEMA_TYPE_ERROR;
}

static int type_is_pointer(SemaType type) {
    return type.kind != SEMA_TYPE_ERROR &&
           type.kind != SEMA_TYPE_UNRESOLVED &&
           type.pointer_level > 0;
}

static int type_is_void_pointer(SemaType type) {
    return type.kind == SEMA_TYPE_VOID && type.pointer_level == 1;
}

static int type_is_integer(SemaType type) {
    return type.pointer_level == 0 &&
           (type.kind == SEMA_TYPE_CHAR || type.kind == SEMA_TYPE_INT);
}

static int type_is_numeric(SemaType type) {
    return type.pointer_level == 0 &&
           (type.kind == SEMA_TYPE_CHAR ||
            type.kind == SEMA_TYPE_INT ||
            type.kind == SEMA_TYPE_FLOAT ||
            type.kind == SEMA_TYPE_DOUBLE);
}

static int type_is_scalar(SemaType type) {
    return type_is_numeric(type) || type_is_pointer(type);
}

static int token_text_equals(const Token *a, const Token *b) {
    if (a == NULL || b == NULL || a->text == NULL || b->text == NULL)
        return 0;
    return a->length == b->length && memcmp(a->text, b->text, a->length) == 0;
}

static int token_matches_cstr(const Token *token, const char *text) {
    if (token == NULL || token->text == NULL || text == NULL)
        return 0;
    size_t len = strlen(text);
    return token->length == len && memcmp(token->text, text, len) == 0;
}

static int type_equals(SemaType a, SemaType b) {
    if (a.kind != b.kind || a.pointer_level != b.pointer_level)
        return 0;
    if (a.kind == SEMA_TYPE_NAMED)
        return token_text_equals(&a.name, &b.name);
    return 1;
}

static SemaType promote_numeric(SemaType a, SemaType b) {
    if (a.kind == SEMA_TYPE_DOUBLE || b.kind == SEMA_TYPE_DOUBLE)
        return sema_type_make(SEMA_TYPE_DOUBLE, 0);
    if (a.kind == SEMA_TYPE_FLOAT || b.kind == SEMA_TYPE_FLOAT)
        return sema_type_make(SEMA_TYPE_FLOAT, 0);
    return sema_type_make(SEMA_TYPE_INT, 0);
}

static int type_is_assignable(SemaType target, SemaType value) {
    if (type_is_error(target) || type_is_error(value))
        return 1;
    if (type_equals(target, value))
        return 1;
    if (type_is_numeric(target) && type_is_numeric(value))
        return 1;
    if (type_is_pointer(target) && type_is_pointer(value) &&
        (type_is_void_pointer(target) || type_is_void_pointer(value)))
        return 1;
    return 0;
}

void sema_type_format(SemaType type, char *buffer, size_t size) {
    if (buffer == NULL || size == 0)
        return;

    const char *base = "<indefinido>";
    size_t base_len = 0;

    switch (type.kind) {
        case SEMA_TYPE_UNRESOLVED: base = "<indefinido>"; break;
        case SEMA_TYPE_ERROR:      base = "<erro>";       break;
        case SEMA_TYPE_VOID:       base = "void";         break;
        case SEMA_TYPE_CHAR:       base = "char";         break;
        case SEMA_TYPE_INT:        base = "int";          break;
        case SEMA_TYPE_FLOAT:      base = "float";        break;
        case SEMA_TYPE_DOUBLE:     base = "double";       break;
        case SEMA_TYPE_NAMED:
            if (type.name.text != NULL && type.name.length > 0) {
                base = type.name.text;
                base_len = type.name.length;
            } else {
                base = "<nomeado>";
            }
            break;
    }

    if (base_len == 0)
        base_len = strlen(base);

    size_t pos = 0;
    size_t max_content = size - 1;
    size_t copy_len = base_len < max_content ? base_len : max_content;
    if (copy_len > 0) {
        memcpy(buffer, base, copy_len);
        pos = copy_len;
    }

    for (unsigned int i = 0; i < type.pointer_level && pos < max_content; i++)
        buffer[pos++] = '*';

    buffer[pos] = '\0';
}

/*================================== SCOPES =================================*/

static size_t hash_token(const Token *token) {
    size_t hash = 2166136261u;
    if (token != NULL && token->text != NULL) {
        for (size_t i = 0; i < token->length; i++) {
            hash ^= (unsigned char)token->text[i];
            hash *= 16777619u;
        }
    }
    return hash % SEMA_SCOPE_BUCKET_COUNT;
}

static void scope_free(SemaScope *scope) {
    if (scope == NULL)
        return;

    for (size_t i = 0; i < SEMA_SCOPE_BUCKET_COUNT; i++) {
        SemaSymbol *sym = scope->buckets[i];
        while (sym != NULL) {
            SemaSymbol *next = sym->next;
            free(sym);
            sym = next;
        }
    }
    free(scope);
}

int sema_init(Sema *sema, const DiagnosticSource *source,
              DiagnosticList *diagnostics, NellAPI *api) {
    if (sema == NULL)
        return 0;

    memset(sema, 0, sizeof *sema);
    sema->source = source;
    sema->diagnostics = diagnostics;
    sema->api = api;

    sema->global_scope = calloc(1, sizeof *sema->global_scope);
    if (sema->global_scope == NULL) {
        sema->oom = 1;
        return 0;
    }
    sema->current_scope = sema->global_scope;
    return 1;
}

void sema_clear(Sema *sema) {
    if (sema == NULL)
        return;

    SemaScope *scope = sema->current_scope;
    while (scope != NULL) {
        SemaScope *parent = scope->parent;
        scope_free(scope);
        scope = parent;
    }

    memset(sema, 0, sizeof *sema);
}

int sema_push_scope(Sema *sema) {
    if (sema == NULL)
        return 0;

    SemaScope *scope = calloc(1, sizeof *scope);
    if (scope == NULL) {
        sema->oom = 1;
        return 0;
    }
    scope->parent = sema->current_scope;
    sema->current_scope = scope;
    return 1;
}

void sema_pop_scope(Sema *sema) {
    if (sema == NULL || sema->current_scope == NULL ||
        sema->current_scope == sema->global_scope)
        return;

    SemaScope *old = sema->current_scope;
    sema->current_scope = old->parent;
    scope_free(old);
}

static const SemaSymbol *scope_find(const SemaScope *scope, const Token *name) {
    if (scope == NULL || name == NULL || name->text == NULL)
        return NULL;

    size_t bucket = hash_token(name);
    for (const SemaSymbol *sym = scope->buckets[bucket]; sym != NULL;
         sym = sym->next) {
        if (token_text_equals(&sym->name, name))
            return sym;
    }
    return NULL;
}

const SemaSymbol *sema_lookup_local(const Sema *sema, const Token *name) {
    if (sema == NULL)
        return NULL;
    return scope_find(sema->current_scope, name);
}

const SemaSymbol *sema_lookup(const Sema *sema, const Token *name) {
    if (sema == NULL)
        return NULL;

    for (const SemaScope *scope = sema->current_scope; scope != NULL;
         scope = scope->parent) {
        const SemaSymbol *sym = scope_find(scope, name);
        if (sym != NULL)
            return sym;
    }
    return NULL;
}

static int declare_symbol(Sema *sema, SemaSymbolKind kind, Token name,
                          SemaType type, ASTNode *declaration,
                          const char *dup_format) {
    if (sema == NULL || sema->current_scope == NULL || name.text == NULL)
        return 0;

    if (sema_lookup_local(sema, &name) != NULL) {
        sema_report_error(sema, span_from_token(&name), dup_format,
                          (int)name.length, name.text);
        return 0;
    }

    SemaSymbol *symbol = malloc(sizeof *symbol);
    if (symbol == NULL) {
        sema->oom = 1;
        return 0;
    }

    size_t bucket = hash_token(&name);
    symbol->kind = kind;
    symbol->name = name;
    symbol->type = type;
    symbol->declaration = declaration;
    symbol->is_self = 0;
    symbol->next = sema->current_scope->buckets[bucket];
    sema->current_scope->buckets[bucket] = symbol;
    return 1;
}

int sema_declare(Sema *sema, Token name, SemaType type,
                 ASTNode *declaration) {
    return declare_symbol(sema, SEMA_SYMBOL_VAR, name, type, declaration,
                          "variável '%.*s' já foi declarada neste escopo");
}

int sema_declare_func(Sema *sema, Token name, SemaType return_type,
                      ASTNode *declaration) {
    return declare_symbol(sema, SEMA_SYMBOL_FUNC, name, return_type,
                          declaration,
                          "função '%.*s' já foi declarada neste escopo");
}

int sema_declare_struct(Sema *sema, Token name, ASTNode *declaration) {
    SemaType type = sema_type_make(SEMA_TYPE_NAMED, 0);
    type.name = name;
    return declare_symbol(sema, SEMA_SYMBOL_STRUCT, name, type, declaration,
                          "struct '%.*s' já foi declarada neste escopo");
}

static int declare_self_symbol(Sema *sema, Token name, SemaType type,
                               ASTNode *declaration) {
    if (!sema_declare(sema, name, type, declaration))
        return 0;

    size_t bucket = hash_token(&name);
    if (sema->current_scope->buckets[bucket] != NULL)
        sema->current_scope->buckets[bucket]->is_self = 1;
    return 1;
}

/*=============================== DIAGNOSTICS ===============================*/

void sema_report_error(Sema *sema, SourceSpan span, const char *format, ...) {
    if (sema == NULL || format == NULL)
        return;

    sema->has_error = 1;
    if (sema->diagnostics == NULL)
        return;

    char message[160];
    va_list args;
    va_start(args, format);
    int result = vsnprintf(message, sizeof message, format, args);
    va_end(args);
    if (result < 0)
        return;

    diagnostics_add(sema->diagnostics, sema->source, DIAGNOSTIC_SEMANTIC,
                    DIAGNOSTIC_ERROR, span, "%s", message);
}

/*================================ ANALYSIS =================================*/

static SemaType set_resolved(ASTNode *node, SemaType type) {
    if (node != NULL)
        node->resolved_type = type;
    return type;
}

SemaType sema_resolve_type(Sema *sema, ASTNode *type_node) {
    if (sema == NULL || type_node == NULL || type_node->kind != AST_TYPE)
        return sema_type_error();

    Token name = type_node->as.type.name;
    SemaTypeKind kind = SEMA_TYPE_UNRESOLVED;

    if (token_matches_cstr(&name, "void"))        kind = SEMA_TYPE_VOID;
    else if (token_matches_cstr(&name, "char"))   kind = SEMA_TYPE_CHAR;
    else if (token_matches_cstr(&name, "int"))    kind = SEMA_TYPE_INT;
    else if (token_matches_cstr(&name, "float"))  kind = SEMA_TYPE_FLOAT;
    else if (token_matches_cstr(&name, "double")) kind = SEMA_TYPE_DOUBLE;

    if (kind == SEMA_TYPE_UNRESOLVED) {
        const SemaSymbol *sym = sema_lookup(sema, &name);
        if (sym != NULL && sym->kind == SEMA_SYMBOL_STRUCT)
            kind = SEMA_TYPE_NAMED;
    }

    if (kind == SEMA_TYPE_UNRESOLVED) {
        sema_report_error(sema, type_node->span,
                          "tipo desconhecido '%.*s'",
                          (int)name.length, name.text != NULL ? name.text : "");
        return set_resolved(type_node, sema_type_error());
    }

    SemaType resolved = sema_type_make(kind, type_node->as.type.pointer_level);
    resolved.name = name;
    return set_resolved(type_node, resolved);
}

static ASTNode *find_own_struct_field(const ASTNode *struct_node,
                                      const Token *field_name) {
    if (struct_node == NULL || struct_node->kind != AST_STRUCT ||
        field_name == NULL || struct_node->as.struct_decl.fields == NULL)
        return NULL;

    const ASTList *fields = struct_node->as.struct_decl.fields;
    for (size_t i = 0; i < fields->size; i++) {
        ASTNode *field = fields->items[i];
        if (field != NULL && field->kind == AST_FIELD &&
            token_text_equals(&field->as.field.name, field_name))
            return field;
    }
    return NULL;
}

static ASTNode *find_struct_field_with_depth(const ASTNode *struct_node,
                                             const Token *field_name,
                                             unsigned int *out_depth) {
    const ASTNode *cur = struct_node;
    unsigned int depth = 0;
    while (cur != NULL && cur->kind == AST_STRUCT && depth < 64) {
        ASTNode *field = find_own_struct_field(cur, field_name);
        if (field != NULL) {
            if (out_depth != NULL)
                *out_depth = depth;
            return field;
        }
        cur = cur->as.struct_decl.base_struct;
        depth++;
    }
    return NULL;
}

static ASTNode *find_struct_field(const ASTNode *struct_node,
                                  const Token *field_name) {
    return find_struct_field_with_depth(struct_node, field_name, NULL);
}

static ASTNode *find_own_struct_method(const ASTNode *struct_node,
                                       const Token *method_name) {
    if (struct_node == NULL || struct_node->kind != AST_STRUCT ||
        struct_node->as.struct_decl.methods == NULL || method_name == NULL)
        return NULL;

    const ASTList *methods = struct_node->as.struct_decl.methods;
    for (size_t i = 0; i < methods->size; i++) {
        ASTNode *method = methods->items[i];
        if (method != NULL && method->kind == AST_FUNC &&
            token_text_equals(&method->as.func_decl.name, method_name))
            return method;
    }
    return NULL;
}

static ASTNode *find_struct_method_inherited(const ASTNode *struct_node,
                                             const Token *method_name) {
    const ASTNode *cur = struct_node;
    unsigned int depth = 0;
    while (cur != NULL && cur->kind == AST_STRUCT && depth < 64) {
        ASTNode *method = find_own_struct_method(cur, method_name);
        if (method != NULL)
            return method;
        cur = cur->as.struct_decl.base_struct;
        depth++;
    }
    return NULL;
}

static size_t count_total_struct_fields_depth(const ASTNode *struct_node,
                                              unsigned int depth) {
    if (struct_node == NULL || struct_node->kind != AST_STRUCT || depth >= 64)
        return 0;

    size_t count = struct_node->as.struct_decl.fields != NULL
        ? struct_node->as.struct_decl.fields->size
        : 0;
    if (struct_node->as.struct_decl.base_struct != NULL) {
        count += count_total_struct_fields_depth(
            struct_node->as.struct_decl.base_struct, depth + 1);
    }
    return count;
}

static size_t count_total_struct_fields(const ASTNode *struct_node) {
    return count_total_struct_fields_depth(struct_node, 0);
}

static const ASTNode *get_struct_field_at_depth(const ASTNode *struct_node,
                                                size_t index,
                                                unsigned int depth) {
    if (struct_node == NULL || struct_node->kind != AST_STRUCT || depth >= 64)
        return NULL;

    size_t base_count = struct_node->as.struct_decl.base_struct != NULL
        ? count_total_struct_fields_depth(
              struct_node->as.struct_decl.base_struct, depth + 1)
        : 0;
    if (index < base_count) {
        return get_struct_field_at_depth(
            struct_node->as.struct_decl.base_struct, index, depth + 1);
    }

    const ASTList *fields = struct_node->as.struct_decl.fields;
    size_t local_idx = index - base_count;
    if (fields == NULL || local_idx >= fields->size)
        return NULL;
    return fields->items[local_idx];
}

static const ASTNode *get_struct_field_at(const ASTNode *struct_node,
                                          size_t index) {
    return get_struct_field_at_depth(struct_node, index, 0);
}

static int is_self_expr(const Sema *sema, const ASTNode *expr) {
    if (sema == NULL || expr == NULL)
        return 0;
    if (expr->kind == AST_GROUP)
        return is_self_expr(sema, expr->as.group.expression);
    if (expr->kind != AST_IDENTIFIER)
        return 0;

    const SemaSymbol *sym = sema_lookup(sema, &expr->as.identifier.name);
    return sym != NULL && sym->is_self;
}

static int is_addressable_receiver(const ASTNode *expr) {
    if (expr == NULL)
        return 0;
    if (expr->kind == AST_GROUP)
        return is_addressable_receiver(expr->as.group.expression);
    if (expr->kind == AST_IDENTIFIER)
        return 1;
    if (expr->kind == AST_OPERATOR &&
        expr->as.operator.symbol.kind == TOKEN_STAR &&
        expr->as.operator.left == NULL &&
        expr->as.operator.right != NULL)
        return 1;
    if (expr->kind == AST_MEMBER) {
        if (expr->as.member.op.kind == TOKEN_ARROW)
            return 1;
        return is_addressable_receiver(expr->as.member.object);
    }
    if (expr->kind == AST_CALL && expr->as.call.resolved_struct != NULL)
        return 1;
    return 0;
}

static SemaType analyze_node(Sema *sema, ASTNode *node);
static SemaType analyze_extension_decl(Sema *sema, ASTNode *node);

static void analyze_struct_field_defaults(Sema *sema, const ASTList *fields,
                                          size_t start_index) {
    if (fields == NULL)
        return;

    for (size_t i = start_index; i < fields->size && !sema->oom; i++) {
        ASTNode *field = fields->items[i];
        if (field == NULL || field->kind != AST_FIELD ||
            field->as.field.default_value == NULL)
            continue;

        int prev_in_default = sema->in_default_param;
        sema->in_default_param = 1;
        SemaType def_type =
            analyze_node(sema, field->as.field.default_value);
        sema->in_default_param = prev_in_default;

        if (!type_is_error(field->resolved_type) &&
            !type_is_error(def_type) &&
            !type_is_assignable(field->resolved_type, def_type)) {
            char dbuf[64], fbuf[64];
            const Token *fname = &field->as.field.name;
            sema_type_format(def_type, dbuf, sizeof dbuf);
            sema_type_format(field->resolved_type, fbuf, sizeof fbuf);
            sema_report_error(sema,
                              field->as.field.default_value->span,
                              "valor padrão do tipo '%s' é incompatível com o campo '%.*s' do tipo '%s'",
                              dbuf, (int)fname->length,
                              fname->text != NULL ? fname->text : "",
                              fbuf);
        }
    }
}

static SemaType analyze_func_body(Sema *sema, ASTNode *node,
                                  ASTNode *owner_struct) {
    if (node == NULL || node->kind != AST_FUNC)
        return sema_type_error();

    node->as.func_decl.defined = 1;

    ASTList *params = node->as.func_decl.params;
    if (params != NULL) {
        for (size_t i = 0; i < params->size && !sema->oom; i++) {
            ASTNode *param = params->items[i];
            if (param == NULL || param->kind != AST_PARAM ||
                param->as.param.default_value == NULL)
                continue;

            int prev_in_default = sema->in_default_param;
            sema->in_default_param = 1;
            SemaType def_type =
                analyze_node(sema, param->as.param.default_value);
            sema->in_default_param = prev_in_default;

            if (!type_is_error(param->resolved_type) &&
                !type_is_error(def_type) &&
                !type_is_assignable(param->resolved_type, def_type)) {
                char dbuf[64], pbuf[64];
                const Token *pname = &param->as.param.name;
                sema_type_format(def_type, dbuf, sizeof dbuf);
                sema_type_format(param->resolved_type, pbuf, sizeof pbuf);
                sema_report_error(sema, param->as.param.default_value->span,
                                  "valor padrão do tipo '%s' é incompatível com o parâmetro '%.*s' do tipo '%s'",
                                  dbuf, (int)pname->length,
                                  pname->text != NULL ? pname->text : "",
                                  pbuf);
            }
        }
    }

    if (!sema_push_scope(sema))
        return set_resolved(node, sema_type_error());

    if (owner_struct != NULL) {
        static const char self_name[] = "self";
        Token self_tok = {
            .kind = TOKEN_IDENTIFIER,
            .text = self_name,
            .length = sizeof self_name - 1,
            .offset = node->span.offset,
            .line = node->span.line,
            .column = node->span.column,
            .block = NULL,
            .token_list = NULL
        };
        SemaType self_type = sema_type_make(SEMA_TYPE_NAMED, 1);
        self_type.name = owner_struct->as.struct_decl.name;
        declare_self_symbol(sema, self_tok, self_type, owner_struct);
    }

    if (params != NULL) {
        for (size_t i = 0; i < params->size && !sema->oom; i++) {
            ASTNode *param = params->items[i];
            if (param == NULL || param->kind != AST_PARAM)
                continue;
            if (owner_struct != NULL &&
                token_matches_cstr(&param->as.param.name, "self")) {
                sema_report_error(sema, span_from_token(&param->as.param.name),
                                  "parâmetro não pode se chamar 'self' em método");
                continue;
            }
            if (sema_lookup_local(sema, &param->as.param.name) != NULL) {
                sema_report_error(sema,
                                  span_from_token(&param->as.param.name),
                                  "parâmetro '%.*s' duplicado",
                                  (int)param->as.param.name.length,
                                  param->as.param.name.text != NULL
                                      ? param->as.param.name.text
                                      : "");
                continue;
            }
            sema_declare(sema, param->as.param.name,
                         param->resolved_type, param);
        }
    }

    int prev_in_function = sema->in_function;
    SemaType prev_return_type = sema->current_return_type;
    unsigned int prev_loop_depth = sema->loop_depth;
    sema->in_function = 1;
    sema->current_return_type = node->as.func_decl.resolved_return_type;
    sema->loop_depth = 0;

    ASTNode *body = node->as.func_decl.body;
    if (body != NULL && body->kind == AST_BLOCK) {
        ASTList *stmts = body->as.block.statements;
        if (stmts != NULL) {
            for (size_t i = 0; i < stmts->size && !sema->oom; i++)
                analyze_node(sema, stmts->items[i]);
        }
        set_resolved(body, sema_type_make(SEMA_TYPE_VOID, 0));
    } else if (body != NULL) {
        analyze_node(sema, body);
    }

    sema->in_function = prev_in_function;
    sema->current_return_type = prev_return_type;
    sema->loop_depth = prev_loop_depth;
    sema_pop_scope(sema);
    return set_resolved(node, sema_type_make(SEMA_TYPE_VOID, 0));
}

static SemaType validate_call_args(Sema *sema, ASTNode *call_node,
                                   ASTNode *callee, ASTNode *fn,
                                   const Token *name, ASTList *args,
                                   const char *label) {
    ASTList *params = fn->as.func_decl.params;
    size_t arg_count = args != NULL ? args->size : 0;
    size_t param_count = params != NULL ? params->size : 0;
    size_t required_count = 0;
    if (params != NULL) {
        for (size_t i = 0; i < params->size; i++) {
            const ASTNode *param = params->items[i];
            if (param != NULL && param->kind == AST_PARAM &&
                param->as.param.default_value == NULL)
                required_count++;
        }
    }

    if (arg_count < required_count || arg_count > param_count) {
        if (required_count == param_count) {
            sema_report_error(sema, call_node->span,
                              "%s '%.*s' espera %zu argumento(s), mas recebeu %zu",
                              label, (int)name->length,
                              name->text != NULL ? name->text : "",
                              param_count, arg_count);
        } else {
            sema_report_error(sema, call_node->span,
                              "%s '%.*s' espera entre %zu e %zu argumento(s), mas recebeu %zu",
                              label, (int)name->length,
                              name->text != NULL ? name->text : "",
                              required_count, param_count, arg_count);
        }
        set_resolved(callee, sema_type_error());
        return set_resolved(call_node, sema_type_error());
    }

    int arg_error = 0;
    for (size_t i = 0; i < arg_count; i++) {
        SemaType ptype = params->items[i]->resolved_type;
        SemaType atype = args->items[i]->resolved_type;
        if (!type_is_error(ptype) && !type_is_error(atype) &&
            !type_is_assignable(ptype, atype)) {
            char pbuf[64], abuf[64];
            sema_type_format(ptype, pbuf, sizeof pbuf);
            sema_type_format(atype, abuf, sizeof abuf);
            sema_report_error(sema, args->items[i]->span,
                              "argumento %zu incompatível para '%.*s': esperado '%s', recebido '%s'",
                              i + 1, (int)name->length,
                              name->text != NULL ? name->text : "",
                              pbuf, abuf);
            arg_error = 1;
        }
    }

    if (arg_error) {
        set_resolved(callee, sema_type_error());
        return set_resolved(call_node, sema_type_error());
    }

    call_node->as.call.resolved_func = fn;
    SemaType ret_type = fn->as.func_decl.resolved_return_type;
    set_resolved(callee, ret_type);
    return set_resolved(call_node, ret_type);
}

static SemaType analyze_prefix_operator(Sema *sema, ASTNode *node) {
    const Token *op = &node->as.operator.symbol;
    SemaType right = analyze_node(sema, node->as.operator.right);
    if (type_is_error(right))
        return set_resolved(node, sema_type_error());

    switch (op->kind) {
        case TOKEN_PLUS:
        case TOKEN_MINUS:
            if (!type_is_numeric(right)) {
                sema_report_error(sema, node->span,
                                  "operador unário '%.*s' exige operando numérico",
                                  (int)op->length, op->text);
                return set_resolved(node, sema_type_error());
            }
            return set_resolved(node, right);

        case TOKEN_NOT:
            if (!type_is_scalar(right)) {
                sema_report_error(sema, node->span,
                                  "operador '!' exige operando numérico ou ponteiro");
                return set_resolved(node, sema_type_error());
            }
            return set_resolved(node, sema_type_make(SEMA_TYPE_INT, 0));

        case TOKEN_STAR:
            if (!type_is_pointer(right)) {
                char buf[64];
                sema_type_format(right, buf, sizeof buf);
                sema_report_error(sema, node->span,
                                  "não é possível desreferenciar valor do tipo '%s'",
                                  buf);
                return set_resolved(node, sema_type_error());
            }
            if (type_is_void_pointer(right)) {
                sema_report_error(sema, node->span,
                                  "não é possível desreferenciar ponteiro do tipo 'void*'");
                return set_resolved(node, sema_type_error());
            }
            right.pointer_level--;
            return set_resolved(node, right);

        case TOKEN_AMPERSAND:
            if (right.pointer_level == UINT_MAX) {
                sema_report_error(sema, node->span,
                                  "nível de ponteiro excede o limite suportado");
                return set_resolved(node, sema_type_error());
            }
            right.pointer_level++;
            return set_resolved(node, right);

        case TOKEN_INCREMENT:
        case TOKEN_DECREMENT:
            if (type_is_void_pointer(right)) {
                sema_report_error(sema, node->span,
                                  "aritmética de ponteiro não é permitida em 'void*'");
                return set_resolved(node, sema_type_error());
            }
            if (!type_is_numeric(right) && !type_is_pointer(right)) {
                sema_report_error(sema, node->span,
                                  "operador '%.*s' exige operando numérico ou ponteiro",
                                  (int)op->length, op->text);
                return set_resolved(node, sema_type_error());
            }
            return set_resolved(node, right);

        default:
            sema_report_error(sema, node->span,
                              "operador unário desconhecido '%.*s'",
                              (int)op->length, op->text);
            return set_resolved(node, sema_type_error());
    }
}

static SemaType analyze_postfix_operator(Sema *sema, ASTNode *node) {
    const Token *op = &node->as.operator.symbol;
    SemaType left = analyze_node(sema, node->as.operator.left);
    if (type_is_error(left))
        return set_resolved(node, sema_type_error());

    if (op->kind == TOKEN_INCREMENT || op->kind == TOKEN_DECREMENT) {
        if (type_is_void_pointer(left)) {
            sema_report_error(sema, node->span,
                              "aritmética de ponteiro não é permitida em 'void*'");
            return set_resolved(node, sema_type_error());
        }
        if (!type_is_numeric(left) && !type_is_pointer(left)) {
            sema_report_error(sema, node->span,
                              "operador '%.*s' exige operando numérico ou ponteiro",
                              (int)op->length, op->text);
            return set_resolved(node, sema_type_error());
        }
        return set_resolved(node, left);
    }

    sema_report_error(sema, node->span,
                      "operador pós-fixo desconhecido '%.*s'",
                      (int)op->length, op->text);
    return set_resolved(node, sema_type_error());
}

static SemaType report_incompatible_binary(Sema *sema, ASTNode *node,
                                           const Token *op, SemaType left,
                                           SemaType right) {
    char lbuf[64], rbuf[64];
    sema_type_format(left, lbuf, sizeof lbuf);
    sema_type_format(right, rbuf, sizeof rbuf);
    sema_report_error(sema, node->span,
                      "tipos incompatíveis '%s' e '%s' para o operador '%.*s'",
                      lbuf, rbuf, (int)op->length, op->text);
    return set_resolved(node, sema_type_error());
}

static SemaType analyze_infix_operator(Sema *sema, ASTNode *node) {
    const Token *op = &node->as.operator.symbol;
    SemaType left = analyze_node(sema, node->as.operator.left);
    SemaType right = analyze_node(sema, node->as.operator.right);
    if (type_is_error(left) || type_is_error(right))
        return set_resolved(node, sema_type_error());

    switch (op->kind) {
        case TOKEN_PLUS:
            if (type_is_numeric(left) && type_is_numeric(right))
                return set_resolved(node, promote_numeric(left, right));
            if (type_is_pointer(left) && type_is_integer(right)) {
                if (type_is_void_pointer(left)) {
                    sema_report_error(sema, node->span,
                                      "aritmética de ponteiro não é permitida em 'void*'");
                    return set_resolved(node, sema_type_error());
                }
                return set_resolved(node, left);
            }
            if (type_is_integer(left) && type_is_pointer(right)) {
                if (type_is_void_pointer(right)) {
                    sema_report_error(sema, node->span,
                                      "aritmética de ponteiro não é permitida em 'void*'");
                    return set_resolved(node, sema_type_error());
                }
                return set_resolved(node, right);
            }
            return report_incompatible_binary(sema, node, op, left, right);

        case TOKEN_MINUS:
            if (type_is_numeric(left) && type_is_numeric(right))
                return set_resolved(node, promote_numeric(left, right));
            if (type_is_pointer(left) && type_is_integer(right)) {
                if (type_is_void_pointer(left)) {
                    sema_report_error(sema, node->span,
                                      "aritmética de ponteiro não é permitida em 'void*'");
                    return set_resolved(node, sema_type_error());
                }
                return set_resolved(node, left);
            }
            if (type_is_pointer(left) && type_is_pointer(right)) {
                if (type_is_void_pointer(left) || type_is_void_pointer(right)) {
                    sema_report_error(sema, node->span,
                                      "aritmética de ponteiro não é permitida em 'void*'");
                    return set_resolved(node, sema_type_error());
                }
                if (type_equals(left, right))
                    return set_resolved(node, sema_type_make(SEMA_TYPE_INT, 0));
            }
            return report_incompatible_binary(sema, node, op, left, right);

        case TOKEN_STAR:
        case TOKEN_SLASH:
            if (type_is_numeric(left) && type_is_numeric(right))
                return set_resolved(node, promote_numeric(left, right));
            return report_incompatible_binary(sema, node, op, left, right);

        case TOKEN_LESS:
        case TOKEN_LESS_EQUAL:
        case TOKEN_GREATER:
        case TOKEN_GREATER_EQUAL:
            if ((type_is_numeric(left) && type_is_numeric(right)) ||
                (type_is_pointer(left) && type_equals(left, right)))
                return set_resolved(node, sema_type_make(SEMA_TYPE_INT, 0));
            return report_incompatible_binary(sema, node, op, left, right);

        case TOKEN_EQUALS:
        case TOKEN_NOT_EQUAL:
            if ((type_is_numeric(left) && type_is_numeric(right)) ||
                (type_is_pointer(left) && type_is_pointer(right) &&
                 (type_equals(left, right) || type_is_void_pointer(left) ||
                  type_is_void_pointer(right))))
                return set_resolved(node, sema_type_make(SEMA_TYPE_INT, 0));
            return report_incompatible_binary(sema, node, op, left, right);

        case TOKEN_ASSIGN:
            if (!type_is_assignable(left, right)) {
                char lbuf[64], rbuf[64];
                sema_type_format(left, lbuf, sizeof lbuf);
                sema_type_format(right, rbuf, sizeof rbuf);
                sema_report_error(sema, node->span,
                                  "não é possível atribuir '%s' a '%s'",
                                  rbuf, lbuf);
                return set_resolved(node, sema_type_error());
            }
            return set_resolved(node, left);

        case TOKEN_PLUS_ASSIGN:
        case TOKEN_MINUS_ASSIGN:
            if (type_is_numeric(left) && type_is_numeric(right))
                return set_resolved(node, left);
            if (type_is_pointer(left) && type_is_integer(right)) {
                if (type_is_void_pointer(left)) {
                    sema_report_error(sema, node->span,
                                      "aritmética de ponteiro não é permitida em 'void*'");
                    return set_resolved(node, sema_type_error());
                }
                return set_resolved(node, left);
            }
            return report_incompatible_binary(sema, node, op, left, right);

        case TOKEN_STAR_ASSIGN:
        case TOKEN_SLASH_ASSIGN:
            if (type_is_numeric(left) && type_is_numeric(right))
                return set_resolved(node, left);
            return report_incompatible_binary(sema, node, op, left, right);

        default:
            sema_report_error(sema, node->span,
                              "operador binário desconhecido '%.*s'",
                              (int)op->length, op->text);
            return set_resolved(node, sema_type_error());
    }
}

static SemaType analyze_variable(Sema *sema, ASTNode *node) {
    SemaType var_type = sema_type_error();

    if (node->as.variable.declared_type != NULL) {
        var_type = sema_resolve_type(sema, node->as.variable.declared_type);
        if (var_type.kind == SEMA_TYPE_VOID && var_type.pointer_level == 0) {
            sema_report_error(sema, node->as.variable.declared_type->span,
                              "variável não pode ter tipo 'void'");
            var_type = sema_type_error();
        }

        if (node->as.variable.initializer != NULL) {
            SemaType init_type = analyze_node(sema, node->as.variable.initializer);
            if (!type_is_error(var_type) && !type_is_error(init_type) &&
                !type_is_assignable(var_type, init_type)) {
                char tbuf[64], ibuf[64];
                sema_type_format(var_type, tbuf, sizeof tbuf);
                sema_type_format(init_type, ibuf, sizeof ibuf);
                sema_report_error(sema, node->as.variable.initializer->span,
                                  "não é possível inicializar variável do tipo '%s' com '%s'",
                                  tbuf, ibuf);
            }
        } else if (var_type.kind == SEMA_TYPE_NAMED &&
                   var_type.pointer_level == 0) {
            const SemaSymbol *sym = sema_lookup(sema, &var_type.name);
            if (sym != NULL && sym->kind == SEMA_SYMBOL_STRUCT &&
                sym->declaration != NULL &&
                sym->declaration->kind == AST_STRUCT) {
                node->as.variable.resolved_struct = sym->declaration;
            }
        }
    } else if (node->as.variable.initializer != NULL) {
        SemaType init_type = analyze_node(sema, node->as.variable.initializer);
        if (init_type.kind == SEMA_TYPE_VOID && init_type.pointer_level == 0) {
            sema_report_error(sema, node->span,
                              "não é possível inferir tipo 'void' para variável");
            var_type = sema_type_error();
        } else {
            var_type = init_type;
        }
    }

    set_resolved(node, var_type);
    sema_declare(sema, node->as.variable.name, var_type, node);
    return var_type;
}

static SemaType analyze_node(Sema *sema, ASTNode *node) {
    if (sema == NULL || node == NULL || sema->oom)
        return sema_type_error();

    switch (node->kind) {
        case AST_LITERAL:
            switch (node->as.literal.value.kind) {
                case TOKEN_INT:
                    return set_resolved(node, sema_type_make(SEMA_TYPE_INT, 0));
                case TOKEN_FLOAT:
                    return set_resolved(node, sema_type_make(SEMA_TYPE_FLOAT, 0));
                case TOKEN_STRING:
                    return set_resolved(node, sema_type_make(SEMA_TYPE_CHAR, 1));
                default:
                    return set_resolved(node, sema_type_error());
            }

        case AST_IDENTIFIER: {
            const Token *name = &node->as.identifier.name;
            const SemaSymbol *sym = sema_lookup(sema, name);
            if (sym == NULL) {
                sema_report_error(sema, node->span,
                                  "identificador '%.*s' não declarado",
                                  (int)name->length,
                                  name->text != NULL ? name->text : "");
                return set_resolved(node, sema_type_error());
            }
            if (sym->kind == SEMA_SYMBOL_FUNC) {
                sema_report_error(sema, node->span,
                                  "função '%.*s' deve ser chamada com '()'",
                                  (int)name->length,
                                  name->text != NULL ? name->text : "");
                return set_resolved(node, sema_type_error());
            }
            if (sym->kind == SEMA_SYMBOL_STRUCT) {
                sema_report_error(sema, node->span,
                                  "tipo struct '%.*s' não pode ser usado como valor",
                                  (int)name->length,
                                  name->text != NULL ? name->text : "");
                return set_resolved(node, sema_type_error());
            }
            return set_resolved(node, sym->type);
        }

        case AST_GROUP:
            return set_resolved(node,
                                analyze_node(sema, node->as.group.expression));

        case AST_TYPE:
            return sema_resolve_type(sema, node);

        case AST_BLOCK: {
            if (!sema_push_scope(sema))
                return set_resolved(node, sema_type_error());

            ASTList *stmts = node->as.block.statements;
            if (stmts != NULL) {
                for (size_t i = 0; i < stmts->size && !sema->oom; i++)
                    analyze_node(sema, stmts->items[i]);
            }

            sema_pop_scope(sema);
            return set_resolved(node, sema_type_make(SEMA_TYPE_VOID, 0));
        }

        case AST_IF: {
            SemaType cond_type = analyze_node(sema, node->as.if_stmt.condition);
            if (!type_is_error(cond_type) && !type_is_scalar(cond_type)) {
                char buf[64];
                sema_type_format(cond_type, buf, sizeof buf);
                sema_report_error(sema, node->as.if_stmt.condition->span,
                                  "condição do 'if' exige tipo numérico ou ponteiro, recebido '%s'",
                                  buf);
            }

            analyze_node(sema, node->as.if_stmt.then_branch);
            if (node->as.if_stmt.else_branch != NULL)
                analyze_node(sema, node->as.if_stmt.else_branch);

            return set_resolved(node, sema_type_make(SEMA_TYPE_VOID, 0));
        }

        case AST_WHILE: {
            SemaType cond_type = analyze_node(sema, node->as.while_stmt.condition);
            if (!type_is_error(cond_type) && !type_is_scalar(cond_type)) {
                char buf[64];
                sema_type_format(cond_type, buf, sizeof buf);
                sema_report_error(sema, node->as.while_stmt.condition->span,
                                  "condição do 'while' exige tipo numérico ou ponteiro, recebido '%s'",
                                  buf);
            }

            sema->loop_depth++;
            analyze_node(sema, node->as.while_stmt.body);
            sema->loop_depth--;
            return set_resolved(node, sema_type_make(SEMA_TYPE_VOID, 0));
        }

        case AST_FOR: {
            static const char for_iter_name[] = "it";

            SemaType start_type = analyze_node(sema, node->as.for_stmt.start);
            if (!type_is_error(start_type) && !type_is_integer(start_type)) {
                char buf[64];
                sema_type_format(start_type, buf, sizeof buf);
                sema_report_error(sema, node->as.for_stmt.start->span,
                                  "início do intervalo do 'for' exige tipo inteiro, recebido '%s'",
                                  buf);
            }

            SemaType end_type = analyze_node(sema, node->as.for_stmt.end);
            if (!type_is_error(end_type) && !type_is_integer(end_type)) {
                char buf[64];
                sema_type_format(end_type, buf, sizeof buf);
                sema_report_error(sema, node->as.for_stmt.end->span,
                                  "fim do intervalo do 'for' exige tipo inteiro, recebido '%s'",
                                  buf);
            }

            SemaType iter_type = sema_type_make(SEMA_TYPE_INT, 0);
            node->as.for_stmt.iter_type = iter_type;

            if (!sema_push_scope(sema))
                return set_resolved(node, sema_type_error());

            Token it_tok = {
                .kind = TOKEN_IDENTIFIER,
                .text = for_iter_name,
                .length = sizeof for_iter_name - 1,
                .offset = node->span.offset,
                .line = node->span.line,
                .column = node->span.column,
                .block = NULL,
                .token_list = NULL
            };
            sema_declare(sema, it_tok, iter_type, node);

            sema->loop_depth++;
            ASTNode *body = node->as.for_stmt.body;
            if (body != NULL && body->kind == AST_BLOCK) {
                ASTList *stmts = body->as.block.statements;
                if (stmts != NULL) {
                    for (size_t i = 0; i < stmts->size && !sema->oom; i++)
                        analyze_node(sema, stmts->items[i]);
                }
                set_resolved(body, sema_type_make(SEMA_TYPE_VOID, 0));
            } else if (body != NULL) {
                analyze_node(sema, body);
            }
            sema->loop_depth--;

            sema_pop_scope(sema);
            return set_resolved(node, sema_type_make(SEMA_TYPE_VOID, 0));
        }

        case AST_VARIABLE:
            return analyze_variable(sema, node);

        case AST_FUNC:
            if (sema->current_scope != sema->global_scope) {
                sema_report_error(sema, node->span,
                                  "declaração de função só é permitida no escopo global");
                return set_resolved(node, sema_type_error());
            }
            if (node->as.func_decl.duplicate)
                return set_resolved(node, sema_type_error());
            return analyze_func_body(sema, node, NULL);

        case AST_RETURN: {
            ASTNode *value = node->as.return_stmt.value;
            if (!sema->in_function) {
                sema_report_error(sema, node->span,
                                  "'return' só pode ser usado dentro de uma função");
                if (value != NULL)
                    analyze_node(sema, value);
                return set_resolved(node, sema_type_error());
            }

            SemaType expected = sema->current_return_type;
            int expected_is_void =
                expected.kind == SEMA_TYPE_VOID && expected.pointer_level == 0;

            if (value == NULL) {
                if (!type_is_error(expected) && !expected_is_void) {
                    char ebuf[64];
                    sema_type_format(expected, ebuf, sizeof ebuf);
                    sema_report_error(sema, node->span,
                                      "função com retorno '%s' exige um valor em 'return'",
                                      ebuf);
                }
            } else {
                SemaType val_type = analyze_node(sema, value);
                if (!type_is_error(expected)) {
                    if (expected_is_void) {
                        sema_report_error(sema, value->span,
                                          "função com retorno 'void' não pode retornar um valor");
                    } else if (!type_is_error(val_type) &&
                               !type_is_assignable(expected, val_type)) {
                        char vbuf[64], ebuf[64];
                        sema_type_format(val_type, vbuf, sizeof vbuf);
                        sema_type_format(expected, ebuf, sizeof ebuf);
                        sema_report_error(sema, value->span,
                                          "não é possível retornar '%s' em função com retorno '%s'",
                                          vbuf, ebuf);
                    }
                }
            }

            return set_resolved(node, sema_type_make(SEMA_TYPE_VOID, 0));
        }

        case AST_BREAK:
            if (sema->loop_depth == 0) {
                sema_report_error(sema, node->span,
                                  "'break' só pode ser usado dentro de um laço 'for' ou 'while'");
                return set_resolved(node, sema_type_error());
            }
            return set_resolved(node, sema_type_make(SEMA_TYPE_VOID, 0));

        case AST_CONTINUE:
            if (sema->loop_depth == 0) {
                sema_report_error(sema, node->span,
                                  "'continue' só pode ser usado dentro de um laço 'for' ou 'while'");
                return set_resolved(node, sema_type_error());
            }
            return set_resolved(node, sema_type_make(SEMA_TYPE_VOID, 0));

        case AST_CALL: {
            ASTList *args = node->as.call.args;
            if (args != NULL) {
                for (size_t i = 0; i < args->size && !sema->oom; i++)
                    analyze_node(sema, args->items[i]);
            }

            ASTNode *callee = node->as.call.callee;
            if (callee != NULL && callee->kind == AST_MEMBER) {
                ASTNode *obj = callee->as.member.object;
                SemaType obj_type = analyze_node(sema, obj);
                if (type_is_error(obj_type)) {
                    set_resolved(callee, sema_type_error());
                    return set_resolved(node, sema_type_error());
                }

                Token op = callee->as.member.op;
                int receiver_is_pointer = 0;
                if (op.kind == TOKEN_DOT) {
                    if (obj_type.kind == SEMA_TYPE_NAMED &&
                        obj_type.pointer_level == 0) {
                        if (!is_addressable_receiver(obj)) {
                            sema_report_error(sema, obj->span,
                                              "não é possível chamar método em valor temporário não endereçável");
                            set_resolved(callee, sema_type_error());
                            return set_resolved(node, sema_type_error());
                        }
                        receiver_is_pointer = 0;
                    } else if (obj_type.kind == SEMA_TYPE_NAMED &&
                               obj_type.pointer_level == 1 &&
                               is_self_expr(sema, obj)) {
                        receiver_is_pointer = 1;
                    } else {
                        char buf[64];
                        sema_type_format(obj_type, buf, sizeof buf);
                        sema_report_error(sema, callee->span,
                                          "operador '.' exige struct, recebido '%s'",
                                          buf);
                        set_resolved(callee, sema_type_error());
                        return set_resolved(node, sema_type_error());
                    }
                } else if (op.kind == TOKEN_ARROW) {
                    if (obj_type.kind != SEMA_TYPE_NAMED ||
                        obj_type.pointer_level != 1) {
                        char buf[64];
                        sema_type_format(obj_type, buf, sizeof buf);
                        sema_report_error(sema, callee->span,
                                          "operador '->' exige ponteiro para struct, recebido '%s'",
                                          buf);
                        set_resolved(callee, sema_type_error());
                        return set_resolved(node, sema_type_error());
                    }
                    receiver_is_pointer = 1;
                } else {
                    set_resolved(callee, sema_type_error());
                    return set_resolved(node, sema_type_error());
                }

                const SemaSymbol *sym = sema_lookup(sema, &obj_type.name);
                if (sym == NULL || sym->kind != SEMA_SYMBOL_STRUCT ||
                    sym->declaration == NULL ||
                    sym->declaration->kind != AST_STRUCT) {
                    sema_report_error(sema, callee->span,
                                      "tipo struct '%.*s' não declarado",
                                      (int)obj_type.name.length,
                                      obj_type.name.text != NULL
                                          ? obj_type.name.text
                                          : "");
                    set_resolved(callee, sema_type_error());
                    return set_resolved(node, sema_type_error());
                }

                ASTNode *st = sym->declaration;
                const Token *mname = &callee->as.member.member;
                ASTNode *method = find_struct_method_inherited(st, mname);
                if (method == NULL) {
                    if (find_struct_field(st, mname) != NULL) {
                        sema_report_error(sema, span_from_token(mname),
                                          "'%.*s' na struct '%.*s' não é um método",
                                          (int)mname->length,
                                          mname->text != NULL ? mname->text : "",
                                          (int)obj_type.name.length,
                                          obj_type.name.text != NULL
                                              ? obj_type.name.text
                                              : "");
                    } else {
                        sema_report_error(sema, span_from_token(mname),
                                          "struct '%.*s' não possui método '%.*s'",
                                          (int)obj_type.name.length,
                                          obj_type.name.text != NULL
                                              ? obj_type.name.text
                                              : "",
                                          (int)mname->length,
                                          mname->text != NULL ? mname->text : "");
                    }
                    set_resolved(callee, sema_type_error());
                    return set_resolved(node, sema_type_error());
                }

                if (method->as.func_decl.duplicate) {
                    set_resolved(callee, sema_type_error());
                    return set_resolved(node, sema_type_error());
                }

                if (!method->as.func_decl.defined || sema->in_default_param)
                    method->as.func_decl.needs_prototype = 1;

                node->as.call.receiver_is_pointer = receiver_is_pointer;
                if (method->as.func_decl.owner_struct != st)
                    node->as.call.receiver_needs_cast = 1;
                return validate_call_args(sema, node, callee, method, mname,
                                          args, "método");
            }

            if (callee == NULL || callee->kind != AST_IDENTIFIER) {
                sema_report_error(sema,
                                  callee != NULL ? callee->span : node->span,
                                  "expressão não é chamável");
                return set_resolved(node, sema_type_error());
            }

            const Token *name = &callee->as.identifier.name;
            const SemaSymbol *sym = sema_lookup(sema, name);
            if (sym == NULL) {
                sema_report_error(sema, callee->span,
                                  "função '%.*s' não declarada",
                                  (int)name->length,
                                  name->text != NULL ? name->text : "");
                set_resolved(callee, sema_type_error());
                return set_resolved(node, sema_type_error());
            }
            if (sym->kind == SEMA_SYMBOL_STRUCT && sym->declaration != NULL &&
                sym->declaration->kind == AST_STRUCT) {
                ASTNode *st = sym->declaration;
                size_t arg_count = args != NULL ? args->size : 0;
                size_t field_count = count_total_struct_fields(st);
                if (arg_count > field_count) {
                    sema_report_error(sema, node->span,
                                      "struct '%.*s' aceita no máximo %zu argumento(s), mas recebeu %zu",
                                      (int)name->length,
                                      name->text != NULL ? name->text : "",
                                      field_count, arg_count);
                    set_resolved(callee, sema_type_error());
                    return set_resolved(node, sema_type_error());
                }

                int arg_error = 0;
                for (size_t i = 0; i < arg_count; i++) {
                    const ASTNode *field = get_struct_field_at(st, i);
                    SemaType ftype = field != NULL ? field->resolved_type
                                                   : sema_type_error();
                    SemaType atype = args->items[i]->resolved_type;
                    if (!type_is_error(ftype) && !type_is_error(atype) &&
                        !type_is_assignable(ftype, atype)) {
                        char fbuf[64], abuf[64];
                        sema_type_format(ftype, fbuf, sizeof fbuf);
                        sema_type_format(atype, abuf, sizeof abuf);
                        sema_report_error(sema, args->items[i]->span,
                                          "argumento %zu incompatível para struct '%.*s': esperado '%s', recebido '%s'",
                                          i + 1, (int)name->length,
                                          name->text != NULL ? name->text : "",
                                          fbuf, abuf);
                        arg_error = 1;
                    }
                }

                if (arg_error) {
                    set_resolved(callee, sema_type_error());
                    return set_resolved(node, sema_type_error());
                }

                node->as.call.resolved_struct = st;
                SemaType st_type = sema_type_make(SEMA_TYPE_NAMED, 0);
                st_type.name = st->as.struct_decl.name;
                set_resolved(callee, st_type);
                return set_resolved(node, st_type);
            }

            if (sym->kind != SEMA_SYMBOL_FUNC || sym->declaration == NULL ||
                sym->declaration->kind != AST_FUNC) {
                sema_report_error(sema, callee->span,
                                  "'%.*s' não é uma função",
                                  (int)name->length,
                                  name->text != NULL ? name->text : "");
                set_resolved(callee, sema_type_error());
                return set_resolved(node, sema_type_error());
            }

            ASTNode *fn = sym->declaration;
            if (!fn->as.func_decl.defined || sema->in_default_param)
                fn->as.func_decl.needs_prototype = 1;

            return validate_call_args(sema, node, callee, fn, name, args,
                                      "função");
        }

        case AST_STRUCT: {
            if (sema->current_scope != sema->global_scope) {
                sema_report_error(sema, node->span,
                                  "declaração de struct só é permitida no escopo global");
                return set_resolved(node, sema_type_error());
            }
            if (node->as.struct_decl.duplicate)
                return set_resolved(node, sema_type_error());

            analyze_struct_field_defaults(sema, node->as.struct_decl.fields, 0);

            ASTList *methods = node->as.struct_decl.methods;
            if (methods != NULL) {
                for (size_t i = 0; i < methods->size && !sema->oom; i++) {
                    ASTNode *method = methods->items[i];
                    if (method == NULL || method->kind != AST_FUNC ||
                        method->as.func_decl.duplicate)
                        continue;
                    analyze_func_body(sema, method, node);
                }
            }

            return set_resolved(node, sema_type_make(SEMA_TYPE_VOID, 0));
        }

        case AST_MEMBER: {
            SemaType obj_type = analyze_node(sema, node->as.member.object);
            if (type_is_error(obj_type))
                return set_resolved(node, sema_type_error());

            Token op = node->as.member.op;
            if (op.kind == TOKEN_DOT) {
                if (obj_type.kind == SEMA_TYPE_NAMED &&
                    obj_type.pointer_level == 1 &&
                    is_self_expr(sema, node->as.member.object)) {
                    node->as.member.emit_as_arrow = 1;
                } else if (obj_type.kind != SEMA_TYPE_NAMED ||
                           obj_type.pointer_level != 0) {
                    char buf[64];
                    sema_type_format(obj_type, buf, sizeof buf);
                    sema_report_error(sema, node->span,
                                      "operador '.' exige struct, recebido '%s'",
                                      buf);
                    return set_resolved(node, sema_type_error());
                }
            } else if (op.kind == TOKEN_ARROW) {
                if (obj_type.kind != SEMA_TYPE_NAMED ||
                    obj_type.pointer_level != 1) {
                    char buf[64];
                    sema_type_format(obj_type, buf, sizeof buf);
                    sema_report_error(sema, node->span,
                                      "operador '->' exige ponteiro para struct, recebido '%s'",
                                      buf);
                    return set_resolved(node, sema_type_error());
                }
            } else {
                return set_resolved(node, sema_type_error());
            }

            const SemaSymbol *sym = sema_lookup(sema, &obj_type.name);
            if (sym == NULL || sym->kind != SEMA_SYMBOL_STRUCT ||
                sym->declaration == NULL || sym->declaration->kind != AST_STRUCT) {
                sema_report_error(sema, node->span,
                                  "tipo struct '%.*s' não declarado",
                                  (int)obj_type.name.length,
                                  obj_type.name.text != NULL ? obj_type.name.text : "");
                return set_resolved(node, sema_type_error());
            }

            unsigned int base_depth = 0;
            const ASTNode *field =
                find_struct_field_with_depth(sym->declaration,
                                             &node->as.member.member,
                                             &base_depth);
            if (field == NULL) {
                const Token *mname = &node->as.member.member;
                if (find_struct_method_inherited(sym->declaration, mname) != NULL) {
                    sema_report_error(sema, span_from_token(mname),
                                      "método '%.*s' da struct '%.*s' deve ser chamado com '()'",
                                      (int)mname->length,
                                      mname->text != NULL ? mname->text : "",
                                      (int)obj_type.name.length,
                                      obj_type.name.text != NULL
                                          ? obj_type.name.text
                                          : "");
                } else {
                    sema_report_error(sema, span_from_token(mname),
                                      "struct '%.*s' não possui campo '%.*s'",
                                      (int)obj_type.name.length,
                                      obj_type.name.text != NULL
                                          ? obj_type.name.text
                                          : "",
                                      (int)mname->length,
                                      mname->text != NULL ? mname->text : "");
                }
                return set_resolved(node, sema_type_error());
            }

            node->as.member.base_depth = base_depth;
            return set_resolved(node, field->resolved_type);
        }

        case AST_CAST: {
            SemaType target = sema_resolve_type(sema, node->as.cast.target_type);
            SemaType expr_type = analyze_node(sema, node->as.cast.expression);
            if (type_is_error(target) || type_is_error(expr_type))
                return set_resolved(node, sema_type_error());

            if (target.kind == SEMA_TYPE_VOID && target.pointer_level == 0)
                return set_resolved(node, target);

            if (type_is_scalar(target) && type_is_scalar(expr_type))
                return set_resolved(node, target);

            if (target.kind == SEMA_TYPE_NAMED && target.pointer_level == 0 &&
                expr_type.kind == SEMA_TYPE_NAMED &&
                expr_type.pointer_level == 0) {
                if (!is_addressable_receiver(node->as.cast.expression)) {
                    sema_report_error(sema, node->as.cast.expression->span,
                                      "cast para struct por valor exige operando endereçável");
                    return set_resolved(node, sema_type_error());
                }
                node->as.cast.struct_value_cast = 1;
                return set_resolved(node, target);
            }

            char tbuf[64], ebuf[64];
            sema_type_format(expr_type, ebuf, sizeof ebuf);
            sema_type_format(target, tbuf, sizeof tbuf);
            sema_report_error(sema, node->span,
                              "não é possível converter '%s' para '%s'",
                              ebuf, tbuf);
            return set_resolved(node, sema_type_error());
        }

        case AST_EXTENSION:
            return analyze_extension_decl(sema, node);

        case AST_OPERATOR:
            if (node->as.operator.left == NULL &&
                node->as.operator.right != NULL)
                return analyze_prefix_operator(sema, node);
            if (node->as.operator.left != NULL &&
                node->as.operator.right == NULL)
                return analyze_postfix_operator(sema, node);
            if (node->as.operator.left != NULL &&
                node->as.operator.right != NULL)
                return analyze_infix_operator(sema, node);
            return set_resolved(node, sema_type_error());

        case AST_CUSTOM:
        default:
            if (node->kind == AST_CUSTOM || node->kind >= AST_USER_BASE) {
                const NamedBlock *block = node->as.custom.block;
                if (block != NULL && block->sema != NULL) {
                    if (!block->sema(block, sema, node)) {
                        sema->has_error = 1;
                        return set_resolved(node, sema_type_error());
                    }
                }
                return node->resolved_type;
            }
            return set_resolved(node, sema_type_error());
    }
}

static void predeclare_struct_name(Sema *sema, ASTNode *node) {
    if (sema == NULL || node == NULL || node->kind != AST_STRUCT || sema->oom)
        return;

    if (!sema_declare_struct(sema, node->as.struct_decl.name, node))
        node->as.struct_decl.duplicate = 1;
}

static void predeclare_struct_base(Sema *sema, ASTNode *node) {
    if (sema == NULL || node == NULL || node->kind != AST_STRUCT ||
        node->as.struct_decl.duplicate || sema->oom)
        return;

    ASTNode *base_type = node->as.struct_decl.base_type;
    if (base_type == NULL)
        return;

    const Token *bname = &base_type->as.type.name;
    const SemaSymbol *sym = sema_lookup(sema, bname);
    if (sym == NULL) {
        sema_report_error(sema, base_type->span,
                          "struct base '%.*s' não declarada",
                          (int)bname->length,
                          bname->text != NULL ? bname->text : "");
        set_resolved(base_type, sema_type_error());
        return;
    }
    if (sym->kind != SEMA_SYMBOL_STRUCT || sym->declaration == NULL ||
        sym->declaration->kind != AST_STRUCT) {
        sema_report_error(sema, base_type->span,
                          "'%.*s' não é uma struct",
                          (int)bname->length,
                          bname->text != NULL ? bname->text : "");
        set_resolved(base_type, sema_type_error());
        return;
    }

    sema_resolve_type(sema, base_type);
    node->as.struct_decl.base_struct = sym->declaration;
}

static void check_struct_inheritance_cycles(Sema *sema, ASTNode *node) {
    if (sema == NULL || node == NULL || node->kind != AST_STRUCT ||
        node->as.struct_decl.duplicate ||
        node->as.struct_decl.base_struct == NULL || sema->oom)
        return;

    const ASTNode *visited[64];
    size_t count = 0;
    const ASTNode *cur = node->as.struct_decl.base_struct;
    while (cur != NULL && cur->kind == AST_STRUCT) {
        if (cur == node) {
            const Token *sname = &node->as.struct_decl.name;
            SourceSpan span = node->as.struct_decl.base_type != NULL
                ? node->as.struct_decl.base_type->span
                : node->span;
            sema_report_error(sema, span,
                              "ciclo de herança detectado envolvendo a struct '%.*s'",
                              (int)sname->length,
                              sname->text != NULL ? sname->text : "");
            node->as.struct_decl.base_struct = NULL;
            return;
        }
        for (size_t i = 0; i < count; i++) {
            if (visited[i] == cur)
                return;
        }
        if (count >= 64)
            return;
        visited[count++] = cur;
        cur = cur->as.struct_decl.base_struct;
    }
}

static void resolve_struct_field_type(Sema *sema, ASTNode *field) {
    const Token *fname = &field->as.field.name;
    SemaType ftype = sema_resolve_type(sema, field->as.field.declared_type);
    if (ftype.kind == SEMA_TYPE_VOID && ftype.pointer_level == 0) {
        sema_report_error(sema, field->as.field.declared_type->span,
                          "campo '%.*s' não pode ter tipo 'void'",
                          (int)fname->length,
                          fname->text != NULL ? fname->text : "");
        ftype = sema_type_error();
    }
    set_resolved(field, ftype);
}

static void predeclare_struct_fields(Sema *sema, ASTNode *node) {
    if (sema == NULL || node == NULL || node->kind != AST_STRUCT ||
        node->as.struct_decl.duplicate || sema->oom)
        return;

    ASTList *fields = node->as.struct_decl.fields;
    if (fields == NULL)
        return;

    const ASTNode *base = node->as.struct_decl.base_struct;
    for (size_t i = 0; i < fields->size && !sema->oom; i++) {
        ASTNode *field = fields->items[i];
        if (field == NULL || field->kind != AST_FIELD)
            continue;

        const Token *fname = &field->as.field.name;
        if (base != NULL) {
            if (token_matches_cstr(fname, "base")) {
                sema_report_error(sema, span_from_token(fname),
                                  "campo 'base' é reservado em structs com herança");
            } else if (find_struct_field(base, fname) != NULL) {
                sema_report_error(sema, span_from_token(fname),
                                  "campo '%.*s' já foi definido na struct base",
                                  (int)fname->length,
                                  fname->text != NULL ? fname->text : "");
            }
        }

        for (size_t j = 0; j < i; j++) {
            const ASTNode *prev = fields->items[j];
            if (prev != NULL && prev->kind == AST_FIELD &&
                token_text_equals(&prev->as.field.name, fname)) {
                const Token *sname = &node->as.struct_decl.name;
                sema_report_error(sema, span_from_token(fname),
                                  "campo '%.*s' duplicado na struct '%.*s'",
                                  (int)fname->length,
                                  fname->text != NULL ? fname->text : "",
                                  (int)sname->length,
                                  sname->text != NULL ? sname->text : "");
                break;
            }
        }

        resolve_struct_field_type(sema, field);
    }
}

static int struct_contains_target(const Sema *sema, const ASTNode *target,
                                  const ASTNode *current,
                                  const ASTNode **stack, size_t depth) {
    if (current == target)
        return 1;
    if (current == NULL || current->kind != AST_STRUCT || depth >= 64)
        return 0;

    for (size_t i = 0; i < depth; i++) {
        if (stack[i] == current)
            return 0;
    }
    stack[depth] = current;

    if (current->as.struct_decl.base_struct != NULL &&
        struct_contains_target(sema, target,
                               current->as.struct_decl.base_struct,
                               stack, depth + 1))
        return 1;

    const ASTList *fields = current->as.struct_decl.fields;
    if (fields == NULL)
        return 0;

    for (size_t i = 0; i < fields->size; i++) {
        const ASTNode *field = fields->items[i];
        if (field == NULL || field->kind != AST_FIELD)
            continue;
        SemaType ftype = field->resolved_type;
        if (ftype.kind == SEMA_TYPE_NAMED && ftype.pointer_level == 0) {
            const SemaSymbol *sym = sema_lookup(sema, &ftype.name);
            if (sym != NULL && sym->kind == SEMA_SYMBOL_STRUCT &&
                sym->declaration != NULL &&
                struct_contains_target(sema, target, sym->declaration,
                                       stack, depth + 1))
                return 1;
        }
    }
    return 0;
}

static void check_struct_field_cycle(Sema *sema, const ASTNode *owner_struct,
                                     ASTNode *field) {
    if (sema == NULL || owner_struct == NULL || field == NULL ||
        field->kind != AST_FIELD)
        return;

    SemaType ftype = field->resolved_type;
    if (ftype.kind != SEMA_TYPE_NAMED || ftype.pointer_level != 0)
        return;

    const SemaSymbol *sym = sema_lookup(sema, &ftype.name);
    const ASTNode *stack[64];
    if (sym != NULL && sym->kind == SEMA_SYMBOL_STRUCT &&
        sym->declaration != NULL &&
        struct_contains_target(sema, owner_struct, sym->declaration, stack, 0)) {
        const Token *fname = &field->as.field.name;
        const Token *sname = &owner_struct->as.struct_decl.name;
        sema_report_error(sema, field->span,
                          "campo '%.*s' não pode incluir a struct '%.*s' por valor (ciclo de tipos)",
                          (int)fname->length,
                          fname->text != NULL ? fname->text : "",
                          (int)sname->length,
                          sname->text != NULL ? sname->text : "");
        set_resolved(field, sema_type_error());
    }
}

static void check_struct_cycles(Sema *sema, ASTNode *node) {
    if (sema == NULL || node == NULL || node->kind != AST_STRUCT ||
        node->as.struct_decl.duplicate || sema->oom)
        return;

    const ASTList *fields = node->as.struct_decl.fields;
    if (fields == NULL)
        return;

    for (size_t i = 0; i < fields->size; i++)
        check_struct_field_cycle(sema, node, fields->items[i]);
}

static void predeclare_func_signature(Sema *sema, ASTNode *node) {
    if (sema == NULL || node == NULL || node->kind != AST_FUNC || sema->oom)
        return;

    ASTList *params = node->as.func_decl.params;
    if (params != NULL) {
        int seen_default = 0;
        for (size_t i = 0; i < params->size && !sema->oom; i++) {
            ASTNode *param = params->items[i];
            if (param == NULL || param->kind != AST_PARAM)
                continue;
            SemaType ptype = sema_resolve_type(sema, param->as.param.declared_type);
            if (ptype.kind == SEMA_TYPE_VOID && ptype.pointer_level == 0) {
                const Token *pname = &param->as.param.name;
                sema_report_error(sema, param->as.param.declared_type->span,
                                  "parâmetro '%.*s' não pode ter tipo 'void'",
                                  (int)pname->length,
                                  pname->text != NULL ? pname->text : "");
                ptype = sema_type_error();
            }
            set_resolved(param, ptype);

            if (param->as.param.default_value != NULL) {
                seen_default = 1;
            } else if (seen_default) {
                const Token *pname = &param->as.param.name;
                sema_report_error(sema, param->span,
                                  "parâmetro obrigatório '%.*s' não pode aparecer após parâmetro com valor padrão",
                                  (int)pname->length,
                                  pname->text != NULL ? pname->text : "");
            }
        }
    }

    SemaType ret_type;
    if (node->as.func_decl.return_type != NULL)
        ret_type = sema_resolve_type(sema, node->as.func_decl.return_type);
    else
        ret_type = sema_type_make(SEMA_TYPE_VOID, 0);

    node->as.func_decl.resolved_return_type = ret_type;
}

static void predeclare_struct_methods(Sema *sema, ASTNode *node) {
    if (sema == NULL || node == NULL || node->kind != AST_STRUCT ||
        node->as.struct_decl.duplicate || sema->oom)
        return;

    ASTList *methods = node->as.struct_decl.methods;
    if (methods == NULL)
        return;

    const Token *sname = &node->as.struct_decl.name;
    for (size_t i = 0; i < methods->size && !sema->oom; i++) {
        ASTNode *method = methods->items[i];
        if (method == NULL || method->kind != AST_FUNC)
            continue;

        method->as.func_decl.owner_struct = node;
        const Token *mname = &method->as.func_decl.name;

        if (find_struct_field(node, mname) != NULL) {
            sema_report_error(sema, span_from_token(mname),
                              "método '%.*s' conflita com campo de mesmo nome na struct '%.*s'",
                              (int)mname->length,
                              mname->text != NULL ? mname->text : "",
                              (int)sname->length,
                              sname->text != NULL ? sname->text : "");
            method->as.func_decl.duplicate = 1;
        } else {
            for (size_t j = 0; j < i; j++) {
                const ASTNode *prev = methods->items[j];
                if (prev != NULL && prev->kind == AST_FUNC &&
                    token_text_equals(&prev->as.func_decl.name, mname)) {
                    sema_report_error(sema, span_from_token(mname),
                                      "método '%.*s' duplicado na struct '%.*s'",
                                      (int)mname->length,
                                      mname->text != NULL ? mname->text : "",
                                      (int)sname->length,
                                      sname->text != NULL ? sname->text : "");
                    method->as.func_decl.duplicate = 1;
                    break;
                }
            }
        }

        predeclare_func_signature(sema, method);
    }
}

static SemaType analyze_extension_decl(Sema *sema, ASTNode *node) {
    if (sema->current_scope != sema->global_scope) {
        sema_report_error(sema, node->span,
                          "declaração de extension só é permitida no escopo global");
        return set_resolved(node, sema_type_error());
    }

    const Token *tname = &node->as.extension_decl.target_name;
    const SemaSymbol *sym = sema_lookup(sema, tname);
    if (sym == NULL) {
        sema_report_error(sema, span_from_token(tname),
                          "struct '%.*s' não declarada para extension",
                          (int)tname->length,
                          tname->text != NULL ? tname->text : "");
        return set_resolved(node, sema_type_error());
    }
    if (sym->kind != SEMA_SYMBOL_STRUCT || sym->declaration == NULL ||
        sym->declaration->kind != AST_STRUCT) {
        sema_report_error(sema, span_from_token(tname),
                          "'%.*s' não é uma struct",
                          (int)tname->length,
                          tname->text != NULL ? tname->text : "");
        return set_resolved(node, sema_type_error());
    }

    ASTNode *target = sym->declaration;
    const ASTNode *base = target->as.struct_decl.base_struct;
    const Token *sname = &target->as.struct_decl.name;
    size_t first_new_field = target->as.struct_decl.fields != NULL
        ? target->as.struct_decl.fields->size
        : 0;
    size_t first_new_method = target->as.struct_decl.methods != NULL
        ? target->as.struct_decl.methods->size
        : 0;

    ASTList *ext_fields = node->as.extension_decl.fields;
    if (ext_fields != NULL) {
        for (size_t i = 0; i < ext_fields->size && !sema->oom; i++) {
            ASTNode *field = ext_fields->items[i];
            if (field == NULL || field->kind != AST_FIELD)
                continue;

            const Token *fname = &field->as.field.name;
            int conflict = 0;
            if (base != NULL) {
                if (token_matches_cstr(fname, "base")) {
                    sema_report_error(sema, span_from_token(fname),
                                      "campo 'base' é reservado em structs com herança");
                    conflict = 1;
                } else if (find_struct_field(base, fname) != NULL) {
                    sema_report_error(sema, span_from_token(fname),
                                      "campo '%.*s' já foi definido na struct base",
                                      (int)fname->length,
                                      fname->text != NULL ? fname->text : "");
                    conflict = 1;
                }
            }

            if (!conflict && find_own_struct_field(target, fname) != NULL) {
                sema_report_error(sema, span_from_token(fname),
                                  "campo '%.*s' duplicado na struct '%.*s'",
                                  (int)fname->length,
                                  fname->text != NULL ? fname->text : "",
                                  (int)sname->length,
                                  sname->text != NULL ? sname->text : "");
                conflict = 1;
            }

            if (!conflict && find_own_struct_method(target, fname) != NULL) {
                sema_report_error(sema, span_from_token(fname),
                                  "campo '%.*s' conflita com método de mesmo nome na struct '%.*s'",
                                  (int)fname->length,
                                  fname->text != NULL ? fname->text : "",
                                  (int)sname->length,
                                  sname->text != NULL ? sname->text : "");
                conflict = 1;
            }

            resolve_struct_field_type(sema, field);
            check_struct_field_cycle(sema, target, field);

            if (!conflict && target->as.struct_decl.fields != NULL) {
                if (!ast_list_push(target->as.struct_decl.fields, field)) {
                    sema->oom = 1;
                    break;
                }
                ext_fields->items[i] = NULL;
            }
        }
    }

    if (!sema->oom)
        analyze_struct_field_defaults(sema, target->as.struct_decl.fields,
                                      first_new_field);

    ASTList *ext_methods = node->as.extension_decl.methods;
    if (ext_methods != NULL) {
        for (size_t i = 0; i < ext_methods->size && !sema->oom; i++) {
            ASTNode *method = ext_methods->items[i];
            if (method == NULL || method->kind != AST_FUNC)
                continue;

            method->as.func_decl.owner_struct = target;
            const Token *mname = &method->as.func_decl.name;

            if (find_struct_field(target, mname) != NULL) {
                sema_report_error(sema, span_from_token(mname),
                                  "método '%.*s' conflita com campo de mesmo nome na struct '%.*s'",
                                  (int)mname->length,
                                  mname->text != NULL ? mname->text : "",
                                  (int)sname->length,
                                  sname->text != NULL ? sname->text : "");
                method->as.func_decl.duplicate = 1;
            } else if (find_own_struct_method(target, mname) != NULL) {
                sema_report_error(sema, span_from_token(mname),
                                  "método '%.*s' duplicado na struct '%.*s'",
                                  (int)mname->length,
                                  mname->text != NULL ? mname->text : "",
                                  (int)sname->length,
                                  sname->text != NULL ? sname->text : "");
                method->as.func_decl.duplicate = 1;
            }

            predeclare_func_signature(sema, method);

            if (!method->as.func_decl.duplicate &&
                target->as.struct_decl.methods != NULL) {
                if (!ast_list_push(target->as.struct_decl.methods, method)) {
                    sema->oom = 1;
                    break;
                }
                ext_methods->items[i] = NULL;
            }
        }
    }

    ASTList *target_methods = target->as.struct_decl.methods;
    if (target_methods != NULL) {
        for (size_t i = first_new_method;
             i < target_methods->size && !sema->oom;
             i++) {
            ASTNode *method = target_methods->items[i];
            if (method == NULL || method->kind != AST_FUNC ||
                method->as.func_decl.duplicate)
                continue;
            analyze_func_body(sema, method, target);
        }
    }

    return set_resolved(node, sema_type_make(SEMA_TYPE_VOID, 0));
}

static void predeclare_function(Sema *sema, ASTNode *node) {
    if (sema == NULL || node == NULL || node->kind != AST_FUNC || sema->oom)
        return;

    predeclare_func_signature(sema, node);

    if (!sema_declare_func(sema, node->as.func_decl.name,
                           node->as.func_decl.resolved_return_type, node))
        node->as.func_decl.duplicate = 1;
}

int sema_analyze(Sema *sema, ASTList *program) {
    if (sema == NULL || program == NULL)
        return 0;

    for (size_t i = 0; i < program->size && !sema->oom; i++) {
        if (program->items[i] != NULL && program->items[i]->kind == AST_STRUCT)
            predeclare_struct_name(sema, program->items[i]);
    }

    for (size_t i = 0; i < program->size && !sema->oom; i++) {
        if (program->items[i] != NULL && program->items[i]->kind == AST_STRUCT)
            predeclare_struct_base(sema, program->items[i]);
    }

    for (size_t i = 0; i < program->size && !sema->oom; i++) {
        if (program->items[i] != NULL && program->items[i]->kind == AST_STRUCT)
            check_struct_inheritance_cycles(sema, program->items[i]);
    }

    for (size_t i = 0; i < program->size && !sema->oom; i++) {
        if (program->items[i] != NULL && program->items[i]->kind == AST_STRUCT)
            predeclare_struct_fields(sema, program->items[i]);
    }

    for (size_t i = 0; i < program->size && !sema->oom; i++) {
        if (program->items[i] != NULL && program->items[i]->kind == AST_STRUCT)
            check_struct_cycles(sema, program->items[i]);
    }

    for (size_t i = 0; i < program->size && !sema->oom; i++) {
        if (program->items[i] != NULL && program->items[i]->kind == AST_STRUCT)
            predeclare_struct_methods(sema, program->items[i]);
    }

    for (size_t i = 0; i < program->size && !sema->oom; i++) {
        if (program->items[i] != NULL && program->items[i]->kind == AST_FUNC)
            predeclare_function(sema, program->items[i]);
    }

    for (size_t i = 0; i < program->size && !sema->oom; i++)
        analyze_node(sema, program->items[i]);

    return !sema->has_error && !sema->oom;
}

void sema_show(const Sema *sema) {
    if (sema == NULL || sema->global_scope == NULL)
        return;

    puts("Sema (escopo global):");
    for (size_t i = 0; i < SEMA_SCOPE_BUCKET_COUNT; i++) {
        for (const SemaSymbol *sym = sema->global_scope->buckets[i];
             sym != NULL; sym = sym->next) {
            char buf[64];
            sema_type_format(sym->type, buf, sizeof buf);
            printf("  %.*s : %s\n", (int)sym->name.length,
                   sym->name.text != NULL ? sym->name.text : "", buf);
        }
    }
}
