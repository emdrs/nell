#include "lexer.h"
#include "parser.h"
#include "named_block.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

static ASTNode *parse_named_block(Parser *p);

void print_indent(int level) { for (int i = 0; i < level; i++) printf("  "); }

void show_ast_node(ASTNode *node, int indent)
{
    if (node == NULL) return;

    print_indent(indent);

    char *old;

    switch (node->type) {
        case AST_NUMBER: {
            printf("NUMBER(%s)\n", node->token->text);
            break;
        }
        case AST_IDENTIFIER: {
            printf("IDENTIFIER(%s)\n", node->token->text);
            break;
        }
        case AST_STRING: {
            printf("STRING(%s)\n", node->token->text);
            break;
        }
        case AST_TYPE: {
            if (node->token == NULL) { printf("TYPE(<infer>)\n"); break; }
            char *name = strdup(node->token->text);
            for (int i = 0; i < node->pointer_level; i++) {
                old = name;
                asprintf(&name, "%s%c", name, '*');
                free(old);
            }
            printf("TYPE(%s)\n", name);
            free(name);
            break;
        }
        case AST_CAST: {
            printf("CAST\n");
            show_ast_node(node->left, indent + 1);
            show_ast_node(node->right, indent + 1);
            break;
        }
        case AST_DEREFERENCE: {
            printf("DEREFERENCE\n");
            show_ast_node(node->right, indent + 1);
            break;
        }
        case AST_ADDRESS_OF: {
            printf("ADDRESS_OF\n");
            show_ast_node(node->right, indent + 1);
            break;
        }
        case AST_INCREMENT: {
            printf("%s%s\n",
                    node->is_prefix ? "PREFIX_" : "POSTFIX_",
                    node->token->type == TOKEN_INCREMENT ? "INCREMENT" : "DECREMENT");
            show_ast_node(node->left, indent + 1);
            break;
        }
        case AST_EXPRESSION: {
            if (node->token != NULL) {
                printf("EXPRESSION(%s)\n", node->token->text);
                show_ast_node(node->left, indent + 1);
                show_ast_node(node->right, indent + 1);
                break;
            }

            printf("EXPRESSION\n");
            show_ast_node(node->left, indent + 1);
            break;
        }
        case AST_GROUP: {
            printf("GROUP\n");
            show_ast_node(node->left, indent + 1);
            break;
        }
        case AST_VARIABLE: {
            printf("VARIABLE(%s)\n", node->token->text);
            show_ast_node(node->left, indent+1);
            show_ast_node(node->right, indent+1);
            break;
        }
        case AST_CONSTANT: {
            printf("CONSTANT(%s)\n", node->token->text);
            show_ast_node(node->left, indent+1);
            show_ast_node(node->right, indent+1);
            break;
        }
        case AST_PARAMETER: {
            printf("PARAMETER\n");
            show_ast_node(node->left, indent+1);
            print_indent(indent + 1);
            printf("NAME(%s)\n", node->token->text);
            break;
        }
        case AST_FUNCTION: {
            printf("FUNCTION(%s)\n", node->token->text);
            show_ast_node(node->left, indent + 1);
            print_indent(indent+1);
            printf("PARAMS:\n");
            for (int i = 0; i < node->children->size; i++)
                show_ast_node(array_list_get(node->children, i), indent+2);
            show_ast_node(node->right, indent + 1);
            break;
        }
        case AST_ASSIGNMENT: {
            printf("ASSIGNMENT\n");
            show_ast_node(node->left, indent + 1);
            show_ast_node(node->right, indent + 1);
            break;
        }
        case AST_STATEMENT: {
            printf("STATEMENT\n");
            show_ast_node(node->left, indent + 1);
            break;
        }
        case AST_IF: {
            printf("IF\n");
            show_ast_node(node->left, indent + 1);
            show_ast_node(node->right, indent + 1);
            break;
        }
        case AST_ELSE: {
            printf("ELSE\n");
            show_ast_node(node->right, indent + 1);
            break;
        }
        case AST_WHILE: {
            printf("WHILE\n");
            show_ast_node(node->left, indent + 1);
            show_ast_node(node->right, indent + 1);
            break;
        }
        case AST_DO_WHILE: {
            printf("DO_WHILE\n");
            show_ast_node(node->right, indent + 1);
            show_ast_node(node->left, indent + 1);
            break;
        }
        case AST_FOR_RANGE: {
            printf("FOR_RANGE\n");
            for (int i = 0; i < 2; i++)
                show_ast_node(array_list_get(node->children, i), indent + 1);
            show_ast_node(node->right, indent + 1);
            break;
        }
        case AST_FIELD: {
            printf("FIELD\n");
            show_ast_node(node->left, indent + 1);
            show_ast_node(node->right, indent + 1);
            if (node->children != NULL) {
                print_indent(indent);
                printf("DEFAULT\n");
                for (int i = 0; i < node->children->size; i++)
                    show_ast_node(array_list_get(node->children, i), indent + 1);
            }
            break;
        }
        case AST_STRUCT: {
            printf("STRUCT\n");
            show_ast_node(node->left, indent + 1);

            print_indent(indent);
            printf("FIELDS\n");

            for (int i = 0; i < node->children->size; i++)
                show_ast_node(array_list_get(node->children, i), indent + 2);
            break;
        }
        case AST_EXTENSION: {
            printf("EXTENSION\n");
            show_ast_node(node->left, indent + 1);
            for (int i = 0; i < node->children->size; i++)
                show_ast_node(array_list_get(node->children, i), indent + 2);
            break;
        }
        case AST_MEMBER: {
            printf("MEMBER\n");
            show_ast_node(node->left, indent + 1);
            show_ast_node(node->right, indent + 1);
            break;
        }
        case AST_TYPEDEF: {
            printf("TYPEDEF\n");
            show_ast_node(node->left, indent + 1);
            show_ast_node(node->right, indent + 1);
            break;
        }
        case AST_BLOCK: {
            printf("BLOCK\n");
            for (int i = 0; i < node->children->size; i++)
                show_ast_node(array_list_get(node->children, i), indent+1);
            break;
        }
        case AST_BREAK: {
            printf("BREAK\n");
            break;
        }
        case AST_CONTINUE: {
            printf("CONTINUE\n");
            break;
        }
        case AST_RETURN: {
            printf("RETURN\n");
            show_ast_node(node->right, indent+1);
            break;
        }
        case AST_ARGUMENT: {
            printf("ARGUMENT\n");
            show_ast_node(node->right, indent + 1);
            break;
        }
        case AST_CALL: {
            printf("CALL\n");
            print_indent(indent+1);
            printf("PARAMS:\n");
            for (int i = 0; i < node->children->size; i++)
                show_ast_node(array_list_get(node->children, i), indent+2);
            break;
        }
        case AST_METHOD_CALL: {
            printf("METHOD_CALL\n");
            show_ast_node(node->left, indent + 1);
            print_indent(indent+1);
            printf("METHOD(%s)\n", node->right->token->text);
            print_indent(indent+1);
            printf("PARAMS:\n");
            for (int i = 0; i < node->children->size; i++)
                show_ast_node(array_list_get(node->children, i), indent+2);
            break;
        }

        case AST_EMPTY: {
            printf("EMPTY\n");
            break;
        }
        case AST_IMPORT: {
            printf("IMPORT(%s", node->token->text);
            if (node->right != NULL)
                printf(" as %s", node->right->token->text);
            printf(")\n");
            break;
        }
        default: {
            printf("NOT IMPLEMENTED SHOW AST\n");
        }
    }
}

