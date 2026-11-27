#ifndef DIAGNOSTICS_H
#define DIAGNOSTICS_H

#include <stddef.h>

typedef enum {
    DIAGNOSTIC_WARNING,
    DIAGNOSTIC_ERROR
} DiagnosticSeverity;

typedef enum {
    DIAGNOSTIC_LEXER,
    DIAGNOSTIC_PARSER,
    DIAGNOSTIC_SEMANTIC,
    DIAGNOSTIC_CODEGEN
} DiagnosticPhase;

typedef struct {
    const char *path; /* Caminho ou nome do arquivo */
    const char *text; /* Código-fonte, mantido vivo até imprimir os diagnósticos */
    size_t length;
} DiagnosticSource;

typedef struct {
    size_t offset;
    size_t length;
    unsigned line;
    unsigned column;
} SourceSpan;

typedef struct {
    const DiagnosticSource *source; /* Não pertence ao diagnóstico */
    DiagnosticPhase phase;
    DiagnosticSeverity severity;
    SourceSpan span;
    char message[160];
} Diagnostic;

typedef struct {
    Diagnostic *items;
    size_t size;
    size_t capacity;
} DiagnosticList;

void diagnostics_init(DiagnosticList *list);
int  diagnostics_add(DiagnosticList *list,
                     const DiagnosticSource *source,
                     DiagnosticPhase phase,
                     DiagnosticSeverity severity,
                     SourceSpan span,
                     const char *format, ...);
int  diagnostics_has_errors(const DiagnosticList *list);
void diagnostics_print(const DiagnosticList *list);
void diagnostics_clear(DiagnosticList *list); /* Libera itens e reinicializa */
void diagnostics_destroy(DiagnosticList *list); /* Clear + libera a estrutura */

#endif /* DIAGNOSTICS_H */
