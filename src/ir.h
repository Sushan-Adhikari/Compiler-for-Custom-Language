/* The form between the tree and MIPS: a flat list of small steps on virtual registers. */
#ifndef SIL_IR_H
#define SIL_IR_H
#include "ast.h"
#include <stdint.h>

typedef struct { int number, v; } Val; /* a number, or virtual register v */

typedef enum {
    I_MOVE, I_BIN, I_LOAD, I_STORE, I_LOADX, I_STOREX, I_CHECK, I_READ, I_READX, I_WRITE,
    I_CALL, I_RETURN, I_LABEL, I_JUMP, I_BRANCH
} Step;

typedef struct {
    Step op;
    Op bin;    /* for I_BIN, and the comparison of I_BRANCH */
    int d;     /* the register that gets the result, or -1 */
    Val a, b;  /* for arrays, a is the index and b the value */
    Val args[4];
    int count; /* of args, or the size of an array for I_CHECK */
    int label, line;
    const char *name;
} Ins;

typedef struct {
    const char *name; /* NULL for the main part */
    Ins *code;
    int n, room;
    int regs, regs_room, params;
    const char **names; /* of the registers that hold a variable */
} Func;

typedef struct { Func *f; int n; Node *globals; } Module;

/* What is still needed after each step: live[i * words] is a set of registers. */
typedef struct { uint64_t *out, *in; int words; } Live;
#define HAS(set, r) ((set)[(r) / 64] >> ((r) % 64) & 1)

Module lower(Program *p, int registers);
void optimise(Module *m, FILE *notes);
void print_ir(Module *m, FILE *out);
void write_mips(Module *m, FILE *out, FILE *places);

int uses(const Ins *i, Val *out);
Live liveness(const Func *f);
int find_label(const Func *f, int label);
void say_val(const Func *f, Val v, FILE *out);
void say_ins(const Func *f, const Ins *i, FILE *out);
Op opposite(Op op);
int compute(Op op, int a, int b);
void *grow(void *p, size_t size);
#endif
