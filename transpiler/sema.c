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

static int type_is_array(SemaType type) {
    return type.kind != SEMA_TYPE_ERROR &&
           type.kind != SEMA_TYPE_UNRESOLVED &&
           type.array_size > 0;
}

static SemaType type_array_element(SemaType type) {
    type.array_size = 0;
    return type;
}

static int type_is_pointer(SemaType type) {
    return type.kind != SEMA_TYPE_ERROR &&
           type.kind != SEMA_TYPE_UNRESOLVED &&
           type.array_size == 0 &&
           type.pointer_level > 0;
}

static int type_is_void_pointer(SemaType type) {
    return type.kind == SEMA_TYPE_VOID && type.array_size == 0 &&
           type.pointer_level == 1;
}

static int type_is_bool(SemaType type) {
    return type.array_size == 0 && type.pointer_level == 0 &&
           type.kind == SEMA_TYPE_BOOL;
}

static int type_is_integer(SemaType type) {
    if (type.array_size != 0 || type.pointer_level != 0)
        return 0;
    switch (type.kind) {
        case SEMA_TYPE_CHAR:
        case SEMA_TYPE_INT:
        case SEMA_TYPE_I8:
        case SEMA_TYPE_I16:
        case SEMA_TYPE_I32:
        case SEMA_TYPE_I64:
        case SEMA_TYPE_U8:
        case SEMA_TYPE_U16:
        case SEMA_TYPE_U32:
        case SEMA_TYPE_U64:
        case SEMA_TYPE_ISIZE:
        case SEMA_TYPE_USIZE:
            return 1;
        default:
            return 0;
    }
}

static int type_is_numeric(SemaType type) {
    return type_is_integer(type) ||
           (type.array_size == 0 && type.pointer_level == 0 &&
            (type.kind == SEMA_TYPE_FLOAT || type.kind == SEMA_TYPE_DOUBLE));
}

static int type_is_scalar(SemaType type) {
    return type_is_numeric(type) || type_is_bool(type) || type_is_pointer(type) ||
           (type.kind == SEMA_TYPE_FUNCTION && type.array_size == 0 &&
            type.pointer_level == 0);
}

