#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lexer.h"
#include "parser.h"
#include "semantic.h"
#include "icg.h"
#include "optimizer.h"
#include "codegen.h"

#define BUF_SIZE (1 << 22)   /* 4 MB output buffer */

static char out_buf[BUF_SIZE];

static void emit_str(int *pos, const char *s) {
    int l = (int)strlen(s);
    if (*pos + l < BUF_SIZE) { memcpy(out_buf + *pos, s, l); *pos += l; }
}
static void emit_char(int *pos, char c) {
    if (*pos < BUF_SIZE - 1) out_buf[(*pos)++] = c;
}

/* Escape a C string for JSON embedding */
static void emit_json_str(int *pos, const char *s) {
    emit_char(pos, '"');
    for (; *s; s++) {
        if      (*s == '"')  { emit_str(pos, "\\\""); }
        else if (*s == '\\') { emit_str(pos, "\\\\"); }
        else if (*s == '\n') { emit_str(pos, "\\n");  }
        else if (*s == '\r') { emit_str(pos, "\\r");  }
        else if (*s == '\t') { emit_str(pos, "\\t");  }
        else emit_char(pos, *s);
    }
    emit_char(pos, '"');
}

/* Read the entire stdin into a dynamically allocated buffer */
static char *read_stdin(void) {
    size_t capacity = 4096, size = 0;
    char *buf = (char *)malloc(capacity);
    if (!buf) return NULL;
    int c;
    while ((c = fgetc(stdin)) != EOF) {
        if (size + 1 >= capacity) {
            capacity *= 2;
            char *nb = (char *)realloc(buf, capacity);
            if (!nb) { free(buf); return NULL; }
            buf = nb;
        }
        buf[size++] = (char)c;
    }
    buf[size] = '\0';
    return buf;
}

int main(void) {
    /* ---- Read source from stdin ---- */
    char *source = read_stdin();
    if (!source) {
        fprintf(stdout, "{\"error\":\"Failed to read source code\"}");
        return 1;
    }

    int pos = 0;
    emit_str(&pos, "{");

    /* ============================================================= */
    /* PHASE 1 – Lexical Analysis                                      */
    /* ============================================================= */
    LexerResult lr = lex(source);

    emit_str(&pos, "\"tokens\":[");
    for (int i = 0; i < lr.count; i++) {
        if (i > 0) emit_char(&pos, ',');
        char tmp[512];
        snprintf(tmp, sizeof(tmp), "{\"type\":\"%s\",\"value\":",
                 token_type_name(lr.tokens[i].type));
        emit_str(&pos, tmp);
        emit_json_str(&pos, lr.tokens[i].value);
        snprintf(tmp, sizeof(tmp), ",\"line\":%d}", lr.tokens[i].line);
        emit_str(&pos, tmp);
    }
    emit_str(&pos, "],");

    emit_str(&pos, "\"lexer_errors\":[");
    for (int i = 0; i < lr.error_count; i++) {
        if (i > 0) emit_char(&pos, ',');
        emit_json_str(&pos, lr.errors[i]);
    }
    emit_str(&pos, "],");

    /* ============================================================= */
    /* PHASE 2 – Syntax Analysis / AST                                */
    /* ============================================================= */
    ParseResult pr = parse(&lr);

    emit_str(&pos, "\"ast\":");
    ast_print_json(pr.root, 0, out_buf, &pos, BUF_SIZE);
    emit_char(&pos, ',');

    emit_str(&pos, "\"parser_errors\":[");
    for (int i = 0; i < pr.error_count; i++) {
        if (i > 0) emit_char(&pos, ',');
        emit_json_str(&pos, pr.errors[i]);
    }
    emit_str(&pos, "],");

    /* ============================================================= */
    /* PHASE 3 – Semantic Analysis                                     */
    /* ============================================================= */
    SemanticResult sr = analyze(pr.root);

    emit_str(&pos, "\"symbol_table\":");
    semantic_table_json(&sr, out_buf, &pos, BUF_SIZE);
    emit_char(&pos, ',');

    emit_str(&pos, "\"semantic_errors\":[");
    for (int i = 0; i < sr.error_count; i++) {
        if (i > 0) emit_char(&pos, ',');
        emit_json_str(&pos, sr.errors[i]);
    }
    emit_str(&pos, "],");

    /* ============================================================= */
    /* PHASE 4 – Intermediate Code Generation                         */
    /* ============================================================= */
    TACList tac = generate_tac(pr.root);

    emit_str(&pos, "\"tac\":");
    tac_to_json(&tac, out_buf, &pos, BUF_SIZE);
    emit_char(&pos, ',');

    /* ============================================================= */
    /* PHASE 5 – Optimization                                          */
    /* ============================================================= */
    OptimizeResult opt = optimize(&tac);

    emit_str(&pos, "\"optimized_tac\":");
    tac_to_json(&opt.optimized, out_buf, &pos, BUF_SIZE);
    emit_char(&pos, ',');

    emit_str(&pos, "\"opt_log\":");
    opt_log_json(&opt, out_buf, &pos, BUF_SIZE);
    emit_char(&pos, ',');

    /* ============================================================= */
    /* PHASE 6 – Target Code Generation                               */
    /* ============================================================= */
    AsmResult asm_out = generate_asm(&opt.optimized);

    emit_str(&pos, "\"assembly\":");
    asm_to_json(&asm_out, out_buf, &pos, BUF_SIZE);

    emit_str(&pos, "}");
    emit_char(&pos, '\0');

    fputs(out_buf, stdout);
    fflush(stdout);

    /* Cleanup */
    free_ast(pr.root);
    free(source);
    return 0;
}
