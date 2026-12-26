#include "ir.h"
#include <stdlib.h>
#include <string.h>

void *grow(void *p, size_t size) {
    p = realloc(p, size);
    if (!p) { fputs("out of memory\n", stderr); exit(1); }
    return p;
}

/* ---- from the tree to steps ---- */

static Func *f;
static int labels, keep_in_registers;

static Val num(int n) { return (Val){1, n}; }
static Val reg(int r) { return (Val){0, r}; }

static int fresh(const char *name) {
    if (f->regs == f->regs_room) f->names = grow(f->names, (size_t)(f->regs_room = f->regs_room * 2 + 16) * sizeof *f->names);
    f->names[f->regs] = name;
    return f->regs++;
}
static Ins *add(Step op, int line) {
    if (f->n == f->room) f->code = grow(f->code, (size_t)(f->room = f->room * 2 + 32) * sizeof *f->code);
    Ins *i = &f->code[f->n++];
    *i = (Ins){.op = op, .d = -1, .line = line, .a = num(0), .b = num(0)};
    return i;
}
static void place(int label, int line) { add(I_LABEL, line)->label = label; }
static void jump(int label, int line) { add(I_JUMP, line)->label = label; }

static int in_register(Node *d) { return d->local || (keep_in_registers && !d->value && !d->shared); }

static Val expression(Node *n);
static void jump_when(Node *n, int truth, int label);

static Val index_of(Node *n) {
    Val at = expression(n->a);
    Ins *i = add(I_CHECK, n->line);
    i->a = at; i->count = n->decl->value; i->name = n->name;
    return at;
}

static Val call(Node *n) {
    Val args[4];
    int count = 0;
    for (Node *a = n->a; a; a = a->next) args[count++] = expression(a);
    int d = fresh(NULL);
    Ins *i = add(I_CALL, n->line);
    i->name = n->name; i->count = count; i->d = d;
    memcpy(i->args, args, sizeof args[0] * (size_t)count);
    return reg(d);
}

static Val expression(Node *n) {
    Ins *i;
    int d;
    switch (n->kind) {
    case N_NUM: return num(n->value);
    case N_VAR:
        if (in_register(n->decl)) return reg(n->decl->slot);
        d = fresh(NULL);
        i = add(I_LOAD, n->line); i->d = d; i->name = n->name;
        return reg(d);
    case N_INDEX: {
        Val at = index_of(n);
        d = fresh(NULL);
        i = add(I_LOADX, n->line); i->d = d; i->a = at; i->name = n->name;
        return reg(d);
    }
    case N_CALL: return call(n);
    case N_BIN: case N_NEG: {
        Val a = n->kind == N_NEG ? num(0) : expression(n->a), b = expression(n->kind == N_NEG ? n->a : n->b);
        d = fresh(NULL);
        i = add(I_BIN, n->line); i->d = d; i->bin = n->kind == N_NEG ? O_SUB : n->op; i->a = a; i->b = b;
        return reg(d);
    }
    default: { /* && || ! give 1 or 0, and only look at the right side if they have to */
        int end = labels++;
        d = fresh(NULL);
        i = add(I_MOVE, n->line); i->d = d; i->a = num(0);
        jump_when(n, 0, end);
        i = add(I_MOVE, n->line); i->d = d; i->a = num(1);
        place(end, n->line);
        return reg(d);
    }
    }
}

Op opposite(Op op) {
    switch (op) {
    case O_LT: return O_GE;
    case O_GE: return O_LT;
    case O_GT: return O_LE;
    case O_LE: return O_GT;
    case O_EQ: return O_NE;
    default: return O_EQ;
    }
}

/* Goes to the label if the condition is true (truth = 1) or false (truth = 0), and otherwise carries on. */
static void jump_when(Node *n, int truth, int label) {
    if (n->kind == N_NOT) { jump_when(n->a, !truth, label); return; }
    if (n->kind == N_AND || n->kind == N_OR) {
        if ((n->kind == N_OR) == truth) { jump_when(n->a, truth, label); jump_when(n->b, truth, label); return; }
        int skip = labels++;
        jump_when(n->a, !truth, skip);
        jump_when(n->b, truth, label);
        place(skip, n->line);
        return;
    }
    Op op = O_NE;
    Val a, b = num(0);
    if (n->kind == N_BIN && n->op >= O_LT && n->op <= O_NE) { op = n->op; a = expression(n->a); b = expression(n->b); }
    else a = expression(n);
    Ins *i = add(I_BRANCH, n->line);
    i->bin = truth ? op : opposite(op); i->a = a; i->b = b; i->label = label;
}

