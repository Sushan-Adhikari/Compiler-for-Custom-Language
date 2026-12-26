#ifndef SIL_AST_H
#define SIL_AST_H
#include <stdio.h>

typedef enum { N_NUM, N_VAR, N_INDEX, N_BIN, N_NEG, N_DECL, N_ASSIGN, N_READ, N_WRITE, N_IF, N_FOR, N_BREAK } Kind;
typedef enum { O_ADD, O_SUB, O_MUL, O_DIV, O_MOD, O_LT, O_GT, O_LE, O_GE, O_EQ, O_NE } Op;

/* a, b, c, d hold: the two sides of an operator or assignment; the index of an array;
   condition, then, else; or init, condition, update, body. `next` links lists. */
typedef struct Node {
    Kind kind;
    Op op;
    int value; /* a number, or the size of a declared array (0 for a plain variable) */
    int line;
    char *name;
    struct Node *a, *b, *c, *d, *next;
} Node;

extern int errors;

Node *node(Kind kind, int line, Node *a, Node *b);
Node *binary(Op op, int line, Node *a, Node *b);
Node *append(Node *list, Node *last);
void error_at(int line, const char *format, ...);

void check(Node *declarations, Node *program);
void print_tree(Node *declarations, Node *program, FILE *out);
void generate(Node *declarations, Node *program, FILE *out);
#endif
