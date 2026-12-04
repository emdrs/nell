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

int sema_declare(Sema *sema, Token name, SemaType type,
                 const ASTNode *declaration) {
    if (sema == NULL || sema->current_scope == NULL || name.text == NULL)
        return 0;

    if (sema_lookup_local(sema, &name) != NULL) {
        sema_report_error(sema, span_from_token(&name),
                          "variável '%.*s' já foi declarada neste escopo",
                          (int)name.length, name.text);
        return 0;
    }

    SemaSymbol *symbol = malloc(sizeof *symbol);
    if (symbol == NULL) {
        sema->oom = 1;
        return 0;
    }

    size_t bucket = hash_token(&name);
    symbol->name = name;
    symbol->type = type;
    symbol->declaration = declaration;
    symbol->next = sema->current_scope->buckets[bucket];
    sema->current_scope->buckets[bucket] = symbol;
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
        sema_report_error(sema, type_node->span,
                          "tipo desconhecido '%.*s'",
                          (int)name.length, name.text != NULL ? name.text : "");
        return set_resolved(type_node, sema_type_error());
    }

    SemaType resolved = sema_type_make(kind, type_node->as.type.pointer_level);
    resolved.name = name;
    return set_resolved(type_node, resolved);
}

static SemaType analyze_node(Sema *sema, ASTNode *node);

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

            analyze_node(sema, node->as.while_stmt.body);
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

            sema_pop_scope(sema);
            return set_resolved(node, sema_type_make(SEMA_TYPE_VOID, 0));
        }

        case AST_VARIABLE:
            return analyze_variable(sema, node);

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

int sema_analyze(Sema *sema, ASTList *program) {
    if (sema == NULL || program == NULL)
        return 0;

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