static void store(Node *target, Val at, Val value, int line) {
    if (target->kind == N_VAR && in_register(target->decl)) {
        Ins *i = add(I_MOVE, line); i->d = target->decl->slot; i->a = value;
    } else {
        Ins *i = add(target->kind == N_VAR ? I_STORE : I_STOREX, line);
        i->name = target->name;
        if (target->kind == N_VAR) i->a = value; else { i->a = at; i->b = value; }
    }
}

static void statements(Node *n, int loop_end) {
    for (; n; n = n->next) {
        switch (n->kind) {
        case N_ASSIGN: {
            Val value = expression(n->b), at = n->a->kind == N_INDEX ? index_of(n->a) : num(0);
            store(n->a, at, value, n->line);
            break;
        }
        case N_UPDATE: { /* the index is worked out once, even in x[f()] += 1 */
            Val value = expression(n->b), at = num(0), old;
            if (n->a->kind == N_INDEX) {
                at = index_of(n->a);
                int d = fresh(NULL);
                Ins *i = add(I_LOADX, n->line); i->d = d; i->a = at; i->name = n->a->name;
                old = reg(d);
            } else old = expression(n->a);
            int d = fresh(NULL);
            Ins *i = add(I_BIN, n->line); i->d = d; i->bin = n->op; i->a = old; i->b = value;
            store(n->a, at, reg(d), n->line);
            break;
        }
        case N_CALL: call(n); break;
        case N_READ:
            for (Node *v = n->a; v; v = v->next) {
                Val at = v->kind == N_INDEX ? index_of(v) : num(0);
                Ins *i = add(v->kind == N_INDEX ? I_READX : I_READ, n->line);
                i->a = at; i->name = v->name;
                if (v->kind == N_VAR && in_register(v->decl)) { i->d = v->decl->slot; i->a = reg(i->d); }
            }
            break;
        case N_WRITE:
            for (Node *e = n->a; e; e = e->next) { Val v = expression(e); add(I_WRITE, n->line)->a = v; }
            break;
        case N_RETURN: { Val v = expression(n->a); add(I_RETURN, n->line)->a = v; break; }
        case N_IF: {
            int other = labels++, end = labels++;
            jump_when(n->a, 0, n->c ? other : end);
            statements(n->b, loop_end);
            if (n->c) { jump(end, n->line); place(other, n->line); statements(n->c, loop_end); }
            place(end, n->line);
            break;
        }
        case N_FOR: { /* the test is written at the top and again at the bottom, which saves a jump each time round */
            int top = labels++, end = labels++;
            statements(n->a, loop_end);
            jump_when(n->b, 0, end);
            place(top, n->line);
            statements(n->d, end);
            statements(n->c, end);
            jump_when(n->b, 1, top);
            place(end, n->line);
            break;
        }
        case N_BREAK: jump(loop_end, n->line); break;
        default: break;
        }
    }
}

Module lower(Program *p, int registers) {
    Module m = {.globals = p->globals};
    keep_in_registers = registers;
    int count = 1;
    for (Node *x = p->functions; x; x = x->next) count++;
    m.f = calloc((size_t)count, sizeof *m.f);
    for (Node *x = p->functions; x || m.n < count; x = x ? x->next : NULL) {
        f = &m.f[m.n++];
        if (x) {
            f->name = x->name;
            for (Node *d = x->a; d; d = d->next, f->params++) d->slot = fresh(d->name);
            for (Node *d = x->b; d; d = d->next) { d->slot = fresh(d->name); add(I_MOVE, x->line)->d = d->slot; }
            statements(x->c, 0);
        } else {
            for (Node *d = p->globals; d; d = d->next) if (in_register(d)) { d->slot = fresh(d->name); add(I_MOVE, d->line)->d = d->slot; }
            statements(p->body, 0);
        }
        add(I_RETURN, f->n ? f->code[f->n - 1].line : 0);
    }
    return m;
}

/* ---- questions about steps ---- */

int uses(const Ins *i, Val *out) {
    int n = 0;
    switch (i->op) {
    case I_BIN: case I_BRANCH: case I_STOREX: out[n++] = i->a; out[n++] = i->b; break;
    case I_CALL: for (; n < i->count; n++) out[n] = i->args[n]; break;
    case I_LOAD: case I_LABEL: case I_JUMP: break;
    case I_READ: if (i->d >= 0) out[n++] = i->a; break; /* keeps its value if there is nothing to read */
    default: out[n++] = i->a;
    }
    return n;
}

int find_label(const Func *fn, int label) {
    for (int k = 0; k < fn->n; k++) if (fn->code[k].op == I_LABEL && fn->code[k].label == label) return k;
    return -1;
}

