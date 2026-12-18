#include "codegen.h"
#include "sema.h"

#include <stdarg.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*================================== BUFFER =================================*/

static void buf_init(CodegenBuffer *buf) {
    buf->data = NULL;
    buf->size = 0;
    buf->capacity = 0;
}

static void buf_clear(CodegenBuffer *buf) {
    free(buf->data);
    buf_init(buf);
}

static void buf_reset(CodegenBuffer *buf) {
    buf->size = 0;
    if (buf->data != NULL)
        buf->data[0] = '\0';
}

static int buf_reserve(Codegen *cg, CodegenBuffer *buf, size_t extra) {
    if (extra > (size_t)-1 - buf->size - 1) {
        cg->oom = 1;
        return 0;
    }

    size_t needed = buf->size + extra + 1;
    if (needed <= buf->capacity)
        return 1;

    size_t new_capacity = buf->capacity == 0 ? 128 : buf->capacity;
    while (new_capacity < needed) {
        if (new_capacity > (size_t)-1 / 2) {
            new_capacity = needed;
            break;
        }
        new_capacity *= 2;
    }

    char *new_data = realloc(buf->data, new_capacity);
    if (new_data == NULL) {
        cg->oom = 1;
        return 0;
    }

    buf->data = new_data;
    buf->capacity = new_capacity;
    if (buf->size == 0)
        buf->data[0] = '\0';
    return 1;
}

static int buf_append_n(Codegen *cg, CodegenBuffer *buf, const char *text,
                        size_t length) {
    if (length == 0)
        return 1;
    if (text == NULL)
        return 0;
    if (!buf_reserve(cg, buf, length))
        return 0;

    memcpy(buf->data + buf->size, text, length);
    buf->size += length;
    buf->data[buf->size] = '\0';
    return 1;
}

static int buf_append(Codegen *cg, CodegenBuffer *buf, const char *text) {
    if (text == NULL)
        return 0;
    return buf_append_n(cg, buf, text, strlen(text));
}

static int buf_append_char(Codegen *cg, CodegenBuffer *buf, char c) {
    return buf_append_n(cg, buf, &c, 1);
}

static int buf_appendf_va(Codegen *cg, CodegenBuffer *buf, const char *format,
                          va_list args) {
    if (format == NULL)
        return 0;

    va_list copy;
    va_copy(copy, args);
    int needed = vsnprintf(NULL, 0, format, copy);
    va_end(copy);
    if (needed < 0)
        return 0;

    if (!buf_reserve(cg, buf, (size_t)needed))
        return 0;

    vsnprintf(buf->data + buf->size, (size_t)needed + 1, format, args);
    buf->size += (size_t)needed;
    return 1;
}

/*================================ LIFECYCLE ================================*/

void codegen_init(Codegen *cg, const DiagnosticSource *source,
                  DiagnosticList *diagnostics, NellAPI *api) {
    if (cg == NULL)
        return;

    cg->source = source;
    cg->diagnostics = diagnostics;
    cg->api = api;
    buf_init(&cg->header);
    buf_init(&cg->body);
    buf_init(&cg->output);
    cg->indent = 0;
    cg->temp_counter = 0;
    cg->needs_stdbool = 0;
    cg->needs_stddef = 0;
    cg->needs_stdint = 0;
    cg->needs_stdlib = 0;
    cg->needs_string = 0;
    cg->needs_new = 0;
    cg->has_error = 0;
    cg->oom = 0;
}

void codegen_clear(Codegen *cg) {
    if (cg == NULL)
        return;

    buf_clear(&cg->header);
    buf_clear(&cg->body);
    buf_clear(&cg->output);
    cg->source = NULL;
    cg->diagnostics = NULL;
    cg->api = NULL;
    cg->indent = 0;
    cg->temp_counter = 0;
    cg->needs_stdbool = 0;
    cg->needs_stddef = 0;
    cg->needs_stdint = 0;
    cg->needs_stdlib = 0;
    cg->needs_string = 0;
    cg->needs_new = 0;
    cg->has_error = 0;
    cg->oom = 0;
}

const char *codegen_output(const Codegen *cg) {
    if (cg == NULL || cg->output.data == NULL)
        return "";
    return cg->output.data;
}

int codegen_write_file(const Codegen *cg, const char *path) {
    if (cg == NULL || path == NULL)
        return 0;

    FILE *file = fopen(path, "wb");
    if (file == NULL)
        return 0;

    size_t size = cg->output.size;
    if (size > 0) {
        size_t written = fwrite(cg->output.data, 1, size, file);
        if (written != size || ferror(file)) {
            fclose(file);
            return 0;
        }
    }

    if (fclose(file) != 0)
        return 0;

    return 1;
}

/*=============================== DIAGNOSTICS ===============================*/

void codegen_report_error(Codegen *cg, SourceSpan span, const char *format, ...) {
    if (cg == NULL || format == NULL)
        return;

    cg->has_error = 1;
    if (cg->diagnostics == NULL)
        return;

    char message[160];
    va_list args;
    va_start(args, format);
    int result = vsnprintf(message, sizeof message, format, args);
    va_end(args);
    if (result < 0)
        return;

    diagnostics_add(cg->diagnostics, cg->source, DIAGNOSTIC_CODEGEN,
                    DIAGNOSTIC_ERROR, span, "%s", message);
}

/*================================ WRITE API ================================*/

int codegen_write(Codegen *cg, const char *text) {
    if (cg == NULL)
        return 0;
    return buf_append(cg, &cg->body, text);
}

int codegen_write_n(Codegen *cg, const char *text, size_t length) {
    if (cg == NULL)
        return 0;
    return buf_append_n(cg, &cg->body, text, length);
}

int codegen_writef(Codegen *cg, const char *format, ...) {
    if (cg == NULL || format == NULL)
        return 0;

    va_list args;
    va_start(args, format);
    int ok = buf_appendf_va(cg, &cg->body, format, args);
    va_end(args);
    return ok;
}

int codegen_write_indent(Codegen *cg) {
    if (cg == NULL)
        return 0;

    for (unsigned int i = 0; i < cg->indent; i++) {
        if (!buf_append_n(cg, &cg->body, "    ", 4))
            return 0;
    }
    return 1;
}

int codegen_write_header(Codegen *cg, const char *text) {
    if (cg == NULL)
        return 0;
    return buf_append(cg, &cg->header, text);
}

int codegen_add_include(Codegen *cg, const char *header_name) {
    if (cg == NULL || header_name == NULL || header_name[0] == '\0')
        return 0;

    size_t name_len = strlen(header_name);
    size_t prefix_len = sizeof "#include " - 1;
    if (name_len > (size_t)-1 - prefix_len - 2) {
        cg->oom = 1;
        return 0;
    }

    size_t line_len = prefix_len + name_len + 1;
    char *line = malloc(line_len + 1);
    if (line == NULL) {
        cg->oom = 1;
        return 0;
    }

    memcpy(line, "#include ", prefix_len);
    memcpy(line + prefix_len, header_name, name_len);
    line[prefix_len + name_len] = '\n';
    line[line_len] = '\0';

    if (cg->header.data != NULL && cg->header.size >= line_len) {
        for (size_t i = 0; i <= cg->header.size - line_len; i++) {
            if ((i == 0 || cg->header.data[i - 1] == '\n') &&
                memcmp(cg->header.data + i, line, line_len) == 0) {
                free(line);
                return 1;
            }
        }
    }

    int ok = buf_append_n(cg, &cg->header, line, line_len);
    free(line);
    return ok;
}

/*================================ EMITTERS =================================*/

static int emit_token_buf(Codegen *cg, CodegenBuffer *buf, Token token) {
    if (token.text == NULL)
        return 0;
    return buf_append_n(cg, buf, token.text, token.length);
}

static int emit_prefixed_token_buf(Codegen *cg, CodegenBuffer *buf,
                                   const char *c_prefix, Token token) {
    if (c_prefix != NULL && c_prefix[0] != '\0') {
        if (!buf_append(cg, buf, c_prefix) || !buf_append(cg, buf, "__"))
            return 0;
    }
    return emit_token_buf(cg, buf, token);
}

static int emit_var_c_name_buf(Codegen *cg, CodegenBuffer *buf,
                               const ASTNode *var) {
    if (cg == NULL || buf == NULL || var == NULL || var->kind != AST_VARIABLE)
        return 0;

    const ASTNode *owner = var->as.variable.owner_struct;
    if (owner != NULL && owner->kind == AST_STRUCT) {
        return emit_prefixed_token_buf(cg, buf,
                                       owner->as.struct_decl.c_prefix,
                                       owner->as.struct_decl.name) &&
               buf_append_char(cg, buf, '_') &&
               emit_token_buf(cg, buf, var->as.variable.name);
    }
    return emit_prefixed_token_buf(cg, buf, var->as.variable.c_prefix,
                                   var->as.variable.name);
}

static const char *operator_c_slug(TokenKind kind, size_t param_count) {
    switch (kind) {
        case TOKEN_PLUS:          return param_count == 1 ? "pos" : "add";
        case TOKEN_MINUS:         return param_count == 1 ? "neg" : "sub";
        case TOKEN_STAR:          return "mul";
        case TOKEN_SLASH:         return "div";
        case TOKEN_PERCENT:       return "mod";
        case TOKEN_EQUALS:        return "eq";
        case TOKEN_NOT_EQUAL:     return "neq";
        case TOKEN_LESS:          return "lt";
        case TOKEN_LESS_EQUAL:    return "lte";
        case TOKEN_GREATER:       return "gt";
        case TOKEN_GREATER_EQUAL: return "gte";
        case TOKEN_NOT:           return "not";
        case TOKEN_PLUS_ASSIGN:   return "add_assign";
        case TOKEN_MINUS_ASSIGN:  return "sub_assign";
        case TOKEN_STAR_ASSIGN:   return "mul_assign";
        case TOKEN_SLASH_ASSIGN:  return "div_assign";
        case TOKEN_PERCENT_ASSIGN: return "mod_assign";
        default:                  return "op";
    }
}

