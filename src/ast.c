#include "ast.h"
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

int errors = 0;
const char *SYMBOL[] = {"+", "-", "*", "/", "%", "<", ">", "<=", ">=", "==", "!=", "<<"};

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

/* ---- the parse tree ---- */

int keep_parse = 0;
Parse *parse_root = NULL;

Parse *parse_node(const char *text, int line, int word) {
    Parse *p = calloc(1, sizeof *p);
    char *copy = malloc(strlen(text) + 1);
    if (!p || !copy) { fputs("out of memory\n", stderr); exit(1); }
    p->text = strcpy(copy, text); p->line = line; p->word = word;
    return p;
}

/* parts[1] to parts[count] are what the rule matched. The last rule used is the whole program. */
Parse *parse_rule(const char *name, int line, const Place *parts, int count) {
    if (!keep_parse) return NULL;
    Parse *p = parse_node(name, line, 0), **end = &p->child;
    for (int k = 1; k <= count; k++) { *end = parts[k].tree; end = &parts[k].tree->next; }
    return parse_root = p;
}

void print_parse(const Parse *p, int depth, FILE *out) {
    for (; p; p = p->next) {
        fprintf(out, p->word ? "%d\t%*s'%s'\n" : "%d\t%*s%s\n", p->line, depth * 2, "", p->text);
        print_parse(p->child, depth + 1, out);
    }
}

/* ---- what each name means ---- */

static Node *find(Node *list, const char *name) {
    for (; list; list = list->next)
        if (!strcmp(list->name, name)) return list;
    return NULL;
}
static int length(Node *list) { int n = 0; for (; list; list = list->next) n++; return n; }

static Program *program;
static Node *function; /* the one being checked, or NULL in the main part */

static void check_node(Node *n, int loops) {
    for (; n; n = n->next) {
        if (n->kind == N_VAR || n->kind == N_INDEX) {
            Node *d = function ? find(function->a, n->name) : NULL;
            if (!d && function) d = find(function->b, n->name);
            if (!d) d = find(program->globals, n->name);
            n->decl = d;
            if (!d) error_at(n->line, "'%s' is not declared", n->name);
            else if (n->kind == N_VAR && d->value) error_at(n->line, "'%s' is an array, so it needs an index", n->name);
            else if (n->kind == N_INDEX && !d->value) error_at(n->line, "'%s' is not an array", n->name);
            if (d && function && !d->local) d->shared = 1;
        }
        if (n->kind == N_CALL) {
            Node *f = n->decl = find(program->functions, n->name);
            if (!f) error_at(n->line, "there is no function called '%s'", n->name);
            else if (length(n->a) != length(f->a)) error_at(n->line, "'%s' takes %d value%s, not %d", n->name, length(f->a), length(f->a) == 1 ? "" : "s", length(n->a));
        }
        if (n->kind == N_BREAK && !loops) error_at(n->line, "break outside a loop");
        if (n->kind == N_RETURN && !function) error_at(n->line, "return outside a function");
        check_node(n->a, loops);
        check_node(n->b, loops);
        check_node(n->c, loops);
        check_node(n->d, loops + (n->kind == N_FOR));
    }
}

static void no_twins(Node *list, Node *before) {
    for (Node *d = list; d; d = d->next)
        if (find(list, d->name) != d || find(before, d->name)) error_at(d->line, "'%s' is declared twice", d->name);
}

void check(Program *p) {
    program = p;
    no_twins(p->globals, NULL);
    no_twins(p->functions, NULL);
    for (Node *f = p->functions; f; f = f->next) {
        no_twins(f->a, NULL);
        no_twins(f->b, f->a);
        if (length(f->a) > 4) error_at(f->line, "a function can take up to 4 values");
        for (Node *d = f->a; d; d = d->next) d->local = 1;
        for (Node *d = f->b; d; d = d->next) {
            d->local = 1;
            if (d->value) error_at(d->line, "arrays have to be declared at the top of the program");
        }
        function = f;
        check_node(f->c, 0);
    }
    function = NULL;
    check_node(p->body, 0);
}

/* ---- the syntax tree and the names as text, each line starting with its source line ---- */

static void tree(Node *n, int depth, FILE *out);
static void row(int line, int depth, FILE *out) { fprintf(out, "%d\t%*s", line, depth * 2, ""); }

static void part(const char *label, Node *n, int depth, FILE *out) {
    if (!n) return;
    row(n->line, depth, out);
    fprintf(out, "%s\n", label);
    tree(n, depth + 1, out);
}

static void tree(Node *n, int depth, FILE *out) {
    for (; n; n = n->next) {
        row(n->line, depth, out);
        const char *word = NULL;
        switch (n->kind) {
        case N_NUM: fprintf(out, "%d\n", n->value); break;
        case N_VAR: fprintf(out, "%s\n", n->name); break;
        case N_INDEX: fprintf(out, "%s[ ]\n", n->name); break;
        case N_CALL: fprintf(out, "call %s\n", n->name); break;
        case N_BIN: word = SYMBOL[n->op]; break;
        case N_NEG: word = "negate"; break;
        case N_NOT: word = "!"; break;
        case N_AND: word = "&&"; break;
        case N_OR: word = "||"; break;
        case N_DECL: fprintf(out, n->value ? "integer %s[%d]\n" : "integer %s\n", n->name, n->value); break;
        case N_ASSIGN: word = "="; break;
        case N_UPDATE: fprintf(out, "%s=\n", SYMBOL[n->op]); break;
        case N_READ: word = "read"; break;
        case N_WRITE: word = "write"; break;
        case N_BREAK: word = "break"; break;
        case N_RETURN: word = "return"; break;
        case N_IF: word = "if"; break;
        case N_FOR: word = "loop"; break;
        case N_FUNCTION: fprintf(out, "function %s\n", n->name); break;
        }
        if (word) fprintf(out, "%s\n", word);
        if (n->kind == N_IF) {
            tree(n->a, depth + 1, out);
            part("then", n->b, depth, out);
            part("else", n->c, depth, out);
        } else if (n->kind == N_FOR) {
            part("start", n->a, depth + 1, out);
            part("while", n->b, depth + 1, out);
            part("step", n->c, depth + 1, out);
            part("do", n->d, depth + 1, out);
        } else {
            tree(n->a, depth + 1, out);
            tree(n->b, depth + 1, out);
            tree(n->c, depth + 1, out);
        }
    }
}

void print_tree(Program *p, FILE *out) {
    tree(p->globals, 0, out);
    tree(p->functions, 0, out);
    tree(p->body, 0, out);
}

static void names(Node *d, const char *what, const char *owner, FILE *out) {
    for (; d; d = d->next) {
        fprintf(out, "%d\t%s\t", d->line, d->name);
        if (d->value) fprintf(out, "array of %d\tthe whole program\n", d->value);
        else if (owner) fprintf(out, "%s\t%s\n", what, owner);
        else fprintf(out, "%s\t%s\n", what, d->shared ? "the whole program" : "the main part only");
    }
}

void print_names(Program *p, FILE *out) {
    names(p->globals, "number", NULL, out);
    for (Node *f = p->functions; f; f = f->next) {
        fprintf(out, "%d\t%s\tfunction\tthe whole program\n", f->line, f->name);
        names(f->a, "parameter", f->name, out);
        names(f->b, "number", f->name, out);
    }
}