// name, struct name, type (*name)(type, type)
int is_type(Parser *p, int offset) {
    return is_identifier(parser_peek(p, offset));
}

ASTNode * parse_type(Parser *p)
{
    if(!is_type(p, 0)) return NULL;

    ASTNode *node = create_ast_node(AST_TYPE);

    Token *token = parser_peek(p, 0);

    node->token = token;
    parser_advance(p, 1); // identifier

    while (parser_peek(p, 0)->type == TOKEN_STAR) {
        node->pointer_level++;
        parser_advance(p, 1); // *
    }

    node->explicit_pointer_level = node->pointer_level;

    return node;
}

ASTNode * parse_cast(Parser *p)
{
    if (parser_peek(p, 0)->type != TOKEN_LPAREN) return NULL;

    if(!is_type(p, 1)) return NULL;
    parser_advance(p, 1);// (
    ASTNode *type = parse_type(p);

    if (parser_peek(p, 0)->type != TOKEN_RPAREN) {
        parser_set_error(p, 2.0/4.0, "')' needed on cast", parser_peek(p, 0), 0);
        return NULL;
    }
    parser_advance(p, 1);

    ASTNode *factor = parse_factor(p);

    if (factor == NULL) { // Pode ser um (value) e não um cast
        parser_set_error(p, 3.0/4.0, "Factor needed on cast", parser_peek(p, 0), 0);
        return NULL;
    }

    ASTNode *node = create_ast_node(AST_CAST);
    node->left = type;
    node->right = factor;
    node->token = type->token;

    return node;
}

ASTNode * parse_dereference(Parser *p)
{
    Token *token = parser_peek(p, 0);
    if (token->type != TOKEN_STAR) return NULL;
    parser_advance(p, 1);

    ASTNode *node = create_ast_node(AST_DEREFERENCE);
    node->token = token;
    node->right = parse_factor(p);

    if (node->right == NULL)
        parser_set_error_and_abort(p, 1.0/2.0, "Factor needed on dereference",
                                   parser_peek(p, 0));

    return node;
}

ASTNode * parse_address_of(Parser *p)
{
    Token *token = parser_peek(p, 0);
    if (token->type != TOKEN_AMPERSAND) return NULL;
    parser_advance(p, 1);

    ASTNode *node = create_ast_node(AST_ADDRESS_OF);
    node->token = token;
    node->right = parse_lvalue(p);

    if (node->right == NULL)
        parser_set_error_and_abort(p, 1.0/2.0, "Lvalue needed on address_of",
                                   parser_peek(p, 0));

    return node;
}

ASTNode * parse_prefix_increment(Parser *p)
{
    Token *token = parser_peek(p, 0);
    if (token->type != TOKEN_INCREMENT && token->type != TOKEN_DECREMENT)
        return NULL;

    parser_advance(p, 1); // ++ or --

    ASTNode *node = create_ast_node(AST_INCREMENT);
    node->token = token;
    node->is_prefix = 1;
    node->left = parse_factor(p);

    if (node->left == NULL)
        parser_set_error_and_abort(p, 1.0/2.0,
                "Operand needed after increment/decrement", token);

    return node;
}

ASTNode * parse_unary(Parser *p)
{
    Token *token = parser_peek(p, 0);
    if (token->type == TOKEN_MINUS || token->type == TOKEN_BANG) {
        parser_advance(p, 1);
        ASTNode *node = create_ast_node(AST_EXPRESSION);
        node->token = token;
        node->left = parse_factor(p);
        if (node->left == NULL)
            parser_set_error_and_abort(p, 1.0f/2.0f,
                    "Operand needed after unary operator", token);
        return node;
    }

    ParseFunction parses[] = {
        parse_prefix_increment,
        parse_dereference,
        parse_address_of
    };

    return try_parses(p, parses, parses_count(parses));
}

ASTNode * parse_group(Parser *p)
{
    if (parser_peek(p, 0)->type != TOKEN_LPAREN) return NULL;
    parser_advance(p, 1);

    ASTNode *node = create_ast_node(AST_GROUP);
    node->left = parse_expression(p);

    parser_match(p, TOKEN_RPAREN, "')' needed to close group");

    return node;
}