static int emit_type_mangled_buf(Codegen *cg, CodegenBuffer *buf,
                                 SemaType type) {
    if (cg == NULL || buf == NULL)
        return 0;

    switch (type.kind) {
        case SEMA_TYPE_VOID:
            if (!buf_append(cg, buf, "void")) return 0;
            break;
        case SEMA_TYPE_BOOL:
            if (!buf_append(cg, buf, "bool")) return 0;
            break;
        case SEMA_TYPE_CHAR:
            if (!buf_append(cg, buf, "char")) return 0;
            break;
        case SEMA_TYPE_INT:
            if (!buf_append(cg, buf, "int")) return 0;
            break;
        case SEMA_TYPE_I8:
            if (!buf_append(cg, buf, "i8")) return 0;
            break;
        case SEMA_TYPE_I16:
            if (!buf_append(cg, buf, "i16")) return 0;
            break;
        case SEMA_TYPE_I32:
            if (!buf_append(cg, buf, "i32")) return 0;
            break;
        case SEMA_TYPE_I64:
            if (!buf_append(cg, buf, "i64")) return 0;
            break;
        case SEMA_TYPE_U8:
            if (!buf_append(cg, buf, "u8")) return 0;
            break;
        case SEMA_TYPE_U16:
            if (!buf_append(cg, buf, "u16")) return 0;
            break;
        case SEMA_TYPE_U32:
            if (!buf_append(cg, buf, "u32")) return 0;
            break;
        case SEMA_TYPE_U64:
            if (!buf_append(cg, buf, "u64")) return 0;
            break;
        case SEMA_TYPE_ISIZE:
            if (!buf_append(cg, buf, "isize")) return 0;
            break;
        case SEMA_TYPE_USIZE:
            if (!buf_append(cg, buf, "usize")) return 0;
            break;
        case SEMA_TYPE_FLOAT:
            if (!buf_append(cg, buf, "float")) return 0;
            break;
        case SEMA_TYPE_DOUBLE:
            if (!buf_append(cg, buf, "double")) return 0;
            break;
        case SEMA_TYPE_CALLBACK:
            if (!buf_append(cg, buf, "callback")) return 0;
            break;
        case SEMA_TYPE_FUNCTION: {
            if (type.func_sig == NULL)
                return 0;
            if (!buf_append(cg, buf, "fn"))
                return 0;
            size_t n = sema_func_type_param_count(type);
            for (size_t i = 0; i < n; i++) {
                SemaType pt = sema_func_type_param(type, i);
                if (!buf_append_char(cg, buf, '_') ||
                    !emit_type_mangled_buf(cg, buf, pt))
                    return 0;
            }
            if (!buf_append(cg, buf, "_ret_") ||
                !emit_type_mangled_buf(cg, buf,
                                       sema_func_type_return(type)))
                return 0;
            break;
        }
        case SEMA_TYPE_NAMED: {
            const char *c_prefix = NULL;
            if (type.name.text == NULL || type.name.length == 0)
                return 0;
            if (type.struct_decl != NULL &&
                type.struct_decl->kind == AST_STRUCT)
                c_prefix = type.struct_decl->as.struct_decl.c_prefix;
            if (!emit_prefixed_token_buf(cg, buf, c_prefix, type.name))
                return 0;
            break;
        }
        case SEMA_TYPE_ENUM: {
            const char *c_prefix = NULL;
            if (type.name.text == NULL || type.name.length == 0)
                return 0;
            if (type.enum_decl != NULL &&
                type.enum_decl->kind == AST_ENUM)
                c_prefix = type.enum_decl->as.enum_decl.c_prefix;
            if (!emit_prefixed_token_buf(cg, buf, c_prefix, type.name))
                return 0;
            break;
        }
        case SEMA_TYPE_UNRESOLVED:
        case SEMA_TYPE_ERROR:
        default:
            return 0;
    }

    for (unsigned int i = 0; i < type.pointer_level; i++) {
        if (!buf_append(cg, buf, "_ptr"))
            return 0;
    }
    if (type.array_size > 0) {
        char arr_suffix[32];
        int len = snprintf(arr_suffix, sizeof arr_suffix, "_arr%zu",
                           type.array_size);
        if (len < 0 || !buf_append_n(cg, buf, arr_suffix, (size_t)len))
            return 0;
    }
    return 1;
}

static int emit_func_c_name_buf(Codegen *cg, CodegenBuffer *buf,
                                const ASTNode *fn) {
    if (cg == NULL || buf == NULL || fn == NULL || fn->kind != AST_FUNC)
        return 0;

    if (fn->as.func_decl.is_operator) {
        const ASTList *params = fn->as.func_decl.params;
        size_t param_count = params != NULL ? params->size : 0;
        const char *c_prefix = fn->as.func_decl.c_prefix;
        if (c_prefix != NULL && c_prefix[0] != '\0') {
            if (!buf_append(cg, buf, c_prefix) || !buf_append(cg, buf, "__"))
                return 0;
        }
        if (!buf_append(cg, buf, "nell_op_") ||
            !buf_append(cg, buf,
                        operator_c_slug(fn->as.func_decl.name.kind,
                                        param_count)))
            return 0;
        for (size_t i = 0; i < param_count; i++) {
            const ASTNode *param = params->items[i];
            if (param == NULL || param->kind != AST_PARAM)
                return 0;
            if (!buf_append_char(cg, buf, '_') ||
                !emit_type_mangled_buf(cg, buf, param->resolved_type))
                return 0;
        }
        return 1;
    }

    const ASTNode *owner = fn->as.func_decl.owner_struct;
    if (owner != NULL && owner->kind == AST_STRUCT) {
        if (!emit_prefixed_token_buf(cg, buf, owner->as.struct_decl.c_prefix,
                                     owner->as.struct_decl.name) ||
            !buf_append_char(cg, buf, '_') ||
            !emit_token_buf(cg, buf, fn->as.func_decl.name))
            return 0;
    } else {
        if (!emit_prefixed_token_buf(cg, buf, fn->as.func_decl.c_prefix,
                                     fn->as.func_decl.name))
            return 0;
    }

    if (fn->as.func_decl.overload_id > 0) {
        char suffix[32];
        int len = snprintf(suffix, sizeof suffix, "__ov%u",
                           fn->as.func_decl.overload_id);
        if (len < 0 || !buf_append_n(cg, buf, suffix, (size_t)len))
            return 0;
    }
    return 1;
}

static int emit_token(Codegen *cg, Token token) {
    if (cg == NULL)
        return 0;
    return emit_token_buf(cg, &cg->body, token);
}

static int emit_type_specifier_buf(Codegen *cg, CodegenBuffer *buf,
                                   SemaType type) {
    if (cg == NULL || buf == NULL)
        return 0;

    switch (type.kind) {
        case SEMA_TYPE_VOID:
            if (!buf_append(cg, buf, "void")) return 0;
            break;
        case SEMA_TYPE_BOOL:
            cg->needs_stdbool = 1;
            if (!buf_append(cg, buf, "bool")) return 0;
            break;
        case SEMA_TYPE_CHAR:
            if (!buf_append(cg, buf, "char")) return 0;
            break;
        case SEMA_TYPE_INT:
            if (!buf_append(cg, buf, "int")) return 0;
            break;
        case SEMA_TYPE_I8:
            cg->needs_stdint = 1;
            if (!buf_append(cg, buf, "int8_t")) return 0;
            break;
        case SEMA_TYPE_I16:
            cg->needs_stdint = 1;
            if (!buf_append(cg, buf, "int16_t")) return 0;
            break;
        case SEMA_TYPE_I32:
            cg->needs_stdint = 1;
            if (!buf_append(cg, buf, "int32_t")) return 0;
            break;
        case SEMA_TYPE_I64:
            cg->needs_stdint = 1;
            if (!buf_append(cg, buf, "int64_t")) return 0;
            break;
        case SEMA_TYPE_U8:
            cg->needs_stdint = 1;
            if (!buf_append(cg, buf, "uint8_t")) return 0;
            break;
        case SEMA_TYPE_U16:
            cg->needs_stdint = 1;
            if (!buf_append(cg, buf, "uint16_t")) return 0;
            break;
        case SEMA_TYPE_U32:
            cg->needs_stdint = 1;
            if (!buf_append(cg, buf, "uint32_t")) return 0;
            break;
        case SEMA_TYPE_U64:
            cg->needs_stdint = 1;
            if (!buf_append(cg, buf, "uint64_t")) return 0;
            break;
        case SEMA_TYPE_ISIZE:
            cg->needs_stddef = 1;
            if (!buf_append(cg, buf, "ptrdiff_t")) return 0;
            break;
        case SEMA_TYPE_USIZE:
            cg->needs_stddef = 1;
            if (!buf_append(cg, buf, "size_t")) return 0;
            break;
        case SEMA_TYPE_FLOAT:
            if (!buf_append(cg, buf, "float")) return 0;
            break;
        case SEMA_TYPE_DOUBLE:
            if (!buf_append(cg, buf, "double")) return 0;
            break;
        case SEMA_TYPE_CALLBACK:
            if (!buf_append(cg, buf, "NellCallbackFn")) return 0;
            break;
        case SEMA_TYPE_NAMED: {
            const char *c_prefix = NULL;
            if (type.name.text == NULL || type.name.length == 0)
                return 0;
            if (type.struct_decl != NULL && type.struct_decl->kind == AST_STRUCT)
                c_prefix = type.struct_decl->as.struct_decl.c_prefix;
            if (!emit_prefixed_token_buf(cg, buf, c_prefix, type.name))
                return 0;
            break;
        }
        case SEMA_TYPE_ENUM: {
            const char *c_prefix = NULL;
            if (type.name.text == NULL || type.name.length == 0)
                return 0;
            if (type.enum_decl != NULL && type.enum_decl->kind == AST_ENUM)
                c_prefix = type.enum_decl->as.enum_decl.c_prefix;
            if (!emit_prefixed_token_buf(cg, buf, c_prefix, type.name))
                return 0;
            break;
        }
        case SEMA_TYPE_FUNCTION:
        case SEMA_TYPE_UNRESOLVED:
        case SEMA_TYPE_ERROR:
        default:
            return 0;
    }
    return 1;
}

