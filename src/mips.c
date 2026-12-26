/* MIPS32 for Linux. First every virtual register gets a real one (linear scan) or a place on the stack,
   then each step becomes a few instructions. */
#include "ir.h"
#include <stdlib.h>
#include <string.h>

static FILE *out;
static const Func *f;
static int *where, *from, *to, frame, function_number; /* where[r]: 0-7 is $t, 8-15 is $s, 16 and up a stack place, -1 nowhere */

#define EMIT(...) (fputc('\t', out), fprintf(out, __VA_ARGS__), fputc('\n', out))

static const char *NAME[] = {"$t0", "$t1", "$t2", "$t3", "$t4", "$t5", "$t6", "$t7", "$s0", "$s1", "$s2", "$s3", "$s4", "$s5", "$s6", "$s7"};
static int is_call(const Ins *i) { return i->op == I_CALL || i->op == I_READ || i->op == I_READX || i->op == I_WRITE; }

/* ---- registers ---- */

static int by_start(const void *a, const void *b) { int x = *(const int *)a, y = *(const int *)b; return from[x] != from[y] ? from[x] - from[y] : x - y; }

static int allocate(void) {
    Live l = liveness(f);
    size_t n = (size_t)f->regs + 1;
    where = grow(where, n * sizeof *where); from = grow(from, n * sizeof *from); to = grow(to, n * sizeof *to);
    char *over_call = calloc(n, 1);
    int *order = grow(NULL, n * sizeof *order), count = 0, places = 0, holder[16];
    for (int r = 0; r < f->regs; r++) { from[r] = -2; to[r] = -1; where[r] = -1; }
    for (int k = 0; k < f->n; k++) {
        const Ins *i = &f->code[k];
        for (int r = 0; r < f->regs; r++) {
            int in = (int)HAS(l.in + k * l.words, r), after = (int)HAS(l.out + k * l.words, r);
            if (!in && !after && i->d != r) continue;
            if (from[r] < -1) from[r] = r < f->params ? -1 : k; /* parameters are there before the first step */
            to[r] = after ? k + 1 : k;
            if (after && is_call(i) && i->d != r) over_call[r] = 1;
        }
    }
    for (int r = 0; r < f->regs; r++) if (from[r] >= -1) order[count++] = r;
    qsort(order, (size_t)count, sizeof *order, by_start);
    for (int p = 0; p < 16; p++) holder[p] = -1;
    for (int k = 0; k < count; k++) {
        int r = order[k], pick = -1;
        for (int p = 0; p < 16; p++) if (holder[p] >= 0 && to[holder[p]] <= from[r]) holder[p] = -1;
        for (int p = over_call[r] ? 8 : 0; p < 16 && pick < 0; p++) if (holder[p] < 0) pick = p;
        if (pick < 0) { /* none left: whoever is needed for longest goes to the stack */
            int longest = r;
            for (int p = over_call[r] ? 8 : 0; p < 16; p++) if (to[holder[p]] > to[longest]) { longest = holder[p]; pick = p; }
            where[longest] = 16 + places++;
            if (longest == r) continue;
        }
        holder[pick] = r; where[r] = pick;
    }
    free(over_call); free(order); free(l.in); free(l.out);
    return places;
}

static int slot(int r) { return 16 + 4 * (where[r] - 16); } /* above the 16 bytes the calling rules reserve */

/* ---- instructions ---- */

static void load_number(const char *r, int value) {
    if (value >= -32768 && value <= 32767) { EMIT("li\t%s,%d", r, value); return; }
    EMIT("lui\t%s,%u", r, (unsigned)value >> 16);
    if (value & 0xffff) EMIT("ori\t%s,%s,%u", r, r, (unsigned)value & 0xffff);
}
/* the register that holds a value; `spare` is used if it is a number or on the stack */
static const char *get(Val v, const char *spare) {
    if (v.number) { if (!v.v) return "$zero"; load_number(spare, v.v); return spare; }
    if (where[v.v] < 16) return NAME[where[v.v]];
    EMIT("lw\t%s,%d($sp)", spare, slot(v.v));
    return spare;
}
static const char *target(int r) { return r >= 0 && where[r] >= 0 && where[r] < 16 ? NAME[where[r]] : "$t8"; }
static void put(int r, const char *reg) {
    if (r < 0 || where[r] < 0) return;
    if (where[r] >= 16) EMIT("sw\t%s,%d($sp)", reg, slot(r));
    else if (strcmp(reg, NAME[where[r]])) EMIT("move\t%s,%s", NAME[where[r]], reg);
}
static void into(const char *reg, Val v) {
    const char *r = get(v, reg);
    if (strcmp(r, reg)) EMIT("move\t%s,%s", reg, r);
}
static int small(Val v) { return v.number && v.v >= -32767 && v.v <= 32766; }

