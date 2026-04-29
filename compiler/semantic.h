#ifndef SEMANTIC_H
#define SEMANTIC_H

#include "parser.h"

#define MAX_SYMBOLS 256
#define MAX_SCOPES   16

typedef struct {
    char name[MAX_TOKEN_LEN];
    char type[32];
    int  scope;
    int  line;
} Symbol;

typedef struct {
    Symbol symbols[MAX_SYMBOLS];
    int    count;
    int    scope_level;
    int    error_count;
    char   errors[64][256];
    int    warning_count;
    char   warnings[32][256];
} SemanticResult;

SemanticResult analyze(ASTNode *root);
/* Returns JSON representation of the symbol table */
void semantic_table_json(SemanticResult *sr, char *buf, int *pos, int max);

#endif