static int emit_c_decl_buf(Codegen *cg, CodegenBuffer *out, SemaType type,
                           const CodegenBuffer *inner);

static int emit_c_decl_buf(Codegen *cg, CodegenBuffer *out, SemaType type,
                           const CodegenBuffer *inner) {
    if (cg == NULL || out == NULL)
        return 0;

    if (type.kind == SEMA_TYPE_FUNCTION) {
        if (type.array_size != 0 || type.func_sig == NULL)
            return 0;
        if (type.pointer_level == UINT_MAX)
            return 0;

        CodegenBuffer wrapped;
        buf_init(&wrapped);
        int ok = buf_append_char(cg, &wrapped, '(');
        for (unsigned int i = 0;
             ok && i < type.pointer_level + 1; i++)
            ok = buf_append_char(cg, &wrapped, '*');
        if (ok && inner != NULL && inner->size > 0)
            ok = buf_append_n(cg, &wrapped, inner->data, inner->size);
        if (ok)
            ok = buf_append_char(cg, &wrapped, ')') &&
                 buf_append_char(cg, &wrapped, '(');
        if (ok) {
            size_t n = sema_func_type_param_count(type);
            if (n == 0) {
                ok = buf_append(cg, &wrapped, "void");
            } else {
                CodegenBuffer empty;
                buf_init(&empty);
                for (size_t i = 0; i < n && ok; i++) {
                    if (i > 0)
                        ok = buf_append(cg, &wrapped, ", ");
                    if (ok) {
                        SemaType pt = sema_func_type_param(type, i);
                        ok = emit_c_decl_buf(cg, &wrapped, pt, &empty);
                    }
                }
                buf_clear(&empty);
            }
        }
        if (ok)
            ok = buf_append_char(cg, &wrapped, ')');
        if (ok) {
            SemaType ret = sema_func_type_return(type);
            ok = emit_c_decl_buf(cg, out, ret, &wrapped);
        }
        buf_clear(&wrapped);
        return ok;
    }

    if (!emit_type_specifier_buf(cg, out, type))
        return 0;
    if (type.pointer_level > 0) {
        if (!buf_append_char(cg, out, ' '))
            return 0;
        for (unsigned int i = 0; i < type.pointer_level; i++) {
            if (!buf_append_char(cg, out, '*'))
                return 0;
        }
    }
    if (inner != NULL && inner->size > 0) {
        if (type.pointer_level == 0 &&
            !buf_append_char(cg, out, ' '))
            return 0;
        if (!buf_append_n(cg, out, inner->data, inner->size))
            return 0;
    }
    if (type.array_size > 0) {
        char suffix[32];
        int len = snprintf(suffix, sizeof suffix, "[%zu]",
                           type.array_size);
        if (len < 0 ||
            !buf_append_n(cg, out, suffix, (size_t)len))
            return 0;
    }
    return 1;
}

static int emit_type_buf(Codegen *cg, CodegenBuffer *buf, SemaType type) {
    CodegenBuffer empty;
    buf_init(&empty);
    int ok = emit_c_decl_buf(cg, buf, type, &empty);
    buf_clear(&empty);
    return ok;
}

static int emit_named_decl_buf(Codegen *cg, CodegenBuffer *out, SemaType type,
                               int is_const, int use_var,
                               const ASTNode *var, Token name,
                               const char *c_prefix) {
    int leading_const = is_const && type.kind != SEMA_TYPE_FUNCTION &&
                        type.pointer_level == 0;
    if (leading_const && !buf_append(cg, out, "const "))
        return 0;

    CodegenBuffer inner;
    buf_init(&inner);
    int ok = 1;
    if (is_const && !leading_const)
        ok = buf_append(cg, &inner, "const ");
    if (ok) {
        if (use_var)
            ok = emit_var_c_name_buf(cg, &inner, var);
        else
            ok = emit_prefixed_token_buf(cg, &inner, c_prefix, name);
    }
    if (ok)
        ok = emit_c_decl_buf(cg, out, type, &inner);
    buf_clear(&inner);
    return ok;
}

int codegen_emit_type(Codegen *cg, SemaType type) {
    if (cg == NULL)
        return 0;
    return emit_type_buf(cg, &cg->body, type);
}

static int emit_func_signature_buf(Codegen *cg, CodegenBuffer *buf,
                                   const ASTNode *node) {
    if (cg == NULL || buf == NULL || node == NULL || node->kind != AST_FUNC)
        return 0;

    SemaType ret = node->as.func_decl.resolved_return_type;
    if (ret.kind == SEMA_TYPE_UNRESOLVED || ret.kind == SEMA_TYPE_ERROR) {
        codegen_report_error(cg, node->span,
                             "tipo de retorno não resolvido para a função '%.*s'",
                             (int)node->as.func_decl.name.length,
                             node->as.func_decl.name.text != NULL
                                 ? node->as.func_decl.name.text
                                 : "");
        return 0;
    }

    CodegenBuffer decl;
    buf_init(&decl);
    if (!emit_func_c_name_buf(cg, &decl, node) ||
        !buf_append_char(cg, &decl, '(')) {
        buf_clear(&decl);
        return 0;
    }

    int ok = 1;
    size_t c_params = 0;
    const ASTNode *owner = node->as.func_decl.owner_struct;
    if (owner != NULL && owner->kind == AST_STRUCT) {
        if (!node->as.func_decl.is_mutating &&
            !buf_append(cg, &decl, "const "))
            ok = 0;
        if (ok && !emit_prefixed_token_buf(cg, &decl,
                                           owner->as.struct_decl.c_prefix,
                                           owner->as.struct_decl.name))
            ok = 0;
        if (ok && !buf_append(cg, &decl, " *self"))
            ok = 0;
        if (!ok) {
            buf_clear(&decl);
            return 0;
        }
        c_params++;
    }

    const ASTList *params = node->as.func_decl.params;
    if ((params == NULL || params->size == 0) && c_params == 0) {
        if (!buf_append(cg, &decl, "void")) {
            buf_clear(&decl);
            return 0;
        }
    } else if (params != NULL) {
        for (size_t i = 0; i < params->size && ok; i++) {
            const ASTNode *param = params->items[i];
            if (c_params > 0 &&
                !buf_append(cg, &decl, ", ")) {
                ok = 0;
                break;
            }
            if (param == NULL || param->kind != AST_PARAM) {
                ok = 0;
                break;
            }
            SemaType ptype = param->resolved_type;
            if (ptype.kind == SEMA_TYPE_UNRESOLVED ||
                ptype.kind == SEMA_TYPE_ERROR) {
                codegen_report_error(cg, param->span,
                                     "tipo não resolvido para o parâmetro '%.*s'",
                                     (int)param->as.param.name.length,
                                     param->as.param.name.text != NULL
                                         ? param->as.param.name.text
                                         : "");
                ok = 0;
                break;
            }
            CodegenBuffer pname;
            buf_init(&pname);
            if (!emit_token_buf(cg, &pname, param->as.param.name) ||
                !emit_c_decl_buf(cg, &decl, ptype, &pname))
                ok = 0;
            buf_clear(&pname);
            c_params++;
        }
    }

    if (ok && !buf_append_char(cg, &decl, ')'))
        ok = 0;
    if (ok)
        ok = emit_c_decl_buf(cg, buf, ret, &decl);
    buf_clear(&decl);
    return ok;
}

static int struct_has_any_default(const ASTNode *st, unsigned int depth) {
    if (st == NULL || st->kind != AST_STRUCT || depth >= 64)
        return 0;

    if (st->as.struct_decl.base_struct != NULL &&
        struct_has_any_default(st->as.struct_decl.base_struct, depth + 1))
        return 1;

    const ASTList *fields = st->as.struct_decl.fields;
    if (fields != NULL) {
        for (size_t i = 0; i < fields->size; i++) {
            const ASTNode *field = fields->items[i];
            if (field != NULL && field->kind == AST_FIELD &&
                field->as.field.default_value != NULL)
                return 1;
        }
    }
    return 0;
}

static size_t count_struct_fields_cg(const ASTNode *st, unsigned int depth) {
    if (st == NULL || st->kind != AST_STRUCT || depth >= 64)
        return 0;

    size_t count = st->as.struct_decl.fields != NULL
        ? st->as.struct_decl.fields->size
        : 0;
    if (st->as.struct_decl.base_struct != NULL)
        count += count_struct_fields_cg(st->as.struct_decl.base_struct,
                                         depth + 1);
    return count;
}

