#include <stdio.h>
#include <ctype.h>
#include <string.h>

#define MAX 100

// ---------------- TOKEN STRUCT ----------------
typedef struct {
    char type[20];
    char value[50];
} Token;

Token tokens[MAX];
int tokenCount = 0;

// ---------------- SYMBOL TABLE ----------------
char symbolTable[MAX][50];
int symCount = 0;

// ---------------- KEYWORDS ----------------
char *keywords[] = {"int", "if", "else", "for", "switch"};
int keywordCount = 5;

// ---------------- CHECK FUNCTIONS ----------------
int isKeyword(char *word) {
    for (int i = 0; i < keywordCount; i++) {
        if (strcmp(word, keywords[i]) == 0)
            return 1;
    }
    return 0;
}

int existsInSymbolTable(char *word) {
    for (int i = 0; i < symCount; i++) {
        if (strcmp(symbolTable[i], word) == 0)
            return 1;
    }
    return 0;
}

void addToSymbolTable(char *word) {
    if (!existsInSymbolTable(word)) {
        strcpy(symbolTable[symCount++], word);
    }
}

// ---------------- ADD TOKEN ----------------
void addToken(char *type, char *value) {
    strcpy(tokens[tokenCount].type, type);
    strcpy(tokens[tokenCount].value, value);
    tokenCount++;
}

// ---------------- LEXICAL ANALYZER ----------------
void lexicalAnalyzer(char *input) {
    int i = 0;

    while (input[i] != '\0') {

        // Ignore spaces
        if (isspace(input[i])) {
            i++;
            continue;
        }

        // -------- IDENTIFIER or KEYWORD --------
        if (isalpha(input[i])) {
            char buffer[50];
            int j = 0;

            while (isalnum(input[i])) {
                buffer[j++] = input[i++];
            }
            buffer[j] = '\0';

            if (isKeyword(buffer)) {
                addToken("KEYWORD", buffer);
            } else {
                addToken("IDENTIFIER", buffer);
                addToSymbolTable(buffer);
            }
        }

        // -------- NUMBER --------
        else if (isdigit(input[i])) {
            char buffer[50];
            int j = 0;

            while (isdigit(input[i])) {
                buffer[j++] = input[i++];
            }
            buffer[j] = '\0';

            addToken("NUMBER", buffer);
        }

        // -------- OPERATORS --------
        else if (input[i] == '+' || input[i] == '-' ||
                 input[i] == '*' || input[i] == '/' ||
                 input[i] == '=') {

            char op[2] = {input[i], '\0'};
            addToken("OPERATOR", op);
            i++;
        }

        // -------- SYMBOLS --------
        else if (input[i] == ';' || input[i] == '(' || input[i] == ')') {
            char sym[2] = {input[i], '\0'};
            addToken("SYMBOL", sym);
            i++;
        }

        else {
            printf("Unknown character: %c\n", input[i]);
            i++;
        }
    }
}

// ---------------- PRINT OUTPUT ----------------
void printTokens() {
    printf("\nTOKENS:\n");
    for (int i = 0; i < tokenCount; i++) {
        printf("<%s , %s>\n", tokens[i].type, tokens[i].value);
    }
}

void printSymbolTable() {
    printf("\nSYMBOL TABLE:\n");
    for (int i = 0; i < symCount; i++) {
        printf("%s\n", symbolTable[i]);
    }
}

// ---------------- MAIN ----------------
int main() {
    FILE *fp = fopen("input.c", "r");
    FILE *out = fopen("output.txt", "w");

    if (!fp) {
        printf("Error opening input file\n");
        return 1;
    }

    char input[500];
    fread(input, sizeof(char), 500, fp);

    fclose(fp);

    lexicalAnalyzer(input);

    fprintf(out, "TOKENS:\n");
    for (int i = 0; i < tokenCount; i++) {
        fprintf(out, "<%s , %s>\n", tokens[i].type, tokens[i].value);
    }

    fprintf(out, "\nSYMBOL TABLE:\n");
    for (int i = 0; i < symCount; i++) {
        fprintf(out, "%s\n", symbolTable[i]);
    }

    fclose(out);

    return 0;
}