/* leaves the upper part of an element's address in $t9 and returns the bytes to add to the name */
static int element(const char *name, Val at) {
    if (at.number) { EMIT("lui\t$t9,%%hi(v_%s+%d)", name, at.v * 4); return at.v * 4; }
    const char *r = get(at, "$t9");
    EMIT("sll\t$v1,%s,2", r);
    EMIT("lui\t$t9,%%hi(v_%s)", name);
    EMIT("addu\t$t9,$t9,$v1");
    return 0;
}

static void arithmetic(const Ins *i) {
    const char *d = target(i->d), *a = get(i->a, "$t8"), *b;
    Op op = i->bin;
    if (op == O_SHL) { EMIT("sll\t%s,%s,%d", d, a, i->b.v); put(i->d, d); return; }
    if (small(i->b) && (op == O_ADD || op == O_SUB)) { EMIT("addiu\t%s,%s,%d", d, a, op == O_ADD ? i->b.v : -i->b.v); put(i->d, d); return; }
    if (small(i->b) && op >= O_LT && op <= O_GE) { /* x <= 5 is x < 6 */
        EMIT("slti\t%s,%s,%d", d, a, i->b.v + (op == O_GT || op == O_LE));
        if (op == O_GT || op == O_GE) EMIT("xori\t%s,%s,1", d, d);
        put(i->d, d);
        return;
    }
    b = get(i->b, "$t9");
    switch (op) {
    case O_ADD: EMIT("addu\t%s,%s,%s", d, a, b); break;
    case O_SUB: EMIT("subu\t%s,%s,%s", d, a, b); break;
    case O_MUL: EMIT("mul\t%s,%s,%s", d, a, b); break;
    case O_DIV: case O_MOD:
        if (!i->b.number || !i->b.v) EMIT("teq\t%s,$zero,7", b);
        EMIT("div\t$zero,%s,%s", a, b);
        EMIT(op == O_DIV ? "mflo\t%s" : "mfhi\t%s", d);
        break;
    case O_LT: EMIT("slt\t%s,%s,%s", d, a, b); break;
    case O_GT: EMIT("slt\t%s,%s,%s", d, b, a); break;
    case O_LE: EMIT("slt\t%s,%s,%s", d, b, a); EMIT("xori\t%s,%s,1", d, d); break;
    case O_GE: EMIT("slt\t%s,%s,%s", d, a, b); EMIT("xori\t%s,%s,1", d, d); break;
    case O_EQ: EMIT("xor\t%s,%s,%s", d, a, b); EMIT("sltiu\t%s,%s,1", d, d); break;
    case O_NE: EMIT("xor\t%s,%s,%s", d, a, b); EMIT("sltu\t%s,$zero,%s", d, d); break;
    default: break;
    }
    put(i->d, d);
}

static void branch(const Ins *i) {
    const char *a = get(i->a, "$t8");
    Op op = i->bin;
    if (op == O_EQ || op == O_NE) { const char *b = get(i->b, "$t9"); EMIT("%s\t%s,%s,$L%d", op == O_EQ ? "beq" : "bne", a, b, i->label); }
    else if (i->b.number && !i->b.v) EMIT("%s\t%s,$L%d", op == O_LT ? "bltz" : op == O_GT ? "bgtz" : op == O_LE ? "blez" : "bgez", a, i->label);
    else {
        int yes;
        if (small(i->b)) { EMIT("slti\t$t9,%s,%d", a, i->b.v + (op == O_GT || op == O_LE)); yes = op == O_LT || op == O_LE; }
        else {
            const char *b = get(i->b, "$t9");
            if (op == O_LT || op == O_GE) EMIT("slt\t$t9,%s,%s", a, b); else EMIT("slt\t$t9,%s,%s", b, a);
            yes = op == O_LT || op == O_GT;
        }
        EMIT("%s\t$t9,$zero,$L%d", yes ? "bne" : "beq", i->label);
    }
    EMIT("nop");
}