int is_factor(Token *token) { return is_number(token) || is_identifier(token); }

static ASTNode *parse_new(Parser *p)
{
    Token *keyword = parser_peek(p, 0);
    if (keyword->type != TOKEN_NEW) return NULL;
    parser_advance(p, 1);
    ASTNode *constructor = parse_call(p);
    if (constructor == NULL)
        parser_set_error_and_abort(p, 1.0/2.0,
                "'new' must be followed by a struct constructor call",
                parser_peek(p, 0));

    ASTNode *node = create_ast_node(AST_NEW);
    node->token = keyword;
    node->left = constructor;
    return node;
}

ASTNode * parse_factor(Parser *p)
{
    ParseFunction parses[] = {
        parse_new,
        parse_call,
        parse_string,
        parse_number,
        parse_member,
        parse_identifier,
        parse_cast,
        parse_group,
        parse_unary
    };

    return try_parses(p, parses, parses_count(parses));
}

int is_operator(Token *token)
{
    return token->type == TOKEN_MINUS ||
           token->type == TOKEN_PLUS  ||
           token->type == TOKEN_STAR  ||
           token->type == TOKEN_SLASH;
}

int is_bool_operator(Token *token)
{
    return token->type == TOKEN_GREATER        ||
           token->type == TOKEN_GREATER_EQUALS ||
           token->type == TOKEN_LESS           ||
           token->type == TOKEN_LESS_EQUALS    ||
           token->type == TOKEN_EQUALS         ||
           token->type == TOKEN_NOT_EQUALS     ||
           token->type == TOKEN_AND            ||
           token->type == TOKEN_OR;
}

ASTNode * parse_expression(Parser *p)
{
    Token *token = parser_peek(p, 0);

    ASTNode *factor = parse_factor(p);

    if (factor == NULL) {
        parser_set_error(p, 0, "Factor needed on expression", token, 0);
        return NULL;
    }

    while (parser_peek(p, 0)->type == TOKEN_INCREMENT ||
           parser_peek(p, 0)->type == TOKEN_DECREMENT) {
        Token *op = parser_peek(p, 0);
        parser_advance(p, 1); // ++ or --

        ASTNode *increment = create_ast_node(AST_INCREMENT);
        increment->token = op;
        increment->is_prefix = 0;
        increment->left = factor;
        factor = increment;
    }

    token = parser_peek(p, 0);

    if (!is_operator(token) && !is_bool_operator(token)) return factor;
    parser_advance(p, 1); // operator

    ASTNode *expression = create_ast_node(AST_EXPRESSION);
    expression->left = factor;
    expression->token = token;
    expression->right = parse_expression(p);

    return expression;
}

int is_assign(Token *token)
{
    return token->type == TOKEN_ASSIGN       ||
           token->type == TOKEN_COLON_ASSIGN ||
           token->type == TOKEN_PLUS_ASSIGN  ||
           token->type == TOKEN_MINUS_ASSIGN ||
           token->type == TOKEN_STAR_ASSIGN  ||
           token->type == TOKEN_SLASH_ASSIGN;
}

ASTNode * parse_variable(Parser *p)
{
    if (parser_peek(p, 0)->type != TOKEN_VAR) return NULL;
    parser_advance(p, 1); // var

    Token *token = parser_peek(p, 0);
    if(!is_identifier(token))
        parser_set_error_and_abort(p, 1.0f/5.0f, "Name needed in variable", token);

    ASTNode *node = create_ast_node(AST_VARIABLE);
    node->token = token;
    parser_advance(p, 1); // name

    token = parser_peek(p, 0);

    if (token->type == TOKEN_COLON) {
        parser_advance(p, 1); // :
        if (!is_type(p, 0)) {
            parser_set_error(p, 2.0f/6.0f, "Type needed after ':'", token, 0);
            return NULL;
        }
        node->left = parse_type(p);
        token = parser_peek(p, 0);

        if (token->type == TOKEN_ASSIGN){
            parser_advance(p, 1); // =
            token = parser_peek(p, 0);
            node->right = parse_expression(p);
        
            if (node->right == NULL)
                parser_set_error_and_abort(p, 3.0f/6.0f,
                        "Expression needed after assign", token);
        }
        return node;
    }

    if(token->type != TOKEN_COLON_ASSIGN) {
        parser_set_error(p, 2.0f/6.0f, "Type needed to create a variable", token, 0);
        return NULL;
    }
    
    parser_advance(p, 1); // :=
    token = parser_peek(p, 0);
    node->right = parse_expression(p);
    node->left = create_ast_node(AST_TYPE);

    if (node->right == NULL)
        parser_set_error_and_abort(p, 3.0f/4.0f, "Expression needed in variable",
                token);
   
    return node;
}

int is_constant(Parser *p)
{
    if(parser_peek(p, 0)->type != TOKEN_LET) return 0;
    return 1;
}

ASTNode * parse_constant(Parser *p)
{
    if (!is_constant(p)) return NULL;
    parser_advance(p, 1); // let

    Token *token = parser_peek(p, 0);
    if(!is_identifier(token))
        parser_set_error_and_abort(p, 1.0f/5.0f, "Name needed in constant", token);

    ASTNode *node = create_ast_node(AST_CONSTANT);
    node->token = token;
    parser_advance(p, 1); // name

    token = parser_peek(p, 0);

    if (token->type == TOKEN_COLON) {
        parser_advance(p, 1); // :
        if (!is_type(p, 0)) {
            parser_set_error(p, 2.0f/6.0f, "Type needed after ':'", token, 0);
            return NULL;
        }
        node->left = parse_type(p);
        token = parser_peek(p, 0);

        if (token->type == TOKEN_ASSIGN){
            parser_advance(p, 1); // =
            token = parser_peek(p, 0);
            node->right = parse_expression(p);
        
            if (node->right == NULL)
                parser_set_error_and_abort(p, 3.0f/6.0f,
                        "Expression needed after assign", token);
        }
        return node;
    }

    if(token->type != TOKEN_COLON_ASSIGN) {
        parser_set_error(p, 2.0f/6.0f, "Type needed to create a constant", token, 0);
        return NULL;
    }
    
    parser_advance(p, 1); // :=
    token = parser_peek(p, 0);
    node->right = parse_expression(p);
    node->left = create_ast_node(AST_TYPE);

    if (node->right == NULL)
        parser_set_error_and_abort(p, 3.0f/4.0f, "Expression needed in variable",
                token);
   
    return node;
}

