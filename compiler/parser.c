#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "parser.h"


typedef struct {
    LexerResult *lr;
    int          pos;
    ParseResult  result;
} Parser;

static ASTNode *new_node(NodeType type, const char *value, int line) {
    ASTNode *n = (ASTNode *)calloc(1, sizeof(ASTNode));
    n->type  = type;
    n->line  = line;
    if (value) strncpy(n->value, value, MAX_TOKEN_LEN - 1);
    return n;
}

static void add_child(ASTNode *parent, ASTNode *child) {
    /* child may be NULL – we store it as a sentinel so positional
       indices remain stable (e.g. for-loop: init=0 cond=1 update=2 body=3) */
    if (parent->child_count < MAX_CHILDREN)
        parent->children[parent->child_count++] = child;
}

static Token *peek(Parser *p) {
    return &p->lr->tokens[p->pos];
}

static Token *consume(Parser *p) {
    Token *t = &p->lr->tokens[p->pos];
    if (t->type != TOK_EOF) p->pos++;
    return t;
}

static Token *expect(Parser *p, TokenType t) {
    if (peek(p)->type == t) return consume(p);
    /* Error recovery */
    if (p->result.error_count < 64) {
        snprintf(p->result.errors[p->result.error_count++], 256,
                 "Line %d: Expected '%s' but got '%s' ('%s')",
                 peek(p)->line, token_type_name(t),
                 token_type_name(peek(p)->type), peek(p)->value);
    }
    return peek(p);
}

static int match(Parser *p, TokenType t) {
    if (peek(p)->type == t) { consume(p); return 1; }
    return 0;
}

/* Forward declarations */
static ASTNode *parse_statement(Parser *p);
static ASTNode *parse_expression(Parser *p);
static ASTNode *parse_assignment(Parser *p);
static ASTNode *parse_block(Parser *p);

/* ------------------------------------------------------------------ */
/* Expression parsing (precedence climbing)                            */
/* ------------------------------------------------------------------ */

static ASTNode *parse_primary(Parser *p) {
    Token *t = peek(p);
    if (t->type == TOK_INT_LITERAL) {
        consume(p);
        return new_node(NODE_INT_LITERAL, t->value, t->line);
    }
    if (t->type == TOK_FLOAT_LITERAL) {
        consume(p);
        return new_node(NODE_FLOAT_LITERAL, t->value, t->line);
    }
    if (t->type == TOK_STRING_LITERAL) {
        consume(p);
        return new_node(NODE_STRING_LITERAL, t->value, t->line);
    }
    if (t->type == TOK_IDENTIFIER) {
        consume(p);
        return new_node(NODE_IDENTIFIER, t->value, t->line);
    }
    if (t->type == TOK_LPAREN) {
        consume(p);
        ASTNode *expr = parse_expression(p);
        expect(p, TOK_RPAREN);
        return expr;
    }
    /* Unary minus / not */
    if (t->type == TOK_MINUS || t->type == TOK_NOT) {
        consume(p);
        ASTNode *n = new_node(NODE_UNARY_OP, t->value, t->line);
        add_child(n, parse_primary(p));
        return n;
    }
    /* Unknown */
    if (p->result.error_count < 64) {
        snprintf(p->result.errors[p->result.error_count++], 256,
                 "Line %d: Unexpected token '%s' in expression", t->line, t->value);
    }
    consume(p);
    return new_node(NODE_INT_LITERAL, "0", t->line);
}

/* Postfix: ++ / -- */
static ASTNode *parse_postfix(Parser *p) {
    ASTNode *node = parse_primary(p);
    Token *t = peek(p);
    if (t->type == TOK_INC || t->type == TOK_DEC) {
        consume(p);
        char op[4];
        snprintf(op, sizeof(op), "%s_POST", t->value);
        ASTNode *n = new_node(NODE_UNARY_OP, op, t->line);
        add_child(n, node);
        return n;
    }
    return node;
}

static int precedence(TokenType t) {
    switch (t) {
        case TOK_OR:      return 1;
        case TOK_AND:     return 2;
        case TOK_EQ:
        case TOK_NEQ:     return 3;
        case TOK_LT:
        case TOK_LE:
        case TOK_GT:
        case TOK_GE:      return 4;
        case TOK_PLUS:
        case TOK_MINUS:   return 5;
        case TOK_STAR:
        case TOK_SLASH:
        case TOK_PERCENT: return 6;
        default:          return 0;
    }
}

