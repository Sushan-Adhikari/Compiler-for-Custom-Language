#include "ast.h"
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

int errors = 0;

Node *node(Kind kind, int line, Node *a, Node *b) {
    Node *n = calloc(1, sizeof *n);
    if (!n) { fputs("out of memory\n", stderr); exit(1); }
    n->kind = kind; n->line = line; n->a = a; n->b = b;
    return n;
}

Node *binary(Op op, int line, Node *a, Node *b) {
    Node *n = node(N_BIN, line, a, b);
    n->op = op;
    return n;
}

Node *append(Node *list, Node *last) {
    if (!list) return last;
    Node *n = list;
    while (n->next) n = n->next;
    n->next = last;
    return list;
}

void error_at(int line, const char *format, ...) {
    va_list args;
    va_start(args, format);
    fprintf(stderr, "line %d: ", line);
    vfprintf(stderr, format, args);
    fputc('\n', stderr);
    va_end(args);
    errors++;
}

/* ---- names and types ---- */

static Node *find(Node *declarations, const char *name) {
    for (Node *d = declarations; d; d = d->next)
        if (!strcmp(d->name, name)) return d;
    return NULL;
}

static void check_node(Node *decls, Node *n, int loops) {
    for (; n; n = n->next) {
        if (n->kind == N_VAR || n->kind == N_INDEX) {
            Node *d = find(decls, n->name);
            if (!d) error_at(n->line, "'%s' is not declared", n->name);
            else if (n->kind == N_VAR && d->value) error_at(n->line, "'%s' is an array, so it needs an index", n->name);
            else if (n->kind == N_INDEX && !d->value) error_at(n->line, "'%s' is not an array", n->name);
            else n->value = d->value;
        }
        if (n->kind == N_BREAK && !loops) error_at(n->line, "break outside a loop");
        check_node(decls, n->a, loops);
        check_node(decls, n->b, loops);
        check_node(decls, n->c, loops);
        check_node(decls, n->d, loops + (n->kind == N_FOR));
    }
}

void check(Node *decls, Node *program) {
    for (Node *d = decls; d; d = d->next)
        if (find(decls, d->name) != d) error_at(d->line, "'%s' is declared twice", d->name);
    check_node(decls, program, 0);
}

/* ---- the syntax tree as text ---- */

static const char *SYMBOL[] = {"+", "-", "*", "/", "%", "<", ">", "<=", ">=", "==", "!="};

static void tree(Node *n, int depth, FILE *out);

static void part(const char *label, Node *n, int depth, FILE *out) {
    if (!n) return;
    fprintf(out, "%*s%s\n", depth * 2, "", label);
    tree(n, depth + 1, out);
}

static void tree(Node *n, int depth, FILE *out) {
    for (; n; n = n->next) {
        fprintf(out, "%*s", depth * 2, "");
        switch (n->kind) {
        case N_NUM: fprintf(out, "%d\n", n->value); break;
        case N_VAR: fprintf(out, "%s\n", n->name); break;
        case N_INDEX: fprintf(out, "%s[ ]\n", n->name); tree(n->a, depth + 1, out); break;
        case N_BIN: fprintf(out, "%s\n", SYMBOL[n->op]); tree(n->a, depth + 1, out); tree(n->b, depth + 1, out); break;
        case N_NEG: fputs("negate\n", out); tree(n->a, depth + 1, out); break;
        case N_DECL: fprintf(out, n->value ? "integer %s[%d]\n" : "integer %s\n", n->name, n->value); break;
        case N_ASSIGN: fputs("=\n", out); tree(n->a, depth + 1, out); tree(n->b, depth + 1, out); break;
        case N_READ: fputs("read\n", out); tree(n->a, depth + 1, out); break;
        case N_WRITE: fputs("write\n", out); tree(n->a, depth + 1, out); break;
        case N_BREAK: fputs("break\n", out); break;
        case N_IF:
            fputs("if\n", out); tree(n->a, depth + 1, out);
            part("then", n->b, depth, out); part("else", n->c, depth, out);
            break;
        case N_FOR:
            fputs("for\n", out);
            part("start", n->a, depth + 1, out); part("while", n->b, depth + 1, out);
            part("step", n->c, depth + 1, out); part("do", n->d, depth + 1, out);
            break;
        }
    }
}

void print_tree(Node *decls, Node *program, FILE *out) {
    tree(decls, 0, out);
    tree(program, 0, out);
}
