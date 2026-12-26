<img src="web/logo.svg" width="56" alt="">

# SIL compiler

A compiler for a small language, written in C with Flex and Bison. It produces MIPS assembly that runs on Linux. The web page shows the program, its assembly and the machine side by side, one step at a time.

**[Open it in the browser](https://sushan-adhikari.github.io/Compiler-for-Custom-Language/)**

![A program on the left, its MIPS assembly in the middle, and variables and registers on the right](screenshot.png)

I wrote the first version from January to April 2025, as lab work in my sixth semester, which I spent as an exchange student. It is kept with its log in [`legacy/`](legacy/). In December 2026 I tested it properly, found that it compiled ordinary programs wrongly, and rewrote the code generator.

## How to use it

1. Choose an example or write a program. It is compiled as you type, and mistakes are reported with their line.
2. Put the numbers that `read` should get in the box on the right.
3. Press **Run**, or go one line or one instruction at a time. The current line and instruction are highlighted, and so are the values that changed.

```
// Greatest common divisor of two numbers
decl
  integer a, b, t;
enddecl
begin
  read(a, b);
  for (; b != 0; ) {
    t = a % b;
    a = b;
    b = t;
  }
  write(a);
end
```

Values are 32-bit integers and wrap around. There are arrays, `if` (with braces, or with `then` and `endif`), `for`, `break`, comparisons, `+ - * / %` and `++ -- += -=`. A bad array index or a division by zero stops the program.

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

- `tests/random_programs.py` writes random programs, with nested loops, conditions, arrays and `break`, and works out in Python what each must print.
- `make test` compiles them and runs the assembly in the simulator that the web page uses ([`web/mips.js`](web/mips.js)).
- `make test-mips` assembles the same programs with GCC and runs them in QEMU, so the result does not depend on my simulator. GitHub does this on every push, and also runs the 2025 version on the same programs for comparison.

## Run it

You need a C compiler, Make, Flex, Bison 3.8 or newer, Python 3 and Node 20 or newer. On Ubuntu: `sudo apt install build-essential flex bison`. On a Mac, `brew install bison` and add `BISON=$(brew --prefix bison)/bin/bison` to each `make` command.

```bash
git clone https://github.com/Sushan-Adhikari/Compiler-for-Custom-Language.git
cd Compiler-for-Custom-Language
make
./build/sil examples/gcd.sil > gcd.s      # MIPS assembly
./build/sil --tree examples/gcd.sil       # the syntax tree
make test                                 # 1,000 random programs in the simulator
make serve                                # the web page on http://localhost:8016 (needs Emscripten)
```

To run the assembly for real, on Ubuntu:

```bash
sudo apt install gcc-mips-linux-gnu qemu-user
mips-linux-gnu-gcc -static -no-pie gcd.s -o gcd && echo 1071 462 | qemu-mips ./gcd   # prints 21
make test-mips
```

## Where things are

`src/sil.l` splits the text into words, `src/sil.y` builds the tree, `src/ast.c` checks names and prints the tree, and `src/codegen.c` writes the assembly.

## Limits

There are no functions, strings or other types. The code is simple and not optimised: every value goes through memory. One very long loop or `if` body could be out of reach of a MIPS branch, in which case the assembler reports an error.
