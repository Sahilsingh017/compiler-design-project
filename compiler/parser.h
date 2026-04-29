#ifndef PARSER_H
#define PARSER_H

#include "lexer.h"

typedef enum {
    NODE_PROGRAM,
    NODE_VAR_DECL,
    NODE_ASSIGN,
    NODE_IF,
    NODE_FOR,
    NODE_SWITCH,
    NODE_CASE,
    NODE_DEFAULT,
    NODE_BREAK,
    NODE_RETURN,
    NODE_BLOCK,
    NODE_BINARY_OP,
    NODE_UNARY_OP,
    NODE_IDENTIFIER,
    NODE_INT_LITERAL,
    NODE_FLOAT_LITERAL,
    NODE_STRING_LITERAL,
    NODE_EXPR_STMT
} NodeType;

#define MAX_CHILDREN 64

typedef struct ASTNode {
    NodeType      type;
    char          value[MAX_TOKEN_LEN];   /* operator, name, literal value */
    struct ASTNode *children[MAX_CHILDREN];
    int           child_count;
    int           line;
    /* For variable declarations */
    char          data_type[32];          /* "int", "float", "char" */
} ASTNode;

typedef struct {
    ASTNode *root;
    int      error_count;
    char     errors[64][256];
} ParseResult;

ParseResult parse(LexerResult *lr);
void        ast_print_json(ASTNode *node, int depth, char *buf, int *pos, int max);
void        free_ast(ASTNode *node);

#endif