static int type_is_enum(SemaType type) {
    return type.array_size == 0 && type.pointer_level == 0 &&
           type.kind == SEMA_TYPE_ENUM;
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

static int type_equals(SemaType a, SemaType b);

static size_t func_sig_param_count(const ASTNode *sig) {
    if (sig == NULL)
        return 0;
    if (sig->kind == AST_TYPE)
        return sig->as.type.fn_params != NULL ? sig->as.type.fn_params->size : 0;
    if (sig->kind == AST_FUNC)
        return sig->as.func_decl.params != NULL
            ? sig->as.func_decl.params->size
            : 0;
    return 0;
}

static SemaType func_sig_param_type(const ASTNode *sig, size_t i) {
    const ASTList *list = NULL;
    if (sig != NULL && sig->kind == AST_TYPE)
        list = sig->as.type.fn_params;
    else if (sig != NULL && sig->kind == AST_FUNC)
        list = sig->as.func_decl.params;
    if (list == NULL || i >= list->size || list->items[i] == NULL)
        return sema_type_error();
    return list->items[i]->resolved_type;
}

static SemaType func_sig_return(const ASTNode *sig) {
    if (sig != NULL && sig->kind == AST_TYPE && sig->as.type.fn_return != NULL)
        return sig->as.type.fn_return->resolved_type;
    if (sig != NULL && sig->kind == AST_FUNC)
        return sig->as.func_decl.resolved_return_type;
    return sema_type_error();
}

static size_t hash_token(const Token *token);

static SemaType type_from_func_decl(const ASTNode *decl) {
    SemaType type = sema_type_make(SEMA_TYPE_FUNCTION, 0);
    type.func_sig = decl;
    return type;
}

static size_t count_scope_funcs_same_name(const SemaScope *scope,
                                          const Token *name,
                                          int exported_only) {
    if (scope == NULL || name == NULL || name->text == NULL)
        return 0;
    size_t count = 0;
    size_t bucket = hash_token(name);
    for (const SemaSymbol *sym = scope->buckets[bucket]; sym != NULL;
         sym = sym->next) {
        if (sym->kind != SEMA_SYMBOL_FUNC ||
            !token_text_equals(&sym->name, name))
            continue;
        if (exported_only && sym->is_imported)
            continue;
        count++;
    }
    return count;
}

static int type_is_function(SemaType type) {
    return type.kind == SEMA_TYPE_FUNCTION && type.array_size == 0 &&
           type.pointer_level == 0;
}

size_t sema_func_type_param_count(SemaType type) {
    return func_sig_param_count(type.func_sig);
}

SemaType sema_func_type_param(SemaType type, size_t i) {
    return func_sig_param_type(type.func_sig, i);
}

SemaType sema_func_type_return(SemaType type) {
    return func_sig_return(type.func_sig);
}

int sema_type_equals(SemaType a, SemaType b) {
    return type_equals(a, b);
}

static int type_equals(SemaType a, SemaType b) {
    if (a.kind != b.kind || a.pointer_level != b.pointer_level ||
        a.array_size != b.array_size)
        return 0;
    if (a.kind == SEMA_TYPE_FUNCTION) {
        if (a.func_sig == b.func_sig)
            return 1;
        if (a.func_sig == NULL || b.func_sig == NULL)
            return 0;
        size_t n = func_sig_param_count(a.func_sig);
        if (n != func_sig_param_count(b.func_sig))
            return 0;
        for (size_t i = 0; i < n; i++) {
            if (!type_equals(func_sig_param_type(a.func_sig, i),
                             func_sig_param_type(b.func_sig, i)))
                return 0;
        }
        return type_equals(func_sig_return(a.func_sig),
                           func_sig_return(b.func_sig));
    }
    if (a.kind == SEMA_TYPE_NAMED) {
        if (a.struct_decl != NULL || b.struct_decl != NULL)
            return a.struct_decl == b.struct_decl;
        return token_text_equals(&a.name, &b.name);
    }
    if (a.kind == SEMA_TYPE_ENUM) {
        if (a.enum_decl != NULL || b.enum_decl != NULL)
            return a.enum_decl == b.enum_decl;
        return token_text_equals(&a.name, &b.name);
    }
    return 1;
}

static int int_type_rank(SemaTypeKind kind) {
    switch (kind) {
        case SEMA_TYPE_CHAR:  return 0;
        case SEMA_TYPE_I8:    return 1;
        case SEMA_TYPE_U8:    return 2;
        case SEMA_TYPE_I16:   return 3;
        case SEMA_TYPE_U16:   return 4;
        case SEMA_TYPE_INT:   return 5;
        case SEMA_TYPE_I32:   return 6;
        case SEMA_TYPE_U32:   return 7;
        case SEMA_TYPE_I64:   return 8;
        case SEMA_TYPE_U64:   return 9;
        case SEMA_TYPE_ISIZE: return 10;
        case SEMA_TYPE_USIZE: return 11;
        default:              return -1;
    }
}

static SemaType promote_numeric(SemaType a, SemaType b) {
    if (a.kind == SEMA_TYPE_DOUBLE || b.kind == SEMA_TYPE_DOUBLE)
        return sema_type_make(SEMA_TYPE_DOUBLE, 0);
    if (a.kind == SEMA_TYPE_FLOAT || b.kind == SEMA_TYPE_FLOAT)
        return sema_type_make(SEMA_TYPE_FLOAT, 0);
    if (a.kind == b.kind && a.kind != SEMA_TYPE_CHAR)
        return sema_type_make(a.kind, 0);
    if ((a.kind == SEMA_TYPE_CHAR || a.kind == SEMA_TYPE_INT) &&
        (b.kind == SEMA_TYPE_CHAR || b.kind == SEMA_TYPE_INT))
        return sema_type_make(SEMA_TYPE_INT, 0);
    int ra = int_type_rank(a.kind);
    int rb = int_type_rank(b.kind);
    if (ra >= rb && ra >= 0)
        return sema_type_make(a.kind, 0);
    if (rb > ra && rb >= 0)
        return sema_type_make(b.kind, 0);
    return sema_type_make(SEMA_TYPE_INT, 0);
}

static int is_zero_int_literal(const ASTNode *node) {
    if (node == NULL || node->kind != AST_LITERAL)
        return 0;
    Token tok = node->as.literal.value;
    return tok.kind == TOKEN_INT && tok.text != NULL &&
           tok.length == 1 && tok.text[0] == '0';
}

static int is_null_literal(const ASTNode *node) {
    while (node != NULL && node->kind == AST_GROUP)
        node = node->as.group.expression;
    return node != NULL && node->kind == AST_LITERAL &&
           node->as.literal.value.kind == TOKEN_KW_NULL;
}

static int is_boolean_int_expr(const ASTNode *expr) {
    while (expr != NULL && expr->kind == AST_GROUP)
        expr = expr->as.group.expression;
    if (expr == NULL || expr->kind != AST_OPERATOR)
        return 0;

    TokenKind op = expr->as.operator.symbol.kind;
    if (expr->as.operator.left == NULL)
        return op == TOKEN_NOT;
    if (expr->as.operator.right == NULL)
        return 0;
    return op == TOKEN_EQUALS || op == TOKEN_NOT_EQUAL ||
           op == TOKEN_LESS || op == TOKEN_LESS_EQUAL ||
           op == TOKEN_GREATER || op == TOKEN_GREATER_EQUAL ||
           op == TOKEN_AND_AND || op == TOKEN_OR_OR;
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
    if (type_is_array(value) && type_is_pointer(target)) {
        SemaType decayed = type_array_element(value);
        if (decayed.pointer_level < UINT_MAX) {
            decayed.pointer_level++;
            if (type_equals(target, decayed) || type_is_void_pointer(target))
                return 1;
        }
    }
    return 0;
}

static int type_is_assignable_expr(SemaType target, SemaType value,
                                   const ASTNode *expr) {
    if (type_is_assignable(target, value))
        return 1;
    if (type_is_bool(target) && type_is_integer(value) &&
        is_boolean_int_expr(expr))
        return 1;
    if ((is_zero_int_literal(expr) || is_null_literal(expr)) &&
        (type_is_pointer(target) || target.kind == SEMA_TYPE_CALLBACK ||
         type_is_function(target)))
        return 1;
    return 0;
}

static void fmt_append(char *buffer, size_t size, size_t *pos,
                       const char *text) {
    size_t len = strlen(text);
    size_t room = size - 1 - *pos;
    if (len > room)
        len = room;
    memcpy(buffer + *pos, text, len);
    *pos += len;
    buffer[*pos] = '\0';
}

static void format_function_type(SemaType type, char *buffer, size_t size) {
    size_t pos = 0;
    buffer[0] = '\0';
    fmt_append(buffer, size, &pos, "(");
    size_t n = func_sig_param_count(type.func_sig);
    for (size_t i = 0; i < n; i++) {
        char tmp[128];
        if (i > 0)
            fmt_append(buffer, size, &pos, ", ");
        sema_type_format(func_sig_param_type(type.func_sig, i), tmp,
                         sizeof tmp);
        fmt_append(buffer, size, &pos, tmp);
    }
    fmt_append(buffer, size, &pos, ") -> ");
    char tmp[128];
    sema_type_format(func_sig_return(type.func_sig), tmp, sizeof tmp);
    fmt_append(buffer, size, &pos, tmp);
}

void sema_type_format(SemaType type, char *buffer, size_t size) {
    if (buffer == NULL || size == 0)
        return;

    if (type.kind == SEMA_TYPE_FUNCTION) {
        format_function_type(type, buffer, size);
        return;
    }

    const char *base = "<indefinido>";
    size_t base_len = 0;
    const char *ns_prefix = NULL;

    switch (type.kind) {
        case SEMA_TYPE_UNRESOLVED: base = "<indefinido>";   break;
        case SEMA_TYPE_ERROR:      base = "<erro>";         break;
        case SEMA_TYPE_VOID:       base = "void";           break;
        case SEMA_TYPE_BOOL:       base = "bool";           break;
        case SEMA_TYPE_CHAR:       base = "char";           break;
        case SEMA_TYPE_INT:        base = "int";            break;
        case SEMA_TYPE_I8:         base = "i8";             break;
        case SEMA_TYPE_I16:        base = "i16";            break;
        case SEMA_TYPE_I32:        base = "i32";            break;
        case SEMA_TYPE_I64:        base = "i64";            break;
        case SEMA_TYPE_U8:         base = "u8";             break;
        case SEMA_TYPE_U16:        base = "u16";            break;
        case SEMA_TYPE_U32:        base = "u32";            break;
        case SEMA_TYPE_U64:        base = "u64";            break;
        case SEMA_TYPE_ISIZE:      base = "isize";          break;
        case SEMA_TYPE_USIZE:      base = "usize";          break;
        case SEMA_TYPE_FLOAT:      base = "float";          break;
        case SEMA_TYPE_DOUBLE:     base = "double";         break;
        case SEMA_TYPE_CALLBACK:   base = "NellCallbackFn"; break;
        case SEMA_TYPE_FUNCTION:   base = "fn";             break;
        case SEMA_TYPE_NAMED:
            if (type.name.text != NULL && type.name.length > 0) {
                base = type.name.text;
                base_len = type.name.length;
                if (type.struct_decl != NULL &&
                    type.struct_decl->kind == AST_STRUCT)
                    ns_prefix = type.struct_decl->as.struct_decl.c_prefix;
            } else {
                base = "<nomeado>";
            }
            break;
        case SEMA_TYPE_ENUM:
            if (type.name.text != NULL && type.name.length > 0) {
                base = type.name.text;
                base_len = type.name.length;
                if (type.enum_decl != NULL &&
                    type.enum_decl->kind == AST_ENUM)
                    ns_prefix = type.enum_decl->as.enum_decl.c_prefix;
            } else {
                base = "<enum>";
            }
            break;
    }

    if (base_len == 0)
        base_len = strlen(base);

    size_t pos = 0;
    size_t max_content = size - 1;
    if (ns_prefix != NULL && ns_prefix[0] != '\0') {
        size_t ns_len = strlen(ns_prefix);
        size_t copy_ns = ns_len < max_content ? ns_len : max_content;
        if (copy_ns > 0) {
            memcpy(buffer + pos, ns_prefix, copy_ns);
            pos += copy_ns;
        }
        if (pos < max_content)
            buffer[pos++] = '.';
    }

    size_t remain = max_content - pos;
    size_t copy_len = base_len < remain ? base_len : remain;
    if (copy_len > 0) {
        memcpy(buffer + pos, base, copy_len);
        pos += copy_len;
    }

    for (unsigned int i = 0; i < type.pointer_level && pos < max_content; i++)
        buffer[pos++] = '*';

    if (type.array_size > 0 && pos < max_content) {
        int n = snprintf(buffer + pos, size - pos, "[%zu]", type.array_size);
        if (n > 0) {
            size_t added = (size_t)n;
            pos += (pos + added < size) ? added : max_content - pos;
        }
    }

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

    while (sema->current_scope != NULL &&
           sema->current_scope != sema->global_scope) {
        SemaScope *parent = sema->current_scope->parent;
        scope_free(sema->current_scope);
        sema->current_scope = parent;
    }

    int global_owned = 0;
    for (size_t i = 0; i < sema->owned_scope_count; i++) {
        if (sema->owned_scopes[i] == sema->global_scope)
            global_owned = 1;
        scope_free(sema->owned_scopes[i]);
    }
    if (!global_owned)
        scope_free(sema->global_scope);

    free(sema->owned_scopes);
    memset(sema, 0, sizeof *sema);
}

static SemaScope *create_owned_scope(Sema *sema) {
    if (sema == NULL)
        return NULL;

    if (sema->owned_scope_count == sema->owned_scope_capacity) {
        size_t new_cap = sema->owned_scope_capacity == 0
            ? 8 : sema->owned_scope_capacity * 2;
        SemaScope **next = realloc(sema->owned_scopes, new_cap * sizeof *next);
        if (next == NULL) {
            sema->oom = 1;
            return NULL;
        }
        sema->owned_scopes = next;
        sema->owned_scope_capacity = new_cap;
    }

    SemaScope *scope = calloc(1, sizeof *scope);
    if (scope == NULL) {
        sema->oom = 1;
        return NULL;
    }
    sema->owned_scopes[sema->owned_scope_count++] = scope;
    return scope;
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

static const SemaSymbol *scope_find_exported(const SemaScope *scope,
                                             const Token *name) {
    if (scope == NULL || name == NULL || name->text == NULL)
        return NULL;

    size_t bucket = hash_token(name);
    for (const SemaSymbol *sym = scope->buckets[bucket]; sym != NULL;
         sym = sym->next) {
        if (!sym->is_imported && token_text_equals(&sym->name, name))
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
    symbol->namespace_scope = NULL;
    symbol->is_const_pointee = 0;
    symbol->is_imported = 0;
    symbol->is_const = 0;
    symbol->next = sema->current_scope->buckets[bucket];
    sema->current_scope->buckets[bucket] = symbol;
    return 1;
}

int sema_declare(Sema *sema, Token name, SemaType type,
                 ASTNode *declaration) {
    if (!declare_symbol(sema, SEMA_SYMBOL_VAR, name, type, declaration,
                        "variável '%.*s' já foi declarada neste escopo"))
        return 0;

    if (declaration != NULL && declaration->kind == AST_VARIABLE &&
        declaration->as.variable.is_const) {
        size_t bucket = hash_token(&name);
        if (sema->current_scope->buckets[bucket] != NULL)
            sema->current_scope->buckets[bucket]->is_const = 1;
    }
    return 1;
}

static int func_signatures_equal(const ASTNode *a, const ASTNode *b) {
    if (a == NULL || b == NULL || a->kind != AST_FUNC || b->kind != AST_FUNC)
        return 0;

    const ASTList *ap = a->as.func_decl.params;
    const ASTList *bp = b->as.func_decl.params;
    size_t ac = ap != NULL ? ap->size : 0;
    size_t bc = bp != NULL ? bp->size : 0;
    if (ac != bc)
        return 0;

    for (size_t i = 0; i < ac; i++) {
        SemaType pa = ap->items[i] != NULL ? ap->items[i]->resolved_type
                                           : sema_type_error();
        SemaType pb = bp->items[i] != NULL ? bp->items[i]->resolved_type
                                           : sema_type_error();
        if (type_is_error(pa) || type_is_error(pb))
            return 0;
        if (!type_equals(pa, pb))
            return 0;
    }
    return 1;
}

int sema_declare_func(Sema *sema, Token name, SemaType return_type,
                      ASTNode *declaration) {
    if (sema == NULL || sema->current_scope == NULL || name.text == NULL)
        return 0;

    size_t bucket = hash_token(&name);
    int is_op = (declaration != NULL && declaration->kind == AST_FUNC &&
                 declaration->as.func_decl.is_operator);
    int has_overload = 0;
    for (SemaSymbol *sym = sema->current_scope->buckets[bucket]; sym != NULL;
         sym = sym->next) {
        if (!token_text_equals(&sym->name, &name))
            continue;
        if (sym->kind != SEMA_SYMBOL_FUNC) {
            sema_report_error(sema, span_from_token(&name),
                              is_op ? "operador '%.*s' já foi declarado neste escopo"
                                    : "função '%.*s' já foi declarada neste escopo",
                              (int)name.length, name.text);
            return 0;
        }
        if (sym->declaration != NULL && declaration != NULL &&
            (func_signatures_equal(sym->declaration, declaration) ||
             (sym->declaration->as.func_decl.is_extern &&
              declaration->as.func_decl.is_extern))) {
            sema_report_error(sema, span_from_token(&name),
                              is_op ? "operador '%.*s' já foi declarado com esta assinatura"
                                    : "função '%.*s' já foi declarada neste escopo",
                              (int)name.length, name.text);
            return 0;
        }
        has_overload = 1;
    }

    SemaSymbol *symbol = malloc(sizeof *symbol);
    if (symbol == NULL) {
        sema->oom = 1;
        return 0;
    }

    symbol->kind = SEMA_SYMBOL_FUNC;
    symbol->name = name;
    symbol->type = return_type;
    symbol->declaration = declaration;
    symbol->namespace_scope = NULL;
    symbol->is_const_pointee = 0;
    symbol->is_imported = 0;
    symbol->is_const = 0;
    symbol->next = sema->current_scope->buckets[bucket];
    sema->current_scope->buckets[bucket] = symbol;

    if (has_overload && !is_op) {
        unsigned int max_id = 0;
        for (SemaSymbol *sym = symbol->next; sym != NULL; sym = sym->next) {
            if (sym->kind != SEMA_SYMBOL_FUNC ||
                !token_text_equals(&sym->name, &name) ||
                sym->declaration == NULL ||
                sym->declaration->kind != AST_FUNC ||
                sym->declaration->as.func_decl.is_extern ||
                sym->declaration->as.func_decl.is_operator)
                continue;
            if (sym->declaration->as.func_decl.overload_id == 0)
                sym->declaration->as.func_decl.overload_id = 1;
            if (sym->declaration->as.func_decl.overload_id > max_id)
                max_id = sym->declaration->as.func_decl.overload_id;
        }
        if (declaration != NULL && !declaration->as.func_decl.is_extern)
            declaration->as.func_decl.overload_id = max_id + 1;
    }

    return 1;
}

int sema_declare_struct(Sema *sema, Token name, ASTNode *declaration) {
    SemaType type = sema_type_make(SEMA_TYPE_NAMED, 0);
    type.name = name;
    type.struct_decl = declaration;
    return declare_symbol(sema, SEMA_SYMBOL_STRUCT, name, type, declaration,
                          "struct '%.*s' já foi declarada neste escopo");
}

int sema_declare_enum(Sema *sema, Token name, ASTNode *declaration) {
    SemaType type = sema_type_make(SEMA_TYPE_ENUM, 0);
    type.name = name;
    type.enum_decl = declaration;
    return declare_symbol(sema, SEMA_SYMBOL_ENUM, name, type, declaration,
                          "enum '%.*s' já foi declarado neste escopo");
}

static int sema_declare_namespace(Sema *sema, Token alias,
                                  SemaScope *ns_scope) {
    if (sema == NULL || sema->current_scope == NULL || alias.text == NULL ||
        ns_scope == NULL)
        return 0;

    const SemaSymbol *existing = scope_find(sema->current_scope, &alias);
    if (existing != NULL) {
        if (existing->kind == SEMA_SYMBOL_NAMESPACE &&
            existing->namespace_scope == ns_scope)
            return 1;
        sema_report_error(sema, span_from_token(&alias),
                          existing->kind == SEMA_SYMBOL_NAMESPACE
                              ? "namespace '%.*s' já foi declarado neste escopo"
                              : "conflito de nome '%.*s' ao importar namespace",
                          (int)alias.length, alias.text);
        return 0;
    }

    SemaSymbol *symbol = calloc(1, sizeof *symbol);
    if (symbol == NULL) {
        sema->oom = 1;
        return 0;
    }

    size_t bucket = hash_token(&alias);
    symbol->kind = SEMA_SYMBOL_NAMESPACE;
    symbol->name = alias;
    symbol->type = sema_type_make(SEMA_TYPE_UNRESOLVED, 0);
    symbol->namespace_scope = ns_scope;
    symbol->is_imported = 1;
    symbol->next = sema->current_scope->buckets[bucket];
    sema->current_scope->buckets[bucket] = symbol;
    return 1;
}

static int bind_imported_symbol(Sema *sema, SemaScope *target_scope,
                                const SemaSymbol *src, SourceSpan err_span) {
    if (sema == NULL || target_scope == NULL || src == NULL ||
        src->name.text == NULL)
        return 0;

    size_t bucket = hash_token(&src->name);
    for (const SemaSymbol *existing = target_scope->buckets[bucket];
         existing != NULL; existing = existing->next) {
        if (!token_text_equals(&existing->name, &src->name))
            continue;
        if (existing->kind == src->kind &&
            existing->declaration == src->declaration)
            return 1;
        if (src->kind == SEMA_SYMBOL_FUNC &&
            existing->kind == SEMA_SYMBOL_FUNC &&
            existing->declaration != NULL && src->declaration != NULL &&
            existing->declaration->kind == AST_FUNC &&
            src->declaration->kind == AST_FUNC &&
            existing->declaration->as.func_decl.is_operator ==
                src->declaration->as.func_decl.is_operator) {
            if (!func_signatures_equal(existing->declaration, src->declaration) &&
                !(existing->declaration->as.func_decl.is_extern &&
                  src->declaration->as.func_decl.is_extern))
                continue;
        }
        sema_report_error(sema, err_span,
                          "conflito de nome '%.*s' ao importar módulo",
                          (int)src->name.length, src->name.text);
        return 0;
    }

    SemaSymbol *symbol = calloc(1, sizeof *symbol);
    if (symbol == NULL) {
        sema->oom = 1;
        return 0;
    }

    symbol->kind = src->kind;
    symbol->name = src->name;
    symbol->type = src->type;
    symbol->declaration = src->declaration;
    symbol->is_imported = 1;
    symbol->is_const = src->is_const;
    symbol->is_const_pointee = src->is_const_pointee;
    symbol->next = target_scope->buckets[bucket];
    target_scope->buckets[bucket] = symbol;
    return 1;
}

static int declare_self_symbol(Sema *sema, Token name, SemaType type,
                               ASTNode *declaration, int is_mutating) {
    if (!sema_declare(sema, name, type, declaration))
        return 0;

    if (!is_mutating) {
        size_t bucket = hash_token(&name);
        if (sema->current_scope->buckets[bucket] != NULL) {
            sema->current_scope->buckets[bucket]->is_const = 1;
            sema->current_scope->buckets[bucket]->is_const_pointee = 1;
        }
    }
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

static const SemaSymbol *lookup_maybe_qualified(Sema *sema,
                                                const Token *ns_tok,
                                                const Token *name_tok,
                                                SourceSpan span,
                                                int *out_reported) {
    if (out_reported != NULL)
        *out_reported = 0;
    if (sema == NULL || name_tok == NULL)
        return NULL;

    if (ns_tok != NULL && ns_tok->text != NULL && ns_tok->length > 0) {
        const SemaSymbol *ns_sym = sema_lookup(sema, ns_tok);
        if (ns_sym == NULL) {
            sema_report_error(sema, span,
                              "namespace '%.*s' não declarado",
                              (int)ns_tok->length, ns_tok->text);
            if (out_reported != NULL)
                *out_reported = 1;
            return NULL;
        }
        if (ns_sym->kind != SEMA_SYMBOL_NAMESPACE ||
            ns_sym->namespace_scope == NULL) {
            sema_report_error(sema, span,
                              "'%.*s' não é um namespace",
                              (int)ns_tok->length, ns_tok->text);
            if (out_reported != NULL)
                *out_reported = 1;
            return NULL;
        }
        return scope_find_exported(ns_sym->namespace_scope, name_tok);
    }

    return sema_lookup(sema, name_tok);
}

static SemaType analyze_node(Sema *sema, ASTNode *node);

static int eval_const_int_expr(const ASTNode *node, long long *out_val,
                               unsigned int depth) {
    if (node == NULL || out_val == NULL || depth >= 32)
        return 0;

    switch (node->kind) {
        case AST_LITERAL: {
            Token tok = node->as.literal.value;
            if (tok.kind != TOKEN_INT || tok.text == NULL ||
                tok.length == 0 || tok.length >= 64)
                return 0;
            char buf[64];
            memcpy(buf, tok.text, tok.length);
            buf[tok.length] = '\0';
            char *end = NULL;
            long long val = strtoll(buf, &end, 0);
            if (end != buf + tok.length)
                return 0;
            *out_val = val;
            return 1;
        }
        case AST_GROUP:
            return eval_const_int_expr(node->as.group.expression, out_val,
                                       depth + 1);
        case AST_OPERATOR: {
            TokenKind k = node->as.operator.symbol.kind;
            if (node->as.operator.left == NULL) {
                long long r = 0;
                if (!eval_const_int_expr(node->as.operator.right, &r,
                                         depth + 1))
                    return 0;
                if (k == TOKEN_PLUS) {
                    *out_val = r;
                    return 1;
                }
                if (k == TOKEN_MINUS) {
                    *out_val = -r;
                    return 1;
                }
                return 0;
            }
            if (node->as.operator.right == NULL)
                return 0;
            long long l = 0, r = 0;
            if (!eval_const_int_expr(node->as.operator.left, &l, depth + 1) ||
                !eval_const_int_expr(node->as.operator.right, &r, depth + 1))
                return 0;
            if (k == TOKEN_PLUS) { *out_val = l + r; return 1; }
            if (k == TOKEN_MINUS) { *out_val = l - r; return 1; }
            if (k == TOKEN_STAR) { *out_val = l * r; return 1; }
            if (k == TOKEN_SLASH) {
                if (r == 0)
                    return 0;
                *out_val = l / r;
                return 1;
            }
            if (k == TOKEN_PERCENT) {
                if (r == 0)
                    return 0;
                *out_val = l % r;
                return 1;
            }
            return 0;
        }
        case AST_IDENTIFIER: {
            const ASTNode *decl = node->as.identifier.resolved_decl;
            if (decl != NULL && decl->kind == AST_VARIABLE &&
                decl->as.variable.is_const &&
                decl->as.variable.initializer != NULL) {
                return eval_const_int_expr(decl->as.variable.initializer,
                                           out_val, depth + 1);
            }
            return 0;
        }
        case AST_MEMBER: {
            const ASTNode *decl = node->as.member.resolved_decl;
            if (decl != NULL && decl->kind == AST_VARIABLE &&
                decl->as.variable.is_const &&
                decl->as.variable.initializer != NULL) {
                return eval_const_int_expr(decl->as.variable.initializer,
                                           out_val, depth + 1);
            }
            return 0;
        }
        default:
            return 0;
    }
}

static int resolve_array_size(Sema *sema, ASTNode *size_expr, size_t *out_size) {
    if (sema == NULL || size_expr == NULL || out_size == NULL)
        return 0;

    SemaType st = analyze_node(sema, size_expr);
    if (type_is_error(st))
        return 0;
    if (!type_is_integer(st)) {
        char buf[64];
        sema_type_format(st, buf, sizeof buf);
        sema_report_error(sema, size_expr->span,
                          "tamanho do array exige tipo inteiro, recebido '%s'",
                          buf);
        return 0;
    }

    long long val = 0;
    if (!eval_const_int_expr(size_expr, &val, 0)) {
        sema_report_error(sema, size_expr->span,
                          "tamanho do array deve ser uma expressão inteira constante");
        return 0;
    }
    if (val <= 0) {
        sema_report_error(sema, size_expr->span,
                          "tamanho do array deve ser maior que zero");
        return 0;
    }

    *out_size = (size_t)val;
    return 1;
}

static SemaType resolve_type_node(Sema *sema, ASTNode *type_node,
                                  int allow_unsized_array) {
    if (sema == NULL || type_node == NULL || type_node->kind != AST_TYPE)
        return sema_type_error();

    if (type_node->as.type.is_function) {
        int has_error = 0;
        ASTList *params = type_node->as.type.fn_params;
        if (params != NULL) {
            for (size_t i = 0; i < params->size && !sema->oom; i++) {
                ASTNode *param = params->items[i];
                if (param == NULL || param->kind != AST_TYPE) {
                    has_error = 1;
                    continue;
                }
                SemaType ptype;
                if (param->as.type.is_unsized_array) {
                    ptype = resolve_type_node(sema, param, 1);
                    if (!type_is_error(ptype)) {
                        if (ptype.pointer_level == UINT_MAX) {
                            sema_report_error(
                                sema, param->span,
                                "nível de ponteiro excede o limite suportado");
                            ptype = sema_type_error();
                        } else {
                            ptype.pointer_level++;
                        }
                        set_resolved(param, ptype);
                    }
                } else {
                    ptype = sema_resolve_type(sema, param);
                }
                if (type_is_error(ptype)) {
                    has_error = 1;
                    continue;
                }
                if (ptype.kind == SEMA_TYPE_VOID && ptype.pointer_level == 0 &&
                    ptype.array_size == 0) {
                    sema_report_error(
                        sema, param->span,
                        "parâmetro de tipo função não pode ter tipo 'void'");
                    set_resolved(param, sema_type_error());
                    has_error = 1;
                }
            }
        }

        SemaType ret = sema_type_error();
        ASTNode *ret_node = type_node->as.type.fn_return;
        if (ret_node != NULL) {
            ret = sema_resolve_type(sema, ret_node);
            if (!type_is_error(ret) && type_is_array(ret)) {
                sema_report_error(sema, ret_node->span,
                                  "função não pode retornar um array fixo");
                ret = sema_type_error();
                set_resolved(ret_node, ret);
            }
            if (type_is_error(ret))
                has_error = 1;
        } else {
            has_error = 1;
        }

        if (has_error)
            return set_resolved(type_node, sema_type_error());

        SemaType resolved =
            sema_type_make(SEMA_TYPE_FUNCTION, type_node->as.type.pointer_level);
        resolved.func_sig = type_node;
        return set_resolved(type_node, resolved);
    }

    Token ns = type_node->as.type.namespace_name;
    Token name = type_node->as.type.name;
    SemaTypeKind kind = SEMA_TYPE_UNRESOLVED;
    ASTNode *struct_decl = NULL;
    ASTNode *enum_decl = NULL;
    int reported = 0;

    if (ns.length == 0) {
        if (token_matches_cstr(&name, "void"))              kind = SEMA_TYPE_VOID;
        else if (token_matches_cstr(&name, "bool"))         kind = SEMA_TYPE_BOOL;
        else if (token_matches_cstr(&name, "char"))         kind = SEMA_TYPE_CHAR;
        else if (token_matches_cstr(&name, "int"))          kind = SEMA_TYPE_INT;
        else if (token_matches_cstr(&name, "i8"))           kind = SEMA_TYPE_I8;
        else if (token_matches_cstr(&name, "i16"))          kind = SEMA_TYPE_I16;
        else if (token_matches_cstr(&name, "i32"))          kind = SEMA_TYPE_I32;
        else if (token_matches_cstr(&name, "i64"))          kind = SEMA_TYPE_I64;
        else if (token_matches_cstr(&name, "u8"))           kind = SEMA_TYPE_U8;
        else if (token_matches_cstr(&name, "u16"))          kind = SEMA_TYPE_U16;
        else if (token_matches_cstr(&name, "u32"))          kind = SEMA_TYPE_U32;
        else if (token_matches_cstr(&name, "u64"))          kind = SEMA_TYPE_U64;
        else if (token_matches_cstr(&name, "isize"))        kind = SEMA_TYPE_ISIZE;
        else if (token_matches_cstr(&name, "usize"))        kind = SEMA_TYPE_USIZE;
        else if (token_matches_cstr(&name, "float"))        kind = SEMA_TYPE_FLOAT;
        else if (token_matches_cstr(&name, "double"))       kind = SEMA_TYPE_DOUBLE;
        else if (token_matches_cstr(&name, "NellCallbackFn")) kind = SEMA_TYPE_CALLBACK;
    }

    if (kind == SEMA_TYPE_UNRESOLVED) {
        const SemaSymbol *sym =
            lookup_maybe_qualified(sema, &ns, &name, type_node->span, &reported);
        if (sym != NULL && sym->kind == SEMA_SYMBOL_STRUCT) {
            kind = SEMA_TYPE_NAMED;
            struct_decl = sym->declaration;
        } else if (sym != NULL && sym->kind == SEMA_SYMBOL_ENUM) {
            kind = SEMA_TYPE_ENUM;
            enum_decl = sym->declaration;
        }
    }

    if (kind == SEMA_TYPE_UNRESOLVED) {
        if (!reported) {
            if (ns.text != NULL && ns.length > 0) {
                sema_report_error(sema, type_node->span,
                                  "tipo '%.*s' não encontrado no namespace '%.*s'",
                                  (int)name.length,
                                  name.text != NULL ? name.text : "",
                                  (int)ns.length, ns.text);
            } else {
                sema_report_error(sema, type_node->span,
                                  "tipo desconhecido '%.*s'",
                                  (int)name.length,
                                  name.text != NULL ? name.text : "");
            }
        }
        return set_resolved(type_node, sema_type_error());
    }

    SemaType resolved = sema_type_make(kind, type_node->as.type.pointer_level);
    resolved.name = name;
    resolved.struct_decl = struct_decl;
    resolved.enum_decl = enum_decl;

    if (type_node->as.type.is_unsized_array) {
        if (resolved.kind == SEMA_TYPE_VOID && resolved.pointer_level == 0) {
            sema_report_error(sema, type_node->span,
                              "array não pode ter elementos do tipo 'void'");
            return set_resolved(type_node, sema_type_error());
        }
        if (!allow_unsized_array) {
            sema_report_error(sema, type_node->span,
                              "tipo array sem tamanho não é permitido neste contexto");
            return set_resolved(type_node, sema_type_error());
        }
        return set_resolved(type_node, resolved);
    }

    if (type_node->as.type.array_size_expr != NULL) {
        size_t array_size = 0;
        if (resolved.kind == SEMA_TYPE_VOID && resolved.pointer_level == 0) {
            sema_report_error(sema, type_node->span,
                              "array não pode ter elementos do tipo 'void'");
            return set_resolved(type_node, sema_type_error());
        }
        if (!resolve_array_size(sema, type_node->as.type.array_size_expr,
                                &array_size))
            return set_resolved(type_node, sema_type_error());
        resolved.array_size = array_size;
    }

    return set_resolved(type_node, resolved);
}

SemaType sema_resolve_type(Sema *sema, ASTNode *type_node) {
    return resolve_type_node(sema, type_node, 0);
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

static int is_const_pointee_expr(const Sema *sema, const ASTNode *expr) {
    if (sema == NULL || expr == NULL)
        return 0;
    if (expr->kind == AST_GROUP)
        return is_const_pointee_expr(sema, expr->as.group.expression);
    if (expr->kind == AST_IDENTIFIER) {
        const SemaSymbol *sym = sema_lookup(sema, &expr->as.identifier.name);
        return sym != NULL && sym->is_const_pointee;
    }
    if (expr->kind == AST_OPERATOR &&
        (expr->as.operator.symbol.kind == TOKEN_PLUS ||
         expr->as.operator.symbol.kind == TOKEN_MINUS) &&
        expr->as.operator.left != NULL && expr->as.operator.right != NULL) {
        if (type_is_pointer(expr->as.operator.left->resolved_type))
            return is_const_pointee_expr(sema, expr->as.operator.left);
        if (type_is_pointer(expr->as.operator.right->resolved_type))
            return is_const_pointee_expr(sema, expr->as.operator.right);
    }
    return 0;
}

static int is_assignable_lvalue(const ASTNode *expr) {
    if (expr == NULL)
        return 0;
    if (expr->kind == AST_GROUP)
        return is_assignable_lvalue(expr->as.group.expression);
    if (expr->kind == AST_OPERATOR &&
        expr->as.operator.symbol.kind == TOKEN_STAR &&
        expr->as.operator.left == NULL &&
        expr->as.operator.right != NULL)
        return 1;
    if (expr->kind == AST_MEMBER) {
        if (expr->as.member.object == NULL)
            return 0;
        if (expr->as.member.emit_as_arrow)
            return 1;
        return is_assignable_lvalue(expr->as.member.object);
    }
    return expr->kind == AST_IDENTIFIER || expr->kind == AST_INDEX;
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
        if (expr->as.member.emit_as_arrow)
            return 1;
        return is_addressable_receiver(expr->as.member.object);
    }
    if (expr->kind == AST_INDEX)
        return 1;
    if (expr->kind == AST_CALL && expr->as.call.resolved_struct != NULL)
        return 1;
    return 0;
}

static int is_const_lvalue(const Sema *sema, const ASTNode *expr) {
    if (expr == NULL)
        return 0;
    if (expr->kind == AST_GROUP)
        return is_const_lvalue(sema, expr->as.group.expression);
    if (expr->kind == AST_IDENTIFIER) {
        const ASTNode *decl = expr->as.identifier.resolved_decl;
        if (decl != NULL && decl->kind == AST_VARIABLE)
            return decl->as.variable.is_const ? 1 : 0;
        const SemaSymbol *sym = sema_lookup(sema, &expr->as.identifier.name);
        if (sym != NULL && sym->is_const)
            return sym->is_const_pointee ? 2 : 1;
        return 0;
    }
    if (expr->kind == AST_OPERATOR &&
        expr->as.operator.symbol.kind == TOKEN_STAR &&
        expr->as.operator.left == NULL &&
        expr->as.operator.right != NULL) {
        return is_const_pointee_expr(sema, expr->as.operator.right) ? 2 : 0;
    }
    if (expr->kind == AST_MEMBER) {
        const ASTNode *decl = expr->as.member.resolved_decl;
        if (decl != NULL && decl->kind == AST_VARIABLE)
            return decl->as.variable.is_const ? 1 : 0;
        if (expr->as.member.emit_as_arrow)
            return is_const_pointee_expr(sema, expr->as.member.object) ? 2 : 0;
        if (expr->as.member.op.kind == TOKEN_DOT)
            return is_const_lvalue(sema, expr->as.member.object);
    }
    if (expr->kind == AST_INDEX) {
        const ASTNode *obj = expr->as.index_expr.object;
        if (obj != NULL && type_is_array(obj->resolved_type))
            return is_const_lvalue(sema, obj);
        if (obj != NULL && type_is_pointer(obj->resolved_type) &&
            is_const_pointee_expr(sema, obj))
            return 2;
        return 0;
    }
    return 0;
}

static void report_const_mod_error(Sema *sema, SourceSpan span, int const_kind,
                                   int is_addr) {
    if (is_addr) {
        sema_report_error(sema, span,
                          const_kind == 2
                              ? "não é possível obter endereço mutável de 'self' em método não 'mutating'"
                              : "não é possível obter endereço de uma constante");
    } else {
        sema_report_error(sema, span,
                          const_kind == 2
                              ? "não é possível modificar 'self' em método não 'mutating'"
                              : "não é possível modificar uma constante");
    }
}

static ASTNode *find_enum_variant(const ASTNode *enum_decl,
                                  const Token *name) {
    if (enum_decl == NULL || enum_decl->kind != AST_ENUM || name == NULL ||
        enum_decl->as.enum_decl.variants == NULL)
        return NULL;

    const ASTList *variants = enum_decl->as.enum_decl.variants;
    for (size_t i = 0; i < variants->size; i++) {
        ASTNode *v = variants->items[i];
        if (v != NULL && v->kind == AST_ENUM_VARIANT &&
            token_text_equals(&v->as.enum_variant.name, name))
            return v;
    }
    return NULL;
}

static ASTNode *unwrap_contextual_member(ASTNode *node) {
    while (node != NULL && node->kind == AST_GROUP)
        node = node->as.group.expression;
    if (node != NULL && node->kind == AST_MEMBER &&
        node->as.member.object == NULL)
        return node;
    return NULL;
}

static int is_contextual_member(const ASTNode *node) {
    while (node != NULL && node->kind == AST_GROUP)
        node = node->as.group.expression;
    return node != NULL && node->kind == AST_MEMBER &&
           node->as.member.object == NULL;
}

static const ASTNode *unwrap_array_literal(const ASTNode *node) {
    while (node != NULL && node->kind == AST_GROUP)
        node = node->as.group.expression;
    if (node != NULL && node->kind == AST_ARRAY_LITERAL)
        return node;
    return NULL;
}

static int is_array_literal_node(const ASTNode *node) {
    return unwrap_array_literal(node) != NULL;
}

static SemaType resolve_enum_variant_node(Sema *sema, ASTNode *member_node,
                                          const ASTNode *enum_decl,
                                          const Token *mname) {
    ASTNode *variant = find_enum_variant(enum_decl, mname);
    const Token *ename = &enum_decl->as.enum_decl.name;
    if (variant == NULL) {
        sema_report_error(sema, span_from_token(mname),
                          "enum '%.*s' não possui o valor '%.*s'",
                          (int)ename->length,
                          ename->text != NULL ? ename->text : "",
                          (int)mname->length,
                          mname->text != NULL ? mname->text : "");
        return set_resolved(member_node, sema_type_error());
    }
    if (!variant->as.enum_variant.defined) {
        sema_report_error(sema, span_from_token(mname),
                          "valor '%.*s' ainda não foi definido no enum '%.*s'",
                          (int)mname->length,
                          mname->text != NULL ? mname->text : "",
                          (int)ename->length,
                          ename->text != NULL ? ename->text : "");
        return set_resolved(member_node, sema_type_error());
    }
    member_node->as.member.resolved_decl = variant;
    SemaType etype = sema_type_make(SEMA_TYPE_ENUM, 0);
    etype.name = *ename;
    etype.enum_decl = (ASTNode *)enum_decl;
    return set_resolved(member_node, etype);
}

static ASTNode *find_own_struct_const(const ASTNode *struct_node,
                                      const Token *name) {
    if (struct_node == NULL || struct_node->kind != AST_STRUCT ||
        name == NULL || struct_node->as.struct_decl.constants == NULL)
        return NULL;

    const ASTList *constants = struct_node->as.struct_decl.constants;
    for (size_t i = 0; i < constants->size; i++) {
        ASTNode *c = constants->items[i];
        if (c != NULL && c->kind == AST_VARIABLE &&
            token_text_equals(&c->as.variable.name, name))
            return c;
    }
    return NULL;
}

static SemaType resolve_struct_const_node(Sema *sema, ASTNode *member_node,
                                          const ASTNode *struct_decl,
                                          const Token *mname) {
    ASTNode *c = find_own_struct_const(struct_decl, mname);
    const Token *sname = &struct_decl->as.struct_decl.name;
    if (c == NULL) {
        sema_report_error(sema, span_from_token(mname),
                          "struct '%.*s' não possui a constante '%.*s'",
                          (int)sname->length,
                          sname->text != NULL ? sname->text : "",
                          (int)mname->length,
                          mname->text != NULL ? mname->text : "");
        return set_resolved(member_node, sema_type_error());
    }
    if (!c->as.variable.defined) {
        sema_report_error(sema, span_from_token(mname),
                          "constante '%.*s' ainda não foi definida na struct '%.*s'",
                          (int)mname->length,
                          mname->text != NULL ? mname->text : "",
                          (int)sname->length,
                          sname->text != NULL ? sname->text : "");
        return set_resolved(member_node, sema_type_error());
    }
    member_node->as.member.resolved_decl = c;
    return set_resolved(member_node, c->resolved_type);
}

static SemaType analyze_node_with_expected(Sema *sema, ASTNode *node,
                                           SemaType expected);

static SemaType analyze_array_literal(Sema *sema, ASTNode *node,
                                      SemaType expected) {
    ASTList *elements = node->as.array_literal.elements;
    size_t count = elements != NULL ? elements->size : 0;

    if (type_is_array(expected)) {
        SemaType elem_expected = type_array_element(expected);
        int has_err = 0;

        if (count > expected.array_size) {
            sema_report_error(sema, node->span,
                              "literal de array possui %zu elemento(s), mas o tipo esperado tem tamanho %zu",
                              count, expected.array_size);
            has_err = 1;
        }

        for (size_t i = 0; i < count && !sema->oom; i++) {
            ASTNode *elem = elements->items[i];
            SemaType et = analyze_node_with_expected(sema, elem, elem_expected);
            if (type_is_error(et)) {
                has_err = 1;
                continue;
            }
            if (!type_is_error(elem_expected) &&
                is_const_pointee_expr(sema, elem)) {
                sema_report_error(sema, elem->span,
                                  "não é possível usar 'self' como ponteiro mutável em método não 'mutating'");
                has_err = 1;
            } else if (!type_is_error(elem_expected) &&
                       !type_is_assignable_expr(elem_expected, et, elem)) {
                char ebuf[64], tbuf[64];
                sema_type_format(elem_expected, ebuf, sizeof ebuf);
                sema_type_format(et, tbuf, sizeof tbuf);
                sema_report_error(sema, elem->span,
                                  "elemento %zu do array é do tipo '%s', mas esperado '%s'",
                                  i + 1, tbuf, ebuf);
                has_err = 1;
            }
        }

        if (has_err)
            return set_resolved(node, sema_type_error());
        return set_resolved(node, expected);
    }

    if (count == 0) {
        sema_report_error(sema, node->span,
                          "não é possível inferir o tipo de array vazio");
        return set_resolved(node, sema_type_error());
    }

    SemaType elem_hint = sema_type_make(SEMA_TYPE_UNRESOLVED, 0);
    if (type_is_pointer(expected) && !type_is_void_pointer(expected)) {
        elem_hint = expected;
        elem_hint.pointer_level--;
    }

    SemaType common = sema_type_make(SEMA_TYPE_UNRESOLVED, 0);
    int has_err = 0;
    for (size_t i = 0; i < count && !sema->oom; i++) {
        ASTNode *elem = elements->items[i];
        SemaType et = (elem_hint.kind != SEMA_TYPE_UNRESOLVED)
            ? analyze_node_with_expected(sema, elem, elem_hint)
            : analyze_node(sema, elem);
        if (type_is_error(et)) {
            has_err = 1;
            continue;
        }
        if (et.kind == SEMA_TYPE_VOID && et.pointer_level == 0 &&
            et.array_size == 0) {
            sema_report_error(sema, elem->span,
                              "array não pode ter elementos do tipo 'void'");
            has_err = 1;
            continue;
        }
        if (type_is_array(et)) {
            sema_report_error(sema, elem->span,
                              "arrays multidimensionais ainda não são suportados");
            has_err = 1;
            continue;
        }

        if (common.kind == SEMA_TYPE_UNRESOLVED) {
            if (is_const_pointee_expr(sema, elem)) {
                sema_report_error(sema, elem->span,
                                  "não é possível usar 'self' como ponteiro mutável em método não 'mutating'");
                has_err = 1;
                continue;
            }
            common = et;
            if (elem_hint.kind == SEMA_TYPE_UNRESOLVED)
                elem_hint = et;
            continue;
        }

        if (is_const_pointee_expr(sema, elem)) {
            sema_report_error(sema, elem->span,
                              "não é possível usar 'self' como ponteiro mutável em método não 'mutating'");
            has_err = 1;
        } else if (type_equals(common, et)) {
            continue;
        } else if (type_is_numeric(common) && type_is_numeric(et)) {
            common = promote_numeric(common, et);
        } else if (type_is_pointer(common) &&
                   (is_zero_int_literal(elem) || type_is_void_pointer(et))) {
            continue;
        } else if (type_is_void_pointer(common) && type_is_pointer(et)) {
            common = et;
        } else {
            char cbuf[64], ebuf[64];
            sema_type_format(common, cbuf, sizeof cbuf);
            sema_type_format(et, ebuf, sizeof ebuf);
            sema_report_error(sema, elem->span,
                              "elemento %zu do array tem tipo incompatível '%s' (esperado '%s')",
                              i + 1, ebuf, cbuf);
            has_err = 1;
        }
    }

    if (has_err || common.kind == SEMA_TYPE_UNRESOLVED)
        return set_resolved(node, sema_type_error());

    common.array_size = count;
    return set_resolved(node, common);
}

static SemaType analyze_node_with_expected(Sema *sema, ASTNode *node,
                                           SemaType expected) {
    if (sema == NULL || node == NULL || sema->oom)
        return sema_type_error();

    if (node->kind == AST_GROUP) {
        SemaType inner = analyze_node_with_expected(
            sema, node->as.group.expression, expected);
        return set_resolved(node, inner);
    }

    if (node->kind == AST_ARRAY_LITERAL)
        return analyze_array_literal(sema, node, expected);

    if (node->kind == AST_MEMBER && node->as.member.object == NULL) {
        const Token *mname = &node->as.member.member;
        if (type_is_error(expected))
            return set_resolved(node, sema_type_error());
        if (expected.kind == SEMA_TYPE_UNRESOLVED) {
            sema_report_error(sema, node->span,
                              "não é possível inferir o tipo para '.%.*s' sem contexto",
                              (int)mname->length,
                              mname->text != NULL ? mname->text : "");
            return set_resolved(node, sema_type_error());
        }
        if (type_is_enum(expected) && expected.enum_decl != NULL)
            return resolve_enum_variant_node(sema, node, expected.enum_decl,
                                             mname);
        if (expected.kind == SEMA_TYPE_NAMED &&
            expected.pointer_level == 0 &&
            expected.struct_decl != NULL)
            return resolve_struct_const_node(sema, node, expected.struct_decl,
                                             mname);

        char ebuf[64];
        sema_type_format(expected, ebuf, sizeof ebuf);
        sema_report_error(sema, node->span,
                          "tipo esperado '%s' não é um enum ou struct para '.%.*s'",
                          ebuf, (int)mname->length,
                          mname->text != NULL ? mname->text : "");
        return set_resolved(node, sema_type_error());
    }

    return analyze_node(sema, node);
}

static void analyze_struct_field_defaults(Sema *sema, const ASTList *fields,
                                          size_t start_index) {
    if (fields == NULL)
        return;

    for (size_t i = start_index; i < fields->size && !sema->oom; i++) {
        ASTNode *field = fields->items[i];
        if (field == NULL || field->kind != AST_FIELD ||
            field->as.field.default_value == NULL)
            continue;

        const DiagnosticSource *prev_source = sema->source;
        SemaScope *prev_global = sema->global_scope;
        SemaScope *prev_current = sema->current_scope;
        if (field->as.field.owner_source != NULL)
            sema->source = field->as.field.owner_source;
        if (field->as.field.owner_scope != NULL) {
            sema->global_scope = field->as.field.owner_scope;
            sema->current_scope = field->as.field.owner_scope;
        }

        int prev_in_default = sema->in_default_param;
        sema->in_default_param = 1;
        SemaType def_type = analyze_node_with_expected(
            sema, field->as.field.default_value, field->resolved_type);
        sema->in_default_param = prev_in_default;

        if (!type_is_error(field->resolved_type) &&
            type_is_array(field->resolved_type) &&
            unwrap_array_literal(field->as.field.default_value) == NULL) {
            sema_report_error(sema, field->as.field.default_value->span,
                              "campo array só pode ser inicializado com literal '[...]'");
        } else if (!type_is_error(field->resolved_type) &&
                   !type_is_error(def_type) &&
                   !type_is_assignable_expr(field->resolved_type, def_type,
                                            field->as.field.default_value)) {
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

        sema->source = prev_source;
        sema->global_scope = prev_global;
        sema->current_scope = prev_current;
    }
}

static SemaType analyze_func_body(Sema *sema, ASTNode *node,
                                  ASTNode *owner_struct) {
    if (node == NULL || node->kind != AST_FUNC)
        return sema_type_error();

    node->as.func_decl.defined = 1;
    if (node->as.func_decl.is_extern)
        return set_resolved(node, sema_type_make(SEMA_TYPE_VOID, 0));

    const DiagnosticSource *prev_source = sema->source;
    SemaScope *prev_global = sema->global_scope;
    SemaScope *prev_current = sema->current_scope;
    if (node->as.func_decl.owner_source != NULL)
        sema->source = node->as.func_decl.owner_source;
    if (node->as.func_decl.owner_scope != NULL) {
        sema->global_scope = node->as.func_decl.owner_scope;
        sema->current_scope = node->as.func_decl.owner_scope;
    }

    ASTList *params = node->as.func_decl.params;
    if (params != NULL) {
        for (size_t i = 0; i < params->size && !sema->oom; i++) {
            ASTNode *param = params->items[i];
            if (param == NULL || param->kind != AST_PARAM ||
                param->as.param.default_value == NULL)
                continue;

            int prev_in_default = sema->in_default_param;
            sema->in_default_param = 1;
            SemaType def_type = analyze_node_with_expected(
                sema, param->as.param.default_value, param->resolved_type);
            sema->in_default_param = prev_in_default;

            if (!type_is_error(param->resolved_type) &&
                !type_is_error(def_type) &&
                !type_is_assignable_expr(param->resolved_type, def_type,
                                         param->as.param.default_value)) {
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

    if (!sema_push_scope(sema)) {
        sema->source = prev_source;
        sema->global_scope = prev_global;
        sema->current_scope = prev_current;
        return set_resolved(node, sema_type_error());
    }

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
        self_type.struct_decl = owner_struct;
        declare_self_symbol(sema, self_tok, self_type, owner_struct,
                            node->as.func_decl.is_mutating);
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
    unsigned int prev_switch_depth = sema->switch_depth;
    sema->in_function = 1;
    sema->current_return_type = node->as.func_decl.resolved_return_type;
    sema->loop_depth = 0;
    sema->switch_depth = 0;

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
    sema->switch_depth = prev_switch_depth;
    sema_pop_scope(sema);
    sema->source = prev_source;
    sema->global_scope = prev_global;
    sema->current_scope = prev_current;
    return set_resolved(node, sema_type_make(SEMA_TYPE_VOID, 0));
}

static ASTNode *call_arg_value(ASTNode *arg) {
    if (arg != NULL && arg->kind == AST_NAMED_ARG)
        return arg->as.named_arg.value;
    return arg;
}

static int call_has_named_args(const ASTList *args) {
    if (args == NULL)
        return 0;
    for (size_t i = 0; i < args->size; i++) {
        if (args->items[i] != NULL && args->items[i]->kind == AST_NAMED_ARG)
            return 1;
    }
    return 0;
}

static int store_resolved_call_args(Sema *sema, ASTNode *call_node,
                                    ASTNode *const *slots, size_t count) {
    if (call_node == NULL || call_node->kind != AST_CALL)
        return 0;
    free((void *)call_node->as.call.resolved_args);
    call_node->as.call.resolved_args = NULL;
    call_node->as.call.resolved_arg_count = 0;
    if (count == 0 || slots == NULL)
        return 1;
    const ASTNode **copy = malloc(count * sizeof *copy);
    if (copy == NULL) {
        if (sema != NULL)
            sema->oom = 1;
        return 0;
    }
    for (size_t i = 0; i < count; i++)
        copy[i] = slots[i];
    call_node->as.call.resolved_args = copy;
    call_node->as.call.resolved_arg_count = count;
    return 1;
}

static int type_is_assignable_call_arg(SemaType target, SemaType value,
                                       const ASTNode *expr) {
    if (target.kind == SEMA_TYPE_CALLBACK &&
        value.kind == SEMA_TYPE_FUNCTION)
        return 1;
    return type_is_assignable_expr(target, value, expr);
}

static void mark_callback_call_arg(ASTNode *arg, SemaType ptype,
                                   SemaType atype) {
    if (arg != NULL && arg->kind == AST_IDENTIFIER &&
        ptype.kind == SEMA_TYPE_CALLBACK &&
        atype.kind == SEMA_TYPE_FUNCTION) {
        arg->as.identifier.emit_as_callback = 1;
    }
}

static SemaType validate_func_type_call(Sema *sema, ASTNode *call_node,
                                        ASTNode *callee, SemaType ftype,
                                        ASTList *args) {
    if (call_node->as.call.is_new) {
        sema_report_error(sema, callee != NULL ? callee->span : call_node->span,
                          "'new' só pode ser usado para instanciar structs");
        return set_resolved(call_node, sema_type_error());
    }

    const Token *name = NULL;
    if (callee != NULL && callee->kind == AST_IDENTIFIER)
        name = &callee->as.identifier.name;
    else if (callee != NULL && callee->kind == AST_MEMBER)
        name = &callee->as.member.member;

    if (call_has_named_args(args)) {
        sema_report_error(sema, call_node->span,
                          "chamada de ponteiro de função não aceita argumentos nomeados");
        return set_resolved(call_node, sema_type_error());
    }

    size_t param_count = sema_func_type_param_count(ftype);
    size_t arg_count = args != NULL ? args->size : 0;
    if (arg_count != param_count) {
        if (name != NULL) {
            sema_report_error(sema, call_node->span,
                              "função '%.*s' espera %zu argumento(s), mas recebeu %zu",
                              (int)name->length,
                              name->text != NULL ? name->text : "",
                              param_count, arg_count);
        } else {
            sema_report_error(sema, call_node->span,
                              "ponteiro de função espera %zu argumento(s), mas recebeu %zu",
                              param_count, arg_count);
        }
        return set_resolved(call_node, sema_type_error());
    }

    ASTNode **slots = param_count > 0
        ? calloc(param_count, sizeof *slots)
        : NULL;
    if (param_count > 0 && slots == NULL) {
        sema->oom = 1;
        return set_resolved(call_node, sema_type_error());
    }

    int arg_error = 0;
    for (size_t i = 0; i < param_count; i++) {
        ASTNode *arg_val = args->items[i];
        slots[i] = arg_val;
        SemaType ptype = sema_func_type_param(ftype, i);
        if (arg_val == NULL)
            continue;
        if (is_contextual_member(arg_val) || is_array_literal_node(arg_val))
            analyze_node_with_expected(sema, arg_val, ptype);
        SemaType atype = arg_val->resolved_type;
        if (!type_is_error(ptype) &&
            is_const_pointee_expr(sema, arg_val)) {
            sema_report_error(sema, arg_val->span,
                              "não é possível passar 'self' como ponteiro mutável em método não 'mutating'");
            arg_error = 1;
        } else if (!type_is_error(ptype) && !type_is_error(atype) &&
                   !type_is_assignable_call_arg(ptype, atype, arg_val)) {
            char pbuf[64], abuf[64];
            sema_type_format(ptype, pbuf, sizeof pbuf);
            sema_type_format(atype, abuf, sizeof abuf);
            if (name != NULL) {
                sema_report_error(sema, arg_val->span,
                                  "argumento %zu incompatível para '%.*s': esperado '%s', recebido '%s'",
                                  i + 1, (int)name->length,
                                  name->text != NULL ? name->text : "",
                                  pbuf, abuf);
            } else {
                sema_report_error(sema, arg_val->span,
                                  "argumento %zu incompatível para chamada de função: esperado '%s', recebido '%s'",
                                  i + 1, pbuf, abuf);
            }
            arg_error = 1;
        } else {
            mark_callback_call_arg(arg_val, ptype, atype);
        }
    }

    if (arg_error ||
        !store_resolved_call_args(sema, call_node, slots, param_count)) {
        free(slots);
        return set_resolved(call_node, sema_type_error());
    }
    free(slots);

    SemaType ret = sema_func_type_return(ftype);
    return set_resolved(call_node, ret);
}

static SemaType validate_struct_ctor_call(Sema *sema, ASTNode *call_node,
                                          ASTNode *callee, ASTNode *st,
                                          const Token *name, ASTList *args) {
    size_t arg_count = args != NULL ? args->size : 0;
    size_t field_count = count_total_struct_fields(st);
    if (arg_count > field_count) {
        sema_report_error(sema, call_node->span,
                          "struct '%.*s' aceita no máximo %zu argumento(s), mas recebeu %zu",
                          (int)name->length,
                          name->text != NULL ? name->text : "",
                          field_count, arg_count);
        set_resolved(callee, sema_type_error());
        return set_resolved(call_node, sema_type_error());
    }

    ASTNode **slots = field_count > 0 ? calloc(field_count, sizeof *slots) : NULL;
    if (field_count > 0 && slots == NULL) {
        sema->oom = 1;
        set_resolved(callee, sema_type_error());
        return set_resolved(call_node, sema_type_error());
    }

    int map_error = 0;
    int seen_named = 0;
    for (size_t i = 0; i < arg_count; i++) {
        ASTNode *arg = args->items[i];
        if (arg != NULL && arg->kind == AST_NAMED_ARG) {
            seen_named = 1;
            const Token *fname = &arg->as.named_arg.name;
            size_t found_idx = field_count;
            for (size_t j = field_count; j > 0; j--) {
                const ASTNode *field = get_struct_field_at(st, j - 1);
                if (field != NULL && field->kind == AST_FIELD &&
                    token_text_equals(&field->as.field.name, fname)) {
                    found_idx = j - 1;
                    break;
                }
            }
            if (found_idx == field_count) {
                sema_report_error(sema, arg->span,
                                  "struct '%.*s' não possui campo chamado '%.*s'",
                                  (int)name->length,
                                  name->text != NULL ? name->text : "",
                                  (int)fname->length,
                                  fname->text != NULL ? fname->text : "");
                map_error = 1;
                break;
            }
            if (slots[found_idx] != NULL) {
                sema_report_error(sema, arg->span,
                                  "campo '%.*s' informado mais de uma vez na inicialização de '%.*s'",
                                  (int)fname->length,
                                  fname->text != NULL ? fname->text : "",
                                  (int)name->length,
                                  name->text != NULL ? name->text : "");
                map_error = 1;
                break;
            }
            slots[found_idx] = arg->as.named_arg.value;
        } else {
            if (seen_named) {
                sema_report_error(sema, arg != NULL ? arg->span : call_node->span,
                                  "argumento posicional não pode aparecer após argumento nomeado");
                map_error = 1;
                break;
            }
            slots[i] = arg;
        }
    }

    if (map_error) {
        free(slots);
        set_resolved(callee, sema_type_error());
        return set_resolved(call_node, sema_type_error());
    }

    int arg_error = 0;
    for (size_t i = 0; i < field_count; i++) {
        ASTNode *arg_val = slots[i];
        if (arg_val == NULL)
            continue;
        const ASTNode *field = get_struct_field_at(st, i);
        SemaType ftype = field != NULL ? field->resolved_type : sema_type_error();
        if (is_contextual_member(arg_val) || is_array_literal_node(arg_val))
            analyze_node_with_expected(sema, arg_val, ftype);
        SemaType atype = arg_val->resolved_type;
        if (!type_is_error(ftype) && type_is_array(ftype) &&
            unwrap_array_literal(arg_val) == NULL) {
            sema_report_error(sema, arg_val->span,
                              "campo array só pode ser inicializado com literal '[...]'");
            arg_error = 1;
        } else if (!type_is_error(ftype) &&
                   is_const_pointee_expr(sema, arg_val)) {
            sema_report_error(sema, arg_val->span,
                              "não é possível passar 'self' como ponteiro mutável em método não 'mutating'");
            arg_error = 1;
        } else if (!type_is_error(ftype) && !type_is_error(atype) &&
                   !type_is_assignable_expr(ftype, atype, arg_val)) {
            char fbuf[64], abuf[64];
            sema_type_format(ftype, fbuf, sizeof fbuf);
            sema_type_format(atype, abuf, sizeof abuf);
            sema_report_error(sema, arg_val->span,
                              "argumento %zu incompatível para struct '%.*s': esperado '%s', recebido '%s'",
                              i + 1, (int)name->length,
                              name->text != NULL ? name->text : "",
                              fbuf, abuf);
            arg_error = 1;
        }
    }

    if (arg_error ||
        !store_resolved_call_args(sema, call_node, slots, field_count)) {
        free(slots);
        set_resolved(callee, sema_type_error());
        return set_resolved(call_node, sema_type_error());
    }
    free(slots);

    call_node->as.call.resolved_struct = st;
    SemaType st_type = sema_type_make(SEMA_TYPE_NAMED, 0);
    st_type.name = st->as.struct_decl.name;
    st_type.struct_decl = st;
    set_resolved(callee, st_type);
    SemaType result_type = st_type;
    if (call_node->as.call.is_new)
        result_type.pointer_level = 1;
    return set_resolved(call_node, result_type);
}

typedef struct {
    ASTNode *fn;
    unsigned int inheritance_depth;
} OverloadCandidate;

static int append_overload_candidate(Sema *sema, OverloadCandidate **cands,
                                     size_t *count, size_t *cap,
                                     ASTNode *fn,
                                     unsigned int inheritance_depth) {
    if (*count == *cap) {
        size_t new_cap = *cap == 0 ? 4 : (*cap * 2);
        OverloadCandidate *grown =
            realloc(*cands, new_cap * sizeof *grown);
        if (grown == NULL) {
            sema->oom = 1;
            return 0;
        }
        *cands = grown;
        *cap = new_cap;
    }
    (*cands)[*count].fn = fn;
    (*cands)[*count].inheritance_depth = inheritance_depth;
    (*count)++;
    return 1;
}

static int collect_scope_func_overloads(Sema *sema, const SemaScope *scope,
                                        const Token *name, int exported_only,
                                        OverloadCandidate **out,
                                        size_t *out_count) {
    *out = NULL;
    *out_count = 0;
    if (sema == NULL || scope == NULL || name == NULL || name->text == NULL)
        return 1;

    size_t cap = 0;
    size_t bucket = hash_token(name);
    for (const SemaSymbol *sym = scope->buckets[bucket]; sym != NULL;
         sym = sym->next) {
        if (!token_text_equals(&sym->name, name))
            continue;
        if (exported_only && sym->is_imported)
            continue;
        if (sym->kind != SEMA_SYMBOL_FUNC || sym->declaration == NULL ||
            sym->declaration->kind != AST_FUNC ||
            sym->declaration->as.func_decl.duplicate)
            continue;
        if (!append_overload_candidate(sema, out, out_count, &cap,
                                       sym->declaration, 0)) {
            free(*out);
            *out = NULL;
            *out_count = 0;
            return 0;
        }
    }
    return 1;
}

static int collect_struct_method_overloads(Sema *sema, const ASTNode *st,
                                           const Token *name,
                                           OverloadCandidate **out,
                                           size_t *out_count) {
    *out = NULL;
    *out_count = 0;
    if (sema == NULL || st == NULL || name == NULL)
        return 1;

    size_t cap = 0;
    const ASTNode *cur = st;
    unsigned int depth = 0;
    while (cur != NULL && cur->kind == AST_STRUCT && depth < 64) {
        const ASTList *methods = cur->as.struct_decl.methods;
        if (methods != NULL) {
            for (size_t i = 0; i < methods->size; i++) {
                ASTNode *m = methods->items[i];
                if (m == NULL || m->kind != AST_FUNC ||
                    m->as.func_decl.duplicate ||
                    !token_text_equals(&m->as.func_decl.name, name))
                    continue;
                int overridden = 0;
                for (size_t k = 0; k < *out_count; k++) {
                    if ((*out)[k].inheritance_depth < depth &&
                        func_signatures_equal((*out)[k].fn, m)) {
                        overridden = 1;
                        break;
                    }
                }
                if (overridden)
                    continue;
                if (!append_overload_candidate(sema, out, out_count, &cap,
                                               m, depth)) {
                    free(*out);
                    *out = NULL;
                    *out_count = 0;
                    return 0;
                }
            }
        }
        cur = cur->as.struct_decl.base_struct;
        depth++;
    }
    return 1;
}

static const SemaScope *find_symbol_scope(const Sema *sema, const Token *name,
                                          const SemaSymbol **out_sym) {
    if (out_sym != NULL)
        *out_sym = NULL;
    if (sema == NULL || name == NULL)
        return NULL;

    for (const SemaScope *scope = sema->current_scope; scope != NULL;
         scope = scope->parent) {
        const SemaSymbol *sym = scope_find(scope, name);
        if (sym != NULL) {
            if (out_sym != NULL)
                *out_sym = sym;
            return scope;
        }
    }
    return NULL;
}

static int map_call_args_to_params(Sema *sema, const ASTNode *call_node,
                                   const ASTNode *fn, const Token *name,
                                   ASTList *args, const char *label,
                                   int report_errors, ASTNode ***out_slots,
                                   size_t *out_param_count) {
    *out_slots = NULL;
    *out_param_count = 0;

    ASTList *params = fn->as.func_decl.params;
    size_t param_count = params != NULL ? params->size : 0;
    size_t arg_count = args != NULL ? args->size : 0;
    int has_named = call_has_named_args(args);

    size_t required_count = 0;
    if (params != NULL) {
        for (size_t i = 0; i < params->size; i++) {
            const ASTNode *param = params->items[i];
            if (param != NULL && param->kind == AST_PARAM &&
                param->as.param.default_value == NULL)
                required_count++;
        }
    }

    if (!has_named && (arg_count < required_count || arg_count > param_count)) {
        if (report_errors) {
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
        }
        return 0;
    }

    if (arg_count > param_count) {
        if (report_errors) {
            sema_report_error(sema, call_node->span,
                              "%s '%.*s' aceita no máximo %zu argumento(s), mas recebeu %zu",
                              label, (int)name->length,
                              name->text != NULL ? name->text : "",
                              param_count, arg_count);
        }
        return 0;
    }

    ASTNode **slots = param_count > 0 ? calloc(param_count, sizeof *slots) : NULL;
    if (param_count > 0 && slots == NULL) {
        sema->oom = 1;
        return 0;
    }

    int seen_named = 0;
    for (size_t i = 0; i < arg_count; i++) {
        ASTNode *arg = args->items[i];
        if (arg != NULL && arg->kind == AST_NAMED_ARG) {
            seen_named = 1;
            const Token *aname = &arg->as.named_arg.name;
            size_t found_idx = param_count;
            for (size_t p = 0; p < param_count; p++) {
                const ASTNode *param = params->items[p];
                if (param != NULL && param->kind == AST_PARAM &&
                    token_text_equals(&param->as.param.name, aname)) {
                    found_idx = p;
                    break;
                }
            }
            if (found_idx == param_count) {
                if (report_errors) {
                    sema_report_error(sema, arg->span,
                                      "%s '%.*s' não possui parâmetro chamado '%.*s'",
                                      label, (int)name->length,
                                      name->text != NULL ? name->text : "",
                                      (int)aname->length,
                                      aname->text != NULL ? aname->text : "");
                }
                free(slots);
                return 0;
            }
            if (slots[found_idx] != NULL) {
                if (report_errors) {
                    sema_report_error(sema, arg->span,
                                      "parâmetro '%.*s' informado mais de uma vez na chamada de '%.*s'",
                                      (int)aname->length,
                                      aname->text != NULL ? aname->text : "",
                                      (int)name->length,
                                      name->text != NULL ? name->text : "");
                }
                free(slots);
                return 0;
            }
            slots[found_idx] = arg->as.named_arg.value;
        } else {
            if (seen_named) {
                if (report_errors) {
                    sema_report_error(sema, arg != NULL ? arg->span : call_node->span,
                                      "argumento posicional não pode aparecer após argumento nomeado");
                }
                free(slots);
                return 0;
            }
            slots[i] = arg;
        }
    }

    for (size_t p = 0; p < param_count; p++) {
        const ASTNode *param = params->items[p];
        if (param != NULL && param->kind == AST_PARAM &&
            slots[p] == NULL && param->as.param.default_value == NULL) {
            if (report_errors) {
                const Token *pname = &param->as.param.name;
                sema_report_error(sema, call_node->span,
                                  "parâmetro obrigatório '%.*s' não foi informado na chamada de '%.*s'",
                                  (int)pname->length,
                                  pname->text != NULL ? pname->text : "",
                                  (int)name->length,
                                  name->text != NULL ? name->text : "");
            }
            free(slots);
            return 0;
        }
    }

    *out_slots = slots;
    *out_param_count = param_count;
    return 1;
}

static SemaType validate_call_args(Sema *sema, ASTNode *call_node,
                                   ASTNode *callee, ASTNode *fn,
                                   const Token *name, ASTList *args,
                                   const char *label) {
    ASTList *params = fn->as.func_decl.params;
    ASTNode **slots = NULL;
    size_t param_count = 0;
    if (!map_call_args_to_params(sema, call_node, fn, name, args, label, 1,
                                 &slots, &param_count)) {
        set_resolved(callee, sema_type_error());
        return set_resolved(call_node, sema_type_error());
    }

    int arg_error = 0;
    for (size_t i = 0; i < param_count; i++) {
        ASTNode *arg_val = slots[i];
        if (arg_val == NULL)
            continue;
        SemaType ptype = params->items[i]->resolved_type;
        if (is_contextual_member(arg_val) || is_array_literal_node(arg_val))
            analyze_node_with_expected(sema, arg_val, ptype);
        SemaType atype = arg_val->resolved_type;
        if (!type_is_error(ptype) &&
            is_const_pointee_expr(sema, arg_val)) {
            sema_report_error(sema, arg_val->span,
                              "não é possível passar 'self' como ponteiro mutável em método não 'mutating'");
            arg_error = 1;
        } else if (!type_is_error(ptype) && !type_is_error(atype) &&
                   !type_is_assignable_call_arg(ptype, atype, arg_val)) {
            char pbuf[64], abuf[64];
            sema_type_format(ptype, pbuf, sizeof pbuf);
            sema_type_format(atype, abuf, sizeof abuf);
            sema_report_error(sema, arg_val->span,
                              "argumento %zu incompatível para '%.*s': esperado '%s', recebido '%s'",
                              i + 1, (int)name->length,
                              name->text != NULL ? name->text : "",
                              pbuf, abuf);
            arg_error = 1;
        } else {
            mark_callback_call_arg(arg_val, ptype, atype);
        }
    }

    if (arg_error ||
        !store_resolved_call_args(sema, call_node, slots, param_count)) {
        free(slots);
        set_resolved(callee, sema_type_error());
        return set_resolved(call_node, sema_type_error());
    }
    free(slots);

    call_node->as.call.resolved_func = fn;
    if (callee != NULL && callee->kind == AST_IDENTIFIER)
        callee->as.identifier.resolved_decl = fn;
    SemaType ret_type = fn->as.func_decl.resolved_return_type;
    set_resolved(callee, ret_type);
    return set_resolved(call_node, ret_type);
}

static SemaType resolve_overload_call(Sema *sema, ASTNode *call_node,
                                      ASTNode *callee,
                                      const OverloadCandidate *cands,
                                      size_t cand_count, const Token *name,
                                      ASTList *args, const char *label,
                                      ASTNode **out_fn) {
    if (out_fn != NULL)
        *out_fn = NULL;
    if (cand_count == 0) {
        set_resolved(callee, sema_type_error());
        return set_resolved(call_node, sema_type_error());
    }
    if (cand_count == 1) {
        ASTNode *only = cands[0].fn;
        SemaType res = validate_call_args(sema, call_node, callee, only, name,
                                          args, label);
        if (out_fn != NULL && !type_is_error(res))
            *out_fn = only;
        return res;
    }

    size_t arg_count = args != NULL ? args->size : 0;
    int seen_named = 0;
    for (size_t i = 0; i < arg_count; i++) {
        ASTNode *raw_arg = args->items[i];
        if (raw_arg != NULL && raw_arg->kind == AST_NAMED_ARG) {
            seen_named = 1;
        } else if (seen_named) {
            sema_report_error(sema, raw_arg != NULL ? raw_arg->span : call_node->span,
                              "argumento posicional não pode aparecer após argumento nomeado");
            set_resolved(callee, sema_type_error());
            return set_resolved(call_node, sema_type_error());
        }

        ASTNode *arg_val = call_arg_value(raw_arg);
        if (arg_val != NULL &&
            is_array_literal_node(arg_val) &&
            arg_val->resolved_type.kind == SEMA_TYPE_UNRESOLVED) {
            analyze_node(sema, arg_val);
            if (raw_arg != arg_val)
                set_resolved(raw_arg, arg_val->resolved_type);
        }
        if (arg_val != NULL && type_is_error(arg_val->resolved_type)) {
            set_resolved(callee, sema_type_error());
            return set_resolved(call_node, sema_type_error());
        }
    }

    size_t best_idx = 0;
    size_t best_ties = 0;
    size_t best_conv = 0;
    size_t best_def = 0;
    unsigned int best_depth = 0;

    for (size_t k = 0; k < cand_count; k++) {
        ASTNode *fn = cands[k].fn;
        ASTList *params = fn->as.func_decl.params;
        ASTNode **slots = NULL;
        size_t param_count = 0;
        if (!map_call_args_to_params(sema, call_node, fn, name, args, label, 0,
                                     &slots, &param_count)) {
            if (sema->oom) {
                set_resolved(callee, sema_type_error());
                return set_resolved(call_node, sema_type_error());
            }
            continue;
        }

        size_t conv = 0;
        size_t provided = 0;
        int ok = 1;
        for (size_t i = 0; i < param_count; i++) {
            ASTNode *arg_val = slots[i];
            if (arg_val == NULL)
                continue;
            provided++;
            SemaType ptype = params->items[i]->resolved_type;
            if (is_contextual_member(arg_val)) {
                ASTNode *cm = unwrap_contextual_member(arg_val);
                if (cm == NULL) {
                    ok = 0;
                    break;
                }
                if (type_is_enum(ptype) && ptype.enum_decl != NULL) {
                    if (find_enum_variant(ptype.enum_decl,
                                          &cm->as.member.member) == NULL) {
                        ok = 0;
                        break;
                    }
                    continue;
                }
                if (ptype.kind == SEMA_TYPE_NAMED &&
                    ptype.pointer_level == 0 &&
                    ptype.struct_decl != NULL) {
                    ASTNode *sc = find_own_struct_const(
                        ptype.struct_decl, &cm->as.member.member);
                    if (sc == NULL || !sc->as.variable.defined ||
                        !type_is_assignable(ptype, sc->resolved_type)) {
                        ok = 0;
                        break;
                    }
                    if (!type_equals(ptype, sc->resolved_type))
                        conv++;
                    continue;
                }
                ok = 0;
                break;
            }
            SemaType atype = arg_val->resolved_type;
            if (is_const_pointee_expr(sema, arg_val)) {
                ok = 0;
                break;
            }
            if (!type_is_assignable_call_arg(ptype, atype, arg_val)) {
                ok = 0;
                break;
            }
            if (!type_equals(ptype, atype))
                conv++;
        }
        free(slots);
        if (!ok)
            continue;

        size_t def = param_count - provided;
        unsigned int depth = cands[k].inheritance_depth;
        if (best_ties == 0 || conv < best_conv ||
            (conv == best_conv &&
             (def < best_def ||
              (def == best_def && depth < best_depth)))) {
            best_idx = k;
            best_ties = 1;
            best_conv = conv;
            best_def = def;
            best_depth = depth;
        } else if (conv == best_conv && def == best_def && depth == best_depth) {
            best_ties++;
        }
    }

    if (best_ties == 0) {
        sema_report_error(sema, call_node->span,
                          "nenhuma sobrecarga de %s '%.*s' corresponde aos argumentos informados",
                          label, (int)name->length,
                          name->text != NULL ? name->text : "");
        set_resolved(callee, sema_type_error());
        return set_resolved(call_node, sema_type_error());
    }

    if (best_ties > 1) {
        sema_report_error(sema, call_node->span,
                          "chamada ambígua para %s '%.*s'", label,
                          (int)name->length,
                          name->text != NULL ? name->text : "");
        set_resolved(callee, sema_type_error());
        return set_resolved(call_node, sema_type_error());
    }

    ASTNode *chosen = cands[best_idx].fn;
    SemaType res = validate_call_args(sema, call_node, callee, chosen, name,
                                      args, label);
    if (out_fn != NULL && !type_is_error(res))
        *out_fn = chosen;
    return res;
}

static int collect_operator_candidates_from_scope(
    Sema *sema, const SemaScope *scope, const Token *op, size_t arity,
    int exported_only, OverloadCandidate **out, size_t *out_count,
    size_t *out_cap) {
    if (sema == NULL || scope == NULL || op == NULL || op->text == NULL)
        return 1;

    size_t bucket = hash_token(op);
    for (const SemaSymbol *sym = scope->buckets[bucket]; sym != NULL;
         sym = sym->next) {
        if (exported_only && sym->is_imported)
            continue;
        if (sym->kind != SEMA_SYMBOL_FUNC || sym->declaration == NULL ||
            sym->declaration->kind != AST_FUNC ||
            sym->declaration->as.func_decl.duplicate ||
            !sym->declaration->as.func_decl.is_operator)
            continue;
        if (sym->declaration->as.func_decl.name.kind != op->kind ||
            !token_text_equals(&sym->name, op))
            continue;

        const ASTList *params = sym->declaration->as.func_decl.params;
        size_t param_count = params != NULL ? params->size : 0;
        if (param_count != arity)
            continue;

        int seen = 0;
        for (size_t k = 0; k < *out_count; k++) {
            if ((*out)[k].fn == sym->declaration) {
                seen = 1;
                break;
            }
        }
        if (seen)
            continue;

        if (!append_overload_candidate(sema, out, out_count, out_cap,
                                       sym->declaration, 0))
            return 0;
    }
    return 1;
}

static int collect_operator_overloads(Sema *sema, const Token *op, size_t arity,
                                      SemaType t0, SemaType t1,
                                      OverloadCandidate **out,
                                      size_t *out_count) {
    *out = NULL;
    *out_count = 0;
    if (sema == NULL || op == NULL)
        return 1;

    size_t cap = 0;
    for (const SemaScope *scope = sema->current_scope; scope != NULL;
         scope = scope->parent) {
        if (!collect_operator_candidates_from_scope(sema, scope, op, arity, 0,
                                                  out, out_count, &cap)) {
            free(*out);
            *out = NULL;
            *out_count = 0;
            return 0;
        }
    }

    if (t0.kind == SEMA_TYPE_NAMED && t0.struct_decl != NULL &&
        t0.struct_decl->kind == AST_STRUCT &&
        t0.struct_decl->as.struct_decl.owner_scope != NULL) {
        if (!collect_operator_candidates_from_scope(
                sema, t0.struct_decl->as.struct_decl.owner_scope, op, arity,
                1, out, out_count, &cap)) {
            free(*out);
            *out = NULL;
            *out_count = 0;
            return 0;
        }
    }

    if (arity == 2 && t1.kind == SEMA_TYPE_NAMED && t1.struct_decl != NULL &&
        t1.struct_decl->kind == AST_STRUCT &&
        t1.struct_decl->as.struct_decl.owner_scope != NULL) {
        if (!collect_operator_candidates_from_scope(
                sema, t1.struct_decl->as.struct_decl.owner_scope, op, arity,
                1, out, out_count, &cap)) {
            free(*out);
            *out = NULL;
            *out_count = 0;
            return 0;
        }
    }

    return 1;
}

static SemaType resolve_operator_overload(Sema *sema, ASTNode *op_node,
                                          const Token *op, ASTNode *arg0,
                                          SemaType t0, ASTNode *arg1,
                                          SemaType t1, int allow_left_addr,
                                          int *out_found) {
    *out_found = 0;
    size_t arity = (arg1 != NULL) ? 2 : 1;

    OverloadCandidate *cands = NULL;
    size_t cand_count = 0;
    if (!collect_operator_overloads(sema, op, arity, t0, t1, &cands,
                                    &cand_count)) {
        *out_found = 1;
        return set_resolved(op_node, sema_type_error());
    }
    if (cand_count == 0) {
        free(cands);
        return sema_type_error();
    }

    size_t best_idx = 0;
    size_t best_ties = 0;
    size_t best_conv = 0;
    int best_addr = 0;

    for (size_t k = 0; k < cand_count; k++) {
        ASTNode *fn = cands[k].fn;
        ASTList *params = fn->as.func_decl.params;
        SemaType p0 = params->items[0]->resolved_type;
        if (type_is_error(p0))
            continue;

        size_t conv0 = 0;
        int addr0 = 0;
        if (type_is_pointer(p0) && is_const_pointee_expr(sema, arg0)) {
            continue;
        } else if (type_is_assignable_expr(p0, t0, arg0)) {
            conv0 = type_equals(p0, t0) ? 0 : 1;
        } else if (allow_left_addr && t0.kind == SEMA_TYPE_NAMED &&
                   t0.pointer_level == 0 && p0.kind == SEMA_TYPE_NAMED &&
                   p0.pointer_level == 1 && p0.struct_decl == t0.struct_decl &&
                   is_addressable_receiver(arg0) &&
                   is_const_lvalue(sema, arg0) == 0) {
            conv0 = 0;
            addr0 = 1;
        } else {
            continue;
        }

        size_t conv1 = 0;
        if (arity == 2) {
            SemaType p1 = params->items[1]->resolved_type;
            if (type_is_error(p1) ||
                (type_is_pointer(p1) && is_const_pointee_expr(sema, arg1)) ||
                !type_is_assignable_expr(p1, t1, arg1))
                continue;
            conv1 = type_equals(p1, t1) ? 0 : 1;
        }

        size_t conv = conv0 + conv1;
        if (best_ties == 0 || conv < best_conv ||
            (conv == best_conv && addr0 < best_addr)) {
            best_idx = k;
            best_ties = 1;
            best_conv = conv;
            best_addr = addr0;
        } else if (conv == best_conv && addr0 == best_addr) {
            best_ties++;
        }
    }

    if (best_ties == 0) {
        free(cands);
        return sema_type_error();
    }

    *out_found = 1;
    if (best_ties > 1) {
        sema_report_error(sema, op_node->span,
                          "chamada ambígua para operador '%.*s'",
                          (int)op->length, op->text != NULL ? op->text : "");
        free(cands);
        return set_resolved(op_node, sema_type_error());
    }

    ASTNode *chosen = cands[best_idx].fn;
    if (!chosen->as.func_decl.defined || sema->in_default_param)
        chosen->as.func_decl.needs_prototype = 1;
    op_node->as.operator.resolved_func = chosen;
    op_node->as.operator.take_left_addr = best_addr;
    free(cands);
    return set_resolved(op_node, chosen->as.func_decl.resolved_return_type);
}

static int is_function_designator(const ASTNode *expr) {
    while (expr != NULL && expr->kind == AST_GROUP)
        expr = expr->as.group.expression;
    if (expr == NULL)
        return 0;
    if (expr->kind == AST_IDENTIFIER)
        return expr->as.identifier.resolved_decl != NULL &&
               expr->as.identifier.resolved_decl->kind == AST_FUNC;
    if (expr->kind == AST_MEMBER)
        return expr->as.member.resolved_decl != NULL &&
               expr->as.member.resolved_decl->kind == AST_FUNC;
    return 0;
}

static SemaType analyze_prefix_operator(Sema *sema, ASTNode *node) {
    const Token *op = &node->as.operator.symbol;
    SemaType right = analyze_node(sema, node->as.operator.right);
    if (type_is_error(right))
        return set_resolved(node, sema_type_error());

    switch (op->kind) {
        case TOKEN_PLUS:
        case TOKEN_MINUS:
            if (type_is_numeric(right))
                return set_resolved(node, right);
            {
                int found = 0;
                SemaType ov = resolve_operator_overload(
                    sema, node, op, node->as.operator.right, right, NULL,
                    sema_type_error(), 0, &found);
                if (found)
                    return ov;
            }
            sema_report_error(sema, node->span,
                              "operador unário '%.*s' exige operando numérico",
                              (int)op->length, op->text);
            return set_resolved(node, sema_type_error());

        case TOKEN_NOT:
            if (type_is_bool(right))
                return set_resolved(node, sema_type_make(SEMA_TYPE_BOOL, 0));
            if (type_is_scalar(right))
                return set_resolved(node, sema_type_make(SEMA_TYPE_INT, 0));
            {
                int found = 0;
                SemaType ov = resolve_operator_overload(
                    sema, node, op, node->as.operator.right, right, NULL,
                    sema_type_error(), 0, &found);
                if (found)
                    return ov;
            }
            sema_report_error(sema, node->span,
                              "operador '!' exige operando numérico ou ponteiro");
            return set_resolved(node, sema_type_error());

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
            if (!is_assignable_lvalue(node->as.operator.right)) {
                sema_report_error(sema, span_from_token(op),
                                  "'&' exige um operando endereçável");
                return set_resolved(node, sema_type_error());
            }
            {
                int const_kind = is_const_lvalue(sema, node->as.operator.right);
                if (const_kind != 0) {
                    report_const_mod_error(sema, node->span, const_kind, 1);
                    return set_resolved(node, sema_type_error());
                }
            }
            if (type_is_array(right)) {
                sema_report_error(sema, node->span,
                                  "não é possível obter endereço de array diretamente; use '&arr[0]' ou atribua a um ponteiro");
                return set_resolved(node, sema_type_error());
            }
            if (right.pointer_level == UINT_MAX) {
                sema_report_error(sema, node->span,
                                  "nível de ponteiro excede o limite suportado");
                return set_resolved(node, sema_type_error());
            }
            if (type_is_function(right) &&
                is_function_designator(node->as.operator.right))
                return set_resolved(node, right);
            right.pointer_level++;
            return set_resolved(node, right);

        case TOKEN_INCREMENT:
        case TOKEN_DECREMENT:
            if (!is_assignable_lvalue(node->as.operator.right)) {
                sema_report_error(sema, span_from_token(op),
                                  "operador '%.*s' exige um operando atribuível",
                                  (int)op->length, op->text);
                return set_resolved(node, sema_type_error());
            }
            {
                int const_kind = is_const_lvalue(sema, node->as.operator.right);
                if (const_kind != 0) {
                    report_const_mod_error(sema, node->span, const_kind, 0);
                    return set_resolved(node, sema_type_error());
                }
            }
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
        if (!is_assignable_lvalue(node->as.operator.left)) {
            sema_report_error(sema, span_from_token(op),
                              "operador '%.*s' exige um operando atribuível",
                              (int)op->length, op->text);
            return set_resolved(node, sema_type_error());
        }
        {
            int const_kind = is_const_lvalue(sema, node->as.operator.left);
            if (const_kind != 0) {
                report_const_mod_error(sema, node->span, const_kind, 0);
                return set_resolved(node, sema_type_error());
            }
        }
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

static SemaType resolve_binary_or_report(Sema *sema, ASTNode *node,
                                         const Token *op, SemaType left,
                                         SemaType right, int allow_left_addr) {
    int found = 0;
    SemaType ov = resolve_operator_overload(
        sema, node, op, node->as.operator.left, left, node->as.operator.right,
        right, allow_left_addr, &found);
    if (found)
        return ov;
    return report_incompatible_binary(sema, node, op, left, right);
}

static int compound_base_operator(TokenKind kind, Token *out) {
    if (out == NULL)
        return 0;

    memset(out, 0, sizeof *out);
    switch (kind) {
        case TOKEN_PLUS_ASSIGN:
            out->kind = TOKEN_PLUS;
            out->text = "+";
            out->length = 1;
            return 1;
        case TOKEN_MINUS_ASSIGN:
            out->kind = TOKEN_MINUS;
            out->text = "-";
            out->length = 1;
            return 1;
        case TOKEN_STAR_ASSIGN:
            out->kind = TOKEN_STAR;
            out->text = "*";
            out->length = 1;
            return 1;
        case TOKEN_SLASH_ASSIGN:
            out->kind = TOKEN_SLASH;
            out->text = "/";
            out->length = 1;
            return 1;
        case TOKEN_PERCENT_ASSIGN:
            out->kind = TOKEN_PERCENT;
            out->text = "%";
            out->length = 1;
            return 1;
        default:
            return 0;
    }
}

static SemaType resolve_compound_or_report(Sema *sema, ASTNode *node,
                                           const Token *op, SemaType left,
                                           SemaType right) {
    int found = 0;
    SemaType ov = resolve_operator_overload(
        sema, node, op, node->as.operator.left, left, node->as.operator.right,
        right, 1, &found);
    if (found)
        return ov;

    Token base_op;
    if (compound_base_operator(op->kind, &base_op)) {
        int base_found = 0;
        SemaType base_ov = resolve_operator_overload(
            sema, node, &base_op, node->as.operator.left, left,
            node->as.operator.right, right, 0, &base_found);
        if (base_found) {
            if (type_is_error(base_ov))
                return base_ov;
            if (type_is_array(left)) {
                node->as.operator.resolved_func = NULL;
                node->as.operator.take_left_addr = 0;
                sema_report_error(sema, node->span,
                                  "não é possível atribuir diretamente a um array");
                return set_resolved(node, sema_type_error());
            }
            if (!type_is_assignable(left, base_ov)) {
                char lbuf[64], rbuf[64];
                node->as.operator.resolved_func = NULL;
                node->as.operator.take_left_addr = 0;
                sema_type_format(left, lbuf, sizeof lbuf);
                sema_type_format(base_ov, rbuf, sizeof rbuf);
                sema_report_error(sema, node->span,
                                  "não é possível atribuir '%s' a '%s'",
                                  rbuf, lbuf);
                return set_resolved(node, sema_type_error());
            }
            node->as.operator.assign_from_binary = 1;
            return set_resolved(node, left);
        }
    }

    return report_incompatible_binary(sema, node, op, left, right);
}

static SemaType analyze_infix_operator(Sema *sema, ASTNode *node) {
    const Token *op = &node->as.operator.symbol;
    ASTNode *left_node = node->as.operator.left;
    ASTNode *right_node = node->as.operator.right;
    SemaType left;
    SemaType right;

    if (op->kind == TOKEN_ASSIGN) {
        left = analyze_node(sema, left_node);
        right = analyze_node_with_expected(sema, right_node, left);
    } else if (op->kind == TOKEN_EQUALS || op->kind == TOKEN_NOT_EQUAL ||
               op->kind == TOKEN_LESS || op->kind == TOKEN_LESS_EQUAL ||
               op->kind == TOKEN_GREATER || op->kind == TOKEN_GREATER_EQUAL) {
        int left_ctx = is_contextual_member(left_node);
        int right_ctx = is_contextual_member(right_node);
        if (right_ctx && !left_ctx) {
            left = analyze_node(sema, left_node);
            right = analyze_node_with_expected(sema, right_node, left);
        } else if (left_ctx && !right_ctx) {
            right = analyze_node(sema, right_node);
            left = analyze_node_with_expected(sema, left_node, right);
        } else {
            left = analyze_node(sema, left_node);
            right = analyze_node(sema, right_node);
        }
    } else {
        left = analyze_node(sema, left_node);
        right = analyze_node(sema, right_node);
    }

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
            return resolve_binary_or_report(sema, node, op, left, right, 0);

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
            return resolve_binary_or_report(sema, node, op, left, right, 0);

        case TOKEN_STAR:
        case TOKEN_SLASH:
            if (type_is_numeric(left) && type_is_numeric(right))
                return set_resolved(node, promote_numeric(left, right));
            return resolve_binary_or_report(sema, node, op, left, right, 0);

        case TOKEN_PERCENT:
            if (type_is_integer(left) && type_is_integer(right))
                return set_resolved(node, promote_numeric(left, right));
            return resolve_binary_or_report(sema, node, op, left, right, 0);

        case TOKEN_LESS:
        case TOKEN_LESS_EQUAL:
        case TOKEN_GREATER:
        case TOKEN_GREATER_EQUAL:
            if ((type_is_numeric(left) && type_is_numeric(right)) ||
                (type_is_enum(left) && type_equals(left, right)) ||
                (type_is_pointer(left) && type_equals(left, right)))
                return set_resolved(node, sema_type_make(SEMA_TYPE_INT, 0));
            return resolve_binary_or_report(sema, node, op, left, right, 0);

        case TOKEN_EQUALS:
        case TOKEN_NOT_EQUAL:
            if (type_is_bool(left) && type_is_bool(right))
                return set_resolved(node, sema_type_make(SEMA_TYPE_BOOL, 0));
            if ((type_is_numeric(left) && type_is_numeric(right)) ||
                (type_is_enum(left) && type_equals(left, right)) ||
                (type_is_function(left) &&
                 (is_zero_int_literal(node->as.operator.right) ||
                  is_null_literal(node->as.operator.right) ||
                  (type_is_function(right) && type_equals(left, right)))) ||
                (type_is_function(right) &&
                 (is_zero_int_literal(node->as.operator.left) ||
                  is_null_literal(node->as.operator.left) ||
                  (type_is_function(left) && type_equals(left, right)))) ||
                (type_is_pointer(left) && is_zero_int_literal(node->as.operator.right)) ||
                (type_is_pointer(right) && is_zero_int_literal(node->as.operator.left)) ||
                (type_is_pointer(left) && type_is_pointer(right) &&
                 (type_equals(left, right) || type_is_void_pointer(left) ||
                  type_is_void_pointer(right))))
                return set_resolved(node, sema_type_make(SEMA_TYPE_INT, 0));
            return resolve_binary_or_report(sema, node, op, left, right, 0);

        case TOKEN_AND_AND:
        case TOKEN_OR_OR:
            if (type_is_bool(left) && type_is_bool(right))
                return set_resolved(node, sema_type_make(SEMA_TYPE_BOOL, 0));
            if (type_is_scalar(left) && type_is_scalar(right))
                return set_resolved(node, sema_type_make(SEMA_TYPE_INT, 0));
            return report_incompatible_binary(sema, node, op, left, right);

        case TOKEN_ASSIGN:
            if (!is_assignable_lvalue(left_node)) {
                sema_report_error(sema, span_from_token(op),
                                  "lado esquerdo da atribuição deve ser atribuível");
                return set_resolved(node, sema_type_error());
            }
            {
                int const_kind = is_const_lvalue(sema, left_node);
                if (const_kind != 0) {
                    report_const_mod_error(sema, node->span, const_kind, 0);
                    return set_resolved(node, sema_type_error());
                }
            }
            if (type_is_array(left)) {
                sema_report_error(sema, node->span,
                                  "não é possível atribuir diretamente a um array");
                return set_resolved(node, sema_type_error());
            }
            if (is_const_pointee_expr(sema, node->as.operator.right)) {
                sema_report_error(sema, node->as.operator.right->span,
                                  "não é possível atribuir 'self' a ponteiro mutável em método não 'mutating'");
                return set_resolved(node, sema_type_error());
            }
            if (!type_is_assignable_expr(left, right, node->as.operator.right)) {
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
            if (!is_assignable_lvalue(left_node)) {
                sema_report_error(sema, span_from_token(op),
                                  "lado esquerdo da atribuição deve ser atribuível");
                return set_resolved(node, sema_type_error());
            }
            {
                int const_kind = is_const_lvalue(sema, left_node);
                if (const_kind != 0) {
                    report_const_mod_error(sema, node->span, const_kind, 0);
                    return set_resolved(node, sema_type_error());
                }
            }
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
            return resolve_compound_or_report(sema, node, op, left, right);

        case TOKEN_STAR_ASSIGN:
        case TOKEN_SLASH_ASSIGN:
            if (!is_assignable_lvalue(left_node)) {
                sema_report_error(sema, span_from_token(op),
                                  "lado esquerdo da atribuição deve ser atribuível");
                return set_resolved(node, sema_type_error());
            }
            {
                int const_kind = is_const_lvalue(sema, left_node);
                if (const_kind != 0) {
                    report_const_mod_error(sema, node->span, const_kind, 0);
                    return set_resolved(node, sema_type_error());
                }
            }
            if (type_is_numeric(left) && type_is_numeric(right))
                return set_resolved(node, left);
            return resolve_compound_or_report(sema, node, op, left, right);

        case TOKEN_PERCENT_ASSIGN:
            if (!is_assignable_lvalue(left_node)) {
                sema_report_error(sema, span_from_token(op),
                                  "lado esquerdo da atribuição deve ser atribuível");
                return set_resolved(node, sema_type_error());
            }
            {
                int const_kind = is_const_lvalue(sema, left_node);
                if (const_kind != 0) {
                    report_const_mod_error(sema, node->span, const_kind, 0);
                    return set_resolved(node, sema_type_error());
                }
            }
            if (type_is_integer(left) && type_is_integer(right))
                return set_resolved(node, left);
            return resolve_compound_or_report(sema, node, op, left, right);

        default:
            sema_report_error(sema, node->span,
                              "operador binário desconhecido '%.*s'",
                              (int)op->length, op->text);
            return set_resolved(node, sema_type_error());
    }
}

static SemaType analyze_unsized_array_var(Sema *sema, ASTNode *declared_type,
                                          ASTNode *initializer,
                                          SourceSpan decl_span) {
    SemaType elem_type = resolve_type_node(sema, declared_type, 1);

    if (initializer == NULL) {
        sema_report_error(sema, decl_span,
                          "array sem tamanho exige inicialização com literal '[...]'");
        return sema_type_error();
    }

    const ASTNode *lit = unwrap_array_literal(initializer);
    if (lit == NULL) {
        analyze_node(sema, initializer);
        sema_report_error(sema, initializer->span,
                          "array só pode ser inicializado com literal '[...]'");
        return sema_type_error();
    }

    size_t count = lit->as.array_literal.elements != NULL
        ? lit->as.array_literal.elements->size
        : 0;
    if (count == 0) {
        sema_report_error(sema, initializer->span,
                          "não é possível inferir o tamanho de array vazio");
        return sema_type_error();
    }

    if (type_is_error(elem_type))
        return sema_type_error();

    SemaType expected_arr = elem_type;
    expected_arr.array_size = count;
    SemaType init_type =
        analyze_node_with_expected(sema, initializer, expected_arr);
    if (type_is_error(init_type)) {
        set_resolved(declared_type, expected_arr);
        return sema_type_error();
    }

    set_resolved(declared_type, expected_arr);
    return expected_arr;
}

static SemaType analyze_variable(Sema *sema, ASTNode *node) {
    SemaType var_type = sema_type_error();

    if (node->as.variable.declared_type != NULL) {
        if (node->as.variable.declared_type->as.type.is_unsized_array) {
            var_type = analyze_unsized_array_var(
                sema, node->as.variable.declared_type,
                node->as.variable.initializer, node->span);
        } else {
            var_type = sema_resolve_type(sema, node->as.variable.declared_type);
            if (var_type.kind == SEMA_TYPE_VOID && var_type.pointer_level == 0) {
                sema_report_error(sema, node->as.variable.declared_type->span,
                                  "variável não pode ter tipo 'void'");
                var_type = sema_type_error();
            }

            if (node->as.variable.initializer != NULL) {
                SemaType init_type = analyze_node_with_expected(
                    sema, node->as.variable.initializer, var_type);
                if (!type_is_error(var_type) && type_is_array(var_type) &&
                    unwrap_array_literal(node->as.variable.initializer) == NULL) {
                    sema_report_error(sema, node->as.variable.initializer->span,
                                      "array só pode ser inicializado com literal '[...]'");
                } else if (!type_is_error(var_type) &&
                           is_const_pointee_expr(sema, node->as.variable.initializer)) {
                    sema_report_error(sema, node->as.variable.initializer->span,
                                      "não é possível atribuir 'self' a ponteiro mutável em método não 'mutating'");
                } else if (!type_is_error(var_type) && !type_is_error(init_type) &&
                           !type_is_assignable_expr(var_type, init_type,
                                                    node->as.variable.initializer)) {
                    char tbuf[64], ibuf[64];
                    sema_type_format(var_type, tbuf, sizeof tbuf);
                    sema_type_format(init_type, ibuf, sizeof ibuf);
                    sema_report_error(sema, node->as.variable.initializer->span,
                                      "não é possível inicializar variável do tipo '%s' com '%s'",
                                      tbuf, ibuf);
                }
            } else {
                if (node->as.variable.is_const) {
                    sema_report_error(sema, node->span,
                                      "constante '%.*s' exige inicialização",
                                      (int)node->as.variable.name.length,
                                      node->as.variable.name.text != NULL
                                          ? node->as.variable.name.text
                                          : "");
                }
                if (var_type.kind == SEMA_TYPE_NAMED &&
                    var_type.pointer_level == 0 &&
                    var_type.array_size == 0) {
                    node->as.variable.resolved_struct = var_type.struct_decl;
                }
            }
        }
    } else if (node->as.variable.initializer != NULL) {
        SemaType init_type = analyze_node(sema, node->as.variable.initializer);
        if (init_type.kind == SEMA_TYPE_VOID && init_type.pointer_level == 0 &&
            init_type.array_size == 0) {
            sema_report_error(sema, node->span,
                              "não é possível inferir tipo 'void' para variável");
            var_type = sema_type_error();
        } else if (type_is_array(init_type) &&
                   unwrap_array_literal(node->as.variable.initializer) == NULL) {
            sema_report_error(sema, node->as.variable.initializer->span,
                              "não é possível copiar array diretamente; use um ponteiro ou literal '[...]'");
            var_type = sema_type_error();
        } else if (is_const_pointee_expr(sema, node->as.variable.initializer)) {
            sema_report_error(sema, node->as.variable.initializer->span,
                              "não é possível atribuir 'self' a ponteiro mutável em método não 'mutating'");
            var_type = sema_type_error();
        } else {
            var_type = init_type;
        }
    }

    set_resolved(node, var_type);
    sema_declare(sema, node->as.variable.name, var_type, node);
    return var_type;
}

static int eval_switch_case_const(const ASTNode *node, long long *out_val,
                                  const ASTNode **out_enum_variant,
                                  unsigned int depth) {
    if (node == NULL || depth >= 32)
        return 0;

    switch (node->kind) {
        case AST_LITERAL: {
            Token tok = node->as.literal.value;
            if (tok.kind == TOKEN_KW_TRUE) {
                if (out_val != NULL) *out_val = 1;
                if (out_enum_variant != NULL) *out_enum_variant = NULL;
                return 1;
            }
            if (tok.kind == TOKEN_KW_FALSE) {
                if (out_val != NULL) *out_val = 0;
                if (out_enum_variant != NULL) *out_enum_variant = NULL;
                return 1;
            }
            if (tok.kind != TOKEN_INT || tok.text == NULL ||
                tok.length == 0 || tok.length >= 64)
                return 0;
            char buf[64];
            memcpy(buf, tok.text, tok.length);
            buf[tok.length] = '\0';
            char *end = NULL;
            long long val = strtoll(buf, &end, 0);
            if (end != buf + tok.length)
                return 0;
            if (out_val != NULL) *out_val = val;
            if (out_enum_variant != NULL) *out_enum_variant = NULL;
            return 1;
        }
        case AST_GROUP:
            return eval_switch_case_const(node->as.group.expression, out_val,
                                          out_enum_variant, depth + 1);
        case AST_MEMBER:
            if (node->as.member.resolved_decl != NULL &&
                node->as.member.resolved_decl->kind == AST_ENUM_VARIANT) {
                if (out_enum_variant != NULL)
                    *out_enum_variant = node->as.member.resolved_decl;
                return 1;
            }
            return 0;
        case AST_OPERATOR: {
            TokenKind k = node->as.operator.symbol.kind;
            if (node->as.operator.left == NULL) {
                long long r = 0;
                const ASTNode *rv = NULL;
                if (!eval_switch_case_const(node->as.operator.right, &r, &rv,
                                            depth + 1) || rv != NULL)
                    return 0;
                if (k == TOKEN_PLUS) {
                    if (out_val != NULL) *out_val = r;
                    if (out_enum_variant != NULL) *out_enum_variant = NULL;
                    return 1;
                }
                if (k == TOKEN_MINUS) {
                    if (out_val != NULL) *out_val = -r;
                    if (out_enum_variant != NULL) *out_enum_variant = NULL;
                    return 1;
                }
                return 0;
            }
            if (node->as.operator.right == NULL)
                return 0;
            long long l = 0, r = 0;
            const ASTNode *lv = NULL, *rv = NULL;
            if (!eval_switch_case_const(node->as.operator.left, &l, &lv,
                                        depth + 1) ||
                !eval_switch_case_const(node->as.operator.right, &r, &rv,
                                        depth + 1) ||
                lv != NULL || rv != NULL)
                return 0;
            long long res = 0;
            if (k == TOKEN_PLUS) res = l + r;
            else if (k == TOKEN_MINUS) res = l - r;
            else if (k == TOKEN_STAR) res = l * r;
            else if (k == TOKEN_SLASH) {
                if (r == 0) return 0;
                res = l / r;
            } else if (k == TOKEN_PERCENT) {
                if (r == 0) return 0;
                res = l % r;
            } else {
                return 0;
            }
            if (out_val != NULL) *out_val = res;
            if (out_enum_variant != NULL) *out_enum_variant = NULL;
            return 1;
        }
        default:
            return 0;
    }
}

static SemaType analyze_node(Sema *sema, ASTNode *node) {
    if (sema == NULL || node == NULL || sema->oom)
        return sema_type_error();

    switch (node->kind) {
        case AST_NAMED_ARG:
            return set_resolved(node,
                                analyze_node(sema, node->as.named_arg.value));

        case AST_LITERAL:
            switch (node->as.literal.value.kind) {
                case TOKEN_INT:
                    return set_resolved(node, sema_type_make(SEMA_TYPE_INT, 0));
                case TOKEN_FLOAT:
                    return set_resolved(node, sema_type_make(SEMA_TYPE_FLOAT, 0));
                case TOKEN_STRING:
                    return set_resolved(node, sema_type_make(SEMA_TYPE_CHAR, 1));
                case TOKEN_KW_TRUE:
                case TOKEN_KW_FALSE:
                    return set_resolved(node, sema_type_make(SEMA_TYPE_BOOL, 0));
                case TOKEN_KW_NULL:
                    return set_resolved(node, sema_type_make(SEMA_TYPE_VOID, 1));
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
                const SemaSymbol *dummy = NULL;
                const SemaScope *fscope =
                    find_symbol_scope(sema, name, &dummy);
                if (count_scope_funcs_same_name(fscope, name, 0) > 1) {
                    sema_report_error(sema, node->span,
                                      "função sobrecarregada '%.*s' não pode ser usada como valor",
                                      (int)name->length,
                                      name->text != NULL ? name->text : "");
                    return set_resolved(node, sema_type_error());
                }
                ASTNode *decl = sym->declaration;
                if (decl == NULL || decl->kind != AST_FUNC) {
                    sema_report_error(sema, node->span,
                                      "função '%.*s' não pode ser usada como valor",
                                      (int)name->length,
                                      name->text != NULL ? name->text : "");
                    return set_resolved(node, sema_type_error());
                }
                if (!decl->as.func_decl.defined)
                    decl->as.func_decl.needs_prototype = 1;
                node->as.identifier.resolved_decl = decl;
                return set_resolved(node, type_from_func_decl(decl));
            }
            if (sym->kind == SEMA_SYMBOL_STRUCT) {
                sema_report_error(sema, node->span,
                                  "tipo struct '%.*s' não pode ser usado como valor",
                                  (int)name->length,
                                  name->text != NULL ? name->text : "");
                return set_resolved(node, sema_type_error());
            }
            if (sym->kind == SEMA_SYMBOL_ENUM) {
                sema_report_error(sema, node->span,
                                  "tipo enum '%.*s' não pode ser usado como valor",
                                  (int)name->length,
                                  name->text != NULL ? name->text : "");
                return set_resolved(node, sema_type_error());
            }
            if (sym->kind == SEMA_SYMBOL_NAMESPACE) {
                sema_report_error(sema, node->span,
                                  "namespace '%.*s' não pode ser usado como valor",
                                  (int)name->length,
                                  name->text != NULL ? name->text : "");
                return set_resolved(node, sema_type_error());
            }
            node->as.identifier.resolved_decl = sym->declaration;
            return set_resolved(node, sym->type);
        }

        case AST_GROUP:
            return set_resolved(node,
                                analyze_node(sema, node->as.group.expression));

        case AST_ARRAY_LITERAL:
            return analyze_array_literal(
                sema, node, sema_type_make(SEMA_TYPE_UNRESOLVED, 0));

        case AST_INDEX: {
            SemaType obj_type = analyze_node(sema, node->as.index_expr.object);
            SemaType idx_type = analyze_node(sema, node->as.index_expr.index);
            if (type_is_error(obj_type) || type_is_error(idx_type))
                return set_resolved(node, sema_type_error());

            if (!type_is_integer(idx_type)) {
                char ibuf[64];
                sema_type_format(idx_type, ibuf, sizeof ibuf);
                sema_report_error(sema, node->as.index_expr.index->span,
                                  "índice do array exige tipo inteiro, recebido '%s'",
                                  ibuf);
                return set_resolved(node, sema_type_error());
            }

            if (type_is_array(obj_type))
                return set_resolved(node, type_array_element(obj_type));

            if (type_is_pointer(obj_type)) {
                if (type_is_void_pointer(obj_type)) {
                    sema_report_error(sema, node->span,
                                      "não é possível indexar ponteiro do tipo 'void*'");
                    return set_resolved(node, sema_type_error());
                }
                obj_type.pointer_level--;
                return set_resolved(node, obj_type);
            }

            char obuf[64];
            sema_type_format(obj_type, obuf, sizeof obuf);
            sema_report_error(sema, node->span,
                              "não é possível indexar valor do tipo '%s'",
                              obuf);
            return set_resolved(node, sema_type_error());
        }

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

            SemaType iter_type = (!type_is_error(start_type) &&
                                  !type_is_error(end_type) &&
                                  type_is_integer(start_type) &&
                                  type_is_integer(end_type))
                ? promote_numeric(start_type, end_type)
                : sema_type_make(SEMA_TYPE_INT, 0);
            node->as.for_stmt.iter_type = iter_type;

            if (!sema_push_scope(sema))
                return set_resolved(node, sema_type_error());

            Token it_tok = {0};
            if (node->as.for_stmt.has_iter_name) {
                it_tok = node->as.for_stmt.iter_name;
            } else {
                sema->implicit_for_depth++;
                if (sema->implicit_for_depth == 1) {
                    snprintf(node->as.for_stmt.implicit_iter_name,
                             sizeof node->as.for_stmt.implicit_iter_name,
                             "it");
                } else {
                    snprintf(node->as.for_stmt.implicit_iter_name,
                             sizeof node->as.for_stmt.implicit_iter_name,
                             "it%u", sema->implicit_for_depth);
                }
                it_tok.kind = TOKEN_IDENTIFIER;
                it_tok.text = node->as.for_stmt.implicit_iter_name;
                it_tok.length = strlen(node->as.for_stmt.implicit_iter_name);
                it_tok.offset = node->span.offset;
                it_tok.line = node->span.line;
                it_tok.column = node->span.column;
            }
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

            if (!node->as.for_stmt.has_iter_name)
                sema->implicit_for_depth--;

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
                SemaType val_type = analyze_node_with_expected(
                    sema, value, expected);
                if (!type_is_error(expected)) {
                    if (expected_is_void) {
                        sema_report_error(sema, value->span,
                                          "função com retorno 'void' não pode retornar um valor");
                    } else if (is_const_pointee_expr(sema, value)) {
                        sema_report_error(sema, value->span,
                                          "não é possível retornar 'self' como ponteiro mutável em método não 'mutating'");
                    } else if (!type_is_error(val_type) &&
                               !type_is_assignable_expr(expected, val_type,
                                                        value)) {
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

        case AST_SWITCH: {
            ASTNode *subject = node->as.switch_stmt.subject;
            SemaType subj_type = analyze_node(sema, subject);
            if (!type_is_error(subj_type) &&
                !type_is_integer(subj_type) &&
                !type_is_bool(subj_type) &&
                !type_is_enum(subj_type)) {
                char buf[64];
                sema_type_format(subj_type, buf, sizeof buf);
                sema_report_error(sema, subject != NULL ? subject->span : node->span,
                                  "expressão do 'if ... ==' exige tipo inteiro, bool ou enum, recebido '%s'",
                                  buf);
            }

            long long *seen_ints = NULL;
            size_t seen_int_count = 0;
            size_t seen_int_cap = 0;
            const ASTNode **seen_vars = NULL;
            size_t seen_var_count = 0;
            size_t seen_var_cap = 0;
            int has_default = 0;

            ASTList *cases = node->as.switch_stmt.cases;
            for (size_t i = 0; cases != NULL && i < cases->size && !sema->oom; i++) {
                ASTNode *c = cases->items[i];
                if (c == NULL || c->kind != AST_SWITCH_CASE)
                    continue;

                ASTList *vals = c->as.switch_case.values;
                if (vals == NULL || vals->size == 0) {
                    if (has_default) {
                        sema_report_error(sema, c->span,
                                          "bloco 'if ... ==' não pode ter mais de um 'case' padrão");
                    } else {
                        has_default = 1;
                    }
                } else {
                    for (size_t j = 0; j < vals->size && !sema->oom; j++) {
                        ASTNode *val = vals->items[j];
                        SemaType vt = analyze_node_with_expected(
                            sema, val,
                            !type_is_error(subj_type) ? subj_type : sema_type_error());
                        if (!type_is_error(subj_type) && !type_is_error(vt)) {
                            int type_ok = type_is_enum(subj_type)
                                ? type_equals(subj_type, vt)
                                : (type_is_integer(vt) || type_is_bool(vt));
                            if (!type_ok) {
                                char sbuf[64], vbuf[64];
                                sema_type_format(subj_type, sbuf, sizeof sbuf);
                                sema_type_format(vt, vbuf, sizeof vbuf);
                                sema_report_error(
                                    sema, val->span,
                                    "valor de 'case' incompatível: esperado '%s', recebido '%s'",
                                    sbuf, vbuf);
                                continue;
                            }
                        } else if (type_is_error(vt)) {
                            continue;
                        }

                        long long cval = 0;
                        const ASTNode *ev = NULL;
                        if (!eval_switch_case_const(val, &cval, &ev, 0)) {
                            sema_report_error(
                                sema, val->span,
                                "valor de 'case' deve ser constante literal, expressão constante ou variante de enum");
                            continue;
                        }

                        if (ev != NULL) {
                            int dup = 0;
                            for (size_t k = 0; k < seen_var_count; k++) {
                                if (seen_vars[k] == ev) {
                                    dup = 1;
                                    break;
                                }
                            }
                            if (dup) {
                                sema_report_error(sema, val->span,
                                                  "valor duplicado em 'case'");
                            } else {
                                if (seen_var_count == seen_var_cap) {
                                    size_t ncap = seen_var_cap == 0 ? 8 : seen_var_cap * 2;
                                    const ASTNode **nv = realloc(seen_vars, ncap * sizeof *nv);
                                    if (nv == NULL) {
                                        sema->oom = 1;
                                        break;
                                    }
                                    seen_vars = nv;
                                    seen_var_cap = ncap;
                                }
                                seen_vars[seen_var_count++] = ev;
                            }
                        } else {
                            int dup = 0;
                            for (size_t k = 0; k < seen_int_count; k++) {
                                if (seen_ints[k] == cval) {
                                    dup = 1;
                                    break;
                                }
                            }
                            if (dup) {
                                sema_report_error(sema, val->span,
                                                  "valor duplicado em 'case'");
                            } else {
                                if (seen_int_count == seen_int_cap) {
                                    size_t ncap = seen_int_cap == 0 ? 8 : seen_int_cap * 2;
                                    long long *ni = realloc(seen_ints, ncap * sizeof *ni);
                                    if (ni == NULL) {
                                        sema->oom = 1;
                                        break;
                                    }
                                    seen_ints = ni;
                                    seen_int_cap = ncap;
                                }
                                seen_ints[seen_int_count++] = cval;
                            }
                        }
                    }
                }

                sema->switch_depth++;
                analyze_node(sema, c->as.switch_case.body);
                sema->switch_depth--;
                set_resolved(c, sema_type_make(SEMA_TYPE_VOID, 0));
            }

            free(seen_ints);
            free((void *)seen_vars);
            return set_resolved(node, sema_type_make(SEMA_TYPE_VOID, 0));
        }

        case AST_BREAK:
            if (sema->loop_depth == 0 && sema->switch_depth == 0) {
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
                for (size_t i = 0; i < args->size && !sema->oom; i++) {
                    ASTNode *raw_arg = args->items[i];
                    ASTNode *arg = call_arg_value(raw_arg);
                    if (arg != NULL && arg->kind == AST_IDENTIFIER) {
                        const SemaSymbol *fsym = NULL;
                        const SemaScope *fscope = find_symbol_scope(
                            sema, &arg->as.identifier.name, &fsym);
                        if (fsym != NULL && fsym->kind == SEMA_SYMBOL_FUNC &&
                            fsym->declaration != NULL &&
                            fsym->declaration->as.func_decl.owner_struct == NULL) {
                            size_t ov_count = 0;
                            size_t bucket =
                                hash_token(&arg->as.identifier.name);
                            for (const SemaSymbol *s = fscope->buckets[bucket];
                                 s != NULL; s = s->next) {
                                if (s->kind == SEMA_SYMBOL_FUNC &&
                                    token_text_equals(&s->name,
                                                      &arg->as.identifier.name))
                                    ov_count++;
                            }
                            if (ov_count > 1) {
                                const Token *aname = &arg->as.identifier.name;
                                sema_report_error(sema, arg->span,
                                                  "função sobrecarregada '%.*s' não pode ser passada como callback",
                                                  (int)aname->length,
                                                  aname->text != NULL
                                                      ? aname->text
                                                      : "");
                                set_resolved(arg, sema_type_error());
                                if (raw_arg != arg)
                                    set_resolved(raw_arg, sema_type_error());
                                continue;
                            }
                        }
                    }
                    if (is_contextual_member(arg) || is_array_literal_node(arg))
                        continue;
                    SemaType atype = analyze_node(sema, arg);
                    if (raw_arg != arg)
                        set_resolved(raw_arg, atype);
                }
            }

            ASTNode *callee = node->as.call.callee;
            if (callee != NULL && callee->kind == AST_MEMBER) {
                ASTNode *obj = callee->as.member.object;
                if (obj == NULL) {
                    sema_report_error(sema, callee->span,
                                      "expressão não é chamável");
                    set_resolved(callee, sema_type_error());
                    return set_resolved(node, sema_type_error());
                }
                if (obj != NULL && obj->kind == AST_IDENTIFIER) {
                    const SemaSymbol *ns_sym =
                        sema_lookup(sema, &obj->as.identifier.name);
                    if (ns_sym != NULL && ns_sym->kind == SEMA_SYMBOL_NAMESPACE) {
                        const Token *nsname = &obj->as.identifier.name;
                        const Token *mname = &callee->as.member.member;
                        const SemaSymbol *msym =
                            scope_find_exported(ns_sym->namespace_scope, mname);
                        if (msym == NULL) {
                            sema_report_error(sema, span_from_token(mname),
                                              "'%.*s' não encontrado no namespace '%.*s'",
                                              (int)mname->length,
                                              mname->text != NULL ? mname->text : "",
                                              (int)nsname->length,
                                              nsname->text != NULL ? nsname->text : "");
                            set_resolved(callee, sema_type_error());
                            return set_resolved(node, sema_type_error());
                        }
                        if (msym->kind == SEMA_SYMBOL_STRUCT &&
                            msym->declaration != NULL &&
                            msym->declaration->kind == AST_STRUCT) {
                            return validate_struct_ctor_call(sema, node, callee,
                                                             msym->declaration,
                                                             mname, args);
                        }
                        if (node->as.call.is_new) {
                            sema_report_error(sema, span_from_token(mname),
                                              "'new' só pode ser usado para instanciar structs");
                            set_resolved(callee, sema_type_error());
                            return set_resolved(node, sema_type_error());
                        }
                        if (msym->kind != SEMA_SYMBOL_FUNC ||
                            msym->declaration == NULL ||
                            msym->declaration->kind != AST_FUNC) {
                            sema_report_error(sema, span_from_token(mname),
                                              "'%.*s' não é uma função",
                                              (int)mname->length,
                                              mname->text != NULL ? mname->text : "");
                            set_resolved(callee, sema_type_error());
                            return set_resolved(node, sema_type_error());
                        }

                        OverloadCandidate *cands = NULL;
                        size_t cand_count = 0;
                        if (!collect_scope_func_overloads(
                                sema, ns_sym->namespace_scope, mname, 1, &cands,
                                &cand_count)) {
                            set_resolved(callee, sema_type_error());
                            return set_resolved(node, sema_type_error());
                        }
                        ASTNode *chosen = NULL;
                        SemaType res = resolve_overload_call(
                            sema, node, callee, cands, cand_count, mname, args,
                            "função", &chosen);
                        free(cands);
                        if (chosen != NULL) {
                            if (!chosen->as.func_decl.defined ||
                                sema->in_default_param)
                                chosen->as.func_decl.needs_prototype = 1;
                            callee->as.member.resolved_decl = chosen;
                        }
                        return res;
                    }
                }

                if (node->as.call.is_new) {
                    sema_report_error(sema, callee->span,
                                      "'new' só pode ser usado para instanciar structs");
                    set_resolved(callee, sema_type_error());
                    return set_resolved(node, sema_type_error());
                }

                SemaType obj_type = analyze_node(sema, obj);
                if (type_is_error(obj_type)) {
                    set_resolved(callee, sema_type_error());
                    return set_resolved(node, sema_type_error());
                }

                Token op = callee->as.member.op;
                int receiver_is_pointer = 0;
                int receiver_const_kind = 0;
                if (op.kind == TOKEN_DOT) {
                    if (obj_type.kind == SEMA_TYPE_NAMED &&
                        obj_type.pointer_level == 0 &&
                        obj_type.array_size == 0) {
                        if (!is_addressable_receiver(obj)) {
                            sema_report_error(sema, obj->span,
                                              "não é possível chamar método em valor temporário não endereçável");
                            set_resolved(callee, sema_type_error());
                            return set_resolved(node, sema_type_error());
                        }
                        receiver_const_kind = is_const_lvalue(sema, obj);
                        receiver_is_pointer = 0;
                    } else if (obj_type.kind == SEMA_TYPE_NAMED &&
                               obj_type.pointer_level == 1 &&
                               obj_type.array_size == 0) {
                        receiver_is_pointer = 1;
                        receiver_const_kind = is_const_pointee_expr(sema, obj) ? 2 : 0;
                    } else {
                        char buf[64];
                        sema_type_format(obj_type, buf, sizeof buf);
                        sema_report_error(sema, callee->span,
                                          "operador '.' exige struct ou ponteiro para struct, recebido '%s'",
                                          buf);
                        set_resolved(callee, sema_type_error());
                        return set_resolved(node, sema_type_error());
                    }
                } else {
                    set_resolved(callee, sema_type_error());
                    return set_resolved(node, sema_type_error());
                }

                ASTNode *st = obj_type.struct_decl;
                if (st == NULL || st->kind != AST_STRUCT) {
                    const SemaSymbol *sym = sema_lookup(sema, &obj_type.name);
                    if (sym != NULL && sym->kind == SEMA_SYMBOL_STRUCT &&
                        sym->declaration != NULL &&
                        sym->declaration->kind == AST_STRUCT)
                        st = sym->declaration;
                }
                if (st == NULL) {
                    sema_report_error(sema, callee->span,
                                      "tipo struct '%.*s' não declarado",
                                      (int)obj_type.name.length,
                                      obj_type.name.text != NULL
                                          ? obj_type.name.text
                                          : "");
                    set_resolved(callee, sema_type_error());
                    return set_resolved(node, sema_type_error());
                }

                const Token *mname = &callee->as.member.member;
                OverloadCandidate *cands = NULL;
                size_t cand_count = 0;
                if (!collect_struct_method_overloads(sema, st, mname, &cands,
                                                     &cand_count)) {
                    set_resolved(callee, sema_type_error());
                    return set_resolved(node, sema_type_error());
                }
                if (cand_count == 0) {
                    free(cands);
                    ASTNode *any_method = find_struct_method_inherited(st, mname);
                    if (any_method != NULL) {
                        set_resolved(callee, sema_type_error());
                        return set_resolved(node, sema_type_error());
                    }
                    unsigned int field_depth = 0;
                    ASTNode *field = find_struct_field_with_depth(
                        st, mname, &field_depth);
                    if (field != NULL) {
                        SemaType ftype = field->resolved_type;
                        if (ftype.kind == SEMA_TYPE_FUNCTION &&
                            ftype.pointer_level == 0 &&
                            ftype.array_size == 0) {
                            callee->as.member.base_depth = field_depth;
                            callee->as.member.emit_as_arrow =
                                receiver_is_pointer;
                            callee->as.member.resolved_decl = NULL;
                            return validate_func_type_call(
                                sema, node, callee, ftype, args);
                        }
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

                ASTNode *chosen = NULL;
                SemaType res = resolve_overload_call(sema, node, callee, cands,
                                                     cand_count, mname, args,
                                                     "método", &chosen);
                free(cands);
                if (chosen != NULL) {
                    if (chosen->as.func_decl.is_mutating &&
                        receiver_const_kind != 0) {
                        sema_report_error(
                            sema, callee->span,
                            receiver_const_kind == 2
                                ? "não é possível chamar método 'mutating' '%.*s' em método não 'mutating'"
                                : "não é possível chamar método 'mutating' '%.*s' em uma constante",
                            (int)mname->length,
                            mname->text != NULL ? mname->text : "");
                        set_resolved(callee, sema_type_error());
                        return set_resolved(node, sema_type_error());
                    }
                    if (!chosen->as.func_decl.defined || sema->in_default_param)
                        chosen->as.func_decl.needs_prototype = 1;
                    node->as.call.receiver_is_pointer = receiver_is_pointer;
                    if (chosen->as.func_decl.owner_struct != st)
                        node->as.call.receiver_needs_cast = 1;
                }
                return res;
            }

            if (callee == NULL || callee->kind != AST_IDENTIFIER) {
                if (callee == NULL) {
                    sema_report_error(sema, node->span,
                                      "expressão não é chamável");
                    return set_resolved(node, sema_type_error());
                }
                SemaType ctype = analyze_node(sema, callee);
                if (type_is_error(ctype))
                    return set_resolved(node, sema_type_error());
                if (ctype.kind == SEMA_TYPE_FUNCTION &&
                    ctype.pointer_level == 0 && ctype.array_size == 0)
                    return validate_func_type_call(sema, node, callee, ctype,
                                                   args);
                sema_report_error(sema, callee->span,
                                  "expressão não é chamável");
                return set_resolved(node, sema_type_error());
            }

            const Token *name = &callee->as.identifier.name;
            const SemaSymbol *sym = NULL;
            const SemaScope *sym_scope = find_symbol_scope(sema, name, &sym);
            if (sym == NULL) {
                sema_report_error(sema, callee->span,
                                  node->as.call.is_new
                                      ? "struct '%.*s' não declarada"
                                      : "função '%.*s' não declarada",
                                  (int)name->length,
                                  name->text != NULL ? name->text : "");
                set_resolved(callee, sema_type_error());
                return set_resolved(node, sema_type_error());
            }
            if (sym->kind == SEMA_SYMBOL_STRUCT && sym->declaration != NULL &&
                sym->declaration->kind == AST_STRUCT) {
                return validate_struct_ctor_call(sema, node, callee,
                                                 sym->declaration, name, args);
            }
            if (node->as.call.is_new) {
                sema_report_error(sema, callee->span,
                                  "'new' só pode ser usado para instanciar structs");
                set_resolved(callee, sema_type_error());
                return set_resolved(node, sema_type_error());
            }

            if (sym->kind == SEMA_SYMBOL_VAR &&
                sym->type.kind == SEMA_TYPE_FUNCTION &&
                sym->type.pointer_level == 0 &&
                sym->type.array_size == 0) {
                callee->as.identifier.resolved_decl = sym->declaration;
                return validate_func_type_call(sema, node, callee, sym->type,
                                               args);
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

            OverloadCandidate *cands = NULL;
            size_t cand_count = 0;
            if (!collect_scope_func_overloads(sema, sym_scope, name, 0, &cands,
                                              &cand_count)) {
                set_resolved(callee, sema_type_error());
                return set_resolved(node, sema_type_error());
            }
            if (cand_count == 0) {
                free(cands);
                set_resolved(callee, sema_type_error());
                return set_resolved(node, sema_type_error());
            }

            ASTNode *chosen = NULL;
            SemaType res = resolve_overload_call(sema, node, callee, cands,
                                                 cand_count, name, args,
                                                 "função", &chosen);
            free(cands);
            if (chosen != NULL && (!chosen->as.func_decl.defined ||
                                   sema->in_default_param))
                chosen->as.func_decl.needs_prototype = 1;
            return res;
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
            ASTNode *obj = node->as.member.object;
            if (obj == NULL) {
                return analyze_node_with_expected(
                    sema, node, sema_type_make(SEMA_TYPE_UNRESOLVED, 0));
            }
            if (obj->kind == AST_IDENTIFIER) {
                const SemaSymbol *sym =
                    sema_lookup(sema, &obj->as.identifier.name);
                if (sym != NULL && sym->kind == SEMA_SYMBOL_NAMESPACE) {
                    const Token *nsname = &obj->as.identifier.name;
                    const Token *mname = &node->as.member.member;
                    const SemaSymbol *msym =
                        scope_find_exported(sym->namespace_scope, mname);
                    if (msym == NULL) {
                        sema_report_error(sema, span_from_token(mname),
                                          "'%.*s' não encontrado no namespace '%.*s'",
                                          (int)mname->length,
                                          mname->text != NULL ? mname->text : "",
                                          (int)nsname->length,
                                          nsname->text != NULL ? nsname->text : "");
                        return set_resolved(node, sema_type_error());
                    }
                    if (msym->kind == SEMA_SYMBOL_FUNC) {
                        if (count_scope_funcs_same_name(sym->namespace_scope,
                                                        mname, 1) > 1) {
                            sema_report_error(sema, node->span,
                                              "função sobrecarregada '%.*s' não pode ser usada como valor",
                                              (int)mname->length,
                                              mname->text != NULL
                                                  ? mname->text
                                                  : "");
                            return set_resolved(node, sema_type_error());
                        }
                        ASTNode *decl = msym->declaration;
                        if (decl == NULL || decl->kind != AST_FUNC) {
                            sema_report_error(sema, node->span,
                                              "'%.*s' não é uma função",
                                              (int)mname->length,
                                              mname->text != NULL
                                                  ? mname->text
                                                  : "");
                            return set_resolved(node, sema_type_error());
                        }
                        if (!decl->as.func_decl.defined)
                            decl->as.func_decl.needs_prototype = 1;
                        node->as.member.resolved_decl = decl;
                        return set_resolved(node, type_from_func_decl(decl));
                    }
                    if (msym->kind == SEMA_SYMBOL_STRUCT) {
                        sema_report_error(sema, node->span,
                                          "tipo struct '%.*s' não pode ser usado como valor",
                                          (int)mname->length,
                                          mname->text != NULL ? mname->text : "");
                        return set_resolved(node, sema_type_error());
                    }
                    if (msym->kind == SEMA_SYMBOL_ENUM) {
                        sema_report_error(sema, node->span,
                                          "tipo enum '%.*s' não pode ser usado como valor",
                                          (int)mname->length,
                                          mname->text != NULL ? mname->text : "");
                        return set_resolved(node, sema_type_error());
                    }
                    node->as.member.resolved_decl = msym->declaration;
                    return set_resolved(node, msym->type);
                }
                if (sym != NULL && sym->kind == SEMA_SYMBOL_ENUM &&
                    sym->declaration != NULL &&
                    sym->declaration->kind == AST_ENUM) {
                    return resolve_enum_variant_node(
                        sema, node, sym->declaration, &node->as.member.member);
                }
                if (sym != NULL && sym->kind == SEMA_SYMBOL_STRUCT &&
                    sym->declaration != NULL &&
                    sym->declaration->kind == AST_STRUCT) {
                    return resolve_struct_const_node(
                        sema, node, sym->declaration, &node->as.member.member);
                }
            }
            if (obj->kind == AST_MEMBER && obj->as.member.object != NULL &&
                obj->as.member.object->kind == AST_IDENTIFIER) {
                const SemaSymbol *ns_sym =
                    sema_lookup(sema, &obj->as.member.object->as.identifier.name);
                if (ns_sym != NULL && ns_sym->kind == SEMA_SYMBOL_NAMESPACE &&
                    ns_sym->namespace_scope != NULL &&
                    obj->as.member.op.kind == TOKEN_DOT) {
                    const Token *ename = &obj->as.member.member;
                    const SemaSymbol *esym =
                        scope_find_exported(ns_sym->namespace_scope, ename);
                    if (esym != NULL && esym->kind == SEMA_SYMBOL_ENUM &&
                        esym->declaration != NULL &&
                        esym->declaration->kind == AST_ENUM) {
                        return resolve_enum_variant_node(
                            sema, node, esym->declaration,
                            &node->as.member.member);
                    }
                    if (esym != NULL && esym->kind == SEMA_SYMBOL_STRUCT &&
                        esym->declaration != NULL &&
                        esym->declaration->kind == AST_STRUCT) {
                        return resolve_struct_const_node(
                            sema, node, esym->declaration,
                            &node->as.member.member);
                    }
                }
            }

            SemaType obj_type = analyze_node(sema, obj);
            if (type_is_error(obj_type))
                return set_resolved(node, sema_type_error());

            Token op = node->as.member.op;
            if (op.kind == TOKEN_DOT) {
                if (obj_type.kind == SEMA_TYPE_NAMED &&
                    obj_type.pointer_level == 1 &&
                    obj_type.array_size == 0) {
                    node->as.member.emit_as_arrow = 1;
                } else if (obj_type.kind == SEMA_TYPE_NAMED &&
                           obj_type.pointer_level == 0 &&
                           obj_type.array_size == 0) {
                    node->as.member.emit_as_arrow = 0;
                } else {
                    char buf[64];
                    sema_type_format(obj_type, buf, sizeof buf);
                    sema_report_error(sema, node->span,
                                      "operador '.' exige struct ou ponteiro para struct, recebido '%s'",
                                      buf);
                    return set_resolved(node, sema_type_error());
                }
            } else {
                return set_resolved(node, sema_type_error());
            }

            const ASTNode *st = obj_type.struct_decl;
            if (st == NULL || st->kind != AST_STRUCT) {
                const SemaSymbol *sym = sema_lookup(sema, &obj_type.name);
                if (sym != NULL && sym->kind == SEMA_SYMBOL_STRUCT &&
                    sym->declaration != NULL &&
                    sym->declaration->kind == AST_STRUCT)
                    st = sym->declaration;
            }
            if (st == NULL) {
                sema_report_error(sema, node->span,
                                  "tipo struct '%.*s' não declarado",
                                  (int)obj_type.name.length,
                                  obj_type.name.text != NULL ? obj_type.name.text : "");
                return set_resolved(node, sema_type_error());
            }

            unsigned int base_depth = 0;
            const ASTNode *field =
                find_struct_field_with_depth(st,
                                             &node->as.member.member,
                                             &base_depth);
            if (field == NULL) {
                const Token *mname = &node->as.member.member;
                if (find_own_struct_const(st, mname) != NULL) {
                    sema_report_error(sema, span_from_token(mname),
                                      "constante '%.*s' da struct '%.*s' deve ser acessada pelo tipo",
                                      (int)mname->length,
                                      mname->text != NULL ? mname->text : "",
                                      (int)obj_type.name.length,
                                      obj_type.name.text != NULL
                                          ? obj_type.name.text
                                          : "");
                } else if (find_struct_method_inherited(st, mname) != NULL) {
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

            if (type_is_array(target)) {
                sema_report_error(sema, node->as.cast.target_type->span,
                                  "não é possível converter para tipo array");
                return set_resolved(node, sema_type_error());
            }

            if (target.kind == SEMA_TYPE_VOID && target.pointer_level == 0)
                return set_resolved(node, target);

            if (type_is_pointer(target) && type_is_array(expr_type))
                return set_resolved(node, target);

            if ((type_is_scalar(target) || type_is_enum(target)) &&
                (type_is_scalar(expr_type) || type_is_enum(expr_type)))
                return set_resolved(node, target);

            if (target.kind == SEMA_TYPE_NAMED && target.pointer_level == 0 &&
                target.array_size == 0 &&
                expr_type.kind == SEMA_TYPE_NAMED &&
                expr_type.pointer_level == 0 &&
                expr_type.array_size == 0) {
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
            if (sema->current_scope != sema->global_scope) {
                sema_report_error(sema, node->span,
                                  "declaração de extension só é permitida no escopo global");
                return set_resolved(node, sema_type_error());
            }
            return set_resolved(node, sema_type_make(SEMA_TYPE_VOID, 0));

        case AST_ENUM:
            if (sema->current_scope != sema->global_scope) {
                sema_report_error(sema, node->span,
                                  "declaração de enum só é permitida no escopo global");
                return set_resolved(node, sema_type_error());
            }
            return set_resolved(node, sema_type_make(SEMA_TYPE_VOID, 0));

        case AST_IMPORT:
            if (sema->current_scope != sema->global_scope) {
                sema_report_error(sema, node->span,
                                  "declaração de import só é permitida no escopo global");
                return set_resolved(node, sema_type_error());
            }
            return set_resolved(node, sema_type_make(SEMA_TYPE_VOID, 0));

        case AST_SIZEOF: {
            if (node->as.sizeof_expr.target_type != NULL) {
                SemaType t =
                    sema_resolve_type(sema, node->as.sizeof_expr.target_type);
                if (!type_is_error(t) && t.kind == SEMA_TYPE_VOID &&
                    t.pointer_level == 0 && t.array_size == 0) {
                    sema_report_error(sema, node->as.sizeof_expr.target_type->span,
                                      "não é possível calcular 'sizeof' de 'void'");
                    return set_resolved(node, sema_type_error());
                }
                if (type_is_error(t))
                    return set_resolved(node, sema_type_error());
                node->as.sizeof_expr.resolved_target_type = t;
                node->as.sizeof_expr.has_resolved_type = 1;
                return set_resolved(node, sema_type_make(SEMA_TYPE_USIZE, 0));
            }

            ASTNode *expr = node->as.sizeof_expr.expr;
            if (expr != NULL && expr->kind == AST_INDEX) {
                ASTNode *obj = expr->as.index_expr.object;
                SemaType base_type = sema_type_make(SEMA_TYPE_UNRESOLVED, 0);
                if (obj != NULL && obj->kind == AST_IDENTIFIER) {
                    const SemaSymbol *sym =
                        sema_lookup(sema, &obj->as.identifier.name);
                    if (sym != NULL &&
                        (sym->kind == SEMA_SYMBOL_STRUCT ||
                         sym->kind == SEMA_SYMBOL_ENUM))
                        base_type = sym->type;
                } else if (obj != NULL && obj->kind == AST_MEMBER &&
                           obj->as.member.object != NULL &&
                           obj->as.member.object->kind == AST_IDENTIFIER &&
                           obj->as.member.op.kind == TOKEN_DOT) {
                    const SemaSymbol *ns_sym = sema_lookup(
                        sema, &obj->as.member.object->as.identifier.name);
                    if (ns_sym != NULL &&
                        ns_sym->kind == SEMA_SYMBOL_NAMESPACE &&
                        ns_sym->namespace_scope != NULL) {
                        const SemaSymbol *msym = scope_find_exported(
                            ns_sym->namespace_scope, &obj->as.member.member);
                        if (msym != NULL &&
                            (msym->kind == SEMA_SYMBOL_STRUCT ||
                             msym->kind == SEMA_SYMBOL_ENUM))
                            base_type = msym->type;
                    }
                }
                if (base_type.kind != SEMA_TYPE_UNRESOLVED) {
                    size_t arr_sz = 0;
                    if (!resolve_array_size(sema, expr->as.index_expr.index,
                                            &arr_sz))
                        return set_resolved(node, sema_type_error());
                    base_type.array_size = arr_sz;
                    node->as.sizeof_expr.resolved_target_type = base_type;
                    node->as.sizeof_expr.has_resolved_type = 1;
                    return set_resolved(node,
                                        sema_type_make(SEMA_TYPE_USIZE, 0));
                }
            }
            if (expr != NULL && expr->kind == AST_IDENTIFIER) {
                const SemaSymbol *sym =
                    sema_lookup(sema, &expr->as.identifier.name);
                if (sym != NULL &&
                    (sym->kind == SEMA_SYMBOL_STRUCT ||
                     sym->kind == SEMA_SYMBOL_ENUM)) {
                    node->as.sizeof_expr.resolved_target_type = sym->type;
                    node->as.sizeof_expr.has_resolved_type = 1;
                    return set_resolved(node,
                                        sema_type_make(SEMA_TYPE_USIZE, 0));
                }
            }
            if (expr != NULL && expr->kind == AST_MEMBER &&
                expr->as.member.object != NULL &&
                expr->as.member.object->kind == AST_IDENTIFIER &&
                expr->as.member.op.kind == TOKEN_DOT) {
                const SemaSymbol *ns_sym =
                    sema_lookup(sema, &expr->as.member.object->as.identifier.name);
                if (ns_sym != NULL && ns_sym->kind == SEMA_SYMBOL_NAMESPACE &&
                    ns_sym->namespace_scope != NULL) {
                    const SemaSymbol *msym = scope_find_exported(
                        ns_sym->namespace_scope, &expr->as.member.member);
                    if (msym != NULL &&
                        (msym->kind == SEMA_SYMBOL_STRUCT ||
                         msym->kind == SEMA_SYMBOL_ENUM)) {
                        node->as.sizeof_expr.resolved_target_type = msym->type;
                        node->as.sizeof_expr.has_resolved_type = 1;
                        return set_resolved(node,
                                            sema_type_make(SEMA_TYPE_USIZE, 0));
                    }
                }
            }

            SemaType et = analyze_node(sema, expr);
            if (type_is_error(et))
                return set_resolved(node, sema_type_error());
            if (et.kind == SEMA_TYPE_VOID && et.pointer_level == 0) {
                sema_report_error(sema, expr != NULL ? expr->span : node->span,
                                  "não é possível calcular 'sizeof' de 'void'");
                return set_resolved(node, sema_type_error());
            }
            return set_resolved(node, sema_type_make(SEMA_TYPE_USIZE, 0));
        }

        case AST_ALLOC: {
            SemaType elem =
                sema_resolve_type(sema, node->as.alloc_expr.target_type);
            if (!type_is_error(elem) && type_is_array(elem)) {
                sema_report_error(sema, node->as.alloc_expr.target_type->span,
                                  "não é possível usar tipo array em 'alloc'; use 'alloc(Tipo, quantidade)'");
                elem = sema_type_error();
            } else if (!type_is_error(elem) && elem.kind == SEMA_TYPE_VOID &&
                       elem.pointer_level == 0) {
                sema_report_error(sema, node->as.alloc_expr.target_type->span,
                                  "não é possível alocar tipo 'void'");
                elem = sema_type_error();
            }

            if (node->as.alloc_expr.count != NULL) {
                SemaType ct = analyze_node(sema, node->as.alloc_expr.count);
                if (!type_is_error(ct) && !type_is_integer(ct)) {
                    char buf[64];
                    sema_type_format(ct, buf, sizeof buf);
                    sema_report_error(sema, node->as.alloc_expr.count->span,
                                      "quantidade em 'alloc' exige tipo inteiro, recebido '%s'",
                                      buf);
                    return set_resolved(node, sema_type_error());
                }
                if (type_is_error(ct))
                    return set_resolved(node, sema_type_error());
            }

            if (type_is_error(elem))
                return set_resolved(node, sema_type_error());
            if (elem.pointer_level == UINT_MAX) {
                sema_report_error(sema, node->span,
                                  "nível de ponteiro excede o limite suportado");
                return set_resolved(node, sema_type_error());
            }

            node->as.alloc_expr.resolved_elem_type = elem;
            SemaType ptr_type = elem;
            ptr_type.pointer_level++;
            return set_resolved(node, ptr_type);
        }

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

static void predeclare_struct_name(Sema *sema, ASTNode *node,
                                   const char *c_prefix) {
    if (sema == NULL || node == NULL || node->kind != AST_STRUCT || sema->oom)
        return;

    node->as.struct_decl.c_prefix = c_prefix;
    node->as.struct_decl.owner_scope = sema->global_scope;
    if (!sema_declare_struct(sema, node->as.struct_decl.name, node))
        node->as.struct_decl.duplicate = 1;
}

static void predeclare_enum_name(Sema *sema, ASTNode *node,
                                 const char *c_prefix) {
    if (sema == NULL || node == NULL || node->kind != AST_ENUM || sema->oom)
        return;

    node->as.enum_decl.c_prefix = c_prefix;
    node->as.enum_decl.owner_scope = sema->global_scope;
    if (!sema_declare_enum(sema, node->as.enum_decl.name, node))
        node->as.enum_decl.duplicate = 1;
}

static int is_enum_const_expr(const ASTNode *node) {
    if (node == NULL)
        return 0;
    switch (node->kind) {
        case AST_LITERAL:
            return node->as.literal.value.kind == TOKEN_INT;
        case AST_GROUP:
            return is_enum_const_expr(node->as.group.expression);
        case AST_CAST:
            return is_enum_const_expr(node->as.cast.expression);
        case AST_OPERATOR: {
            TokenKind k = node->as.operator.symbol.kind;
            if (node->as.operator.left == NULL) {
                return (k == TOKEN_PLUS || k == TOKEN_MINUS) &&
                       is_enum_const_expr(node->as.operator.right);
            }
            if (node->as.operator.right == NULL)
                return 0;
            return (k == TOKEN_PLUS || k == TOKEN_MINUS ||
                    k == TOKEN_STAR || k == TOKEN_SLASH ||
                    k == TOKEN_PERCENT) &&
                   is_enum_const_expr(node->as.operator.left) &&
                   is_enum_const_expr(node->as.operator.right);
        }
        case AST_MEMBER:
            return node->as.member.resolved_decl != NULL &&
                   node->as.member.resolved_decl->kind == AST_ENUM_VARIANT;
        default:
            return 0;
    }
}

static void analyze_enum_decl(Sema *sema, ASTNode *node) {
    if (sema == NULL || node == NULL || node->kind != AST_ENUM ||
        node->as.enum_decl.duplicate || sema->oom)
        return;

    const Token *ename = &node->as.enum_decl.name;
    ASTList *variants = node->as.enum_decl.variants;
    if (variants == NULL || variants->size == 0) {
        sema_report_error(sema, node->span,
                          "enum '%.*s' deve possuir ao menos um valor",
                          (int)ename->length,
                          ename->text != NULL ? ename->text : "");
        return;
    }

    for (size_t i = 0; i < variants->size && !sema->oom; i++) {
        ASTNode *v = variants->items[i];
        if (v == NULL || v->kind != AST_ENUM_VARIANT)
            continue;

        const DiagnosticSource *prev_source = sema->source;
        SemaScope *prev_global = sema->global_scope;
        SemaScope *prev_current = sema->current_scope;
        if (v->as.enum_variant.owner_source != NULL)
            sema->source = v->as.enum_variant.owner_source;
        if (v->as.enum_variant.owner_scope != NULL) {
            sema->global_scope = v->as.enum_variant.owner_scope;
            sema->current_scope = v->as.enum_variant.owner_scope;
        }

        v->as.enum_variant.owner_enum = node;
        const Token *vname = &v->as.enum_variant.name;

        int dup = 0;
        for (size_t j = 0; j < i; j++) {
            const ASTNode *prev = variants->items[j];
            if (prev != NULL && prev->kind == AST_ENUM_VARIANT &&
                token_text_equals(&prev->as.enum_variant.name, vname)) {
                sema_report_error(sema, span_from_token(vname),
                                  "valor '%.*s' duplicado no enum '%.*s'",
                                  (int)vname->length,
                                  vname->text != NULL ? vname->text : "",
                                  (int)ename->length,
                                  ename->text != NULL ? ename->text : "");
                dup = 1;
                break;
            }
        }
        if (!dup) {
            if (v->as.enum_variant.value != NULL) {
                SemaType vt = analyze_node(sema, v->as.enum_variant.value);
                if (!type_is_error(vt) &&
                    ((!type_is_integer(vt) && !type_is_enum(vt)) ||
                     !is_enum_const_expr(v->as.enum_variant.value))) {
                    sema_report_error(sema, v->as.enum_variant.value->span,
                                      "valor do enum '%.*s' deve ser uma expressão inteira constante",
                                      (int)ename->length,
                                      ename->text != NULL ? ename->text : "");
                }
            }

            v->as.enum_variant.defined = 1;
        }

        sema->source = prev_source;
        sema->global_scope = prev_global;
        sema->current_scope = prev_current;
    }
}

static void predeclare_struct_base(Sema *sema, ASTNode *node) {
    if (sema == NULL || node == NULL || node->kind != AST_STRUCT ||
        node->as.struct_decl.duplicate || sema->oom)
        return;

    ASTNode *base_type = node->as.struct_decl.base_type;
    if (base_type == NULL)
        return;

    const Token *ns = &base_type->as.type.namespace_name;
    const Token *bname = &base_type->as.type.name;
    int reported = 0;
    const SemaSymbol *sym =
        lookup_maybe_qualified(sema, ns, bname, base_type->span, &reported);
    if (sym == NULL) {
        if (!reported) {
            if (ns->text != NULL && ns->length > 0) {
                sema_report_error(sema, base_type->span,
                                  "struct base '%.*s' não declarada no namespace '%.*s'",
                                  (int)bname->length,
                                  bname->text != NULL ? bname->text : "",
                                  (int)ns->length, ns->text);
            } else {
                sema_report_error(sema, base_type->span,
                                  "struct base '%.*s' não declarada",
                                  (int)bname->length,
                                  bname->text != NULL ? bname->text : "");
            }
        }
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
    const DiagnosticSource *prev_source = sema->source;
    SemaScope *prev_global = sema->global_scope;
    SemaScope *prev_current = sema->current_scope;
    if (field->as.field.owner_source != NULL)
        sema->source = field->as.field.owner_source;
    if (field->as.field.owner_scope != NULL) {
        sema->global_scope = field->as.field.owner_scope;
        sema->current_scope = field->as.field.owner_scope;
    }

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

    sema->source = prev_source;
    sema->global_scope = prev_global;
    sema->current_scope = prev_current;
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

        const DiagnosticSource *prev_source = sema->source;
        if (field->as.field.owner_source != NULL)
            sema->source = field->as.field.owner_source;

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

        sema->source = prev_source;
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
            const ASTNode *dep = ftype.struct_decl;
            if (dep == NULL) {
                const SemaSymbol *sym = sema_lookup(sema, &ftype.name);
                if (sym != NULL && sym->kind == SEMA_SYMBOL_STRUCT)
                    dep = sym->declaration;
            }
            if (dep != NULL &&
                struct_contains_target(sema, target, dep, stack, depth + 1))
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

    const ASTNode *dep = ftype.struct_decl;
    if (dep == NULL) {
        const SemaSymbol *sym = sema_lookup(sema, &ftype.name);
        if (sym != NULL && sym->kind == SEMA_SYMBOL_STRUCT)
            dep = sym->declaration;
    }
    const ASTNode *stack[64];
    if (dep != NULL &&
        struct_contains_target(sema, owner_struct, dep, stack, 0)) {
        const DiagnosticSource *prev_source = sema->source;
        if (field->as.field.owner_source != NULL)
            sema->source = field->as.field.owner_source;

        const Token *fname = &field->as.field.name;
        const Token *sname = &owner_struct->as.struct_decl.name;
        sema_report_error(sema, field->span,
                          "campo '%.*s' não pode incluir a struct '%.*s' por valor (ciclo de tipos)",
                          (int)fname->length,
                          fname->text != NULL ? fname->text : "",
                          (int)sname->length,
                          sname->text != NULL ? sname->text : "");
        set_resolved(field, sema_type_error());
        sema->source = prev_source;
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
            SemaType ptype;
            if (param->as.param.declared_type != NULL &&
                param->as.param.declared_type->as.type.is_unsized_array) {
                ptype = resolve_type_node(sema, param->as.param.declared_type, 1);
                if (!type_is_error(ptype)) {
                    if (ptype.pointer_level == UINT_MAX) {
                        sema_report_error(sema,
                                          param->as.param.declared_type->span,
                                          "nível de ponteiro excede o limite suportado");
                        ptype = sema_type_error();
                    } else {
                        ptype.pointer_level++;
                    }
                    set_resolved(param->as.param.declared_type, ptype);
                }
            } else {
                ptype = sema_resolve_type(sema, param->as.param.declared_type);
                if (ptype.kind == SEMA_TYPE_VOID && ptype.pointer_level == 0) {
                    const Token *pname = &param->as.param.name;
                    sema_report_error(sema, param->as.param.declared_type->span,
                                      "parâmetro '%.*s' não pode ter tipo 'void'",
                                      (int)pname->length,
                                      pname->text != NULL ? pname->text : "");
                    ptype = sema_type_error();
                }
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
    if (node->as.func_decl.return_type != NULL) {
        ret_type = sema_resolve_type(sema, node->as.func_decl.return_type);
        if (!type_is_error(ret_type) && type_is_array(ret_type)) {
            sema_report_error(sema, node->as.func_decl.return_type->span,
                              "função não pode retornar um array fixo");
            ret_type = sema_type_error();
        }
    } else {
        ret_type = sema_type_make(SEMA_TYPE_VOID, 0);
    }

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

        const DiagnosticSource *prev_source = sema->source;
        SemaScope *prev_global = sema->global_scope;
        SemaScope *prev_current = sema->current_scope;
        if (method->as.func_decl.owner_source != NULL)
            sema->source = method->as.func_decl.owner_source;
        if (method->as.func_decl.owner_scope != NULL) {
            sema->global_scope = method->as.func_decl.owner_scope;
            sema->current_scope = method->as.func_decl.owner_scope;
        }

        method->as.func_decl.owner_struct = node;
        const Token *mname = &method->as.func_decl.name;

        if (method->as.func_decl.is_operator) {
            sema_report_error(sema, span_from_token(mname),
                              "sobrecarga de operador '%.*s' deve ser declarada no escopo global",
                              (int)mname->length,
                              mname->text != NULL ? mname->text : "");
            method->as.func_decl.duplicate = 1;
            predeclare_func_signature(sema, method);
            sema->source = prev_source;
            sema->global_scope = prev_global;
            sema->current_scope = prev_current;
            continue;
        }

        predeclare_func_signature(sema, method);

        if (find_struct_field(node, mname) != NULL) {
            sema_report_error(sema, span_from_token(mname),
                              "método '%.*s' conflita com campo de mesmo nome na struct '%.*s'",
                              (int)mname->length,
                              mname->text != NULL ? mname->text : "",
                              (int)sname->length,
                              sname->text != NULL ? sname->text : "");
            method->as.func_decl.duplicate = 1;
        } else {
            int has_overload = 0;
            for (size_t j = 0; j < i; j++) {
                ASTNode *prev = methods->items[j];
                if (prev == NULL || prev->kind != AST_FUNC ||
                    prev->as.func_decl.duplicate ||
                    !token_text_equals(&prev->as.func_decl.name, mname))
                    continue;
                if (func_signatures_equal(prev, method) ||
                    (prev->as.func_decl.is_extern &&
                     method->as.func_decl.is_extern)) {
                    sema_report_error(sema, span_from_token(mname),
                                      "método '%.*s' duplicado na struct '%.*s'",
                                      (int)mname->length,
                                      mname->text != NULL ? mname->text : "",
                                      (int)sname->length,
                                      sname->text != NULL ? sname->text : "");
                    method->as.func_decl.duplicate = 1;
                    break;
                }
                has_overload = 1;
            }
            if (!method->as.func_decl.duplicate && has_overload) {
                unsigned int max_id = 0;
                for (size_t j = 0; j < i; j++) {
                    ASTNode *prev = methods->items[j];
                    if (prev == NULL || prev->kind != AST_FUNC ||
                        prev->as.func_decl.duplicate ||
                        prev->as.func_decl.is_extern ||
                        !token_text_equals(&prev->as.func_decl.name, mname))
                        continue;
                    if (prev->as.func_decl.overload_id == 0)
                        prev->as.func_decl.overload_id = 1;
                    if (prev->as.func_decl.overload_id > max_id)
                        max_id = prev->as.func_decl.overload_id;
                }
                if (!method->as.func_decl.is_extern)
                    method->as.func_decl.overload_id = max_id + 1;
            }
        }

        sema->source = prev_source;
        sema->global_scope = prev_global;
        sema->current_scope = prev_current;
    }
}

static void merge_enum_extension(Sema *sema, ASTNode *node, ASTNode *target) {
    const Token *tname = &node->as.extension_decl.target_name;
    ASTList *ext_fields = node->as.extension_decl.fields;
    ASTList *ext_methods = node->as.extension_decl.methods;
    ASTList *ext_constants = node->as.extension_decl.constants;

    const ASTNode *bad = NULL;
    if (ext_fields != NULL && ext_fields->size > 0)
        bad = ext_fields->items[0];
    else if (ext_methods != NULL && ext_methods->size > 0)
        bad = ext_methods->items[0];
    else if (ext_constants != NULL && ext_constants->size > 0)
        bad = ext_constants->items[0];

    if (bad != NULL) {
        sema_report_error(sema, bad->span.length > 0 ? bad->span : node->span,
                          "extension de enum '%.*s' aceita apenas novas variantes",
                          (int)tname->length,
                          tname->text != NULL ? tname->text : "");
        set_resolved(node, sema_type_error());
        return;
    }

    ASTList *ext_variants = node->as.extension_decl.variants;
    if (ext_variants != NULL && target->as.enum_decl.variants != NULL) {
        for (size_t i = 0; i < ext_variants->size; i++) {
            ASTNode *v = ext_variants->items[i];
            if (v == NULL)
                continue;
            v->as.enum_variant.owner_source = sema->source;
            v->as.enum_variant.owner_scope = sema->global_scope;
            if (!ast_list_push(target->as.enum_decl.variants, v)) {
                sema->oom = 1;
                return;
            }
            ext_variants->items[i] = NULL;
        }
    }
}

static void merge_extension_decl(Sema *sema, ASTNode *node) {
    if (sema == NULL || node == NULL || node->kind != AST_EXTENSION || sema->oom)
        return;

    const Token *ns = &node->as.extension_decl.namespace_name;
    const Token *tname = &node->as.extension_decl.target_name;
    int reported = 0;
    const SemaSymbol *sym =
        lookup_maybe_qualified(sema, ns, tname, span_from_token(tname), &reported);
    if (sym == NULL) {
        if (!reported) {
            if (ns->text != NULL && ns->length > 0) {
                sema_report_error(sema, span_from_token(tname),
                                  "tipo '%.*s' não declarado no namespace '%.*s' para extension",
                                  (int)tname->length,
                                  tname->text != NULL ? tname->text : "",
                                  (int)ns->length, ns->text);
            } else {
                sema_report_error(sema, span_from_token(tname),
                                  "struct '%.*s' não declarada para extension",
                                  (int)tname->length,
                                  tname->text != NULL ? tname->text : "");
            }
        }
        set_resolved(node, sema_type_error());
        return;
    }

    if (sym->kind == SEMA_SYMBOL_ENUM && sym->declaration != NULL &&
        sym->declaration->kind == AST_ENUM) {
        merge_enum_extension(sema, node, sym->declaration);
        return;
    }

    if (sym->kind != SEMA_SYMBOL_STRUCT || sym->declaration == NULL ||
        sym->declaration->kind != AST_STRUCT) {
        sema_report_error(sema, span_from_token(tname),
                          "'%.*s' não é uma struct ou enum",
                          (int)tname->length,
                          tname->text != NULL ? tname->text : "");
        set_resolved(node, sema_type_error());
        return;
    }

    ASTList *ext_variants = node->as.extension_decl.variants;
    if (ext_variants != NULL && ext_variants->size > 0) {
        SourceSpan err_span = ext_variants->items[0] != NULL
            ? ext_variants->items[0]->span
            : node->span;
        sema_report_error(sema, err_span,
                          "extension de struct '%.*s' não pode declarar variantes de enum",
                          (int)tname->length,
                          tname->text != NULL ? tname->text : "");
        set_resolved(node, sema_type_error());
        return;
    }

    ASTNode *target = sym->declaration;
    ASTList *ext_fields = node->as.extension_decl.fields;
    if (ext_fields != NULL && target->as.struct_decl.fields != NULL) {
        for (size_t i = 0; i < ext_fields->size; i++) {
            ASTNode *field = ext_fields->items[i];
            if (field == NULL)
                continue;
            field->as.field.owner_source = sema->source;
            field->as.field.owner_scope = sema->global_scope;
            if (!ast_list_push(target->as.struct_decl.fields, field)) {
                sema->oom = 1;
                return;
            }
            ext_fields->items[i] = NULL;
        }
    }

    ASTList *ext_methods = node->as.extension_decl.methods;
    if (ext_methods != NULL && target->as.struct_decl.methods != NULL) {
        for (size_t i = 0; i < ext_methods->size; i++) {
            ASTNode *method = ext_methods->items[i];
            if (method == NULL)
                continue;
            method->as.func_decl.owner_source = sema->source;
            method->as.func_decl.owner_scope = sema->global_scope;
            method->as.func_decl.c_prefix = target->as.struct_decl.c_prefix;
            if (!ast_list_push(target->as.struct_decl.methods, method)) {
                sema->oom = 1;
                return;
            }
            ext_methods->items[i] = NULL;
        }
    }

    ASTList *ext_constants = node->as.extension_decl.constants;
    if (ext_constants != NULL && target->as.struct_decl.constants != NULL) {
        for (size_t i = 0; i < ext_constants->size; i++) {
            ASTNode *cvar = ext_constants->items[i];
            if (cvar == NULL)
                continue;
            cvar->as.variable.owner_source = sema->source;
            cvar->as.variable.owner_scope = sema->global_scope;
            cvar->as.variable.owner_struct = target;
            cvar->as.variable.c_prefix = target->as.struct_decl.c_prefix;
            if (!ast_list_push(target->as.struct_decl.constants, cvar)) {
                sema->oom = 1;
                return;
            }
            ext_constants->items[i] = NULL;
        }
    }
}

static void analyze_struct_constants(Sema *sema, ASTNode *node) {
    if (sema == NULL || node == NULL || node->kind != AST_STRUCT ||
        node->as.struct_decl.duplicate || sema->oom)
        return;

    ASTList *constants = node->as.struct_decl.constants;
    if (constants == NULL)
        return;

    const Token *sname = &node->as.struct_decl.name;
    for (size_t i = 0; i < constants->size && !sema->oom; i++) {
        ASTNode *c = constants->items[i];
        if (c == NULL || c->kind != AST_VARIABLE)
            continue;

        const DiagnosticSource *prev_source = sema->source;
        SemaScope *prev_global = sema->global_scope;
        SemaScope *prev_current = sema->current_scope;
        if (c->as.variable.owner_source != NULL)
            sema->source = c->as.variable.owner_source;
        if (c->as.variable.owner_scope != NULL) {
            sema->global_scope = c->as.variable.owner_scope;
            sema->current_scope = c->as.variable.owner_scope;
        }

        c->as.variable.owner_struct = node;
        c->as.variable.c_prefix = node->as.struct_decl.c_prefix;
        const Token *cname = &c->as.variable.name;

        int conflict = 0;
        if (find_struct_field(node, cname) != NULL) {
            sema_report_error(sema, span_from_token(cname),
                              "constante '%.*s' conflita com campo de mesmo nome na struct '%.*s'",
                              (int)cname->length,
                              cname->text != NULL ? cname->text : "",
                              (int)sname->length,
                              sname->text != NULL ? sname->text : "");
            conflict = 1;
        } else if (find_own_struct_method(node, cname) != NULL) {
            sema_report_error(sema, span_from_token(cname),
                              "constante '%.*s' conflita com método de mesmo nome na struct '%.*s'",
                              (int)cname->length,
                              cname->text != NULL ? cname->text : "",
                              (int)sname->length,
                              sname->text != NULL ? sname->text : "");
            conflict = 1;
        } else {
            for (size_t j = 0; j < i; j++) {
                const ASTNode *prev = constants->items[j];
                if (prev != NULL && prev->kind == AST_VARIABLE &&
                    token_text_equals(&prev->as.variable.name, cname)) {
                    sema_report_error(sema, span_from_token(cname),
                                      "constante '%.*s' duplicada na struct '%.*s'",
                                      (int)cname->length,
                                      cname->text != NULL ? cname->text : "",
                                      (int)sname->length,
                                      sname->text != NULL ? sname->text : "");
                    conflict = 1;
                    break;
                }
            }
        }

        SemaType c_type = sema_type_error();
        if (c->as.variable.declared_type != NULL) {
            if (c->as.variable.declared_type->as.type.is_unsized_array) {
                c_type = analyze_unsized_array_var(
                    sema, c->as.variable.declared_type,
                    c->as.variable.initializer, c->span);
            } else {
                c_type = sema_resolve_type(sema, c->as.variable.declared_type);
                if (c_type.kind == SEMA_TYPE_VOID && c_type.pointer_level == 0) {
                    sema_report_error(sema, c->as.variable.declared_type->span,
                                      "constante não pode ter tipo 'void'");
                    c_type = sema_type_error();
                }
                if (c->as.variable.initializer != NULL) {
                    SemaType init_type = analyze_node_with_expected(
                        sema, c->as.variable.initializer, c_type);
                    if (!type_is_error(c_type) && type_is_array(c_type) &&
                        unwrap_array_literal(c->as.variable.initializer) == NULL) {
                        sema_report_error(sema, c->as.variable.initializer->span,
                                          "array só pode ser inicializado com literal '[...]'");
                    } else if (!type_is_error(c_type) && !type_is_error(init_type) &&
                               !type_is_assignable_expr(c_type, init_type,
                                                        c->as.variable.initializer)) {
                        char tbuf[64], ibuf[64];
                        sema_type_format(c_type, tbuf, sizeof tbuf);
                        sema_type_format(init_type, ibuf, sizeof ibuf);
                        sema_report_error(sema, c->as.variable.initializer->span,
                                          "não é possível inicializar constante do tipo '%s' com '%s'",
                                          tbuf, ibuf);
                    }
                }
            }
        } else if (c->as.variable.initializer != NULL) {
            SemaType init_type = analyze_node(sema, c->as.variable.initializer);
            if (init_type.kind == SEMA_TYPE_VOID && init_type.pointer_level == 0 &&
                init_type.array_size == 0) {
                sema_report_error(sema, c->span,
                                  "não é possível inferir tipo 'void' para constante");
                c_type = sema_type_error();
            } else if (type_is_array(init_type) &&
                       unwrap_array_literal(c->as.variable.initializer) == NULL) {
                sema_report_error(sema, c->as.variable.initializer->span,
                                  "não é possível copiar array diretamente; use um ponteiro ou literal '[...]'");
                c_type = sema_type_error();
            } else {
                c_type = init_type;
            }
        }

        set_resolved(c, c_type);
        if (!conflict)
            c->as.variable.defined = 1;

        sema->source = prev_source;
        sema->global_scope = prev_global;
        sema->current_scope = prev_current;
    }
}

static int validate_operator_decl(Sema *sema, ASTNode *node) {
    const Token *op = &node->as.func_decl.name;
    ASTList *params = node->as.func_decl.params;
    size_t param_count = params != NULL ? params->size : 0;

    if (op->kind == TOKEN_NOT) {
        if (param_count != 1) {
            sema_report_error(sema, span_from_token(op),
                              "operador unário '%.*s' exige exatamente 1 parâmetro",
                              (int)op->length, op->text != NULL ? op->text : "");
            return 0;
        }
    } else if (op->kind == TOKEN_PLUS || op->kind == TOKEN_MINUS) {
        if (param_count != 1 && param_count != 2) {
            sema_report_error(sema, span_from_token(op),
                              "operador '%.*s' exige 1 ou 2 parâmetros",
                              (int)op->length, op->text != NULL ? op->text : "");
            return 0;
        }
    } else if (param_count != 2) {
        sema_report_error(sema, span_from_token(op),
                          "operador binário '%.*s' exige exatamente 2 parâmetros",
                          (int)op->length, op->text != NULL ? op->text : "");
        return 0;
    }

    int has_named_param = 0;
    int has_param_error = 0;
    for (size_t i = 0; i < param_count; i++) {
        ASTNode *param = params->items[i];
        if (param == NULL || param->kind != AST_PARAM)
            continue;
        if (param->as.param.default_value != NULL) {
            sema_report_error(sema, param->span,
                              "parâmetro de operador '%.*s' não pode ter valor padrão",
                              (int)op->length, op->text != NULL ? op->text : "");
            return 0;
        }
        if (type_is_error(param->resolved_type))
            has_param_error = 1;
        else if (param->resolved_type.kind == SEMA_TYPE_NAMED)
            has_named_param = 1;
    }

    if (!has_named_param && !has_param_error) {
        sema_report_error(sema, span_from_token(op),
                          "sobrecarga do operador '%.*s' exige pelo menos um parâmetro do tipo struct",
                          (int)op->length, op->text != NULL ? op->text : "");
        return 0;
    }

    return 1;
}

static void predeclare_function(Sema *sema, ASTNode *node, const char *c_prefix) {
    if (sema == NULL || node == NULL || node->kind != AST_FUNC || sema->oom)
        return;

    if (node->as.func_decl.is_mutating) {
        sema_report_error(sema, node->span,
                          "modificador 'mutating' só pode ser usado em métodos de struct");
        node->as.func_decl.duplicate = 1;
        return;
    }

    node->as.func_decl.c_prefix = c_prefix;
    node->as.func_decl.owner_source = sema->source;
    node->as.func_decl.owner_scope = sema->global_scope;
    if (node->as.func_decl.is_extern)
        node->as.func_decl.defined = 1;
    predeclare_func_signature(sema, node);

    if (node->as.func_decl.is_operator && !validate_operator_decl(sema, node)) {
        node->as.func_decl.duplicate = 1;
        return;
    }

    if (!sema_declare_func(sema, node->as.func_decl.name,
                           node->as.func_decl.resolved_return_type, node))
        node->as.func_decl.duplicate = 1;
}

static const SemaModuleUnit *find_unit_by_key(const SemaModuleUnit *units,
                                              size_t count,
                                              const void *module_key) {
    if (module_key == NULL)
        return NULL;
    for (size_t i = 0; i < count; i++) {
        if (units[i].module_key == module_key)
            return &units[i];
    }
    return NULL;
}

static void bind_module_imports(Sema *sema, const SemaModuleUnit *unit,
                                const SemaModuleUnit *units, size_t count,
                                SemaSymbolKind filter_kind, int bind_aliases) {
    if (unit->ast == NULL || unit->scope == NULL)
        return;

    sema->source = unit->source;
    sema->global_scope = unit->scope;
    sema->current_scope = unit->scope;

    for (size_t i = 0; i < unit->ast->size && !sema->oom; i++) {
        const ASTNode *stmt = unit->ast->items[i];
        if (stmt == NULL || stmt->kind != AST_IMPORT)
            continue;

        const SemaModuleUnit *dep =
            find_unit_by_key(units, count, stmt->as.import_stmt.resolved_module);
        if (dep == NULL || dep->scope == NULL)
            continue;

        if (stmt->as.import_stmt.has_alias) {
            if (bind_aliases)
                sema_declare_namespace(sema, stmt->as.import_stmt.alias,
                                       dep->scope);
            continue;
        }

        if (bind_aliases)
            continue;

        SourceSpan err_span = span_from_token(&stmt->as.import_stmt.path);
        for (size_t b = 0; b < SEMA_SCOPE_BUCKET_COUNT && !sema->oom; b++) {
            for (const SemaSymbol *sym = dep->scope->buckets[b]; sym != NULL;
                 sym = sym->next) {
                if (sym->is_imported || sym->kind != filter_kind)
                    continue;
                bind_imported_symbol(sema, unit->scope, sym, err_span);
            }
        }
    }
}

int sema_analyze_modules(Sema *sema, SemaModuleUnit *units, size_t count) {
    if (sema == NULL || (count > 0 && units == NULL))
        return 0;

    const DiagnosticSource *orig_source = sema->source;
    SemaScope *orig_global = sema->global_scope;
    SemaScope *orig_current = sema->current_scope;

    for (size_t u = 0; u < count && !sema->oom; u++) {
        units[u].scope = create_owned_scope(sema);
    }

    for (size_t u = 0; u < count && !sema->oom; u++) {
        sema->source = units[u].source;
        sema->global_scope = units[u].scope;
        sema->current_scope = units[u].scope;
        ASTList *ast = units[u].ast;
        for (size_t i = 0; ast != NULL && i < ast->size && !sema->oom; i++) {
            if (ast->items[i] == NULL)
                continue;
            if (ast->items[i]->kind == AST_STRUCT)
                predeclare_struct_name(sema, ast->items[i], units[u].c_prefix);
            else if (ast->items[i]->kind == AST_ENUM)
                predeclare_enum_name(sema, ast->items[i], units[u].c_prefix);
        }
    }

    for (size_t u = 0; u < count && !sema->oom; u++)
        bind_module_imports(sema, &units[u], units, count, SEMA_SYMBOL_STRUCT, 1);

    for (size_t u = 0; u < count && !sema->oom; u++) {
        bind_module_imports(sema, &units[u], units, count, SEMA_SYMBOL_STRUCT, 0);
        bind_module_imports(sema, &units[u], units, count, SEMA_SYMBOL_ENUM, 0);
    }

    for (size_t u = 0; u < count && !sema->oom; u++) {
        sema->source = units[u].source;
        sema->global_scope = units[u].scope;
        sema->current_scope = units[u].scope;
        ASTList *ast = units[u].ast;
        for (size_t i = 0; ast != NULL && i < ast->size && !sema->oom; i++) {
            if (ast->items[i] != NULL && ast->items[i]->kind == AST_FUNC)
                predeclare_function(sema, ast->items[i], units[u].c_prefix);
        }
    }

    for (size_t u = 0; u < count && !sema->oom; u++)
        bind_module_imports(sema, &units[u], units, count, SEMA_SYMBOL_FUNC, 0);

    for (size_t u = 0; u < count && !sema->oom; u++) {
        sema->source = units[u].source;
        sema->global_scope = units[u].scope;
        sema->current_scope = units[u].scope;
        ASTList *ast = units[u].ast;
        for (size_t i = 0; ast != NULL && i < ast->size && !sema->oom; i++) {
            if (ast->items[i] != NULL && ast->items[i]->kind == AST_EXTENSION)
                merge_extension_decl(sema, ast->items[i]);
        }
    }

    for (size_t u = 0; u < count && !sema->oom; u++) {
        sema->source = units[u].source;
        sema->global_scope = units[u].scope;
        sema->current_scope = units[u].scope;
        ASTList *ast = units[u].ast;
        for (size_t i = 0; ast != NULL && i < ast->size && !sema->oom; i++) {
            if (ast->items[i] != NULL && ast->items[i]->kind == AST_ENUM)
                analyze_enum_decl(sema, ast->items[i]);
        }
    }

    for (size_t u = 0; u < count && !sema->oom; u++) {
        sema->source = units[u].source;
        sema->global_scope = units[u].scope;
        sema->current_scope = units[u].scope;
        ASTList *ast = units[u].ast;
        for (size_t i = 0; ast != NULL && i < ast->size && !sema->oom; i++) {
            if (ast->items[i] != NULL && ast->items[i]->kind == AST_STRUCT)
                predeclare_struct_base(sema, ast->items[i]);
        }
    }

    for (size_t u = 0; u < count && !sema->oom; u++) {
        sema->source = units[u].source;
        sema->global_scope = units[u].scope;
        sema->current_scope = units[u].scope;
        ASTList *ast = units[u].ast;
        for (size_t i = 0; ast != NULL && i < ast->size && !sema->oom; i++) {
            if (ast->items[i] != NULL && ast->items[i]->kind == AST_STRUCT)
                check_struct_inheritance_cycles(sema, ast->items[i]);
        }
    }

    for (size_t u = 0; u < count && !sema->oom; u++) {
        sema->source = units[u].source;
        sema->global_scope = units[u].scope;
        sema->current_scope = units[u].scope;
        ASTList *ast = units[u].ast;
        for (size_t i = 0; ast != NULL && i < ast->size && !sema->oom; i++) {
            if (ast->items[i] != NULL && ast->items[i]->kind == AST_STRUCT)
                predeclare_struct_fields(sema, ast->items[i]);
        }
    }

    for (size_t u = 0; u < count && !sema->oom; u++) {
        sema->source = units[u].source;
        sema->global_scope = units[u].scope;
        sema->current_scope = units[u].scope;
        ASTList *ast = units[u].ast;
        for (size_t i = 0; ast != NULL && i < ast->size && !sema->oom; i++) {
            if (ast->items[i] != NULL && ast->items[i]->kind == AST_STRUCT)
                check_struct_cycles(sema, ast->items[i]);
        }
    }

    for (size_t u = 0; u < count && !sema->oom; u++) {
        sema->source = units[u].source;
        sema->global_scope = units[u].scope;
        sema->current_scope = units[u].scope;
        ASTList *ast = units[u].ast;
        for (size_t i = 0; ast != NULL && i < ast->size && !sema->oom; i++) {
            if (ast->items[i] != NULL && ast->items[i]->kind == AST_STRUCT)
                predeclare_struct_methods(sema, ast->items[i]);
        }
    }

    for (size_t u = 0; u < count && !sema->oom; u++) {
        sema->source = units[u].source;
        sema->global_scope = units[u].scope;
        sema->current_scope = units[u].scope;
        ASTList *ast = units[u].ast;
        for (size_t i = 0; ast != NULL && i < ast->size && !sema->oom; i++) {
            if (ast->items[i] != NULL && ast->items[i]->kind == AST_STRUCT)
                analyze_struct_constants(sema, ast->items[i]);
        }
    }

    for (size_t u = 0; u < count && !sema->oom; u++) {
        bind_module_imports(sema, &units[u], units, count, SEMA_SYMBOL_VAR, 0);
        sema->source = units[u].source;
        sema->global_scope = units[u].scope;
        sema->current_scope = units[u].scope;
        ASTList *ast = units[u].ast;
        for (size_t i = 0; ast != NULL && i < ast->size && !sema->oom; i++) {
            ASTNode *stmt = ast->items[i];
            if (stmt != NULL && stmt->kind == AST_VARIABLE)
                stmt->as.variable.c_prefix = units[u].c_prefix;
            analyze_node(sema, stmt);
        }
    }

    sema->source = orig_source;
    sema->global_scope = orig_global;
    sema->current_scope = orig_current;
    return !sema->has_error && !sema->oom;
}

int sema_analyze(Sema *sema, ASTList *program) {
    if (sema == NULL || program == NULL)
        return 0;

    SemaModuleUnit unit = {
        .module_key = NULL,
        .source = sema->source,
        .ast = program,
        .c_prefix = NULL,
        .scope = NULL
    };
    return sema_analyze_modules(sema, &unit, 1);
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