static const ASTNode *unwrap_array_literal_cg(const ASTNode *node) {
    while (node != NULL && node->kind == AST_GROUP)
        node = node->as.group.expression;
    if (node != NULL && node->kind == AST_ARRAY_LITERAL)
        return node;
    return NULL;
}

static int emit_struct_init_list(Codegen *cg, const ASTNode *st,
                                 const ASTList *args,
                                 const ASTNode *const *resolved_args,
                                 size_t resolved_arg_count);

static int emit_array_init_list(Codegen *cg, const ASTNode *arr_lit,
                                SemaType elem_type) {
    const ASTNode *lit = unwrap_array_literal_cg(arr_lit);
    if (cg == NULL || lit == NULL)
        return 0;

    const ASTList *elements = lit->as.array_literal.elements;
    if (elements == NULL || elements->size == 0)
        return codegen_write(cg, "{0}");

    if (!codegen_write(cg, "{ "))
        return 0;
    for (size_t i = 0; i < elements->size; i++) {
        const ASTNode *elem = elements->items[i];
        while (elem != NULL && elem->kind == AST_GROUP)
            elem = elem->as.group.expression;
        if (i > 0 && !codegen_write(cg, ", "))
            return 0;
        if (elem != NULL && elem->kind == AST_CALL &&
            !elem->as.call.is_new &&
            elem->as.call.resolved_struct != NULL &&
            elem_type.kind == SEMA_TYPE_NAMED &&
            elem_type.pointer_level == 0 &&
            elem_type.struct_decl == elem->as.call.resolved_struct) {
            if (!emit_struct_init_list(cg, elem->as.call.resolved_struct,
                                       elem->as.call.args,
                                       elem->as.call.resolved_args,
                                       elem->as.call.resolved_arg_count))
                return 0;
        } else if (!codegen_emit_expression(cg, elements->items[i])) {
            return 0;
        }
    }
    return codegen_write(cg, " }");
}

static int resolved_range_has_arg(const ASTNode *const *resolved_args,
                                  size_t resolved_arg_count,
                                  size_t start, size_t count) {
    if (resolved_args == NULL)
        return 0;
    size_t end = start + count;
    if (end > resolved_arg_count)
        end = resolved_arg_count;
    for (size_t i = start; i < end; i++) {
        if (resolved_args[i] != NULL)
            return 1;
    }
    return 0;
}

static int emit_struct_init_list_at(Codegen *cg, const ASTNode *st,
                                    const ASTList *args,
                                    const ASTNode *const *resolved_args,
                                    size_t resolved_arg_count,
                                    size_t *arg_pos,
                                    unsigned int depth) {
    if (cg == NULL || st == NULL || st->kind != AST_STRUCT || depth >= 64)
        return 0;

    size_t arg_count = args != NULL ? args->size : 0;
    const ASTNode *base = st->as.struct_decl.base_struct;
    size_t base_fields = base != NULL ? count_struct_fields_cg(base, depth + 1)
                                      : 0;
    int base_has_args = resolved_args != NULL
        ? resolved_range_has_arg(resolved_args, resolved_arg_count,
                                 *arg_pos, base_fields)
        : (base_fields > 0 && *arg_pos < arg_count);
    int emit_base = base != NULL &&
                    (base_has_args || struct_has_any_default(base, depth + 1));

    if (!codegen_write(cg, "{ "))
        return 0;

    size_t emitted = 0;
    if (emit_base) {
        if (!codegen_write(cg, ".base = ") ||
            !emit_struct_init_list_at(cg, base, args, resolved_args,
                                       resolved_arg_count, arg_pos, depth + 1))
            return 0;
        emitted++;
    } else if (resolved_args != NULL && base_fields > 0) {
        *arg_pos += base_fields;
    }

    const ASTList *fields = st->as.struct_decl.fields;
    size_t field_count = fields != NULL ? fields->size : 0;
    for (size_t i = 0; i < field_count; i++) {
        const ASTNode *field = fields->items[i];
        if (field == NULL || field->kind != AST_FIELD)
            continue;

        const ASTNode *val = NULL;
        if (resolved_args != NULL) {
            if (*arg_pos < resolved_arg_count)
                val = resolved_args[*arg_pos];
            (*arg_pos)++;
        } else if (*arg_pos < arg_count) {
            val = args->items[*arg_pos];
            (*arg_pos)++;
        }
        if (val == NULL && field->as.field.default_value != NULL)
            val = field->as.field.default_value;

        if (val == NULL)
            continue;

        if (emitted > 0 && !codegen_write(cg, ", "))
            return 0;
        if (!codegen_write(cg, ".") ||
            !emit_token(cg, field->as.field.name) ||
            !codegen_write(cg, " = "))
            return 0;
        if (field->resolved_type.array_size > 0 &&
            unwrap_array_literal_cg(val) != NULL) {
            SemaType elem_type = field->resolved_type;
            elem_type.array_size = 0;
            if (!emit_array_init_list(cg, val, elem_type))
                return 0;
        } else if (!codegen_emit_expression(cg, val)) {
            return 0;
        }
        emitted++;
    }

    return codegen_write(cg, " }");
}

static int emit_struct_init_list(Codegen *cg, const ASTNode *st,
                                 const ASTList *args,
                                 const ASTNode *const *resolved_args,
                                 size_t resolved_arg_count) {
    if (cg == NULL || st == NULL || st->kind != AST_STRUCT)
        return 0;

    size_t arg_count = args != NULL ? args->size : 0;
    size_t total_fields = count_struct_fields_cg(st, 0);
    int has_any = resolved_args != NULL
        ? resolved_range_has_arg(resolved_args, resolved_arg_count,
                                 0, resolved_arg_count)
        : (arg_count > 0);
    if ((total_fields == 0 || !has_any) && !struct_has_any_default(st, 0))
        return codegen_write(cg, "{0}");

    size_t arg_pos = 0;
    return emit_struct_init_list_at(cg, st, args, resolved_args,
                                    resolved_arg_count, &arg_pos, 0);
}

static int needs_unary_space(TokenKind op_kind, const ASTNode *right) {
    if (right == NULL || right->kind != AST_OPERATOR)
        return 0;
    if (right->as.operator.left != NULL || right->as.operator.right == NULL)
        return 0;

    TokenKind rk = right->as.operator.symbol.kind;
    if (op_kind == TOKEN_MINUS &&
        (rk == TOKEN_MINUS || rk == TOKEN_DECREMENT))
        return 1;
    if (op_kind == TOKEN_PLUS &&
        (rk == TOKEN_PLUS || rk == TOKEN_INCREMENT))
        return 1;
    return 0;
}