// add var.member
ASTNode * parse_lvalue(Parser *p)
{
    ParseFunction parses[] = {
        parse_member,
        parse_identifier,
        parse_dereference
    };

    return try_parses(p, parses, parses_count(parses));
}

// add var.member
ASTNode * parse_rvalue(Parser *p)
{
    ParseFunction parses[] = {
        parse_expression,
    };

    return try_parses(p, parses, parses_count(parses));
}

ASTNode * parse_assignment(Parser *p)
{
    ASTNode *lvalue = parse_lvalue(p);

    if (lvalue == NULL) return NULL;

    Token *token = parser_peek(p, 0);
    if (!is_assign(token)) {
        parser_set_error(p, 1.0f/3.0f, "Assign needed on assignment", token, 0);
        return NULL;
    }

    parser_advance(p, 1); // assign

    ASTNode *node = create_ast_node(AST_ASSIGNMENT);
    node->token = token;

    token = parser_peek(p, 0);

    ASTNode *rvalue = parse_rvalue(p);
    if (rvalue == NULL)
        parser_set_error_and_abort(p, 2.0f/3.0f, "Expression needed on assignment",
                token);

    node->left = lvalue;
    node->right = rvalue;

    return node;
}

ASTNode * parse_break(Parser *p)
{
    Token *token = parser_peek(p, 0);

    if (token->type != TOKEN_BREAK) return NULL;
    parser_advance(p, 1); // return

    ASTNode *node = create_ast_node(AST_BREAK);
    node->token = token;

    return node;
}
ASTNode * parse_continue(Parser *p)
{
    Token *token = parser_peek(p, 0);

    if (token->type != TOKEN_CONTINUE) return NULL;
    parser_advance(p, 1); // return

    ASTNode *node = create_ast_node(AST_CONTINUE);
    node->token = token;

    return node;
}

ASTNode * parse_return(Parser *p)
{
    Token *token = parser_peek(p, 0);

    if (token->type != TOKEN_RETURN) return NULL;
    parser_advance(p, 1); // return

    ASTNode *node = create_ast_node(AST_RETURN);
    node->token = token;

    Token *next = parser_peek(p, 0);           
    if (next->type != TOKEN_SEMICOLON)         
        node->right = parse_expression(p);     

    return node;
}

ASTNode * parse_parameter(Parser *p)
{
    // Formato da linguagem: nome: tipo [= valor]
    Token *name = parser_peek(p, 0);
    if(!is_identifier(name))
        parser_set_error_and_abort(p, 0, "Name needed on parameter", name);
    parser_advance(p, 1); // name

    Token *token = parser_peek(p, 0);
    if(token->type != TOKEN_COLON)
        parser_set_error_and_abort(p, 1.0f/3.0f, "':' needed on parameter", token);
    parser_advance(p, 1); // :

    ASTNode *type = parse_type(p);
    if (type == NULL)
        parser_set_error_and_abort(p, 2.0f/3.0f, "Type needed on parameter",
                parser_peek(p, 0));

    ASTNode *node = create_ast_node(AST_PARAMETER);
    node->left = type;
    node->token = name;

    if (parser_peek(p, 0)->type == TOKEN_ASSIGN) {
        parser_advance(p, 1); // =

        ASTNode *default_val = parse_expression(p);
        if (default_val == NULL)
            parser_set_error_and_abort(p, 3.0f/3.0f,
                    "Value needed after '=' on parameter", parser_peek(p, 0));

        node->right = default_val;
    }

    return node;
}

ArrayList * parse_parameters(Parser *p)
{
    Token *token = parser_peek(p, 0);
    if (token->type != TOKEN_LPAREN) return NULL;

    parser_advance(p, 1); // (

    ArrayList *parameters = array_list_create(sizeof(ASTNode), 1);

    while (parser_peek(p, 0)->type != TOKEN_RPAREN) {
        array_list_add(parameters, parse_parameter(p));

        token = parser_peek(p, 0);
        if (token->type == TOKEN_COMMA) {
            parser_advance(p, 1); // ,
            continue;
        }

        if (token->type != TOKEN_RPAREN)
            parser_set_error_and_abort(p, 2.0f/3.0f,
                    "')' needed to end parameters definition", token);
    }

    parser_advance(p, 1); // )
    
    return parameters;
}

ASTNode * parse_void_type(Parser *p)
{
    ASTNode *node = create_ast_node(AST_TYPE);

    Token *token = malloc(sizeof(Token));
    token->type = TOKEN_IDENTIFIER;
    token->text = "void";
    token->line = parser_peek(p, 0)->line;
    token->column = parser_peek(p, 0)->column;

    node->token = token;

    return node;
}

