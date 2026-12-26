#ifndef SIL_AST_H
#define SIL_AST_H
#include <stdio.h>

typedef enum {
    N_NUM, N_VAR, N_INDEX, N_CALL, N_BIN, N_NEG, N_NOT, N_AND, N_OR,
    N_DECL, N_ASSIGN, N_UPDATE, N_READ, N_WRITE, N_IF, N_FOR, N_BREAK, N_RETURN, N_FUNCTION
} Kind;
typedef enum { O_ADD, O_SUB, O_MUL, O_DIV, O_MOD, O_LT, O_GT, O_LE, O_GE, O_EQ, O_NE, O_SHL } Op;

/* a, b, c, d hold: the two sides of an operator or assignment; an index or arguments;
   condition, then, else; init, condition, update, body of a loop;
   or parameters, locals, body of a function. `next` links lists. */
typedef struct Node {
    Kind kind;
    Op op;
    int value; /* a number, or the size of an array (0 for a plain variable) */
    int line;
    char *name;
    struct Node *decl; /* for a name, where it was declared; for a call, the function */
    int local, slot;   /* for a declaration: inside a function, and its virtual register */
    int shared;        /* for a global: used by a function, so it has to stay in memory */
    struct Node *a, *b, *c, *d, *next;
} Node;

typedef struct { Node *globals, *functions, *body; } Program;

/* The parse tree: one node for every grammar rule used and every word, exactly as Bison matched them.
   It is only kept when somebody asks to see it. Bison carries it along inside the location of each symbol. */
typedef struct Parse {
    const char *text;
    int line, word;
    struct Parse *child, *next;
} Parse;
typedef struct { int first_line, last_line; Parse *tree; } Place;
extern int keep_parse;
extern Parse *parse_root;
Parse *parse_node(const char *text, int line, int word);
Parse *parse_rule(const char *name, int line, const Place *parts, int count);
void print_parse(const Parse *p, int depth, FILE *out);

extern int errors;
extern const char *SYMBOL[];

Node *node(Kind kind, int line, Node *a, Node *b);
Node *binary(Op op, int line, Node *a, Node *b);
Node *append(Node *list, Node *last);
void error_at(int line, const char *format, ...);
void check(Program *p);
void print_tree(Program *p, FILE *out);
void print_names(Program *p, FILE *out);
#endif
