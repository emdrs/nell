#ifndef CODEGEN_H
#define CODEGEN_H

#include "parser.h"
#include <stddef.h>

typedef struct {
    char *data;
    size_t size;
    size_t capacity;
} CodegenBuffer;

struct codegen {
    const DiagnosticSource *source;
    DiagnosticList *diagnostics;
    NellAPI *api;
    CodegenBuffer header; /* #includes, typedefs e declarações de topo */
    CodegenBuffer body;   /* código principal gerado */
    CodegenBuffer output; /* resultado final montado (header + body) */
    unsigned int indent;
    unsigned int temp_counter;
    int needs_stdbool;
    int needs_stddef;
    int needs_stdint;
    int needs_stdlib;
    int needs_string;
    int needs_new;
    int has_error;
    int oom;
};

typedef struct {
    const DiagnosticSource *source;
    const ASTList *ast;
} CodegenModuleUnit;

void codegen_init(Codegen *cg, const DiagnosticSource *source,
                  DiagnosticList *diagnostics, NellAPI *api);
void codegen_clear(Codegen *cg);

int         codegen_generate(Codegen *cg, const ASTList *program);
int         codegen_generate_modules(Codegen *cg,
                                     const CodegenModuleUnit *units,
                                     size_t count);
const char *codegen_output(const Codegen *cg);
int         codegen_write_file(const Codegen *cg, const char *path);

int codegen_write(Codegen *cg, const char *text);
int codegen_write_n(Codegen *cg, const char *text, size_t length);
int codegen_writef(Codegen *cg, const char *format, ...);
int codegen_write_indent(Codegen *cg);
int codegen_write_header(Codegen *cg, const char *text);
int codegen_add_include(Codegen *cg, const char *header_name);

int  codegen_emit_statement(Codegen *cg, const ASTNode *node);
int  codegen_emit_expression(Codegen *cg, const ASTNode *node);
int  codegen_emit_type(Codegen *cg, SemaType type);
void codegen_report_error(Codegen *cg, SourceSpan span, const char *format, ...);

#endif /* CODEGEN_H */
