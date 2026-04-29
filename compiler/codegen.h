#ifndef CODEGEN_H
#define CODEGEN_H

#include "optimizer.h"

#define MAX_ASM_LINES 2048
#define MAX_ASM_LINE   128

typedef struct {
    char lines[MAX_ASM_LINES][MAX_ASM_LINE];
    int  count;
} AsmResult;

AsmResult generate_asm(TACList *tl);
void      asm_to_json(AsmResult *ar, char *buf, int *pos, int max);

#endif
