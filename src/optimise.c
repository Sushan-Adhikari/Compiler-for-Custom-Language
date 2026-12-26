/* Makes the steps fewer without changing what the program does. Each pass is simple, and they repeat until nothing changes. */
#include "ir.h"
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

static FILE *notes;
static Func *f;

/* "line 5: `t1 = 2 * 3` ..." for the explanation on the web page */
static void note(const Ins *was, const char *format, ...) {
    if (!notes) return;
    fprintf(notes, "%d\t", was->line);
    say_ins(f, was, notes);
    fputc('\t', notes);
    va_list args;
    va_start(args, format);
    vfprintf(notes, format, args);
    va_end(args);
    fputc('\n', notes);
}

int compute(Op op, int a, int b) {
    int64_t x = a, y = b, r = 0;
    switch (op) {
    case O_ADD: r = x + y; break;
    case O_SUB: r = x - y; break;
    case O_MUL: r = x * y; break;
    case O_DIV: r = x / y; break;
    case O_MOD: r = x % y; break;
    case O_LT: r = x < y; break;
    case O_GT: r = x > y; break;
    case O_LE: r = x <= y; break;
    case O_GE: r = x >= y; break;
    case O_EQ: r = x == y; break;
    case O_NE: r = x != y; break;
    case O_SHL: r = (int64_t)((uint64_t)x << y); break;
    }
    return (int)(uint32_t)r; /* wraps at 32 bits, as the machine does */
}

static int same(Val a, Val b) { return a.number == b.number && a.v == b.v; }
static int is(Val v, int n) { return v.number && v.v == n; }
static int may_stop(const Ins *i) { return (i->bin == O_DIV || i->bin == O_MOD) && (!i->b.number || i->b.v == 0); }

/* ---- pass 1: known values, copies and repeated work, along each stretch without labels ---- */

typedef struct { Ins what; Val result; } Known;
static Known *known;
static int n_known, room_known;

static void remember(const Ins *i, Val result) {
    if (n_known == room_known) known = grow(known, (size_t)(room_known = room_known * 2 + 64) * sizeof *known);
    known[n_known++] = (Known){*i, result};
}
static Known *recall(const Ins *i) {
    for (int k = n_known - 1; k >= 0; k--) {
        const Ins *w = &known[k].what;
        if (w->op != i->op || (i->op == I_BIN && w->bin != i->bin)) continue;
        if (i->name != w->name && (!i->name || !w->name || strcmp(i->name, w->name))) continue;
        if (i->op != I_LOAD && !same(w->a, i->a)) continue;
        if (i->op == I_BIN && !same(w->b, i->b)) continue;
        return &known[k];
    }
    return NULL;
}
static void drop(int k) { known[k] = known[--n_known]; }
static void forget_register(int r) {
    for (int k = n_known - 1; k >= 0; k--) {
        Val v[4];
        int n = uses(&known[k].what, v), hit = !known[k].result.number && known[k].result.v == r;
        for (int u = 0; u < n; u++) hit |= !v[u].number && v[u].v == r;
        if (hit) drop(k);
    }
}
static void forget_memory(const char *name) {
    for (int k = n_known - 1; k >= 0; k--) {
        const Ins *w = &known[k].what;
        if ((w->op == I_LOAD || w->op == I_LOADX) && (!name || !strcmp(w->name, name))) drop(k);
    }
}

