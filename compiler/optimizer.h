#ifndef OPTIMIZER_H
#define OPTIMIZER_H

#include "icg.h"

typedef struct {
    TACList original;
    TACList optimized;
    int     folds_applied;
    char    log[64][256];
    int     log_count;
} OptimizeResult;

OptimizeResult optimize(TACList *tl);
void           opt_log_json(OptimizeResult *or_, char *buf, int *pos, int max);

#endif