int codegen_emit_expression(Codegen *cg, const ASTNode *node) {
    if (cg == NULL || node == NULL)
        return 0;

    switch (node->kind) {
        case AST_NAMED_ARG:
            return codegen_emit_expression(cg, node->as.named_arg.value);

        case AST_LITERAL:
            if (node->as.literal.value.kind == TOKEN_KW_TRUE ||
                node->as.literal.value.kind == TOKEN_KW_FALSE)
                cg->needs_stdbool = 1;
            if (node->as.literal.value.kind == TOKEN_KW_NULL)
                cg->needs_stddef = 1;
            return emit_token(cg, node->as.literal.value);

        case AST_IDENTIFIER: {
            const ASTNode *decl = node->as.identifier.resolved_decl;
            if (node->as.identifier.emit_as_callback &&
                !codegen_write(cg, "(NellCallbackFn)"))
                return 0;
            if (decl != NULL && decl->kind == AST_FUNC)
                return emit_func_c_name_buf(cg, &cg->body, decl);

            const char *c_prefix = NULL;
            if (decl != NULL && decl->kind == AST_VARIABLE)
                c_prefix = decl->as.variable.c_prefix;
            return emit_prefixed_token_buf(cg, &cg->body, c_prefix,
                                           node->as.identifier.name);
        }

        case AST_GROUP:
            if (!buf_append_char(cg, &cg->body, '('))
                return 0;
            if (!codegen_emit_expression(cg, node->as.group.expression))
                return 0;
            return buf_append_char(cg, &cg->body, ')');

        case AST_INDEX:
            if (!codegen_emit_expression(cg, node->as.index_expr.object) ||
                !buf_append_char(cg, &cg->body, '[') ||
                !codegen_emit_expression(cg, node->as.index_expr.index) ||
                !buf_append_char(cg, &cg->body, ']'))
                return 0;
            return 1;

        case AST_ARRAY_LITERAL: {
            SemaType elem_type = node->resolved_type;
            elem_type.array_size = 0;
            if (!buf_append_char(cg, &cg->body, '(') ||
                !codegen_emit_type(cg, node->resolved_type) ||
                !buf_append_char(cg, &cg->body, ')'))
                return 0;
            return emit_array_init_list(cg, node, elem_type);
        }

        case AST_CALL: {
            if (node->as.call.resolved_struct != NULL) {
                const ASTNode *st = node->as.call.resolved_struct;
                if (node->as.call.is_new) {
                    cg->needs_stdlib = 1;
                    cg->needs_stddef = 1;
                    cg->needs_string = 1;
                    cg->needs_new = 1;
                    if (!buf_append_char(cg, &cg->body, '(') ||
                        !emit_prefixed_token_buf(cg, &cg->body,
                                                 st->as.struct_decl.c_prefix,
                                                 st->as.struct_decl.name) ||
                        !codegen_write(cg, " *)_nell_new(&(") ||
                        !emit_prefixed_token_buf(cg, &cg->body,
                                                 st->as.struct_decl.c_prefix,
                                                 st->as.struct_decl.name) ||
                        !buf_append_char(cg, &cg->body, ')') ||
                        !emit_struct_init_list(cg, st, node->as.call.args,
                                               node->as.call.resolved_args,
                                               node->as.call.resolved_arg_count) ||
                        !codegen_write(cg, ", sizeof(") ||
                        !emit_prefixed_token_buf(cg, &cg->body,
                                                 st->as.struct_decl.c_prefix,
                                                 st->as.struct_decl.name) ||
                        !codegen_write(cg, "))"))
                        return 0;
                    return 1;
                }
                if (!buf_append_char(cg, &cg->body, '(') ||
                    !emit_prefixed_token_buf(cg, &cg->body,
                                             st->as.struct_decl.c_prefix,
                                             st->as.struct_decl.name) ||
                    !buf_append_char(cg, &cg->body, ')'))
                    return 0;
                return emit_struct_init_list(cg, st, node->as.call.args,
                                             node->as.call.resolved_args,
                                             node->as.call.resolved_arg_count);
            }

            const ASTNode *fn = node->as.call.resolved_func;
            const ASTNode *callee = node->as.call.callee;
            size_t c_emitted = 0;

            if (fn != NULL && fn->kind == AST_FUNC &&
                fn->as.func_decl.owner_struct != NULL &&
                callee != NULL && callee->kind == AST_MEMBER) {
                const ASTNode *owner = fn->as.func_decl.owner_struct;
                if (!emit_func_c_name_buf(cg, &cg->body, fn) ||
                    !buf_append_char(cg, &cg->body, '('))
                    return 0;
                if (node->as.call.receiver_needs_cast) {
                    if (!buf_append_char(cg, &cg->body, '(') ||
                        (!fn->as.func_decl.is_mutating &&
                         !codegen_write(cg, "const ")) ||
                        !emit_prefixed_token_buf(cg, &cg->body,
                                                 owner->as.struct_decl.c_prefix,
                                                 owner->as.struct_decl.name) ||
                        !codegen_write(cg, " *)"))
                        return 0;
                }
                if (!node->as.call.receiver_is_pointer &&
                    !buf_append_char(cg, &cg->body, '&'))
                    return 0;
                if (!codegen_emit_expression(cg, callee->as.member.object))
                    return 0;
                c_emitted = 1;
            } else {
                if (fn == NULL) {
                    if (!buf_append_char(cg, &cg->body, '(') ||
                        !codegen_emit_expression(cg, callee) ||
                        !codegen_write(cg, ")("))
                        return 0;
                } else {
                    if (!codegen_emit_expression(cg, callee) ||
                        !buf_append_char(cg, &cg->body, '('))
                        return 0;
                }
            }

            const ASTList *args = node->as.call.args;
            if (fn != NULL && fn->kind == AST_FUNC &&
                fn->as.func_decl.params != NULL) {
                const ASTList *params = fn->as.func_decl.params;
                const ASTNode *const *rargs = node->as.call.resolved_args;
                size_t rcount = node->as.call.resolved_arg_count;
                for (size_t i = 0; i < params->size; i++) {
                    const ASTNode *param = params->items[i];
                    const ASTNode *val = NULL;
                    if (rargs != NULL && i < rcount)
                        val = rargs[i];
                    else if (args != NULL && i < args->size)
                        val = args->items[i];
                    if (val == NULL && param != NULL && param->kind == AST_PARAM)
                        val = param->as.param.default_value;
                    if (val == NULL) {
                        codegen_report_error(cg, node->span,
                                             "parâmetro sem valor padrão na chamada");
                        return 0;
                    }
                    if (c_emitted > 0 && !codegen_write(cg, ", "))
                        return 0;
                    if (!codegen_emit_expression(cg, val))
                        return 0;
                    c_emitted++;
                }
            } else if (args != NULL) {
                for (size_t i = 0; i < args->size; i++) {
                    if (c_emitted > 0 && !codegen_write(cg, ", "))
                        return 0;
                    if (!codegen_emit_expression(cg, args->items[i]))
                        return 0;
                    c_emitted++;
                }
            }

            return buf_append_char(cg, &cg->body, ')');
        }

        case AST_MEMBER:
            if (node->as.member.resolved_decl != NULL) {
                const ASTNode *decl = node->as.member.resolved_decl;
                if (decl->kind == AST_FUNC)
                    return emit_func_c_name_buf(cg, &cg->body, decl);
                if (decl->kind == AST_VARIABLE) {
                    return emit_var_c_name_buf(cg, &cg->body, decl);
                }
                if (decl->kind == AST_ENUM_VARIANT &&
                    decl->as.enum_variant.owner_enum != NULL &&
                    decl->as.enum_variant.owner_enum->kind == AST_ENUM) {
                    const ASTNode *en = decl->as.enum_variant.owner_enum;
                    return emit_prefixed_token_buf(cg, &cg->body,
                                                   en->as.enum_decl.c_prefix,
                                                   en->as.enum_decl.name) &&
                           buf_append_char(cg, &cg->body, '_') &&
                           emit_token_buf(cg, &cg->body,
                                          decl->as.enum_variant.name);
                }
            }
            if (!codegen_emit_expression(cg, node->as.member.object))
                return 0;
            if (node->as.member.emit_as_arrow) {
                if (!codegen_write(cg, "->"))
                    return 0;
            } else if (!emit_token(cg, node->as.member.op)) {
                return 0;
            }
            for (unsigned int i = 0; i < node->as.member.base_depth; i++) {
                if (!codegen_write(cg, "base."))
                    return 0;
            }
            return emit_token(cg, node->as.member.member);

        case AST_CAST:
            if (node->as.cast.struct_value_cast) {
                if (!codegen_write(cg, "*(") ||
                    !codegen_emit_type(cg, node->resolved_type) ||
                    !codegen_write(cg, " *)&"))
                    return 0;
                return codegen_emit_expression(cg, node->as.cast.expression);
            }
            if (!buf_append_char(cg, &cg->body, '(') ||
                !codegen_emit_type(cg, node->resolved_type) ||
                !buf_append_char(cg, &cg->body, ')'))
                return 0;
            return codegen_emit_expression(cg, node->as.cast.expression);

        case AST_OPERATOR: {
            const ASTNode *left = node->as.operator.left;
            const ASTNode *right = node->as.operator.right;
            Token op = node->as.operator.symbol;

            if (node->as.operator.resolved_func != NULL) {
                if (node->as.operator.assign_from_binary) {
                    if (left == NULL || right == NULL) {
                        codegen_report_error(cg, node->span,
                                             "operador malformado na geração de código");
                        return 0;
                    }
                    if (!codegen_emit_expression(cg, left) ||
                        !codegen_write(cg, " = "))
                        return 0;
                }
                if (!emit_func_c_name_buf(cg, &cg->body,
                                          node->as.operator.resolved_func) ||
                    !buf_append_char(cg, &cg->body, '('))
                    return 0;
                if (left == NULL && right != NULL) {
                    if (!codegen_emit_expression(cg, right))
                        return 0;
                } else if (left != NULL && right != NULL) {
                    if (node->as.operator.take_left_addr &&
                        !buf_append_char(cg, &cg->body, '&'))
                        return 0;
                    if (!codegen_emit_expression(cg, left) ||
                        !codegen_write(cg, ", ") ||
                        !codegen_emit_expression(cg, right))
                        return 0;
                } else {
                    codegen_report_error(cg, node->span,
                                         "operador malformado na geração de código");
                    return 0;
                }
                return buf_append_char(cg, &cg->body, ')');
            }

            if (left == NULL && right != NULL) {
                if (!emit_token(cg, op))
                    return 0;
                if (needs_unary_space(op.kind, right) &&
                    !buf_append_char(cg, &cg->body, ' '))
                    return 0;
                return codegen_emit_expression(cg, right);
            }

            if (left != NULL && right == NULL) {
                if (!codegen_emit_expression(cg, left))
                    return 0;
                return emit_token(cg, op);
            }

            if (left != NULL && right != NULL) {
                if (!codegen_emit_expression(cg, left))
                    return 0;
                if (!buf_append_char(cg, &cg->body, ' '))
                    return 0;
                if (!emit_token(cg, op))
                    return 0;
                if (!buf_append_char(cg, &cg->body, ' '))
                    return 0;
                return codegen_emit_expression(cg, right);
            }

            codegen_report_error(cg, node->span,
                                 "operador malformado na geração de código");
            return 0;
        }

        case AST_SIZEOF:
            if (!codegen_write(cg, "sizeof("))
                return 0;
            if (node->as.sizeof_expr.has_resolved_type) {
                if (!codegen_emit_type(cg, node->as.sizeof_expr.resolved_target_type))
                    return 0;
            } else if (!codegen_emit_expression(cg, node->as.sizeof_expr.expr)) {
                return 0;
            }
            return buf_append_char(cg, &cg->body, ')');

        case AST_ALLOC:
            cg->needs_stdlib = 1;
            cg->needs_stddef = 1;
            if (!buf_append_char(cg, &cg->body, '(') ||
                !codegen_emit_type(cg, node->resolved_type) ||
                !codegen_write(cg, ")calloc("))
                return 0;
            if (node->as.alloc_expr.count != NULL) {
                if (!codegen_write(cg, "(size_t)(") ||
                    !codegen_emit_expression(cg, node->as.alloc_expr.count) ||
                    !buf_append_char(cg, &cg->body, ')'))
                    return 0;
            } else {
                if (!buf_append_char(cg, &cg->body, '1'))
                    return 0;
            }
            if (!codegen_write(cg, ", sizeof(") ||
                !codegen_emit_type(cg, node->as.alloc_expr.resolved_elem_type) ||
                !codegen_write(cg, "))"))
                return 0;
            return 1;

        case AST_CUSTOM:
        default:
            if (node->kind == AST_CUSTOM || node->kind >= AST_USER_BASE) {
                const NamedBlock *block = node->as.custom.block;
                if (block != NULL && block->emit != NULL) {
                    if (!block->emit(block, cg, node)) {
                        cg->has_error = 1;
                        return 0;
                    }
                    return 1;
                }
                codegen_report_error(cg, node->span,
                                     "bloco nomeado não pode ser usado como expressão");
                return 0;
            }
            codegen_report_error(cg, node->span,
                                 "nó inválido em posição de expressão");
            return 0;
    }
}