ASTNode * parse_function(Parser *p)
{
    if (parser_peek(p, 0)->type != TOKEN_FUNC) return NULL;
    parser_advance(p, 1); // func


    Token *token = parser_peek(p, 0);

    ASTNode *name = parse_identifier(p);
    if (name == NULL)
        parser_set_error_and_abort(p, 1.0f/4.0f, "Name needed on function", token);

    if (parser_peek(p, 0)->type != TOKEN_LPAREN)
        parser_set_error_and_abort(p, 2.0f/4.0f,
                "'(' needed after function name", parser_peek(p, 0));

    ArrayList *parameters = parse_parameters(p);

    if (parameters == NULL) return NULL;

    ASTNode *type = NULL;

    if (parser_peek(p, 0)->type == TOKEN_ARROW) {
        parser_advance(p, 1); // ->
        type = parse_type(p);

        if (type == NULL)
            parser_set_error_and_abort(p, 2.0f/4.0f,
                    "Return type needed after '->'", parser_peek(p, 0));
    } else {
        type = parse_void_type(p);
    }

    ASTNode *node = create_ast_node(AST_FUNCTION);
    node->left = type;
    node->token = name->token;
    node->children = parameters;
    if (parser_peek(p, 0)->type == TOKEN_NAMED_BLOCK) {
        node->right = parse_named_block(p);
        node->right->is_named_function_body = 1;
    } else {
        node->right = parse_block(p);
    }

    return node;

}

static char * operator_internal_name(int type)
{
    switch (type) {
        case TOKEN_PLUS: return "__operator_add";
        case TOKEN_MINUS: return "__operator_sub";
        case TOKEN_STAR: return "__operator_mul";
        case TOKEN_SLASH: return "__operator_div";
        case TOKEN_EQUALS: return "__operator_eq";
        case TOKEN_BANG: return "__operator_not";
        default: return NULL;
    }
}

static ArrayList * parse_operator_parameters(Parser *p)
{
    if (parser_peek(p, 0)->type != TOKEN_LPAREN) return NULL;
    parser_advance(p, 1);

    ArrayList *parameters = array_list_create(sizeof(ASTNode), 2);
    while (parser_peek(p, 0)->type != TOKEN_RPAREN) {
        ASTNode *type = parse_type(p);
        ASTNode *name = parse_identifier(p);
        if (type == NULL || name == NULL)
            parser_set_error_and_abort(p, 0.5f,
                    "Operator parameters use 'Type name' syntax",
                    parser_peek(p, 0));

        ASTNode *parameter = create_ast_node(AST_PARAMETER);
        parameter->left = type;
        parameter->token = name->token;
        array_list_add(parameters, parameter);

        if (parser_peek(p, 0)->type == TOKEN_COMMA) {
            parser_advance(p, 1);
            continue;
        }
        if (parser_peek(p, 0)->type != TOKEN_RPAREN)
            parser_set_error_and_abort(p, 0.75f,
                    "')' needed after operator parameters", parser_peek(p, 0));
    }
    parser_advance(p, 1);
    return parameters;
}

ASTNode * parse_operator_overload(Parser *p)
{
    if (parser_peek(p, 0)->type != TOKEN_FUNC) return NULL;
    int start = p->pos;
    parser_advance(p, 1);

    Token *operator = parser_peek(p, 0);
    char *internal_name = operator_internal_name(operator->type);
    if (internal_name == NULL || parser_peek(p, 1)->type != TOKEN_LPAREN) {
        p->pos = start;
        return NULL;
    }
    parser_advance(p, 1);
    ArrayList *parameters = parse_operator_parameters(p);

    if (parameters->size == 1 && operator->type == TOKEN_MINUS)
        internal_name = "__operator_negate";
    else if (parameters->size == 1 && operator->type == TOKEN_PLUS)
        internal_name = "__operator_positive";
    else if (operator->type == TOKEN_BANG && parameters->size != 1)
        parser_set_error_and_abort(p, 0.75f,
                "'!' overload must have one parameter", operator);
    else if (operator->type != TOKEN_BANG && parameters->size != 1 &&
            parameters->size != 2)
        parser_set_error_and_abort(p, 0.75f,
                "Operator overload must have one or two parameters", operator);

    if (parser_peek(p, 0)->type != TOKEN_ARROW)
        parser_set_error_and_abort(p, 0.8f,
                "'->' and a return type are required for operator overloads",
                parser_peek(p, 0));
    parser_advance(p, 1);
    ASTNode *return_type = parse_type(p);
    if (return_type == NULL)
        parser_set_error_and_abort(p, 0.9f,
                "Operator return type needed after '->'", parser_peek(p, 0));

    ASTNode *node = create_ast_node(AST_FUNCTION);
    node->left = return_type;
    node->children = parameters;
    node->is_operator_overload = 1;
    node->token = calloc(1, sizeof(Token));
    node->token->type = TOKEN_IDENTIFIER;
    node->token->text = internal_name;
    node->token->line = operator->line;
    node->token->column = operator->column;
    asprintf(&node->base_c_name, "nell_operator_%s",
            internal_name + strlen("__operator_"));
    node->c_name = node->base_c_name;
    node->right = parse_block(p);
    return node;
}

ASTNode * parse_argument(Parser *p)
{
    ASTNode *node = create_ast_node(AST_ARGUMENT);
    node->right = parse_expression(p);

    return node;
}

ArrayList * parse_arguments(Parser *p)
{
    Token *token = parser_peek(p, 0);
    if (token->type != TOKEN_LPAREN) return NULL;

    parser_advance(p, 1); // (

    ArrayList *arguments = array_list_create(sizeof(ASTNode), 1);

    while (parser_peek(p, 0)->type != TOKEN_RPAREN) {
        array_list_add(arguments, parse_argument(p));

        token = parser_peek(p, 0);
        if (token->type == TOKEN_COMMA) {
            parser_advance(p, 1); // ,
            continue;
        }

        if (token->type != TOKEN_RPAREN)
            parser_set_error_and_abort(p, 2.0f/3.0f,
                    "')' needed to end parameters execution", token);
    }

    parser_advance(p, 1); // )
    
    return arguments;
}

