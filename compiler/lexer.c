#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "lexer.h"

static const char *KEYWORDS[] = {
    "int","float","char","if","else","for","switch","case","default","break","return", NULL
};
static TokenType KEYWORD_TYPES[] = {
    TOK_INT, TOK_FLOAT, TOK_CHAR, TOK_IF, TOK_ELSE, TOK_FOR,
    TOK_SWITCH, TOK_CASE, TOK_DEFAULT, TOK_BREAK, TOK_RETURN
};

static TokenType keyword_type(const char *word) {
    for (int i = 0; KEYWORDS[i] != NULL; i++) {
        if (strcmp(word, KEYWORDS[i]) == 0) return KEYWORD_TYPES[i];
    }
    return TOK_IDENTIFIER;
}

const char *token_type_name(TokenType t) {
    switch (t) {
        case TOK_INT_LITERAL:   return "INT_LITERAL";
        case TOK_FLOAT_LITERAL: return "FLOAT_LITERAL";
        case TOK_STRING_LITERAL:return "STRING_LITERAL";
        case TOK_IDENTIFIER:    return "IDENTIFIER";
        case TOK_INT:           return "KW_INT";
        case TOK_FLOAT:         return "KW_FLOAT";
        case TOK_CHAR:          return "KW_CHAR";
        case TOK_IF:            return "KW_IF";
        case TOK_ELSE:          return "KW_ELSE";
        case TOK_FOR:           return "KW_FOR";
        case TOK_SWITCH:        return "KW_SWITCH";
        case TOK_CASE:          return "KW_CASE";
        case TOK_DEFAULT:       return "KW_DEFAULT";
        case TOK_BREAK:         return "KW_BREAK";
        case TOK_RETURN:        return "KW_RETURN";
        case TOK_PLUS:          return "PLUS";
        case TOK_MINUS:         return "MINUS";
        case TOK_STAR:          return "STAR";
        case TOK_SLASH:         return "SLASH";
        case TOK_PERCENT:       return "PERCENT";
        case TOK_ASSIGN:        return "ASSIGN";
        case TOK_EQ:            return "EQ";
        case TOK_NEQ:           return "NEQ";
        case TOK_LT:            return "LT";
        case TOK_LE:            return "LE";
        case TOK_GT:            return "GT";
        case TOK_GE:            return "GE";
        case TOK_AND:           return "AND";
        case TOK_OR:            return "OR";
        case TOK_NOT:           return "NOT";
        case TOK_INC:           return "INC";
        case TOK_DEC:           return "DEC";
        case TOK_PLUS_ASSIGN:   return "PLUS_ASSIGN";
        case TOK_MINUS_ASSIGN:  return "MINUS_ASSIGN";
        case TOK_LPAREN:        return "LPAREN";
        case TOK_RPAREN:        return "RPAREN";
        case TOK_LBRACE:        return "LBRACE";
        case TOK_RBRACE:        return "RBRACE";
        case TOK_SEMICOLON:     return "SEMICOLON";
        case TOK_COLON:         return "COLON";
        case TOK_COMMA:         return "COMMA";
        case TOK_EOF:           return "EOF";
        default:                return "UNKNOWN";
    }
}