static void library(const char *format, const char *function) {
    EMIT("lui\t$a0,%%hi(%s)", format);
    EMIT("addiu\t$a0,$a0,%%lo(%s)", format);
    EMIT("jal\t%s", function);
    EMIT("nop");
}

static void step(const Ins *i, int last) {
    int offset;
    const char *r;
    switch (i->op) {
    case I_MOVE:
        if (i->d < 0 || where[i->d] < 0) break;
        if (where[i->d] < 16) into(NAME[where[i->d]], i->a); else put(i->d, get(i->a, "$t8"));
        break;
    case I_BIN: arithmetic(i); break;
    case I_LOAD:
        EMIT("lui\t$t9,%%hi(v_%s)", i->name);
        EMIT("lw\t%s,%%lo(v_%s)($t9)", target(i->d), i->name);
        put(i->d, target(i->d));
        break;
    case I_STORE:
        r = get(i->a, "$t8");
        EMIT("lui\t$t9,%%hi(v_%s)", i->name);
        EMIT("sw\t%s,%%lo(v_%s)($t9)", r, i->name);
        break;
    case I_LOADX:
        offset = element(i->name, i->a);
        EMIT(offset ? "lw\t%s,%%lo(v_%s+%d)($t9)" : "lw\t%s,%%lo(v_%s)($t9)", target(i->d), i->name, offset);
        put(i->d, target(i->d));
        break;
    case I_STOREX:
        r = get(i->b, "$t8");
        offset = element(i->name, i->a);
        EMIT(offset ? "sw\t%s,%%lo(v_%s+%d)($t9)" : "sw\t%s,%%lo(v_%s)($t9)", r, i->name, offset);
        break;
    case I_CHECK:
        r = get(i->a, "$t8");
        if (i->count <= 32767) EMIT("sltiu\t$t9,%s,%d", r, i->count);
        else { load_number("$t9", i->count); EMIT("sltu\t$t9,%s,$t9", r); }
        EMIT("teq\t$t9,$zero,6");
        break;
    case I_READ:
        if (i->d >= 0) { /* read into the stack, starting from the old value */
            r = get(i->a, "$t8");
            EMIT("sw\t%s,%d($sp)", r, frame - 8);
            EMIT("addiu\t$a1,$sp,%d", frame - 8);
        } else { EMIT("lui\t$t9,%%hi(v_%s)", i->name); EMIT("addiu\t$a1,$t9,%%lo(v_%s)", i->name); }
        library("$in", "scanf");
        if (i->d >= 0) { EMIT("lw\t%s,%d($sp)", target(i->d), frame - 8); put(i->d, target(i->d)); }
        break;
    case I_READX:
        offset = element(i->name, i->a);
        EMIT(offset ? "addiu\t$a1,$t9,%%lo(v_%s+%d)" : "addiu\t$a1,$t9,%%lo(v_%s)", i->name, offset);
        library("$in", "scanf");
        break;
    case I_WRITE: into("$a1", i->a); library("$out", "printf"); break;
    case I_CALL:
        for (int k = 0; k < i->count; k++) { char a[] = "$a0"; a[2] = (char)('0' + k); into(a, i->args[k]); }
        EMIT("jal\tf_%s", i->name);
        EMIT("nop");
        put(i->d, "$v0");
        break;
    case I_RETURN:
        into("$v0", i->a);
        if (!last) { EMIT("b\t$E%d", function_number); EMIT("nop"); }
        break;
    case I_LABEL: fprintf(out, "$L%d:\n", i->label); break;
    case I_JUMP: EMIT("b\t$L%d", i->label); EMIT("nop"); break;
    case I_BRANCH: branch(i); break;
    }
}

