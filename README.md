<img src="web/logo.svg" width="56" alt="">

# SIL compiler

A compiler for a small language, written in C with Flex and Bison. It produces MIPS assembly that runs on Linux. The web page shows what happens at every stage in between, for any program you type.

**[Open it in the browser](https://sushan-adhikari.github.io/Compiler-for-Custom-Language/)**

![A program on the left, the parse tree of one of its lines in the middle, and the machine on the right](screenshot.png)

I wrote the first version from January to April 2025, as lab work in my sixth semester, which I spent as an exchange student. It is kept with its log in [`legacy/`](legacy/). In December 2026 I tested it properly, found that it compiled ordinary programs wrongly, and rewrote it. Functions, the optimiser and register allocation are new in that version.

The page [how a compiler thinks](https://sushan-adhikari.github.io/Compiler-for-Custom-Language/how.html) goes through the parser with your own formula, the optimiser, the registers and the tests.

## How to use it

1. Choose an example or write a program. It is compiled as you type, and mistakes are reported with their line.
2. Go through the eight stages at the top. Click a line of the program to see its tree, and press a node to fold it.
3. Put the numbers that `read` should get in the box on the right. Press **Run**, or go one line or one instruction at a time and watch the variables and registers change.
4. Untick **Optimise** to compare the assembly.

```
// A function that calls itself
decl
  integer n;
enddecl

integer factorial(integer k) {
  begin
    if (k < 2) { return 1; }
    return k * factorial(k - 1);
  end
}

begin
  read(n);
  write(factorial(n));
end
```

Values are 32-bit integers and wrap around. There are arrays, functions with up to four parameters and their own variables, `if`, `for`, `while`, `break`, comparisons, `&& || !`, `+ - * / %` and `++ -- += -=`. A bad array index or a division by zero stops the program.

## How it works

Here is `step = 7 - 2 * 3;` on its way through the compiler.

| Stage | What it does | The example becomes |
|---|---|---|
| 1. Tokens, [`sil.l`](src/sil.l) | Flex groups characters into words | `step` `=` `7` `-` `2` `*` `3` `;` |
| 2. Parse tree, [`sil.y`](src/sil.y) | Bison matches the words with grammar rules, from the bottom up | `expr - (expr * expr)`, because `*` binds tighter |
| 3. Syntax tree, [`ast.c`](src/ast.c) | Keeps the meaning and drops the punctuation | `=(step, -(7, *(2, 3)))` |
| 4. Symbol table, [`ast.c`](src/ast.c) | Finds the declaration of every name and reports mistakes | `step`: a number, in the main part only |
| 5. Three-address code, [`ir.c`](src/ir.c) | Flattens the tree into small steps and jumps | `t2 = 2 * 3`, `t3 = 7 - t2`, `step = t3` |
| 6. Optimiser, [`optimise.c`](src/optimise.c) | Works out known values, reuses results, removes what is not needed | `step = 1` |
| 7. Registers, [`mips.c`](src/mips.c) | Gives each value a register for as long as it is needed (linear scan) | `step` is in `$s1` |
| 8. MIPS, [`mips.c`](src/mips.c) | Writes the instructions | `li $s1,1` |

`./build/sil --stages program.sil` prints all of this. The web page is the same C code compiled to WebAssembly, and only draws what it prints.

Some decisions worth knowing about:

- **Loops test at the bottom.** The condition is written twice, before the loop and at its end, which saves a jump each time round.
- **Values that must survive a call** go in `$s` registers, which a function has to restore. Other values go in `$t` registers, which cost nothing to use.
- **A global that a function uses stays in memory**, so that the function and the main part always see the same value.
- **The optimiser never removes a step that could stop the program**, such as a division by something that might be zero.

The optimiser and the registers together make the examples run with 7 to 50% fewer instructions, compared with `-O0`, which keeps globals in memory. Factorial gains least, because nearly all its work is calls.

## What was wrong in 2025

| Program | 2025 version | Reason |
|---|---|---|
| `write(1 + 2 * 3);` | 8 | The left side waited in a register that the right side also used. Now it waits on the stack. |
| `x[0] = 5;` | wrote to `x[5]` | The same mistake, with the index and the value |
| `{ write(1); write(2); }` in an `if` or `for` | only the first statement ran | Only the first statement of a block was compiled |
| `-1 + 3` | -4 | Minus applied to everything after it |
| `17 % 5` | did not compile | `%` was missing from the scanner |
| a variable called `main` | did not assemble | Names now get a prefix |

It passed the lab's own examples, which is why I had not noticed.

## How it is tested

- `tests/random_programs.py` writes random programs, with recursion, nested loops, conditions, arrays and `break`, and works out in Python what each must print.
- `make test` compiles each one with and without the optimiser, and runs both in the simulator that the web page uses ([`web/mips.js`](web/mips.js)). It also has a test for the 2025 mistakes above.
- `make test-mips` assembles the same programs with GCC and runs them in QEMU, so the result does not depend on my simulator. GitHub runs both on every push.

These tests found mistakes that the examples did not. One was two parameters sharing a register when the first was needed only in the first step.

## Run it

You need a C compiler, Make, Flex, Bison 3.8 or newer, Python 3 and Node 20 or newer. On Ubuntu: `sudo apt install build-essential flex bison`. On a Mac, `brew install bison` and add `BISON=$(brew --prefix bison)/bin/bison` to each `make` command.

```bash
git clone https://github.com/Sushan-Adhikari/Compiler-for-Custom-Language.git
cd Compiler-for-Custom-Language
make
./build/sil examples/gcd.sil > gcd.s      # MIPS assembly
./build/sil --parse examples/gcd.sil      # the parse tree
./build/sil --tree examples/gcd.sil       # the syntax tree
./build/sil --stages examples/gcd.sil     # everything, stage by stage
./build/sil -O0 examples/gcd.sil          # without the optimiser
make test                                 # 1,000 random programs in the simulator
make serve                                # the web page on http://localhost:8016 (needs Emscripten)
```

To run the assembly for real, on Ubuntu:

```bash
sudo apt install gcc-mips-linux-gnu qemu-user
mips-linux-gnu-gcc -static -no-pie gcd.s -o gcd && echo 1071 462 | qemu-mips ./gcd   # prints 21
make test-mips
```

## Limits

There is one type, the 32-bit integer, and arrays can only be global. The optimiser works inside one function at a time and mostly within stretches of code without labels, so it does not move work out of loops. One very long loop or `if` body could be out of reach of a MIPS branch, in which case the assembler reports an error.