static int emit_block_inline(Codegen *cg, const ASTNode *block,
                             int trailing_newline) {
    if (cg == NULL || block == NULL || block->kind != AST_BLOCK)
        return 0;

    if (!codegen_write(cg, "{\n"))
        return 0;

    cg->indent++;
    const ASTList *stmts = block->as.block.statements;
    if (stmts != NULL) {
        for (size_t i = 0; i < stmts->size && !cg->oom; i++) {
            if (!codegen_emit_statement(cg, stmts->items[i]))
                break;
        }
    }
    cg->indent--;

    if (cg->has_error || cg->oom)
        return 0;
    if (!codegen_write_indent(cg) || !codegen_write(cg, "}"))
        return 0;
    if (trailing_newline && !codegen_write(cg, "\n"))
        return 0;
    return 1;
}

static int emit_switch(Codegen *cg, const ASTNode *node, int leading_indent);

static int emit_if(Codegen *cg, const ASTNode *node, int leading_indent) {
    if (cg == NULL || node == NULL || node->kind != AST_IF)
        return 0;

    if (leading_indent && !codegen_write_indent(cg))
        return 0;
    if (!codegen_write(cg, "if ("))
        return 0;
    if (!codegen_emit_expression(cg, node->as.if_stmt.condition))
        return 0;
    if (!codegen_write(cg, ") "))
        return 0;

    int has_else = node->as.if_stmt.else_branch != NULL;
    if (!emit_block_inline(cg, node->as.if_stmt.then_branch, !has_else))
        return 0;

    if (has_else) {
        if (!codegen_write(cg, " else "))
            return 0;

        const ASTNode *else_branch = node->as.if_stmt.else_branch;
        if (else_branch->kind == AST_IF)
            return emit_if(cg, else_branch, 0);
        if (else_branch->kind == AST_SWITCH)
            return emit_switch(cg, else_branch, 0);
        return emit_block_inline(cg, else_branch, 1);
    }

    return 1;
}

static int emit_switch(Codegen *cg, const ASTNode *node, int leading_indent) {
    if (cg == NULL || node == NULL || node->kind != AST_SWITCH)
        return 0;

    if (leading_indent && !codegen_write_indent(cg))
        return 0;
    int bool_subj = node->as.switch_stmt.subject != NULL &&
                    node->as.switch_stmt.subject->resolved_type.kind == SEMA_TYPE_BOOL &&
                    node->as.switch_stmt.subject->resolved_type.pointer_level == 0 &&
                    node->as.switch_stmt.subject->resolved_type.array_size == 0;
    if (!codegen_write(cg, "switch (") ||
        (bool_subj && !codegen_write(cg, "(int)")) ||
        !codegen_emit_expression(cg, node->as.switch_stmt.subject) ||
        !codegen_write(cg, ") {\n"))
        return 0;

    cg->indent++;
    const ASTList *cases = node->as.switch_stmt.cases;
    for (size_t i = 0; cases != NULL && i < cases->size && !cg->oom && !cg->has_error; i++) {
        const ASTNode *c = cases->items[i];
        if (c == NULL || c->kind != AST_SWITCH_CASE)
            continue;

        const ASTList *vals = c->as.switch_case.values;
        if (vals == NULL || vals->size == 0) {
            if (!codegen_write_indent(cg) || !codegen_write(cg, "default:"))
                return 0;
        } else {
            for (size_t j = 0; j < vals->size; j++) {
                if (j > 0 && !codegen_write(cg, "\n"))
                    return 0;
                if (!codegen_write_indent(cg) ||
                    !codegen_write(cg, "case ") ||
                    !codegen_emit_expression(cg, vals->items[j]) ||
                    !codegen_write(cg, ":"))
                    return 0;
            }
        }

        const ASTNode *body = c->as.switch_case.body;
        const ASTList *stmts = (body != NULL && body->kind == AST_BLOCK)
            ? body->as.block.statements
            : NULL;
        size_t stmt_count = stmts != NULL ? stmts->size : 0;

        if (stmt_count == 0) {
            if (!codegen_write(cg, "\n"))
                return 0;
            cg->indent++;
            if (!codegen_write_indent(cg) || !codegen_write(cg, "break;\n")) {
                cg->indent--;
                return 0;
            }
            cg->indent--;
        } else {
            if (!codegen_write(cg, " {\n"))
                return 0;
            cg->indent++;
            for (size_t k = 0; k < stmt_count && !cg->oom && !cg->has_error; k++) {
                if (!codegen_emit_statement(cg, stmts->items[k])) {
                    cg->indent--;
                    return 0;
                }
            }
            const ASTNode *last = stmts->items[stmt_count - 1];
            int ends_jump = last != NULL &&
                            (last->kind == AST_RETURN ||
                             last->kind == AST_BREAK ||
                             last->kind == AST_CONTINUE);
            if (!ends_jump &&
                (!codegen_write_indent(cg) || !codegen_write(cg, "break;\n"))) {
                cg->indent--;
                return 0;
            }
            cg->indent--;
            if (!codegen_write_indent(cg) || !codegen_write(cg, "}\n"))
                return 0;
        }
    }
    cg->indent--;

    if (cg->has_error || cg->oom)
        return 0;
    return codegen_write_indent(cg) && codegen_write(cg, "}\n");
}

static int emit_while(Codegen *cg, const ASTNode *node) {
    if (cg == NULL || node == NULL || node->kind != AST_WHILE)
        return 0;

    if (!codegen_write_indent(cg))
        return 0;
    if (!codegen_write(cg, "while ("))
        return 0;
    if (!codegen_emit_expression(cg, node->as.while_stmt.condition))
        return 0;
    if (!codegen_write(cg, ") "))
        return 0;

    return emit_block_inline(cg, node->as.while_stmt.body, 1);
}

static int emit_for_bound(Codegen *cg, SemaType iter_type,
                          const char *prefix, unsigned int id,
                          const ASTNode *expr) {
    if (!codegen_write_indent(cg))
        return 0;
    if (!codegen_emit_type(cg, iter_type))
        return 0;
    if (iter_type.pointer_level == 0 && !buf_append_char(cg, &cg->body, ' '))
        return 0;
    if (!codegen_writef(cg, "%s%u = ", prefix, id))
        return 0;
    if (!codegen_emit_expression(cg, expr))
        return 0;
    return codegen_write(cg, ";\n");
}

static int emit_for(Codegen *cg, const ASTNode *node) {
    if (cg == NULL || node == NULL || node->kind != AST_FOR)
        return 0;

    SemaType iter_type = node->as.for_stmt.iter_type;
    if (iter_type.kind == SEMA_TYPE_UNRESOLVED ||
        iter_type.kind == SEMA_TYPE_ERROR) {
        codegen_report_error(cg, node->span,
                             "tipo não resolvido para o iterador do 'for'");
        return 0;
    }

    const char *iter_name = "it";
    size_t iter_name_len = 2;
    if (node->as.for_stmt.has_iter_name &&
        node->as.for_stmt.iter_name.text != NULL &&
        node->as.for_stmt.iter_name.length > 0) {
        iter_name = node->as.for_stmt.iter_name.text;
        iter_name_len = node->as.for_stmt.iter_name.length;
    } else if (node->as.for_stmt.implicit_iter_name[0] != '\0') {
        iter_name = node->as.for_stmt.implicit_iter_name;
        iter_name_len = strlen(iter_name);
    }

    unsigned int id = cg->temp_counter++;
    if (!codegen_write_indent(cg) || !codegen_write(cg, "{\n"))
        return 0;

    cg->indent++;
    int ok = emit_for_bound(cg, iter_type, "_nell_start_", id,
                            node->as.for_stmt.start) &&
             emit_for_bound(cg, iter_type, "_nell_end_", id,
                            node->as.for_stmt.end) &&
             codegen_write_indent(cg) &&
             codegen_write(cg, "for (") &&
             codegen_emit_type(cg, iter_type) &&
             (iter_type.pointer_level != 0 ||
              buf_append_char(cg, &cg->body, ' ')) &&
             codegen_write_n(cg, iter_name, iter_name_len) &&
             codegen_writef(cg, " = _nell_start_%u; ", id) &&
             codegen_write_n(cg, iter_name, iter_name_len) &&
             codegen_writef(cg, " <= _nell_end_%u; ", id) &&
             codegen_write_n(cg, iter_name, iter_name_len) &&
             codegen_write(cg, "++) ") &&
             emit_block_inline(cg, node->as.for_stmt.body, 1);
    cg->indent--;

    if (!ok)
        return 0;

    return codegen_write_indent(cg) && codegen_write(cg, "}\n");
}

