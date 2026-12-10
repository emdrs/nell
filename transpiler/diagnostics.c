#include "diagnostics.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void diagnostics_init(DiagnosticList *list) {
    if (list == NULL)
        return;

    list->items = NULL;
    list->size = 0;
    list->capacity = 0;
}

int diagnostics_add(DiagnosticList *list,
                    const DiagnosticSource *source,
                    DiagnosticPhase phase,
                    DiagnosticSeverity severity,
                    SourceSpan span,
                    const char *format, ...) {
    if (list == NULL || format == NULL)
        return 0;

    if (list->size == list->capacity) {
        size_t new_capacity = list->capacity == 0 ? 8 : list->capacity * 2;
        if (new_capacity < list->capacity ||
            new_capacity > (size_t)-1 / sizeof *list->items)
            return 0;

        Diagnostic *items = realloc(list->items,
                                    new_capacity * sizeof *items);
        if (items == NULL)
            return 0;

        list->items = items;
        list->capacity = new_capacity;
    }

    Diagnostic diagnostic = {
        .source = source,
        .phase = phase,
        .severity = severity,
        .span = span
    };

    va_list args;
    va_start(args, format);
    int result = vsnprintf(diagnostic.message, sizeof diagnostic.message,
                           format, args);
    va_end(args);
    if (result < 0)
        return 0;

    list->items[list->size++] = diagnostic;
    return 1;
}

int diagnostics_has_errors(const DiagnosticList *list) {
    if (list == NULL)
        return 0;

    for (size_t i = 0; i < list->size; i++) {
        if (list->items[i].severity == DIAGNOSTIC_ERROR)
            return 1;
    }

    return 0;
}

void diagnostics_print(const DiagnosticList *list) {
    if (list == NULL)
        return;

    if (list->size > 0)
        fflush(stdout);

    for (size_t i = 0; i < list->size; i++) {
        const Diagnostic *diagnostic = &list->items[i];
        const char *path = diagnostic->source != NULL &&
                           diagnostic->source->path != NULL
                               ? diagnostic->source->path
                               : "<input>";
        const char *severity = diagnostic->severity == DIAGNOSTIC_WARNING
                                   ? "aviso"
                                   : "erro";
        const char *phase;
        switch (diagnostic->phase) {
            case DIAGNOSTIC_LEXER:    phase = "lexer"; break;
            case DIAGNOSTIC_PARSER:   phase = "parser"; break;
            case DIAGNOSTIC_SEMANTIC: phase = "semantica"; break;
            case DIAGNOSTIC_CODEGEN:  phase = "codegen"; break;
            default:                  phase = "desconhecida"; break;
        }

        fprintf(stderr, "%s:%u:%u: %s[%s]: %s\n",
                path, diagnostic->span.line, diagnostic->span.column,
                severity, phase, diagnostic->message);

        const DiagnosticSource *source = diagnostic->source;
        if (source == NULL || source->text == NULL)
            continue;

        size_t offset = diagnostic->span.offset;
        if (offset > source->length)
            offset = source->length;

        size_t line_start = offset;
        while (line_start > 0 && source->text[line_start - 1] != '\n')
            line_start--;

        size_t line_end = offset;
        while (line_end < source->length && source->text[line_end] != '\n' &&
               source->text[line_end] != '\r')
            line_end++;

        fputs("  ", stderr);
        if (line_end > line_start)
            fwrite(source->text + line_start, 1, line_end - line_start, stderr);
        fputc('\n', stderr);
        fputs("  ", stderr);
        for (size_t column = 1; column < diagnostic->span.column; column++)
            fputc(' ', stderr);

        size_t marker_length = diagnostic->span.length;
        size_t available = line_end > offset ? line_end - offset : 0;
        if (marker_length > available)
            marker_length = available;
        fputc('^', stderr);
        for (size_t marker = 1; marker < marker_length; marker++)
            fputc('~', stderr);
        fputc('\n', stderr);
    }
}

void diagnostics_clear(DiagnosticList *list) {
    if (list == NULL)
        return;

    free(list->items);
    diagnostics_init(list);
}

void diagnostics_destroy(DiagnosticList *list) {
    if (list == NULL)
        return;

    diagnostics_clear(list);
    free(list);
}
