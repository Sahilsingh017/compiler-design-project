#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "codegen.h"

#define MAX_REGS 32
static char reg_map[MAX_REGS][MAX_OPERAND];
static int  reg_used = 0;

static void reset_regs(void) {
    reg_used = 0;
    memset(reg_map, 0, sizeof(reg_map));
}

static const char *get_reg(const char *name) {
    /* If already mapped, return it */
    for (int i = 0; i < reg_used; i++)
        if (strcmp(reg_map[i], name) == 0) {
            static char res[16];
            snprintf(res, sizeof(res), "R%d", i);
            return res;
        }
    /* Allocate new register (wrap around if too many) */
    int idx = reg_used % MAX_REGS;
    strncpy(reg_map[idx], name, MAX_OPERAND-1);
    if (reg_used < MAX_REGS) reg_used++;
    static char res[16];
    snprintf(res, sizeof(res), "R%d", idx);
    return res;
}

static int is_temp(const char *s) {
    return s && s[0] == 't' && s[1] >= '0' && s[1] <= '9';
}

static int is_literal(const char *s) {
    if (!s || !*s) return 0;
    int i = 0;
    if (s[0] == '-') i++;
    if (s[0] == '"') return 1; /* string */
    for (; s[i]; i++)
        if (s[i] != '.' && (s[i] < '0' || s[i] > '9')) return 0;
    return 1;
}

static void add_line(AsmResult *ar, const char *line) {
    if (ar->count < MAX_ASM_LINES)
        strncpy(ar->lines[ar->count++], line, MAX_ASM_LINE-1);
}

