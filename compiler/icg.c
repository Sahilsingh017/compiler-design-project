#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "icg.h"

static int temp_count  = 0;
static int label_count = 0;

static void new_temp(char *buf) {
    snprintf(buf, MAX_OPERAND, "t%d", temp_count++);
}

static void new_label(char *buf) {
    snprintf(buf, MAX_OPERAND, "L%d", label_count++);
}

static void emit(TACList *tl, const char *op, const char *a1, const char *a2, const char *res) {
    if (tl->count >= MAX_TAC) return;
    TACEntry *e = &tl->entries[tl->count++];
    strncpy(e->op,     op  ? op  : "", MAX_OPERAND-1);
    strncpy(e->arg1,   a1  ? a1  : "", MAX_OPERAND-1);
    strncpy(e->arg2,   a2  ? a2  : "", MAX_OPERAND-1);
    strncpy(e->result, res ? res : "", MAX_OPERAND-1);
}

/* Forward declaration */
static void gen_node(TACList *tl, ASTNode *node, char *result_out);

static void gen_node(TACList *tl, ASTNode *node, char *result_out) {
    if (!node) { if (result_out) result_out[0] = '\0'; return; }

    switch (node->type) {
        /* ---- Literals ---- */
        case NODE_INT_LITERAL:
        case NODE_FLOAT_LITERAL:
            if (result_out) strncpy(result_out, node->value, MAX_OPERAND-1);
            break;

        case NODE_STRING_LITERAL:
            if (result_out) {
                char tmp[MAX_OPERAND];
                snprintf(tmp, sizeof(tmp), "\"%s\"", node->value);
                strncpy(result_out, tmp, MAX_OPERAND-1);
            }
            break;

        /* ---- Identifier ---- */
        case NODE_IDENTIFIER:
            if (result_out) strncpy(result_out, node->value, MAX_OPERAND-1);
            break;

        /* ---- Variable Declaration ---- */
        case NODE_VAR_DECL:
            if (node->child_count > 0) {
                char rhs[MAX_OPERAND];
                gen_node(tl, node->children[0], rhs);
                emit(tl, "=", rhs, "", node->value);
            }
            break;

        /* ---- Binary Op ---- */
        case NODE_BINARY_OP: {
            char lhs[MAX_OPERAND], rhs[MAX_OPERAND], tmp[MAX_OPERAND];
            gen_node(tl, node->children[0], lhs);
            gen_node(tl, node->children[1], rhs);
            new_temp(tmp);
            emit(tl, node->value, lhs, rhs, tmp);
            if (result_out) strncpy(result_out, tmp, MAX_OPERAND-1);
            break;
        }

        /* ---- Unary Op ---- */
        case NODE_UNARY_OP: {
            char operand[MAX_OPERAND], tmp[MAX_OPERAND];
            gen_node(tl, node->children[0], operand);
            new_temp(tmp);
            emit(tl, node->value, operand, "", tmp);
            if (result_out) strncpy(result_out, tmp, MAX_OPERAND-1);
            break;
        }

        /* ---- Assignment ---- */
        case NODE_ASSIGN: {
            char lhs[MAX_OPERAND], rhs[MAX_OPERAND];
            gen_node(tl, node->children[0], lhs);
            gen_node(tl, node->children[1], rhs);
            if (strcmp(node->value, "=") == 0) {
                emit(tl, "=", rhs, "", lhs);
            } else {
                /* += or -= */
                char op[4] = {node->value[0], '\0'};  /* '+' or '-' */
                char tmp[MAX_OPERAND];
                new_temp(tmp);
                emit(tl, op, lhs, rhs, tmp);
                emit(tl, "=", tmp, "", lhs);
            }
            if (result_out) strncpy(result_out, lhs, MAX_OPERAND-1);
            break;
        }

        /* ---- If ---- */
        case NODE_IF: {
            char cond[MAX_OPERAND];
            char label_else[MAX_OPERAND], label_end[MAX_OPERAND];
            new_label(label_else);
            new_label(label_end);

            gen_node(tl, node->children[0], cond);   /* condition */
            emit(tl, "JMP_IF_FALSE", cond, "", label_else);
            gen_node(tl, node->children[1], NULL);   /* then */
            emit(tl, "JMP", "", "", label_end);
            emit(tl, "LABEL", "", "", label_else);
            if (node->child_count > 2)
                gen_node(tl, node->children[2], NULL); /* else */
            emit(tl, "LABEL", "", "", label_end);
            break;
        }

        /* ---- For ---- */
        case NODE_FOR: {
            char label_start[MAX_OPERAND], label_end[MAX_OPERAND], cond[MAX_OPERAND];
            new_label(label_start);
            new_label(label_end);

            /* init (child 0) */
            if (node->child_count > 0) gen_node(tl, node->children[0], NULL);
            emit(tl, "LABEL", "", "", label_start);
            /* condition (child 1) */
            if (node->child_count > 1) gen_node(tl, node->children[1], cond);
            emit(tl, "JMP_IF_FALSE", cond, "", label_end);
            /* body (child 3) */
            if (node->child_count > 3) gen_node(tl, node->children[3], NULL);
            /* update (child 2) */
            if (node->child_count > 2) gen_node(tl, node->children[2], NULL);
            emit(tl, "JMP", "", "", label_start);
            emit(tl, "LABEL", "", "", label_end);
            break;
        }

        /* ---- Switch ---- */
        case NODE_SWITCH: {
            char expr[MAX_OPERAND];
            char label_end[MAX_OPERAND];
            new_label(label_end);

            gen_node(tl, node->children[0], expr);  /* switch expr */

            /* For each case, generate: cmp + conditional jump to case body */
            int n_cases = node->child_count - 1;
            char *case_labels = (char *)malloc(MAX_OPERAND * n_cases);
            for (int i = 0; i < n_cases; i++) {
                ASTNode *c = node->children[i + 1];
                char lbl[MAX_OPERAND];
                new_label(lbl);
                memcpy(case_labels + i * MAX_OPERAND, lbl, MAX_OPERAND);
                if (c->type == NODE_CASE) {
                    char cval[MAX_OPERAND], tmp[MAX_OPERAND];
                    gen_node(tl, c->children[0], cval); /* case value */
                    new_temp(tmp);
                    emit(tl, "==", expr, cval, tmp);
                    emit(tl, "JMP_IF_TRUE", tmp, "", lbl);
                } else {
                    /* default */
                    emit(tl, "JMP", "", "", lbl);
                }
            }
            emit(tl, "JMP", "", "", label_end);

            /* Case bodies */
            for (int i = 0; i < n_cases; i++) {
                char *lbl = case_labels + i * MAX_OPERAND;
                emit(tl, "LABEL", "", "", lbl);
                ASTNode *c = node->children[i + 1];
                int start = (c->type == NODE_CASE) ? 1 : 0;
                for (int j = start; j < c->child_count; j++) {
                    if (c->children[j]->type == NODE_BREAK) {
                        emit(tl, "JMP", "", "", label_end);
                        break;
                    }
                    gen_node(tl, c->children[j], NULL);
                }
            }
            free(case_labels);
            emit(tl, "LABEL", "", "", label_end);
            break;
        }

        /* ---- Block ---- */
        case NODE_BLOCK:
        case NODE_PROGRAM:
            for (int i = 0; i < node->child_count; i++)
                gen_node(tl, node->children[i], NULL);
            break;

        /* ---- Return ---- */
        case NODE_RETURN: {
            char val[MAX_OPERAND] = "";
            if (node->child_count > 0) gen_node(tl, node->children[0], val);
            emit(tl, "RETURN", val, "", "");
            break;
        }

        /* ---- Expr Stmt ---- */
        case NODE_EXPR_STMT: {
            char tmp[MAX_OPERAND];
            if (node->child_count > 0) gen_node(tl, node->children[0], tmp);
            break;
        }

        default: break;
    }
}

