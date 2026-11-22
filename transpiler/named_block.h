#ifndef NELL_NAMED_BLOCK_H
#define NELL_NAMED_BLOCK_H

#include "langb.h"
#include "lexer.h"

typedef struct NellTranslatorAPI NellTranslatorAPI;

typedef Token (*NellNamedLexer)(Lexer *lexer, NellTranslatorAPI *api);
typedef ASTNode *(*NellNamedParser)(Parser *parser, NellTranslatorAPI *api);
typedef int (*NellNamedSema)(SemanticAnalyzer *sema, ASTNode *node,
        NellTranslatorAPI *api);
typedef char *(*NellNamedCodegen)(ASTNode *node, int level,
        NellTranslatorAPI *api);

struct NellTranslatorAPI {
    void *context;
    int (*register_named_block)(void *context, const char *name,
            NellNamedLexer lexer, NellNamedParser parser,
            NellNamedSema sema, NellNamedCodegen codegen);
    Token (*lex_raw_block)(Lexer *lexer, const char *name);
    Token *(*parser_peek)(Parser *parser, int offset);
    void (*parser_advance)(Parser *parser, int amount);
    ASTNode *(*create_ast_node)(int type);
};

void nell_named_blocks_init(void);
int nell_named_blocks_prepare_source(char *source, const char *include_dir);
void nell_named_blocks_set_compiler(const char *path);
int nell_named_block_try_lex(Lexer *lexer, Token *token);
int nell_named_block_has(const char *name);
NellNamedLexer nell_named_block_lexer(const char *name);
NellNamedParser nell_named_block_parser(const char *name);
NellNamedSema nell_named_block_sema(const char *name);
NellNamedCodegen nell_named_block_codegen(const char *name);
NellTranslatorAPI *nell_translator_api(void);
Token nell_lex_raw_block(Lexer *lexer, const char *name);

#endif