ASTNode * parse_call(Parser *p)
{
    ASTNode *name = parse_identifier(p);

    if (name == NULL) return NULL;

    // Pre-scan the ( '.' | '->' IDENT )* chain without consuming
    int offset = 0;
    while ((parser_peek(p, offset)->type == TOKEN_DOT ||
            parser_peek(p, offset)->type == TOKEN_ARROW) &&
           is_identifier(parser_peek(p, offset + 1)))
        offset += 2;

    if (offset == 0) {
        ArrayList *arguments = parse_arguments(p);

        if (arguments == NULL) return NULL;

        ASTNode *node = create_ast_node(AST_CALL);
        node->token = name->token;
        node->children = arguments;

        return node;
    }

    // Member form: only a method call if the chain ends before '('
    if (parser_peek(p, offset)->type != TOKEN_LPAREN) return NULL;

    // Consume the chain: the last identifier is the method,
    // everything before it is the receiver
    ASTNode *receiver = name;
    Token *sep = NULL;
    ASTNode *method = NULL;

    while (parser_peek(p, 0)->type == TOKEN_DOT ||
           parser_peek(p, 0)->type == TOKEN_ARROW) {
        sep = parser_peek(p, 0);
        parser_advance(p, 1); // . | ->
        method = parse_identifier(p);

        if (parser_peek(p, 0)->type == TOKEN_DOT ||
            parser_peek(p, 0)->type == TOKEN_ARROW) {
            ASTNode *member = create_ast_node(AST_MEMBER);
            member->left = receiver;
            member->right = method;
            member->token = sep;
            receiver = member;
        }
    }

    ArrayList *arguments = parse_arguments(p);

    if (arguments == NULL) return NULL;

    ASTNode *node = create_ast_node(AST_METHOD_CALL);
    node->left = receiver;
    node->right = method;
    node->token = sep;
    node->children = arguments;

    return node;
}

ASTNode * parse_else(Parser *p)
{
    if (parser_peek(p, 0)->type != TOKEN_ELSE) return NULL;
    parser_advance(p, 1); // else

    ASTNode *node = create_ast_node(AST_ELSE);

    if (parser_peek(p, 0)->type == TOKEN_IF) {
        node->right = parse_if(p);
        return node;
    }

    node->right = parse_block(p);

    return node;
}

ASTNode * parse_if(Parser *p)
{
    if (parser_peek(p, 0)->type != TOKEN_IF) return NULL;
    parser_advance(p, 1); // if

    ASTNode *node = create_ast_node(AST_IF);
    node->left = parse_expression(p);
    if (node->left == NULL) {
        parser_set_error_and_abort(p, 2.0/5.0, "if needs a condition", parser_peek(p, 0));
    }

    // Parênteses são opcionais: um group isolado é a própria condição.
    if (node->left->type == AST_GROUP)
        node->left = node->left->left;

    node->right = parse_statement(p);

    return node;
}

ASTNode * parse_while(Parser *p)
{
    if (parser_peek(p, 0)->type != TOKEN_WHILE) return NULL;
    parser_advance(p, 1); // while

    ASTNode *node = create_ast_node(AST_WHILE);
    node->left = parse_expression(p);
    if (node->left == NULL)
        parser_set_error_and_abort(p, 2.0/5.0, "while needs a condition", parser_peek(p, 0));

    // Parênteses são opcionais: um group isolado é a própria condição.
    if (node->left->type == AST_GROUP)
        node->left = node->left->left;

    node->right = parse_block(p);

    return node;
}

ASTNode * parse_do_while(Parser *p)
{
    if (parser_peek(p, 0)->type != TOKEN_DO) return NULL;
    parser_advance(p, 1); // do

    ASTNode *node = create_ast_node(AST_DO_WHILE);

    node->right = parse_block(p);
    if (node->right == NULL)
        parser_set_error_and_abort(p, 1.0/3.0, "'{' needed after 'do'",
                parser_peek(p, 0));

    if (parser_peek(p, 0)->type != TOKEN_WHILE)
        parser_set_error_and_abort(p, 2.0/3.0,
                "'while' needed after do block", parser_peek(p, 0));
    parser_advance(p, 1); // while

    node->left = parse_expression(p);
    if (node->left == NULL)
        parser_set_error_and_abort(p, 2.5/3.0,
                "do-while needs a condition", parser_peek(p, 0));

    // Parênteses são opcionais: um group isolado é a própria condição.
    if (node->left->type == AST_GROUP)
        node->left = node->left->left;

    if (parser_peek(p, 0)->type == TOKEN_SEMICOLON)
        parser_advance(p, 1); // ; (opcional)

    return node;
}

int for_header_has_semicolon(Parser *p)
{
    int depth = 0;

    for (int i = 0; p->pos + i < p->list->size; i++) {
        Token *token = array_list_get(p->list, p->pos + i);

        if (token->type == TOKEN_EOF) return 0;

        if (token->type == TOKEN_LPAREN) {
            depth++;
        } else if (token->type == TOKEN_RPAREN) {
            depth--;
            if (depth == 0) return 0;
        } else if (token->type == TOKEN_SEMICOLON && depth > 0) {
            return 1;
        }
    }

    return 0;
}

ASTNode * parse_for(Parser *p)
{
    if (parser_peek(p, 0)->type != TOKEN_FOR) return NULL;

    Token *for_token = parser_peek(p, 0);
    parser_advance(p, 1); // for

    if (parser_peek(p, 0)->type == TOKEN_LPAREN && for_header_has_semicolon(p))
        parser_set_error_and_abort(p, 0,
                "C-style for is not supported; use 'for start..end'",
                parser_peek(p, 0));

    ASTNode *node = create_ast_node(AST_FOR_RANGE);
    node->token = for_token;
    node->children = array_list_create(sizeof(ASTNode), 2);

    ASTNode *start = parse_expression(p);
    if (start == NULL)
        parser_set_error_and_abort(p, 1.0/3.0,
                "Range start needed in for", parser_peek(p, 0));

    if (parser_peek(p, 0)->type != TOKEN_DOUBLE_DOT)
        parser_set_error_and_abort(p, 1.0/2.0,
                "for needs a range (start..end)", parser_peek(p, 0));
    parser_advance(p, 1); // ..

    ASTNode *end = parse_expression(p);
    if (end == NULL)
        parser_set_error_and_abort(p, 2.0/3.0,
                "Range end needed in for", parser_peek(p, 0));

    array_list_add(node->children, start);
    array_list_add(node->children, end);

    node->right = parse_block(p);

    return node;
}

