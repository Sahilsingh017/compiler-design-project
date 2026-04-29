#ifndef ICG_H
#define ICG_H

#include "parser.h"

#define MAX_TAC     1024
#define MAX_OPERAND  64

typedef struct {
    char op[MAX_OPERAND];
    char arg1[MAX_OPERAND];
    char arg2[MAX_OPERAND];
    char result[MAX_OPERAND];
} TACEntry;

typedef struct {
    TACEntry entries[MAX_TAC];
    int      count;
} TACList;

TACList generate_tac(ASTNode *root);
void    tac_to_json(TACList *tl, char *buf, int *pos, int max);

#endif