static int emit_struct(Codegen *cg, const ASTNode *node) {
    if (cg == NULL || node == NULL || node->kind != AST_STRUCT)
        return 0;

    if (!node->as.struct_decl.is_extern) {
        Token name = node->as.struct_decl.name;
        const char *c_prefix = node->as.struct_decl.c_prefix;
        if (!codegen_write_indent(cg) ||
            !codegen_write(cg, "typedef struct ") ||
            !emit_prefixed_token_buf(cg, &cg->body, c_prefix, name) ||
            !codegen_write(cg, " ") ||
            !emit_prefixed_token_buf(cg, &cg->body, c_prefix, name) ||
            !codegen_write(cg, ";\n"))
            return 0;

        if (!codegen_write_indent(cg) ||
            !codegen_write(cg, "struct ") ||
            !emit_prefixed_token_buf(cg, &cg->body, c_prefix, name) ||
            !codegen_write(cg, " {\n"))
            return 0;

        cg->indent++;
        const ASTNode *base = node->as.struct_decl.base_struct;
        if (base != NULL) {
            if (!codegen_write_indent(cg) ||
                !emit_prefixed_token_buf(cg, &cg->body,
                                         base->as.struct_decl.c_prefix,
                                         base->as.struct_decl.name) ||
                !codegen_write(cg, " base;\n")) {
                cg->indent--;
                return 0;
            }
        }

        const ASTList *fields = node->as.struct_decl.fields;
        if (base == NULL && (fields == NULL || fields->size == 0)) {
            if (!codegen_write_indent(cg) ||
                !codegen_write(cg, "char _nell_empty;\n")) {
                cg->indent--;
                return 0;
            }
        } else if (fields != NULL) {
            for (size_t i = 0; i < fields->size; i++) {
                const ASTNode *field = fields->items[i];
                if (field == NULL || field->kind != AST_FIELD)
                    continue;
                SemaType ftype = field->resolved_type;
                if (ftype.kind == SEMA_TYPE_UNRESOLVED ||
                    ftype.kind == SEMA_TYPE_ERROR) {
                    codegen_report_error(cg, field->span,
                                         "tipo não resolvido para o campo '%.*s'",
                                         (int)field->as.field.name.length,
                                         field->as.field.name.text != NULL
                                             ? field->as.field.name.text
                                             : "");
                    cg->indent--;
                    return 0;
                }
                if (!codegen_write_indent(cg) ||
                    !emit_named_decl_buf(cg, &cg->body, ftype, 0, 0, NULL,
                                         field->as.field.name, NULL) ||
                    !codegen_write(cg, ";\n")) {
                    cg->indent--;
                    return 0;
                }
            }
        }
        cg->indent--;

        if (!codegen_write_indent(cg) || !codegen_write(cg, "};\n"))
            return 0;
    }

    const ASTList *constants = node->as.struct_decl.constants;
    if (constants != NULL) {
        for (size_t i = 0; i < constants->size; i++) {
            const ASTNode *c = constants->items[i];
            if (c == NULL || c->kind != AST_VARIABLE ||
                !c->as.variable.defined)
                continue;
            SemaType ctype = c->resolved_type;
            if (ctype.kind == SEMA_TYPE_UNRESOLVED ||
                ctype.kind == SEMA_TYPE_ERROR)
                continue;

            if (!codegen_write_indent(cg))
                return 0;
            if (!emit_named_decl_buf(cg, &cg->body, ctype, 1, 1, c,
                                     c->as.variable.name, NULL))
                return 0;

            const ASTNode *init = c->as.variable.initializer;
            if (init != NULL) {
                if (!codegen_write(cg, " = "))
                    return 0;
                if (ctype.array_size > 0 &&
                    unwrap_array_literal_cg(init) != NULL) {
                    SemaType elem_type = ctype;
                    elem_type.array_size = 0;
                    if (!emit_array_init_list(cg, init, elem_type))
                        return 0;
                } else if (init->kind == AST_CALL &&
                           !init->as.call.is_new &&
                           init->as.call.resolved_struct != NULL &&
                           ctype.pointer_level == 0 &&
                           ctype.array_size == 0 &&
                           ctype.kind == SEMA_TYPE_NAMED &&
                           ctype.struct_decl == init->as.call.resolved_struct) {
                    if (!emit_struct_init_list(cg,
                                               init->as.call.resolved_struct,
                                               init->as.call.args,
                                               init->as.call.resolved_args,
                                               init->as.call.resolved_arg_count))
                        return 0;
                } else {
                    if (!codegen_emit_expression(cg, init))
                        return 0;
                }
            }
            if (!codegen_write(cg, ";\n"))
                return 0;
        }
    }

    const ASTList *methods = node->as.struct_decl.methods;
    if (methods != NULL) {
        for (size_t i = 0; i < methods->size; i++) {
            const ASTNode *method = methods->items[i];
            if (method == NULL || method->kind != AST_FUNC ||
                method->as.func_decl.is_extern ||
                !method->as.func_decl.needs_prototype)
                continue;
            if (!codegen_write_indent(cg) ||
                !emit_func_signature_buf(cg, &cg->body, method) ||
                !codegen_write(cg, ";\n"))
                return 0;
        }
        for (size_t i = 0; i < methods->size; i++) {
            const ASTNode *method = methods->items[i];
            if (method == NULL || method->kind != AST_FUNC ||
                method->as.func_decl.is_extern)
                continue;
            if (!codegen_emit_statement(cg, method))
                return 0;
        }
    }

    return 1;
}

int codegen_emit_statement(Codegen *cg, const ASTNode *node) {
    if (cg == NULL || node == NULL)
        return 0;

    switch (node->kind) {
        case AST_VARIABLE: {
            Token name = node->as.variable.name;
            SemaType type = node->resolved_type;
            if (type.kind == SEMA_TYPE_UNRESOLVED ||
                type.kind == SEMA_TYPE_ERROR) {
                codegen_report_error(cg, node->span,
                                     "tipo não resolvido para a variável '%.*s'",
                                     (int)name.length,
                                     name.text != NULL ? name.text : "");
                return 0;
            }

            if (!codegen_write_indent(cg))
                return 0;
            if (!emit_named_decl_buf(cg, &cg->body, type,
                                     node->as.variable.is_const, 0, NULL,
                                     name, node->as.variable.c_prefix)) {
                if (!cg->oom) {
                    codegen_report_error(cg, node->span,
                                         "tipo inválido na geração de código");
                }
                return 0;
            }

            if (node->as.variable.initializer != NULL) {
                if (!codegen_write(cg, " = "))
                    return 0;
                if (type.array_size > 0 &&
                    unwrap_array_literal_cg(node->as.variable.initializer) != NULL) {
                    SemaType elem_type = type;
                    elem_type.array_size = 0;
                    if (!emit_array_init_list(cg, node->as.variable.initializer,
                                              elem_type))
                        return 0;
                } else if (!codegen_emit_expression(
                               cg, node->as.variable.initializer)) {
                    return 0;
                }
            } else if (node->as.variable.resolved_struct != NULL) {
                if (!codegen_write(cg, " = "))
                    return 0;
                if (!emit_struct_init_list(cg, node->as.variable.resolved_struct,
                                           NULL, NULL, 0))
                    return 0;
            }

            return codegen_write(cg, ";\n");
        }

        case AST_BLOCK:
            if (!codegen_write_indent(cg))
                return 0;
            return emit_block_inline(cg, node, 1);

        case AST_IF:
            return emit_if(cg, node, 1);

        case AST_SWITCH:
            return emit_switch(cg, node, 1);

        case AST_WHILE:
            return emit_while(cg, node);

        case AST_FOR:
            return emit_for(cg, node);

        case AST_FUNC:
            if (node->as.func_decl.is_extern)
                return 1;
            if (!codegen_write_indent(cg))
                return 0;
            if (!emit_func_signature_buf(cg, &cg->body, node))
                return 0;
            if (!codegen_write(cg, " "))
                return 0;
            return emit_block_inline(cg, node->as.func_decl.body, 1);

        case AST_STRUCT:
            return emit_struct(cg, node);

        case AST_ENUM:
        case AST_EXTENSION:
        case AST_IMPORT:
            return 1;

        case AST_RETURN:
            if (!codegen_write_indent(cg))
                return 0;
            if (node->as.return_stmt.value == NULL)
                return codegen_write(cg, "return;\n");
            if (!codegen_write(cg, "return "))
                return 0;
            if (!codegen_emit_expression(cg, node->as.return_stmt.value))
                return 0;
            return codegen_write(cg, ";\n");

        case AST_BREAK:
            return codegen_write_indent(cg) && codegen_write(cg, "break;\n");

        case AST_CONTINUE:
            return codegen_write_indent(cg) && codegen_write(cg, "continue;\n");

        case AST_LITERAL:
        case AST_IDENTIFIER:
        case AST_OPERATOR:
        case AST_GROUP:
        case AST_CALL:
        case AST_MEMBER:
        case AST_CAST:
        case AST_SIZEOF:
        case AST_ALLOC:
        case AST_INDEX:
        case AST_ARRAY_LITERAL:
            if (!codegen_write_indent(cg))
                return 0;
            if (!codegen_emit_expression(cg, node))
                return 0;
            return codegen_write(cg, ";\n");

        case AST_TYPE:
        case AST_PARAM:
        case AST_FIELD:
            codegen_report_error(cg, node->span,
                                 "tipo isolado não pode ser emitido como instrução");
            return 0;

        case AST_CUSTOM:
        default:
            if (node->kind == AST_CUSTOM || node->kind >= AST_USER_BASE) {
                const NamedBlock *block = node->as.custom.block;
                if (block != NULL && block->emit != NULL) {
                    if (!block->emit(block, cg, node)) {
                        cg->has_error = 1;
                        return 0;
                    }
                }
                return 1;
            }
            codegen_report_error(cg, node->span,
                                 "nó desconhecido na geração de código");
            return 0;
    }
}

