#ifndef LEXER_H
#define LEXER_H

#define MAX_TOKEN_LEN 128
#define MAX_TOKENS    2048

typedef enum {
    /* Literals */
    TOK_INT_LITERAL,
    TOK_FLOAT_LITERAL,
    TOK_STRING_LITERAL,
    /* Identifiers */
    TOK_IDENTIFIER,
    /* Keywords */
    TOK_INT,
    TOK_FLOAT,
    TOK_CHAR,
    TOK_IF,
    TOK_ELSE,
    TOK_FOR,
    TOK_SWITCH,
    TOK_CASE,
    TOK_DEFAULT,
    TOK_BREAK,
    TOK_RETURN,
    /* Operators */
    TOK_PLUS,
    TOK_MINUS,
    TOK_STAR,
    TOK_SLASH,
    TOK_PERCENT,
    TOK_ASSIGN,
    TOK_EQ,
    TOK_NEQ,
    TOK_LT,
    TOK_LE,
    TOK_GT,
    TOK_GE,
    TOK_AND,
    TOK_OR,
    TOK_NOT,
    TOK_INC,
    TOK_DEC,
    TOK_PLUS_ASSIGN,
    TOK_MINUS_ASSIGN,
    /* Punctuation */
    TOK_LPAREN,
    TOK_RPAREN,
    TOK_LBRACE,
    TOK_RBRACE,
    TOK_SEMICOLON,
    TOK_COLON,
    TOK_COMMA,
    /* Special */
    TOK_EOF,
    TOK_UNKNOWN
} TokenType;

typedef struct {
    TokenType type;
    char      value[MAX_TOKEN_LEN];
    int       line;
} Token;

typedef struct {
    Token tokens[MAX_TOKENS];
    int   count;
    int   error_count;
    char  errors[64][256];
} LexerResult;

LexerResult lex(const char *source);
const char *token_type_name(TokenType t);

#endif
