%{
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Define YYSTYPE
typedef union {
    int num;
    char *str;
} YYSTYPE;

#define YYSTYPE YYSTYPE

// Function declarations
int yylex();
void yyerror(const char *s);

// Symbol table (simple implementation)
#define MAX_SYMBOLS 100
char *symbols[MAX_SYMBOLS];
int symbol_count = 0;

void add_symbol(char *name) {
    if (symbol_count < MAX_SYMBOLS) {
        symbols[symbol_count++] = strdup(name);
    }
}

int find_symbol(char *name) {
    for (int i = 0; i < symbol_count; i++) {
        if (strcmp(symbols[i], name) == 0) {
            return i;
        }
    }
    return -1;
}

%}

%token INT CHAR IF ELSE WHILE RETURN IDENTIFIER NUMBER
%token PLUS MINUS MULTIPLY DIVIDE ASSIGN EQUAL NOT_EQUAL LESS GREATER LESS_EQUAL GREATER_EQUAL
%token LPAREN RPAREN LBRACE RBRACE SEMICOLON COMMA

%%

program : statements
        ;

statements : statement
           | statements statement
           ;

statement : declaration SEMICOLON
          | assignment SEMICOLON
          | if_statement
          | while_statement
          | return_statement SEMICOLON
          ;

declaration : type IDENTIFIER { add_symbol($2); printf("Declared variable: %s\n", $2); }
            ;

type : INT
     | CHAR
     ;

assignment : IDENTIFIER ASSIGN expression { if (find_symbol($1) == -1) yyerror("Undeclared variable"); }
           ;

expression : term
           | expression PLUS term
           | expression MINUS term
           ;

term : factor
     | term MULTIPLY factor
     | term DIVIDE factor
     ;

factor : IDENTIFIER { if (find_symbol($1) == -1) yyerror("Undeclared variable"); }
       | NUMBER
       | LPAREN expression RPAREN
       ;

if_statement : IF LPAREN condition RPAREN LBRACE statements RBRACE
             | IF LPAREN condition RPAREN LBRACE statements RBRACE ELSE LBRACE statements RBRACE
             ;

while_statement : WHILE LPAREN condition RPAREN LBRACE statements RBRACE
                ;

condition : expression EQUAL expression
          | expression NOT_EQUAL expression
          | expression LESS expression
          | expression GREATER expression
          | expression LESS_EQUAL expression
          | expression GREATER_EQUAL expression
          ;

return_statement : RETURN expression
                 ;

%%

void yyerror(const char *s) {
    fprintf(stderr, "Error: %s\n", s);
}

int main() {
    yyparse();
    return 0;
}