static int emit_forward_typedef_if_named(Codegen *cg, SemaType t,
                                         const ASTNode **emitted,
                                         size_t *emitted_count,
                                         size_t max_emitted) {
    if (t.kind == SEMA_TYPE_FUNCTION) {
        size_t n = sema_func_type_param_count(t);
        for (size_t i = 0; i < n; i++) {
            if (!emit_forward_typedef_if_named(
                    cg, sema_func_type_param(t, i), emitted,
                    emitted_count, max_emitted))
                return 0;
        }
        return emit_forward_typedef_if_named(
            cg, sema_func_type_return(t), emitted, emitted_count,
            max_emitted);
    }
    if (t.kind != SEMA_TYPE_NAMED || t.struct_decl == NULL ||
        t.struct_decl->kind != AST_STRUCT)
        return 1;

    for (size_t i = 0; i < *emitted_count; i++) {
        if (emitted[i] == t.struct_decl)
            return 1;
    }
    if (*emitted_count < max_emitted)
        emitted[(*emitted_count)++] = t.struct_decl;

    const char *c_prefix = t.struct_decl->as.struct_decl.c_prefix;
    Token name = t.struct_decl->as.struct_decl.name;
    return buf_append(cg, &cg->header, "typedef struct ") &&
           emit_prefixed_token_buf(cg, &cg->header, c_prefix, name) &&
           buf_append(cg, &cg->header, " ") &&
           emit_prefixed_token_buf(cg, &cg->header, c_prefix, name) &&
           buf_append(cg, &cg->header, ";\n");
}

static int emit_enum(Codegen *cg, const ASTNode *node) {
    if (cg == NULL || node == NULL || node->kind != AST_ENUM)
        return 0;
    if (node->as.enum_decl.duplicate)
        return 1;

    Token name = node->as.enum_decl.name;
    const char *c_prefix = node->as.enum_decl.c_prefix;
    if (!codegen_write(cg, "typedef enum ") ||
        !emit_prefixed_token_buf(cg, &cg->body, c_prefix, name) ||
        !codegen_write(cg, " {\n"))
        return 0;

    cg->indent++;
    const ASTList *variants = node->as.enum_decl.variants;
    if (variants != NULL) {
        for (size_t i = 0; i < variants->size; i++) {
            const ASTNode *v = variants->items[i];
            if (v == NULL || v->kind != AST_ENUM_VARIANT)
                continue;
            if (!codegen_write_indent(cg) ||
                !emit_prefixed_token_buf(cg, &cg->body, c_prefix, name) ||
                !buf_append_char(cg, &cg->body, '_') ||
                !emit_token(cg, v->as.enum_variant.name)) {
                cg->indent--;
                return 0;
            }
            if (v->as.enum_variant.value != NULL) {
                if (!codegen_write(cg, " = ") ||
                    !codegen_emit_expression(cg, v->as.enum_variant.value)) {
                    cg->indent--;
                    return 0;
                }
            }
            if (!codegen_write(cg, i + 1 < variants->size ? ",\n" : "\n")) {
                cg->indent--;
                return 0;
            }
        }
    }
    cg->indent--;

    return codegen_write(cg, "} ") &&
           emit_prefixed_token_buf(cg, &cg->body, c_prefix, name) &&
           codegen_write(cg, ";\n");
}

static int emit_enum_to_header(Codegen *cg, const ASTNode *node) {
    if (cg == NULL || node == NULL || node->kind != AST_ENUM)
        return 0;
    if (node->as.enum_decl.duplicate)
        return 1;

    CodegenBuffer saved_body = cg->body;
    unsigned int saved_indent = cg->indent;
    cg->body = cg->header;
    cg->indent = 0;

    int ok = emit_enum(cg, node);

    cg->header = cg->body;
    cg->body = saved_body;
    cg->indent = saved_indent;
    return ok;
}

int codegen_generate_modules(Codegen *cg, const CodegenModuleUnit *units,
                             size_t count) {
    if (cg == NULL || (count > 0 && units == NULL))
        return 0;

    buf_reset(&cg->header);
    buf_reset(&cg->body);
    buf_reset(&cg->output);
    cg->indent = 0;
    cg->temp_counter = 0;
    cg->needs_stdbool = 0;
    cg->needs_stddef = 0;
    cg->needs_stdint = 0;
    cg->needs_stdlib = 0;
    cg->needs_string = 0;
    cg->needs_new = 0;
    cg->has_error = 0;
    cg->oom = 0;

    const DiagnosticSource *orig_source = cg->source;
    const ASTNode *emitted_typedefs[256];
    size_t emitted_typedef_count = 0;

    for (size_t u = 0; u < count && !cg->oom && !cg->has_error; u++) {
        const ASTList *program = units[u].ast;
        cg->source = units[u].source;
        for (size_t i = 0; program != NULL && i < program->size &&
                           !cg->oom && !cg->has_error; i++) {
            const ASTNode *node = program->items[i];
            if (node != NULL && node->kind == AST_ENUM) {
                if (!emit_enum_to_header(cg, node))
                    break;
            }
        }
    }

    for (size_t u = 0; u < count && !cg->oom && !cg->has_error; u++) {
        const ASTList *program = units[u].ast;
        cg->source = units[u].source;
        for (size_t i = 0; program != NULL && i < program->size &&
                           !cg->oom && !cg->has_error; i++) {
            const ASTNode *node = program->items[i];
            if (node == NULL || node->kind != AST_FUNC ||
                !node->as.func_decl.needs_prototype)
                continue;
            if (!emit_forward_typedef_if_named(
                    cg, node->as.func_decl.resolved_return_type,
                    emitted_typedefs, &emitted_typedef_count, 256))
                break;
            const ASTList *params = node->as.func_decl.params;
            for (size_t p = 0; params != NULL && p < params->size; p++) {
                const ASTNode *param = params->items[p];
                if (param != NULL &&
                    !emit_forward_typedef_if_named(
                        cg, param->resolved_type,
                        emitted_typedefs, &emitted_typedef_count, 256))
                    break;
            }
        }
    }

    for (size_t u = 0; u < count && !cg->oom && !cg->has_error; u++) {
        const ASTList *program = units[u].ast;
        cg->source = units[u].source;
        for (size_t i = 0; program != NULL && i < program->size &&
                           !cg->oom && !cg->has_error; i++) {
            const ASTNode *node = program->items[i];
            if (node != NULL && node->kind == AST_FUNC &&
                !node->as.func_decl.is_extern &&
                node->as.func_decl.needs_prototype) {
                if (!emit_func_signature_buf(cg, &cg->header, node) ||
                    !buf_append(cg, &cg->header, ";\n"))
                    break;
            }
        }
    }

    for (size_t u = 0; u < count && !cg->oom && !cg->has_error; u++) {
        const ASTList *program = units[u].ast;
        cg->source = units[u].source;
        for (size_t i = 0; program != NULL && i < program->size &&
                           !cg->oom && !cg->has_error; i++)
            codegen_emit_statement(cg, program->items[i]);
    }

    cg->source = orig_source;

    if (cg->has_error || cg->oom)
        return 0;

    int has_std_includes = cg->needs_stdbool || cg->needs_stddef ||
                           cg->needs_stdint || cg->needs_stdlib ||
                           cg->needs_string;
    if (cg->needs_stdbool &&
        !buf_append(cg, &cg->output, "#include <stdbool.h>\n"))
        return 0;
    if (cg->needs_stddef &&
        !buf_append(cg, &cg->output, "#include <stddef.h>\n"))
        return 0;
    if (cg->needs_stdint &&
        !buf_append(cg, &cg->output, "#include <stdint.h>\n"))
        return 0;
    if (cg->needs_stdlib &&
        !buf_append(cg, &cg->output, "#include <stdlib.h>\n"))
        return 0;
    if (cg->needs_string &&
        !buf_append(cg, &cg->output, "#include <string.h>\n"))
        return 0;
    if (has_std_includes && (cg->header.size > 0 || cg->body.size > 0 || cg->needs_new) &&
        !buf_append_char(cg, &cg->output, '\n'))
        return 0;

    if (cg->needs_new) {
        if (!buf_append(cg, &cg->output,
                        "static inline void *_nell_new(const void *src, size_t size) {\n"
                        "    void *ptr = malloc(size);\n"
                        "    if (ptr != NULL) memcpy(ptr, src, size);\n"
                        "    return ptr;\n"
                        "}\n"))
            return 0;
        if (cg->header.size > 0 || cg->body.size > 0) {
            if (!buf_append_char(cg, &cg->output, '\n'))
                return 0;
        }
    }

    if (cg->header.size > 0 &&
        !buf_append_n(cg, &cg->output, cg->header.data, cg->header.size))
        return 0;

    if (cg->header.size > 0 && cg->body.size > 0 &&
        !buf_append_char(cg, &cg->output, '\n'))
        return 0;

    if (cg->body.size > 0 &&
        !buf_append_n(cg, &cg->output, cg->body.data, cg->body.size))
        return 0;

    if (cg->output.data == NULL && !buf_reserve(cg, &cg->output, 0))
        return 0;

    return !cg->has_error && !cg->oom;
}

int codegen_generate(Codegen *cg, const ASTList *program) {
    if (cg == NULL || program == NULL)
        return 0;

    CodegenModuleUnit unit = {
        .source = cg->source,
        .ast = program
    };
    return codegen_generate_modules(cg, &unit, 1);
}