static int known_values(void) {
    int changed = 0;
    Val *copy = grow(NULL, (size_t)(f->regs + 1) * sizeof *copy); /* copy[r]: what r is known to equal, or r itself */
    for (int r = 0; r < f->regs; r++) copy[r] = (Val){0, r};
    n_known = 0;
    for (int k = 0; k < f->n; k++) {
        Ins *i = &f->code[k], was = *i;
        if (i->op == I_LABEL) { for (int r = 0; r < f->regs; r++) copy[r] = (Val){0, r}; n_known = 0; continue; }
        Val *operand[4];
        int n = 0;
        if (i->op == I_CALL) for (; n < i->count; n++) operand[n] = &i->args[n];
        else if (i->op != I_READ && i->op != I_LOAD && i->op != I_JUMP) { operand[n++] = &i->a; if (i->op == I_BIN || i->op == I_BRANCH || i->op == I_STOREX) operand[n++] = &i->b; }
        for (int u = 0; u < n; u++) if (!operand[u]->number && !same(copy[operand[u]->v], *operand[u])) { *operand[u] = copy[operand[u]->v]; changed = 1; }

        if (i->op == I_BIN) {
            if (i->a.number && !i->b.number && (i->bin == O_ADD || i->bin == O_MUL || i->bin == O_EQ || i->bin == O_NE)) { Val t = i->a; i->a = i->b; i->b = t; }
            Val result = {0, -1};
            const char *why = "";
            if (i->a.number && i->b.number && !may_stop(i)) { result = (Val){1, compute(i->bin, i->a.v, i->b.v)}; why = "worked out now"; }
            else if (is(i->b, 0) && (i->bin == O_ADD || i->bin == O_SUB)) { result = i->a; why = "adding nothing"; }
            else if (is(i->b, 1) && (i->bin == O_MUL || i->bin == O_DIV)) { result = i->a; why = "times or divided by one"; }
            else if (is(i->b, 0) && i->bin == O_MUL) { result = (Val){1, 0}; why = "times zero"; }
            else if (!i->a.number && same(i->a, i->b) && i->bin == O_SUB) { result = (Val){1, 0}; why = "minus itself"; }
            else if (i->bin == O_MUL && i->b.number && i->b.v > 1 && !(i->b.v & (i->b.v - 1))) {
                int by = 0;
                while (1 << by < i->b.v) by++;
                i->bin = O_SHL; i->b.v = by; changed = 1;
                note(&was, "a shift is cheaper than multiplying");
            }
            if (result.number || result.v >= 0) { *i = (Ins){.op = I_MOVE, .d = was.d, .a = result, .line = was.line}; changed = 1; note(&was, "%s", why); }
        }
        if (i->op == I_BRANCH && i->a.number && i->b.number) {
            int yes = compute(i->bin, i->a.v, i->b.v);
            note(&was, yes ? "always true, so it just goes there" : "never true, so it is removed");
            if (yes) i->op = I_JUMP; else { *i = (Ins){.op = I_MOVE, .d = -1, .line = was.line}; }
            changed = 1;
            continue;
        }
        if (i->op == I_CHECK) {
            if (i->a.number && i->a.v >= 0 && i->a.v < i->count) { note(&was, "the index is known and fits"); *i = (Ins){.op = I_MOVE, .d = -1, .line = was.line}; changed = 1; continue; }
            if (recall(i)) { note(&was, "already checked"); *i = (Ins){.op = I_MOVE, .d = -1, .line = was.line}; changed = 1; continue; }
            remember(i, (Val){1, 0});
        }
        if (i->op == I_BIN || i->op == I_LOAD || i->op == I_LOADX) {
            Known *old = recall(i);
            if (old) {
                note(&was, i->op == I_BIN ? "worked out before" : "still known, no need to read memory");
                *i = (Ins){.op = I_MOVE, .d = was.d, .a = old->result, .line = was.line};
                changed = 1;
            }
        }
        if (i->op == I_CALL) forget_memory(NULL);
        if (i->op == I_STORE || i->op == I_STOREX || i->op == I_READX || (i->op == I_READ && i->d < 0)) forget_memory(i->name);
        if (i->op == I_STORE) { Ins load = {.op = I_LOAD, .d = -1, .name = i->name}; remember(&load, i->a); }
        if (i->op == I_STOREX) { Ins load = {.op = I_LOADX, .d = -1, .name = i->name, .a = i->a}; remember(&load, i->b); }
        if (i->d >= 0) {
            int d = i->d;
            for (int r = 0; r < f->regs; r++) if (!copy[r].number && copy[r].v == d) copy[r] = (Val){0, r};
            copy[d] = (Val){0, d};
            forget_register(d);
            if (i->op == I_MOVE && !same(i->a, (Val){0, d})) copy[d] = i->a;
            Val v[4];
            int m = uses(i, v), own = 0;
            for (int u = 0; u < m; u++) own |= !v[u].number && v[u].v == d;
            if (!own && (i->op == I_BIN || i->op == I_LOAD || i->op == I_LOADX)) remember(i, (Val){0, d});
        }
    }
    free(copy);
    return changed;
}

