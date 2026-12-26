/* MIPS32 for Linux. Every expression leaves its value in $t0.
   While the right side of an operator is worked out, the left side waits on the stack,
   so nested expressions cannot overwrite each other. */
#include "ast.h"

static FILE *out;
static int labels;

#define EMIT(...) (fputc('\t', out), fprintf(out, __VA_ARGS__), fputc('\n', out))

static void load_number(const char *reg, int value) {
    if (value >= -32768 && value <= 32767) { EMIT("li\t%s,%d", reg, value); return; }
    EMIT("lui\t%s,%u", reg, (unsigned)value >> 16);
    EMIT("ori\t%s,%s,%u", reg, reg, (unsigned)value & 0xffff);
}

static void push(void) { EMIT("addiu\t$sp,$sp,-4"); EMIT("sw\t$t0,0($sp)"); }
static void pop(const char *reg) { EMIT("lw\t%s,0($sp)", reg); EMIT("addiu\t$sp,$sp,4"); }

static void load_variable(const char *reg, const char *name) {
    EMIT("lui\t%s,%%hi(v_%s)", reg, name);
    EMIT("lw\t%s,%%lo(v_%s)(%s)", reg, name, reg);
}

static void expression(Node *n);

/* Leaves the address of an array element in $t2, minus %lo(name). Stops the program on a bad index. */
static void element(Node *n) {
    expression(n->a);
    load_number("$t2", n->value);
    EMIT("sltu\t$t2,$t0,$t2");
    EMIT("teq\t$t2,$zero,6");
    EMIT("sll\t$t0,$t0,2");
    EMIT("lui\t$t2,%%hi(v_%s)", n->name);
    EMIT("addu\t$t2,$t2,$t0");
}

static void expression(Node *n) {
    switch (n->kind) {
    case N_NUM: load_number("$t0", n->value); return;
    case N_VAR: load_variable("$t0", n->name); return;
    case N_INDEX: element(n); EMIT("lw\t$t0,%%lo(v_%s)($t2)", n->name); return;
    case N_NEG: expression(n->a); EMIT("subu\t$t0,$zero,$t0"); return;
    default: break;
    }
    expression(n->a);
    if (n->b->kind == N_NUM) load_number("$t1", n->b->value);
    else if (n->b->kind == N_VAR) load_variable("$t1", n->b->name);
    else { push(); expression(n->b); EMIT("move\t$t1,$t0"); pop("$t0"); }

    switch (n->op) {
    case O_ADD: EMIT("addu\t$t0,$t0,$t1"); break;
    case O_SUB: EMIT("subu\t$t0,$t0,$t1"); break;
    case O_MUL: EMIT("mul\t$t0,$t0,$t1"); break;
    case O_DIV: case O_MOD:
        EMIT("teq\t$t1,$zero,7");
        EMIT("div\t$zero,$t0,$t1");
        EMIT(n->op == O_DIV ? "mflo\t$t0" : "mfhi\t$t0");
        break;
    case O_LT: EMIT("slt\t$t0,$t0,$t1"); break;
    case O_GT: EMIT("slt\t$t0,$t1,$t0"); break;
    case O_LE: EMIT("slt\t$t0,$t1,$t0"); EMIT("xori\t$t0,$t0,1"); break;
    case O_GE: EMIT("slt\t$t0,$t0,$t1"); EMIT("xori\t$t0,$t0,1"); break;
    case O_EQ: EMIT("xor\t$t0,$t0,$t1"); EMIT("sltiu\t$t0,$t0,1"); break;
    case O_NE: EMIT("xor\t$t0,$t0,$t1"); EMIT("sltu\t$t0,$zero,$t0"); break;
    }
}

static void jump(int label) { EMIT("b\t$L%d", label); EMIT("nop"); }
static void jump_if_zero(int label) { EMIT("beq\t$t0,$zero,$L%d", label); EMIT("nop"); }
static void place(int label) { fprintf(out, "$L%d:\n", label); }
static void call(const char *function) { EMIT("jal\t%s", function); EMIT("nop"); }

static void statements(Node *n, int loop_end) {
    for (; n; n = n->next) {
        fprintf(out, "\t# line %d\n", n->line);
        switch (n->kind) {
        case N_ASSIGN:
            expression(n->b);
            if (n->a->kind == N_VAR) {
                EMIT("lui\t$t2,%%hi(v_%s)", n->a->name);
            } else {
                push();
                element(n->a);
                pop("$t0");
            }
            EMIT("sw\t$t0,%%lo(v_%s)($t2)", n->a->name);
            break;
        case N_READ:
            for (Node *v = n->a; v; v = v->next) {
                if (v->kind == N_VAR) EMIT("lui\t$t2,%%hi(v_%s)", v->name);
                else element(v);
                EMIT("addiu\t$a1,$t2,%%lo(v_%s)", v->name);
                EMIT("lui\t$a0,%%hi($in)");
                EMIT("addiu\t$a0,$a0,%%lo($in)");
                call("scanf");
            }
            break;
        case N_WRITE:
            for (Node *e = n->a; e; e = e->next) {
                expression(e);
                EMIT("move\t$a1,$t0");
                EMIT("lui\t$a0,%%hi($out)");
                EMIT("addiu\t$a0,$a0,%%lo($out)");
                call("printf");
            }
            break;
        case N_IF: {
            int other = labels++, end = labels++;
            expression(n->a);
            jump_if_zero(n->c ? other : end);
            statements(n->b, loop_end);
            if (n->c) { jump(end); place(other); statements(n->c, loop_end); }
            place(end);
            break;
        }
        case N_FOR: {
            int test = labels++, end = labels++;
            statements(n->a, loop_end);
            place(test);
            fprintf(out, "\t# line %d\n", n->line);
            expression(n->b);
            jump_if_zero(end);
            statements(n->d, end);
            statements(n->c, end);
            jump(test);
            place(end);
            break;
        }
        case N_BREAK: jump(loop_end); break;
        default: break;
        }
    }
}

void generate(Node *decls, Node *program, FILE *file) {
    out = file;
    labels = 0;
    EMIT(".abicalls");
    EMIT(".option\tpic0");
    EMIT(".bss");
    EMIT(".align\t2");
    /* the v_ keeps a variable called main or printf apart from the real ones */
    for (Node *d = decls; d; d = d->next) fprintf(out, "v_%s:\t.space\t%u\n", d->name, 4u * (unsigned)(d->value ? d->value : 1));
    EMIT(".rdata");
    fputs("$in:\t.asciiz\t\"%d\"\n$out:\t.asciiz\t\"%d\\n\"\n", out);
    EMIT(".text");
    EMIT(".globl\tmain");
    EMIT(".type\tmain,@function");
    EMIT(".set\tnoreorder");
    fputs("main:\n", out);
    EMIT("addiu\t$sp,$sp,-24");
    EMIT("sw\t$ra,20($sp)");
    statements(program, 0);
    fputs("\t# end\n", out);
    EMIT("lw\t$ra,20($sp)");
    EMIT("move\t$v0,$zero");
    EMIT("jr\t$ra");
    EMIT("addiu\t$sp,$sp,24");
    EMIT(".section\t.note.GNU-stack,\"\",@progbits");
}