AsmResult generate_asm(TACList *tl) {
    AsmResult ar;
    memset(&ar, 0, sizeof(ar));
    reset_regs();

    char buf[MAX_ASM_LINE];

    for (int i = 0; i < tl->count; i++) {
        TACEntry *e = &tl->entries[i];

        /* LABEL */
        if (strcmp(e->op, "LABEL") == 0) {
            snprintf(buf, sizeof(buf), "%s:", e->result);
            add_line(&ar, buf);
            continue;
        }

        /* JMP */
        if (strcmp(e->op, "JMP") == 0) {
            snprintf(buf, sizeof(buf), "    JMP %s", e->result);
            add_line(&ar, buf);
            continue;
        }

        /* JMP_IF_FALSE */
        if (strcmp(e->op, "JMP_IF_FALSE") == 0) {
            const char *cond_reg;
            if (is_literal(e->arg1)) {
                snprintf(buf, sizeof(buf), "    LOAD R_tmp, %s", e->arg1);
                add_line(&ar, buf);
                cond_reg = "R_tmp";
            } else {
                cond_reg = get_reg(e->arg1);
            }
            snprintf(buf, sizeof(buf), "    JMP_IF_FALSE %s, %s", cond_reg, e->result);
            add_line(&ar, buf);
            continue;
        }

        /* JMP_IF_TRUE */
        if (strcmp(e->op, "JMP_IF_TRUE") == 0) {
            const char *cond_reg;
            if (is_literal(e->arg1)) {
                snprintf(buf, sizeof(buf), "    LOAD R_tmp, %s", e->arg1);
                add_line(&ar, buf);
                cond_reg = "R_tmp";
            } else {
                cond_reg = get_reg(e->arg1);
            }
            snprintf(buf, sizeof(buf), "    JMP_IF_TRUE %s, %s", cond_reg, e->result);
            add_line(&ar, buf);
            continue;
        }

        /* RETURN */
        if (strcmp(e->op, "RETURN") == 0) {
            if (e->arg1[0]) {
                if (is_literal(e->arg1))
                    snprintf(buf, sizeof(buf), "    LOAD R0, %s", e->arg1);
                else
                    snprintf(buf, sizeof(buf), "    MOV  R0, %s", get_reg(e->arg1));
                add_line(&ar, buf);
            }
            add_line(&ar, "    RET");
            continue;
        }

        /* Simple assignment: result = arg1 */
        if (strcmp(e->op, "=") == 0) {
            const char *dst = get_reg(e->result);
            if (is_literal(e->arg1)) {
                snprintf(buf, sizeof(buf), "    LOAD %s, %s", dst, e->arg1);
            } else {
                const char *src = get_reg(e->arg1);
                snprintf(buf, sizeof(buf), "    MOV  %s, %s", dst, src);
            }
            add_line(&ar, buf);
            continue;
        }

        /* Arithmetic / logical binary ops */
        const char *asm_op = NULL;
        if      (strcmp(e->op, "+")  == 0) asm_op = "ADD";
        else if (strcmp(e->op, "-")  == 0) asm_op = "SUB";
        else if (strcmp(e->op, "*")  == 0) asm_op = "MUL";
        else if (strcmp(e->op, "/")  == 0) asm_op = "DIV";
        else if (strcmp(e->op, "%")  == 0) asm_op = "MOD";
        else if (strcmp(e->op, "==") == 0) asm_op = "CMP_EQ";
        else if (strcmp(e->op, "!=") == 0) asm_op = "CMP_NE";
        else if (strcmp(e->op, "<")  == 0) asm_op = "CMP_LT";
        else if (strcmp(e->op, "<=") == 0) asm_op = "CMP_LE";
        else if (strcmp(e->op, ">")  == 0) asm_op = "CMP_GT";
        else if (strcmp(e->op, ">=") == 0) asm_op = "CMP_GE";
        else if (strcmp(e->op, "&&") == 0) asm_op = "AND";
        else if (strcmp(e->op, "||") == 0) asm_op = "OR";

        if (asm_op && e->arg1[0] && e->arg2[0]) {
            const char *dst  = get_reg(e->result);

            /* Load arg1 into a register if needed */
            const char *r1;
            if (is_literal(e->arg1)) {
                snprintf(buf, sizeof(buf), "    LOAD R_a, %s", e->arg1);
                add_line(&ar, buf);
                r1 = "R_a";
            } else {
                r1 = get_reg(e->arg1);
            }

            /* Load arg2 into a register if needed */
            const char *r2;
            if (is_literal(e->arg2)) {
                snprintf(buf, sizeof(buf), "    LOAD R_b, %s", e->arg2);
                add_line(&ar, buf);
                r2 = "R_b";
            } else {
                r2 = get_reg(e->arg2);
            }

            snprintf(buf, sizeof(buf), "    %s  %s, %s, %s", asm_op, dst, r1, r2);
            add_line(&ar, buf);
            continue;
        }

        /* Unary ops: -, ! */
        if (e->arg1[0] && !e->arg2[0]) {
            const char *dst = get_reg(e->result);
            const char *src;
            if (is_literal(e->arg1)) {
                snprintf(buf, sizeof(buf), "    LOAD R_a, %s", e->arg1);
                add_line(&ar, buf);
                src = "R_a";
            } else {
                src = get_reg(e->arg1);
            }
            if      (strcmp(e->op, "-")          == 0)
                snprintf(buf, sizeof(buf), "    NEG  %s, %s", dst, src);
            else if (strcmp(e->op, "!")           == 0)
                snprintf(buf, sizeof(buf), "    NOT  %s, %s", dst, src);
            else if (strcmp(e->op, "++_POST")     == 0) {
                snprintf(buf, sizeof(buf), "    MOV  %s, %s", dst, src);
                add_line(&ar, buf);
                snprintf(buf, sizeof(buf), "    INC  %s", src);
            } else if (strcmp(e->op, "--_POST")   == 0) {
                snprintf(buf, sizeof(buf), "    MOV  %s, %s", dst, src);
                add_line(&ar, buf);
                snprintf(buf, sizeof(buf), "    DEC  %s", src);
            } else {
                snprintf(buf, sizeof(buf), "    ; Unknown unary op %s", e->op);
            }
            add_line(&ar, buf);
            continue;
        }

        /* Fallback comment */
        snprintf(buf, sizeof(buf), "    ; unhandled: %s %s %s -> %s",
                 e->op, e->arg1, e->arg2, e->result);
        add_line(&ar, buf);
    }

    return ar;
}

void asm_to_json(AsmResult *ar, char *buf, int *pos, int max) {
#define AEMIT(s)  do{int _l=strlen(s);if(*pos+_l<max){memcpy(buf+*pos,s,_l);*pos+=_l;}}while(0)
#define AEMITC(c) do{if(*pos<max-1)buf[(*pos)++]=(c);}while(0)
    AEMIT("[");
    for (int i = 0; i < ar->count; i++) {
        if (i > 0) AEMIT(",");
        AEMIT("\"");
        for (const char *s = ar->lines[i]; *s; s++) {
            if      (*s == '"')  AEMIT("\\\"");
            else if (*s == '\\') AEMIT("\\\\");
            else { char cc[2]={*s,0}; AEMIT(cc); }
        }
        AEMIT("\"");
    }
    AEMIT("]");
}