static ASTNode *parse_binop(Parser *p, int min_prec) {
    ASTNode *left = parse_postfix(p);
    while (1) {
        TokenType tt = peek(p)->type;
        int prec = precedence(tt);
        if (prec < min_prec) break;
        Token *op = consume(p);
        ASTNode *right = parse_binop(p, prec + 1);
        ASTNode *n = new_node(NODE_BINARY_OP, op->value, op->line);
        add_child(n, left);
        add_child(n, right);
        left = n;
    }
    return left;
}

static ASTNode *parse_expression(Parser *p) {
    return parse_binop(p, 1);
}

/* ------------------------------------------------------------------ */
/* Statement parsing                                                   */
/* ------------------------------------------------------------------ */

static int is_type(TokenType t) {
    return t == TOK_INT || t == TOK_FLOAT || t == TOK_CHAR;
}

static ASTNode *parse_var_decl(Parser *p) {
    Token *type_tok = consume(p); /* int/float/char */
    Token *name_tok = expect(p, TOK_IDENTIFIER);
    ASTNode *n = new_node(NODE_VAR_DECL, name_tok->value, name_tok->line);
    strncpy(n->data_type, type_tok->value, 31);

    if (peek(p)->type == TOK_ASSIGN) {
        consume(p);
        add_child(n, parse_expression(p));
    }
    expect(p, TOK_SEMICOLON);
    return n;
}

static ASTNode *parse_assignment_or_expr(Parser *p) {
    /* Assess if this is an assignment: IDENTIFIER (=|+=|-=) expr */
    if (peek(p)->type == TOK_IDENTIFIER) {
        Token *id = consume(p);
        TokenType nt = peek(p)->type;
        if (nt == TOK_ASSIGN || nt == TOK_PLUS_ASSIGN || nt == TOK_MINUS_ASSIGN) {
            Token *op = consume(p);
            ASTNode *rhs = parse_expression(p);
            expect(p, TOK_SEMICOLON);
            ASTNode *n = new_node(NODE_ASSIGN, op->value, id->line);
            add_child(n, new_node(NODE_IDENTIFIER, id->value, id->line));
            add_child(n, rhs);
            return n;
        } else if (nt == TOK_INC || nt == TOK_DEC) {
            /* i++ ; */
            Token *op = consume(p);
            expect(p, TOK_SEMICOLON);
            char post_op[8];
            snprintf(post_op, sizeof(post_op), "%s_POST", op->value);
            ASTNode *n = new_node(NODE_EXPR_STMT, post_op, op->line);
            add_child(n, new_node(NODE_IDENTIFIER, id->value, id->line));
            return n;
        } else {
            /* Part of a larger expression – push back by rewinding */
            /* We can't un-consume, so rebuild an identifier-rooted expression */
            ASTNode *idNode = new_node(NODE_IDENTIFIER, id->value, id->line);
            /* Continue as binary expression */
            while (1) {
                TokenType tt = peek(p)->type;
                int prec = precedence(tt);
                if (prec < 1) break;
                Token *op = consume(p);
                ASTNode *right = parse_binop(p, prec + 1);
                ASTNode *bin = new_node(NODE_BINARY_OP, op->value, op->line);
                add_child(bin, idNode);
                add_child(bin, right);
                idNode = bin;
            }
            ASTNode *stmt = new_node(NODE_EXPR_STMT, "", id->line);
            add_child(stmt, idNode);
            expect(p, TOK_SEMICOLON);
            return stmt;
        }
    }
    /* Plain expression statement */
    ASTNode *e = parse_expression(p);
    expect(p, TOK_SEMICOLON);
    ASTNode *stmt = new_node(NODE_EXPR_STMT, "", e->line);
    add_child(stmt, e);
    return stmt;
}

static ASTNode *parse_if(Parser *p) {
    Token *t = consume(p); /* 'if' */
    ASTNode *n = new_node(NODE_IF, "if", t->line);
    expect(p, TOK_LPAREN);
    add_child(n, parse_expression(p));   /* condition */
    expect(p, TOK_RPAREN);
    add_child(n, parse_block(p));        /* then block */
    if (peek(p)->type == TOK_ELSE) {
        consume(p);
        if (peek(p)->type == TOK_IF)
            add_child(n, parse_if(p));   /* else-if */
        else
            add_child(n, parse_block(p));/* else block */
    }
    return n;
}