/* ------------------------------------------------------------------ */
/* JSON output                                                          */
/* ------------------------------------------------------------------ */

void tac_to_json(TACList *tl, char *buf, int *pos, int max) {
#define TEMIT(s)  do{int _l=strlen(s);if(*pos+_l<max){memcpy(buf+*pos,s,_l);*pos+=_l;}}while(0)
#define TEMITC(c) do{if(*pos<max-1)buf[(*pos)++]=(c);}while(0)
    char tmp[256];
    TEMIT("[");
    for (int i = 0; i < tl->count; i++) {
        if (i > 0) TEMIT(",");
        TACEntry *e = &tl->entries[i];
        snprintf(tmp, sizeof(tmp),
                 "{\"op\":\"%s\",\"arg1\":\"%s\",\"arg2\":\"%s\",\"result\":\"%s\"}",
                 e->op, e->arg1, e->arg2, e->result);
        TEMIT(tmp);
    }
    TEMIT("]");
}

/* ------------------------------------------------------------------ */
/* Public                                                               */
/* ------------------------------------------------------------------ */

TACList generate_tac(ASTNode *root) {
    temp_count  = 0;
    label_count = 0;
    TACList tl;
    memset(&tl, 0, sizeof(tl));
    gen_node(&tl, root, NULL);
    return tl;
}