ASTNode * parse_typedef(Parser *p)
{
    if (parser_peek(p, 0)->type != TOKEN_TYPEDEF) return NULL;
    parser_advance(p, 1); // typedef

    ASTNode * type = parse_type(p);
    if (type == NULL) {
        parser_set_error_and_abort(p, 1.0f/3.0f, "Type needed in typedef",
                parser_peek(p, 0));
        return NULL;
    }

    ASTNode *identifier = parse_identifier(p);
    if (identifier == NULL) {
        parser_set_error_and_abort(p, 2.0f/3.0f, "Identifier needed in typedef",
                parser_peek(p, 0));
        return NULL;
    }

    ASTNode *node = create_ast_node(AST_TYPEDEF);
    node->left = type;
    node->right = identifier;

    return node;
}

ASTNode * parse_import(Parser *p)
{
    if (parser_peek(p, 0)->type != TOKEN_IMPORT) return NULL;

    if (p->level != 1)
        parser_set_error_and_abort(p, 0,
                "import is only allowed at global scope", parser_peek(p, 0));

    parser_advance(p, 1); // import

    ASTNode *name = parse_string(p);

    if (name == NULL)
        parser_set_error_and_abort(p, 1.0f/3.0f,
                "Module name needed after 'import'", parser_peek(p, 0));

    ASTNode *node = create_ast_node(AST_IMPORT);
    node->token = name->token;

    if (parser_peek(p, 0)->type == TOKEN_AS) {
        parser_advance(p, 1); // as

        ASTNode *alias = parse_identifier(p);
        if (alias == NULL)
            parser_set_error_and_abort(p, 2.0f/3.0f,
                    "Alias name needed after 'as'", parser_peek(p, 0));

        node->right = alias;
    }

    if (parser_peek(p, 0)->type == TOKEN_SEMICOLON)
        parser_advance(p, 1); // ; (opcional)

    return node;
}

ASTNode * parse_instruction(Parser *p)
{
    ParseFunction parses[] = {
        parse_assignment,
        parse_variable,
        parse_return,
        parse_constant,
        parse_break,
        parse_continue,
        parse_expression,
        parse_typedef,
    };

    return try_parses(p, parses, parses_count(parses));
}

ASTNode * parse_field(Parser *p)
{
    ASTNode *type;

    ASTNode *name = parse_identifier(p);
    // Formato da linguagem: nome: tipo [= valor]
    if (name == NULL)
        parser_set_error_and_abort(p, 0, "Name needed on field",
                parser_peek(p, 0));

    Token *token = parser_peek(p, 0);
    if (token->type != TOKEN_COLON)
        parser_set_error_and_abort(p, 0, "Colon needed on field", token);

    parser_advance(p, 1); // :

    type = parse_type(p);
    if (type == NULL)
        parser_set_error_and_abort(p, 0, "Type needed on field", parser_peek(p, 0));

    ASTNode *default_val = NULL;
    if (parser_peek(p, 0)->type == TOKEN_ASSIGN) {
        parser_advance(p, 1); // =
        default_val = parse_expression(p);
        if (default_val == NULL)
            parser_set_error_and_abort(p, 1.0f,
                    "Value needed after '=' on field", parser_peek(p, 0));
    }

    parser_match(p, TOKEN_SEMICOLON, "';' needed to define a field");

    ASTNode *node = create_ast_node(AST_FIELD);
    node->left = type;
    node->right = name;

    if (default_val != NULL) {
        node->children = array_list_create(sizeof(ASTNode), 1);
        array_list_add(node->children, default_val);
    }

    return node;
}

ASTNode * parse_struct(Parser *p)
{
    if (parser_peek(p, 0)->type != TOKEN_STRUCT) return NULL;
    Token *token = parser_peek(p, 1);
    if (token->type != TOKEN_IDENTIFIER) {
        parser_set_error(p, 1.0/3.0, "struct name has to be identifier", token, 0);
        return NULL;
    }
    if (parser_peek(p, 2)->type != TOKEN_LBRACE &&
            parser_peek(p, 2)->type != TOKEN_COLON) {
        parser_set_error(p, 2.0/3.0, "struct need a block", token, 0);
        return NULL;
    }
    parser_advance(p, 1); // struct
    
    ASTNode *name = parse_identifier(p);

    ASTNode *node = create_ast_node(AST_STRUCT);
    node->left = name;
    node->children = array_list_create(sizeof(ASTNode), 1);

    if (parser_peek(p, 0)->type == TOKEN_COLON) {
        parser_advance(p, 1);
        ASTNode *base = parse_identifier(p);
        if (base == NULL)
            parser_set_error_and_abort(p, 1.0/2.0,
                    "Base struct name needed after ':'", parser_peek(p, 0));
        node->base_type = base->token->text;
    }
    if (parser_peek(p, 0)->type != TOKEN_LBRACE)
        parser_set_error_and_abort(p, 1.0/2.0, "'{' needed after struct name",
                parser_peek(p, 0));
    parser_advance(p, 1); // {

    while (parser_peek(p, 0)-> type != TOKEN_RBRACE) {
        ASTNode *child = NULL;

        if (parser_peek(p, 0)->type == TOKEN_FUNC) {
            child = parse_function(p);
            if (child == NULL) {
                parser_report_error(p);
                exit(1);
            }
            child->method_owner = name->token->text;
        } else {
            child = parse_field(p);
            if (child == NULL) {
                parser_report_error(p);
                exit(1);
            }
        }

        array_list_add(node->children, child);
    }
    parser_advance(p, 1); // }
    if (parser_peek(p, 0)->type == TOKEN_SEMICOLON)
        parser_advance(p, 1); // ; (opcional)

    return node;
}