static ASTNode *parse_for(Parser *p) {
    Token *t = consume(p); /* 'for' */
    ASTNode *n = new_node(NODE_FOR, "for", t->line);
    expect(p, TOK_LPAREN);

    /* ---- child[0]: init ---- */
    if (peek(p)->type == TOK_SEMICOLON) {
        consume(p);                          /* empty init */
        add_child(n, NULL);                  /* sentinel keeps index stable */
    } else if (is_type(peek(p)->type)) {
        add_child(n, parse_var_decl(p));     /* e.g. int i = 0; — already consumes ';' */
    } else {
        add_child(n, parse_assignment_or_expr(p)); /* consumes ';' */
    }

    /* ---- child[1]: condition ---- */
    if (peek(p)->type != TOK_SEMICOLON) {
        add_child(n, parse_expression(p));
    } else {
        add_child(n, new_node(NODE_INT_LITERAL, "1", t->line)); /* omitted ⟹ always-true */
    }
    expect(p, TOK_SEMICOLON);

    /* ---- child[2]: update (no trailing semicolon) ---- */
    if (peek(p)->type == TOK_RPAREN) {
        add_child(n, NULL);                  /* empty update */
    } else if (peek(p)->type == TOK_IDENTIFIER) {
        Token *id = consume(p);
        TokenType nt = peek(p)->type;
        if (nt == TOK_ASSIGN || nt == TOK_PLUS_ASSIGN || nt == TOK_MINUS_ASSIGN) {
            Token *op = consume(p);
            ASTNode *rhs = parse_expression(p);
            ASTNode *upd = new_node(NODE_ASSIGN, op->value, id->line);
            add_child(upd, new_node(NODE_IDENTIFIER, id->value, id->line));
            add_child(upd, rhs);
            add_child(n, upd);
        } else if (nt == TOK_INC || nt == TOK_DEC) {
            /* i++ / i-- in for-update → emit as NODE_UNARY_OP (post) */
            Token *op = consume(p);
            char post_op[16];
            snprintf(post_op, sizeof(post_op), "%s_POST", op->value);
            ASTNode *upd = new_node(NODE_UNARY_OP, post_op, op->line);
            add_child(upd, new_node(NODE_IDENTIFIER, id->value, id->line));
            add_child(n, upd);
        } else {
            /* bare identifier expression in update position */
            add_child(n, new_node(NODE_IDENTIFIER, id->value, id->line));
        }
    } else {
        add_child(n, parse_expression(p));
    }

    expect(p, TOK_RPAREN);
    /* ---- child[3]: body ---- */
    add_child(n, parse_block(p));
    return n;
}

static ASTNode *parse_switch(Parser *p) {
    Token *t = consume(p); /* 'switch' */
    ASTNode *n = new_node(NODE_SWITCH, "switch", t->line);
    expect(p, TOK_LPAREN);
    add_child(n, parse_expression(p)); /* condition */
    expect(p, TOK_RPAREN);
    expect(p, TOK_LBRACE);
    while (peek(p)->type != TOK_RBRACE && peek(p)->type != TOK_EOF) {
        if (peek(p)->type == TOK_CASE) {
            Token *ct = consume(p);
            ASTNode *caseNode = new_node(NODE_CASE, "case", ct->line);
            add_child(caseNode, parse_expression(p));
            expect(p, TOK_COLON);
            while (peek(p)->type != TOK_CASE &&
                   peek(p)->type != TOK_DEFAULT &&
                   peek(p)->type != TOK_RBRACE &&
                   peek(p)->type != TOK_EOF) {
                add_child(caseNode, parse_statement(p));
            }
            add_child(n, caseNode);
        } else if (peek(p)->type == TOK_DEFAULT) {
            Token *dt = consume(p);
            ASTNode *defNode = new_node(NODE_DEFAULT, "default", dt->line);
            expect(p, TOK_COLON);
            while (peek(p)->type != TOK_CASE &&
                   peek(p)->type != TOK_RBRACE &&
                   peek(p)->type != TOK_EOF) {
                add_child(defNode, parse_statement(p));
            }
            add_child(n, defNode);
        } else {
            add_child(n, parse_statement(p));
        }
    }
    expect(p, TOK_RBRACE);
    return n;
}

static ASTNode *parse_statement(Parser *p) {
    Token *t = peek(p);
    if (is_type(t->type))            return parse_var_decl(p);
    if (t->type == TOK_IF)           return parse_if(p);
    if (t->type == TOK_FOR)          return parse_for(p);
    if (t->type == TOK_SWITCH)       return parse_switch(p);
    if (t->type == TOK_LBRACE)       return parse_block(p);
    if (t->type == TOK_BREAK) {
        consume(p); expect(p, TOK_SEMICOLON);
        return new_node(NODE_BREAK, "break", t->line);
    }
    if (t->type == TOK_RETURN) {
        consume(p);
        ASTNode *n = new_node(NODE_RETURN, "return", t->line);
        if (peek(p)->type != TOK_SEMICOLON)
            add_child(n, parse_expression(p));
        expect(p, TOK_SEMICOLON);
        return n;
    }
    return parse_assignment_or_expr(p);
}