Live liveness(const Func *fn) {
    Live l = {.words = fn->regs / 64 + 1};
    size_t size = (size_t)(fn->n + 1) * (size_t)l.words;
    l.in = calloc(size, sizeof *l.in); l.out = calloc(size, sizeof *l.out);
    int top = 1, *where, again = 1;
    for (int k = 0; k < fn->n; k++) if (fn->code[k].op == I_LABEL && fn->code[k].label >= top) top = fn->code[k].label + 1;
    where = calloc((size_t)top, sizeof *where);
    for (int k = 0; k < fn->n; k++) if (fn->code[k].op == I_LABEL) where[fn->code[k].label] = k;
    while (again) {
        again = 0;
        for (int k = fn->n - 1; k >= 0; k--) {
            const Ins *i = &fn->code[k];
            uint64_t *in = l.in + k * l.words, *out = l.out + k * l.words;
            const uint64_t *next = i->op == I_JUMP || i->op == I_RETURN ? NULL : l.in + (k + 1) * l.words;
            const uint64_t *other = i->op == I_JUMP || i->op == I_BRANCH ? l.in + where[i->label] * l.words : NULL;
            Val v[4];
            int n = uses(i, v);
            for (int w = 0; w < l.words; w++) {
                uint64_t o = (next ? next[w] : 0) | (other ? other[w] : 0), x = o;
                if (i->d >= 0 && i->d / 64 == w) x &= ~(1ull << (i->d % 64));
                for (int u = 0; u < n; u++) if (!v[u].number && v[u].v / 64 == w) x |= 1ull << (v[u].v % 64);
                if (x != in[w] || o != out[w]) again = 1;
                in[w] = x; out[w] = o;
            }
        }
    }
    free(where);
    return l;
}

/* ---- steps as text ---- */

void say_val(const Func *fn, Val v, FILE *out) {
    if (v.number) fprintf(out, "%d", v.v);
    else if (fn->names[v.v]) fputs(fn->names[v.v], out);
    else fprintf(out, "t%d", v.v);
}

void say_ins(const Func *fn, const Ins *i, FILE *out) {
    if (i->d >= 0 && i->op != I_READ) { say_val(fn, (Val){0, i->d}, out); fputs(" = ", out); }
#define SAY(v) say_val(fn, v, out)
    switch (i->op) {
    case I_MOVE: SAY(i->a); break;
    case I_BIN: SAY(i->a); fprintf(out, " %s ", SYMBOL[i->bin]); SAY(i->b); break;
    case I_LOAD: fprintf(out, "memory %s", i->name); break;
    case I_STORE: fprintf(out, "memory %s = ", i->name); SAY(i->a); break;
    case I_LOADX: fprintf(out, "memory %s[", i->name); SAY(i->a); fputc(']', out); break;
    case I_STOREX: fprintf(out, "memory %s[", i->name); SAY(i->a); fputs("] = ", out); SAY(i->b); break;
    case I_CHECK: fputs("stop unless ", out); SAY(i->a); fprintf(out, " is in %s[%d]", i->name, i->count); break;
    case I_READ: fprintf(out, i->d >= 0 ? "read %s" : "read memory %s", i->name); break;
    case I_READX: fprintf(out, "read memory %s[", i->name); SAY(i->a); fputc(']', out); break;
    case I_WRITE: fputs("write ", out); SAY(i->a); break;
    case I_CALL:
        fprintf(out, "%s(", i->name);
        for (int k = 0; k < i->count; k++) { if (k) fputs(", ", out); SAY(i->args[k]); }
        fputc(')', out);
        break;
    case I_RETURN: fputs(fn->name ? "return " : "finish", out); if (fn->name) SAY(i->a); break;
    case I_LABEL: fprintf(out, "L%d:", i->label); break;
    case I_JUMP: fprintf(out, "go to L%d", i->label); break;
    case I_BRANCH: fputs("if ", out); SAY(i->a); fprintf(out, " %s ", SYMBOL[i->bin]); SAY(i->b); fprintf(out, " go to L%d", i->label); break;
    }
}

void print_ir(Module *m, FILE *out) {
    for (int k = 0; k < m->n; k++) {
        const Func *fn = &m->f[k];
        if (m->n > 1) fprintf(out, "0\t%s:\n", fn->name ? fn->name : "main part");
        for (int j = 0; j < fn->n; j++) {
            fprintf(out, "%d\t%s", fn->code[j].line, fn->code[j].op == I_LABEL ? "" : "  ");
            say_ins(fn, &fn->code[j], out);
            fputc('\n', out);
        }
    }
}