LexerResult lex(const char *source) {
    LexerResult lr;
    memset(&lr, 0, sizeof(lr));

    int i = 0, line = 1;
    int len = (int)strlen(source);

    while (i < len) {
        char c = source[i];

        /* newline */
        if (c == '\n') { line++; i++; continue; }

        /* whitespace */
        if (isspace((unsigned char)c)) { i++; continue; }

        /* single-line comment */
        if (c == '/' && i + 1 < len && source[i+1] == '/') {
            while (i < len && source[i] != '\n') i++;
            continue;
        }

        /* multi-line comment */
        if (c == '/' && i + 1 < len && source[i+1] == '*') {
            i += 2;
            while (i + 1 < len && !(source[i] == '*' && source[i+1] == '/')) {
                if (source[i] == '\n') line++;
                i++;
            }
            i += 2;
            continue;
        }

        /* String literal */
        if (c == '"') {
            int start = i + 1;
            i++;
            char buf[MAX_TOKEN_LEN] = {0};
            int bi = 0;
            while (i < len && source[i] != '"') {
                if (source[i] == '\\' && i + 1 < len) { i++; }
                if (bi < MAX_TOKEN_LEN - 1) buf[bi++] = source[i];
                i++;
            }
            i++; /* consume closing quote */
            buf[bi] = '\0';
            if (lr.count < MAX_TOKENS) {
                lr.tokens[lr.count].type = TOK_STRING_LITERAL;
                strncpy(lr.tokens[lr.count].value, buf, MAX_TOKEN_LEN-1);
                lr.tokens[lr.count].line = line;
                lr.count++;
            }
            continue;
        }

        /* Number literal */
        if (isdigit((unsigned char)c)) {
            char buf[MAX_TOKEN_LEN];
            int bi = 0;
            int is_float = 0;
            while (i < len && (isdigit((unsigned char)source[i]) || source[i] == '.')) {
                if (source[i] == '.') is_float = 1;
                if (bi < MAX_TOKEN_LEN - 1) buf[bi++] = source[i];
                i++;
            }
            buf[bi] = '\0';
            if (lr.count < MAX_TOKENS) {
                lr.tokens[lr.count].type = is_float ? TOK_FLOAT_LITERAL : TOK_INT_LITERAL;
                strncpy(lr.tokens[lr.count].value, buf, MAX_TOKEN_LEN-1);
                lr.tokens[lr.count].line = line;
                lr.count++;
            }
            continue;
        }

        /* Identifier / keyword */
        if (isalpha((unsigned char)c) || c == '_') {
            char buf[MAX_TOKEN_LEN];
            int bi = 0;
            while (i < len && (isalnum((unsigned char)source[i]) || source[i] == '_')) {
                if (bi < MAX_TOKEN_LEN - 1) buf[bi++] = source[i];
                i++;
            }
            buf[bi] = '\0';
            if (lr.count < MAX_TOKENS) {
                lr.tokens[lr.count].type = keyword_type(buf);
                strncpy(lr.tokens[lr.count].value, buf, MAX_TOKEN_LEN-1);
                lr.tokens[lr.count].line = line;
                lr.count++;
            }
            continue;
        }

        /* Two-char operators */
        if (i + 1 < len) {
            char nc = source[i+1];
            Token tok;
            tok.line = line;
            int matched = 1;
            if      (c == '=' && nc == '=') { tok.type = TOK_EQ;           strcpy(tok.value, "=="); }
            else if (c == '!' && nc == '=') { tok.type = TOK_NEQ;          strcpy(tok.value, "!="); }
            else if (c == '<' && nc == '=') { tok.type = TOK_LE;           strcpy(tok.value, "<="); }
            else if (c == '>' && nc == '=') { tok.type = TOK_GE;           strcpy(tok.value, ">="); }
            else if (c == '&' && nc == '&') { tok.type = TOK_AND;          strcpy(tok.value, "&&"); }
            else if (c == '|' && nc == '|') { tok.type = TOK_OR;           strcpy(tok.value, "||"); }
            else if (c == '+' && nc == '+') { tok.type = TOK_INC;          strcpy(tok.value, "++"); }
            else if (c == '-' && nc == '-') { tok.type = TOK_DEC;          strcpy(tok.value, "--"); }
            else if (c == '+' && nc == '=') { tok.type = TOK_PLUS_ASSIGN;  strcpy(tok.value, "+="); }
            else if (c == '-' && nc == '=') { tok.type = TOK_MINUS_ASSIGN; strcpy(tok.value, "-="); }
            else matched = 0;

            if (matched) {
                if (lr.count < MAX_TOKENS) lr.tokens[lr.count++] = tok;
                i += 2;
                continue;
            }
        }

        /* Single-char operators / punctuation */
        {
            Token tok;
            tok.line = line;
            tok.value[0] = c; tok.value[1] = '\0';
            switch (c) {
                case '+': tok.type = TOK_PLUS;      break;
                case '-': tok.type = TOK_MINUS;     break;
                case '*': tok.type = TOK_STAR;      break;
                case '/': tok.type = TOK_SLASH;     break;
                case '%': tok.type = TOK_PERCENT;   break;
                case '=': tok.type = TOK_ASSIGN;    break;
                case '<': tok.type = TOK_LT;        break;
                case '>': tok.type = TOK_GT;        break;
                case '!': tok.type = TOK_NOT;       break;
                case '(': tok.type = TOK_LPAREN;    break;
                case ')': tok.type = TOK_RPAREN;    break;
                case '{': tok.type = TOK_LBRACE;    break;
                case '}': tok.type = TOK_RBRACE;    break;
                case ';': tok.type = TOK_SEMICOLON; break;
                case ':': tok.type = TOK_COLON;     break;
                case ',': tok.type = TOK_COMMA;     break;
                default:
                    if (lr.error_count < 64) {
                        snprintf(lr.errors[lr.error_count++], 256,
                                 "Line %d: Unknown character '%c'", line, c);
                    }
                    tok.type = TOK_UNKNOWN;
                    break;
            }
            if (lr.count < MAX_TOKENS) lr.tokens[lr.count++] = tok;
            i++;
        }
    }

    /* EOF token */
    if (lr.count < MAX_TOKENS) {
        lr.tokens[lr.count].type = TOK_EOF;
        strcpy(lr.tokens[lr.count].value, "EOF");
        lr.tokens[lr.count].line = line;
        lr.count++;
    }

    return lr;
}