static ASTNode *parse_block(Parser *p) {
    Token *t = peek(p);
    ASTNode *block = new_node(NODE_BLOCK, "", t->line);
    if (peek(p)->type == TOK_LBRACE) {
        consume(p);
        while (peek(p)->type != TOK_RBRACE && peek(p)->type != TOK_EOF) {
            add_child(block, parse_statement(p));
        }
        expect(p, TOK_RBRACE);
    } else {
        add_child(block, parse_statement(p));
    }
    return block;
}

/* ------------------------------------------------------------------ */
/* JSON AST dump                                                         */
/* ------------------------------------------------------------------ */

static const char *node_type_name(NodeType t) {
    switch (t) {
        case NODE_PROGRAM:      return "Program";
        case NODE_VAR_DECL:     return "VarDecl";
        case NODE_ASSIGN:       return "Assign";
        case NODE_IF:           return "If";
        case NODE_FOR:          return "For";
        case NODE_SWITCH:       return "Switch";
        case NODE_CASE:         return "Case";
        case NODE_DEFAULT:      return "Default";
        case NODE_BREAK:        return "Break";
        case NODE_RETURN:       return "Return";
        case NODE_BLOCK:        return "Block";
        case NODE_BINARY_OP:    return "BinaryOp";
        case NODE_UNARY_OP:     return "UnaryOp";
        case NODE_IDENTIFIER:   return "Identifier";
        case NODE_INT_LITERAL:  return "IntLiteral";
        case NODE_FLOAT_LITERAL:return "FloatLiteral";
        case NODE_STRING_LITERAL:return "StringLiteral";
        case NODE_EXPR_STMT:    return "ExprStmt";
        default:                return "Unknown";
    }
}

static void esc(char *buf, int *pos, int max, const char *s) {
    for (; *s && *pos < max - 1; s++) {
        char c = *s;
        if      (c == '"')  { buf[(*pos)++] = '\\'; if (*pos < max-1) buf[(*pos)++] = '"'; }
        else if (c == '\\') { buf[(*pos)++] = '\\'; if (*pos < max-1) buf[(*pos)++] = '\\'; }
        else                  buf[(*pos)++] = c;
    }
}

#define EMIT(s)  do { int _l = strlen(s); if(*pos + _l < max) { memcpy(buf+*pos, s, _l); *pos += _l; } } while(0)
#define EMITC(c) do { if(*pos < max-1) buf[(*pos)++] = (c); } while(0)

void ast_print_json(ASTNode *node, int depth, char *buf, int *pos, int max) {
    if (!node) { EMIT("null"); return; }
    char tmp[128];

    EMITC('{');
    EMIT("\"type\":\""); esc(buf, pos, max, node_type_name(node->type)); EMIT("\"");
    if (node->value[0]) {
        EMIT(",\"value\":\""); esc(buf, pos, max, node->value); EMITC('"');
    }
    if (node->data_type[0]) {
        EMIT(",\"dataType\":\""); esc(buf, pos, max, node->data_type); EMITC('"');
    }
    snprintf(tmp, sizeof(tmp), ",\"line\":%d", node->line);
    EMIT(tmp);
    /* Always emit children array if count > 0; NULL sentinels become JSON null */
    if (node->child_count > 0) {
        EMIT(",\"children\":[");
        for (int i = 0; i < node->child_count; i++) {
            if (i > 0) EMITC(',');
            if (node->children[i])
                ast_print_json(node->children[i], depth + 1, buf, pos, max);
            else
                EMIT("null");   /* sentinel for optional for-loop parts */
        }
        EMITC(']');
    }
    EMITC('}');
}

/* ------------------------------------------------------------------ */
/* Public API                                                           */
/* ------------------------------------------------------------------ */

ParseResult parse(LexerResult *lr) {
    Parser p;
    memset(&p, 0, sizeof(p));
    p.lr = lr;

    ASTNode *root = new_node(NODE_PROGRAM, "program", 1);

    while (peek(&p)->type != TOK_EOF) {
        ASTNode *stmt = parse_statement(&p);
        if (stmt) add_child(root, stmt);
    }

    p.result.root = root;
    return p.result;
}

void free_ast(ASTNode *node) {
    if (!node) return;
    for (int i = 0; i < node->child_count; i++) free_ast(node->children[i]);
    free(node);
}