static void write_function(FILE *places) {
    int stack = allocate(), saved[8], n_saved = 0, used[8] = {0}, early = 0, calls = 0;
    for (int r = 0; r < f->regs; r++) if (where[r] >= 8 && where[r] < 16) used[where[r] - 8] = 1;
    for (int p = 0; p < 8; p++) if (used[p]) saved[n_saved++] = p + 8;
    for (int k = 0; k < f->n; k++) { calls |= is_call(&f->code[k]); early |= f->code[k].op == I_RETURN && k + 1 < f->n; }
    /* 16 bytes for calls, stack places, saved registers, one place for read, the return address */
    frame = stack || n_saved || calls ? (16 + 4 * stack + 4 * n_saved + 8 + 7) / 8 * 8 : 0;
    const char *name = f->name ? f->name : "main";
    if (f->name) fprintf(out, "f_%s:\n", name); else fputs("main:\n", out);
    fprintf(out, "\t# line %d\n", f->n ? f->code[0].line : 0);
    if (frame) EMIT("addiu\t$sp,$sp,-%d", frame);
    if (calls) EMIT("sw\t$ra,%d($sp)", frame - 4);
    for (int k = 0; k < n_saved; k++) EMIT("sw\t%s,%d($sp)", NAME[saved[k]], 16 + 4 * (stack + k));
    for (int r = 0; r < f->params; r++) if (where[r] >= 0) { char a[] = "$a0"; a[2] = (char)('0' + r); put(r, a); }
    int line = f->n ? f->code[0].line : 0;
    for (int k = 0; k < f->n; k++) {
        if (f->code[k].line != line && f->code[k].op != I_LABEL) fprintf(out, "\t# line %d\n", line = f->code[k].line);
        for (int r = 0; r < f->regs; r++) if (f->names[r] && where[r] >= 0 && (from[r] < 0 ? 0 : from[r]) == k) {
            if (where[r] < 16) fprintf(out, "\t# hold %s %s\n", f->names[r], NAME[where[r]]); else fprintf(out, "\t# hold %s %d($sp)\n", f->names[r], slot(r));
        }
        step(&f->code[k], k + 1 == f->n);
        for (int r = 0; r < f->regs; r++) if (f->names[r] && where[r] >= 0 && to[r] == k) fprintf(out, "\t# drop %s\n", f->names[r]);
    }
    fprintf(out, "\t# end %s\n", name);
    if (early) fprintf(out, "$E%d:\n", function_number);
    for (int k = 0; k < n_saved; k++) EMIT("lw\t%s,%d($sp)", NAME[saved[k]], 16 + 4 * (stack + k));
    if (calls) EMIT("lw\t$ra,%d($sp)", frame - 4);
    EMIT("jr\t$ra");
    if (frame) EMIT("addiu\t$sp,$sp,%d", frame); else EMIT("nop");
    if (places) for (int r = 0; r < f->regs; r++) {
        if (where[r] < 0) continue;
        fprintf(places, "0\t%s\t", f->name ? f->name : "main part");
        say_val(f, (Val){0, r}, places);
        if (where[r] < 16) fprintf(places, "\t%s", NAME[where[r]]); else fprintf(places, "\t%d($sp)", slot(r));
        fprintf(places, "\t%d\t%d\n", from[r], to[r]); /* the first and last step that need it */
    }
}

static int in_memory(const Module *m, const char *name) {
    for (int k = 0; k < m->n; k++) for (int j = 0; j < m->f[k].n; j++) {
        const Ins *i = &m->f[k].code[j];
        if ((i->op == I_LOAD || i->op == I_STORE || i->op == I_LOADX || i->op == I_STOREX || i->op == I_READX || (i->op == I_READ && i->d < 0)) && !strcmp(i->name, name)) return 1;
    }
    return 0;
}

void write_mips(Module *m, FILE *file, FILE *places) {
    out = file;
    EMIT(".abicalls");
    EMIT(".option\tpic0");
    EMIT(".bss");
    EMIT(".align\t2");
    /* v_ and f_ keep a variable or function called main or printf apart from the real ones */
    for (Node *d = m->globals; d; d = d->next) if (in_memory(m, d->name)) fprintf(out, "v_%s:\t.space\t%u\n", d->name, 4u * (unsigned)(d->value ? d->value : 1));
    EMIT(".rdata");
    fputs("$in:\t.asciiz\t\"%d\"\n$out:\t.asciiz\t\"%d\\n\"\n", out);
    EMIT(".text");
    EMIT(".globl\tmain");
    EMIT(".type\tmain,@function");
    EMIT(".set\tnoreorder");
    for (int k = 0; k < m->n; k++) { f = &m->f[k]; function_number = k; write_function(places); }
    EMIT(".section\t.note.GNU-stack,\"\",@progbits");
}
