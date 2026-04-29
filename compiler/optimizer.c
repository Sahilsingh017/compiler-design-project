#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "optimizer.h"

static int is_number(const char *s) {
    if (!s || !*s) return 0;
    int i = 0;
    if (s[i] == '-') i++;
    int has_digit = 0;
    for (; s[i]; i++) {
        if (isdigit((unsigned char)s[i])) { has_digit = 1; continue; }
        if (s[i] == '.') continue;
        return 0;
    }
    return has_digit;
}

static double to_num(const char *s) { return atof(s); }

static void format_num(char *buf, double v) {
    if (v == (long long)v)
        snprintf(buf, MAX_OPERAND, "%lld", (long long)v);
    else
        snprintf(buf, MAX_OPERAND, "%g", v);
}

OptimizeResult optimize(TACList *tl) {
    OptimizeResult or_;
    memset(&or_, 0, sizeof(or_));
    or_.original = *tl;

    TACList *out = &or_.optimized;
    out->count = 0;

    for (int i = 0; i < tl->count; i++) {
        TACEntry *e = &tl->entries[i];
        TACEntry ne = *e; /* copy */
        int folded = 0;

        /* ---- Constant Folding for arithmetic / comparison ops ---- */
        if (is_number(e->arg1) && is_number(e->arg2)) {
            double a = to_num(e->arg1), b = to_num(e->arg2);
            double res = 0;
            int    valid = 1, is_cmp = 0;
            int    cmp_res = 0;

            if      (strcmp(e->op, "+")  == 0) res = a + b;
            else if (strcmp(e->op, "-")  == 0) res = a - b;
            else if (strcmp(e->op, "*")  == 0) res = a * b;
            else if (strcmp(e->op, "/")  == 0) {
                if (b == 0.0) { valid = 0; } else res = a / b;
            }
            else if (strcmp(e->op, "%")  == 0) {
                if (b == 0.0) { valid = 0; } else res = (double)((long long)a % (long long)b);
            }
            else if (strcmp(e->op, "==") == 0) { is_cmp = 1; cmp_res = (a == b); }
            else if (strcmp(e->op, "!=") == 0) { is_cmp = 1; cmp_res = (a != b); }
            else if (strcmp(e->op, "<")  == 0) { is_cmp = 1; cmp_res = (a <  b); }
            else if (strcmp(e->op, "<=") == 0) { is_cmp = 1; cmp_res = (a <= b); }
            else if (strcmp(e->op, ">")  == 0) { is_cmp = 1; cmp_res = (a >  b); }
            else if (strcmp(e->op, ">=") == 0) { is_cmp = 1; cmp_res = (a >= b); }
            else valid = 0;

            if (valid) {
                char folded_val[MAX_OPERAND];
                if (is_cmp)
                    snprintf(folded_val, sizeof(folded_val), "%d", cmp_res);
                else
                    format_num(folded_val, res);

                /* Replace the op with a simple assignment of the constant */
                strcpy(ne.op,   "=");
                strncpy(ne.arg1, folded_val, MAX_OPERAND-1);
                ne.arg2[0] = '\0';

                if (or_.log_count < 64) {
                    snprintf(or_.log[or_.log_count++], 256,
                             "Constant Fold: %s %s %s => %s (stored into %s)",
                             e->arg1, e->op, e->arg2, folded_val, e->result);
                }
                folded = 1;
                or_.folds_applied++;
            }
        }

        /* ---- Dead assignment elimination: x = x (no-op) ---- */
        if (!folded && strcmp(e->op, "=") == 0 &&
            strcmp(e->arg1, e->result) == 0) {
            if (or_.log_count < 64) {
                snprintf(or_.log[or_.log_count++], 256,
                         "Eliminated self-assignment: %s = %s", e->result, e->arg1);
            }
            or_.folds_applied++;
            continue; /* skip adding to output */
        }

        if (out->count < MAX_TAC)
            out->entries[out->count++] = ne;
    }

    return or_;
}

void opt_log_json(OptimizeResult *or_, char *buf, int *pos, int max) {
#define OEMIT(s)  do{int _l=strlen(s);if(*pos+_l<max){memcpy(buf+*pos,s,_l);*pos+=_l;}}while(0)
#define OEMITC(c) do{if(*pos<max-1)buf[(*pos)++]=(c);}while(0)
    char tmp[512];
    OEMIT("{\"folds_applied\":");
    snprintf(tmp, sizeof(tmp), "%d", or_->folds_applied);
    OEMIT(tmp);
    OEMIT(",\"log\":[");
    for (int i = 0; i < or_->log_count; i++) {
        if (i > 0) OEMIT(",");
        OEMIT("\"");
        /* escape */
        for (const char *s = or_->log[i]; *s; s++) {
            if (*s == '"') OEMIT("\\\"");
            else { char cc[2]={*s,0}; OEMIT(cc); }
        }
        OEMIT("\"");
    }
    OEMIT("]}");
}