ASTNode * parse_extension(Parser *p)
{
    Token *keyword = parser_peek(p, 0);
    if (keyword->type != TOKEN_EXTENSION)
        return NULL;

    parser_advance(p, 1);
    ASTNode *target = parse_identifier(p);
    if (target == NULL)
        parser_set_error_and_abort(p, 1.0/3.0,
                "Struct name needed after 'extension'", parser_peek(p, 0));
    if (parser_peek(p, 0)->type != TOKEN_LBRACE)
        parser_set_error_and_abort(p, 2.0/3.0,
                "'{' needed after extension target", parser_peek(p, 0));
    parser_advance(p, 1);

    ASTNode *node = create_ast_node(AST_EXTENSION);
    node->token = keyword;
    node->left = target;
    node->children = array_list_create(sizeof(ASTNode), 1);

    while (parser_peek(p, 0)->type != TOKEN_RBRACE) {
        ASTNode *child = NULL;
        if (parser_peek(p, 0)->type == TOKEN_FUNC) {
            child = parse_function(p);
            if (child == NULL) {
                parser_report_error(p);
                exit(1);
            }
            child->method_owner = target->token->text;
        } else {
            child = parse_field(p);
            if (child == NULL) {
                parser_report_error(p);
                exit(1);
            }
        }
        array_list_add(node->children, child);
    }
    parser_advance(p, 1);
    if (parser_peek(p, 0)->type == TOKEN_SEMICOLON)
        parser_advance(p, 1);
    return node;
}

ASTNode * parse_member(Parser *p)
{
    if (!is_identifier(parser_peek(p, 0))) return NULL;
    Token *token = parser_peek(p, 1);
    if (token->type != TOKEN_DOT && token->type != TOKEN_ARROW) return NULL;

    ASTNode *node = create_ast_node(AST_MEMBER);
    node->left = parse_identifier(p);
    parser_advance(p, 1); // . | ->

    node->right = parse_identifier(p);
    node->token = token;
    if (node->right == NULL)
        parser_set_error_and_abort(p, 2.0/3.0, "member needs a identifier", token);

    token = parser_peek(p, 0);
    while (token->type == TOKEN_DOT || token->type == TOKEN_ARROW) {
        parser_advance(p, 1); // . | ->

        if (!is_identifier(parser_peek(p, 0)))
            parser_set_error_and_abort(p, 2.0/3.0, "member needs a identifier", token);
        
        ASTNode *node2 = create_ast_node(AST_MEMBER);

        node2->left = node;
        node2->right = parse_identifier(p);
        node2->token = token;
        node = node2;

        token = parser_peek(p, 0);
    }

    return node;
}

static ASTNode *parse_named_block(Parser *p)
{
    Token *token = parser_peek(p, 0);
    if (token->type != TOKEN_NAMED_BLOCK) return NULL;
    NellNamedParser callback = nell_named_block_parser(token->text);
    if (callback == NULL) {
        parser_set_error_and_abort(p, 1.0/2.0,
                "No parser registered for named block", token);
        return NULL;
    }
    return callback(p, nell_translator_api());
}

ASTNode * parse_statement(Parser *p)
{
    ParseFunction parses[] = {
        parse_named_block,
        parse_operator_overload,
        parse_import,
        parse_function,
        parse_if,
        parse_else,
        parse_while,
        parse_do_while,
        parse_for,
        parse_struct,
        parse_extension,
        parse_block,
    };

    ASTNode *node = try_parses(p, parses, parses_count(parses));

    if (node != NULL) return node;

    ASTNode *instruction = parse_instruction(p);

    if (instruction == NULL) {
        parser_report_error(p);
        exit(1);
    }

    parser_match(p, TOKEN_SEMICOLON, "';' needed to end a instruction");

    node = create_ast_node(AST_STATEMENT);
    node->left = instruction;

    return node;
}

ASTNode * parse_block(Parser *p)
{
    ParseFunction parses[] = {
        parse_statement
    };

    int is_root = p->level == 0;
    Token *token = parser_peek(p, 0);
    if (!is_root) {
        if (token->type != TOKEN_LBRACE) {
            parser_set_error(p, 0, "'{' needed start a block", token, 0);
            return NULL;
        }
        parser_advance(p, 1); // {
    }

    ASTNode *block = create_ast_node(AST_BLOCK);
    block->children = array_list_create(sizeof(ASTNode), 1);

    p->level++;

    while (parser_peek(p, 0)->type != (is_root ? TOKEN_EOF : TOKEN_RBRACE)) {
        ASTNode *node = try_parses(p, parses, parses_count(parses));

        if (node == NULL) {
            parser_report_error(p);
            exit(1);
        }

        array_list_add(block->children, node);
    }

    if (!is_root) parser_match(p, TOKEN_RBRACE, "'}' needed end a block");

    p->level--;

    return block;
}

ASTNode * parse(ArrayList *list, char *source, char *file_name)
{
    Parser p = {0}; 
    p.list = list;
    p.source = source;
    p.file_name = file_name;
    p.error_info.progress = -1;

    ASTNode *ast = parse_block(&p);

    Token *t = parser_peek(&p, 0);
    if (t->type != TOKEN_EOF) {
        printf("Erro: unexpected token at end\n");
        printf("Got: '%s'", t->text);
        exit(1);
    }

    return ast;
}