/* ---- pass 2: results nobody uses ---- */

static int unused(void) {
    int changed = 0, to = 0;
    Live l = liveness(f);
    for (int k = 0; k < f->n; k++) {
        Ins *i = &f->code[k];
        int needed = i->d >= 0 && HAS(l.out + k * l.words, i->d);
        int pure = i->op == I_MOVE || i->op == I_LOAD || i->op == I_LOADX || (i->op == I_BIN && !may_stop(i));
        if (pure && (!needed || (i->op == I_MOVE && same(i->a, (Val){0, i->d})))) {
            if (i->d >= 0 && i->op != I_MOVE) note(i, "nobody uses the result");
            changed = 1;
            continue;
        }
        /* t = a + b, then x = t: write x directly */
        Ins *next = k + 1 < f->n ? &f->code[k + 1] : NULL;
        if (next && next->op == I_MOVE && next->d >= 0 && i->d >= 0 && i->op != I_READ && same(next->a, (Val){0, i->d}) && !HAS(l.out + (k + 1) * l.words, i->d) && next->d != i->d) {
            i->d = next->d;
            next->d = -1;
            f->code[to++] = *i;
            k++;
            changed = 1;
            continue;
        }
        f->code[to++] = *i;
    }
    f->n = to;
    free(l.in); free(l.out);
    return changed;
}

/* ---- pass 3: jumps and code that is never reached ---- */

static int jumps(void) {
    int changed = 0, to = 0, reached = 1;
    for (int k = 0; k < f->n; k++) {
        Ins *i = &f->code[k];
        if (i->op != I_JUMP && i->op != I_BRANCH) continue;
        for (int hops = 0; hops < f->n; hops++) { /* a jump to a jump */
            int at = find_label(f, i->label);
            while (at < f->n && f->code[at].op == I_LABEL) at++;
            if (at == f->n || f->code[at].op != I_JUMP || f->code[at].label == i->label) break;
            i->label = f->code[at].label; changed = 1;
        }
    }
    int top = 0;
    for (int k = 0; k < f->n; k++) if (f->code[k].label >= top) top = f->code[k].label + 1;
    char *wanted = calloc((size_t)top + 1, 1);
    for (int k = 0; k < f->n; k++) if (f->code[k].op == I_JUMP || f->code[k].op == I_BRANCH) wanted[f->code[k].label] = 1;
    for (int k = 0; k < f->n; k++) {
        Ins *i = &f->code[k];
        if (i->op == I_LABEL) { if (!wanted[i->label]) { changed = 1; continue; } reached = 1; }
        if (!reached) { if (i->op != I_MOVE && i->op != I_JUMP && i->op != I_RETURN) note(i, "never reached"); changed = 1; continue; }
        if (i->op == I_JUMP || i->op == I_BRANCH) { /* to the very next step */
            int next = k + 1;
            while (next < f->n && f->code[next].op == I_LABEL && f->code[next].label != i->label) next++;
            if (next < f->n && f->code[next].op == I_LABEL) { changed = 1; continue; }
        }
        f->code[to++] = *i;
        if (i->op == I_JUMP || i->op == I_RETURN) reached = 0;
    }
    f->n = to;
    free(wanted);
    return changed;
}

void optimise(Module *m, FILE *out) {
    notes = out;
    for (int k = 0; k < m->n; k++) {
        f = &m->f[k];
        for (int round = 0; round < 50; round++) if (!(unused() | known_values() | jumps())) break;
    }
}
