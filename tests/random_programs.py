"""Writes random SIL programs with the output each one must print, worked out here without the compiler."""
import json
import pathlib
import random
import shutil
import subprocess
import sys

OUT = pathlib.Path("build/random")
SCALARS, ARRAYS, LOOPS = ["a", "b", "main", "printf"], {"x": 5, "add": 8}, ["i", "j", "k"]


class Stop(Exception):
    """The program divides by zero or uses an index outside an array."""


class Break(Exception):
    pass


def wrap(n):
    return (n + 2**31) % 2**32 - 2**31


def divide(a, b):
    if b == 0:
        raise Stop
    q = abs(a) // abs(b)
    return q if (a < 0) == (b < 0) else -q


OPS = {
    "+": lambda a, b: a + b, "-": lambda a, b: a - b, "*": lambda a, b: a * b, "/": divide, "%": lambda a, b: a - b * divide(a, b),
    "<": lambda a, b: a < b, ">": lambda a, b: a > b, "<=": lambda a, b: a <= b, ">=": lambda a, b: a >= b, "==": lambda a, b: a == b, "!=": lambda a, b: a != b,
}
LEVEL = {"==": 1, "!=": 1, "<": 2, ">": 2, "<=": 2, ">=": 2, "+": 3, "-": 3, "*": 4, "/": 4, "%": 4}


class Program:
    def __init__(self, rng):
        self.rng, self.names = rng, SCALARS + LOOPS
        self.body = self.block(3, [])

    # an expression is (text, level, function of the memory)
    def expression(self, depth):
        r = self.rng
        kind = r.random()
        if depth == 0 or kind < 0.2:
            if r.random() < 0.5:
                n = r.choice([0, 1, 2, 3, 7, 40000, 65536, 2147483647, r.randrange(100)])
                return str(n), 9, lambda m: n
            name = r.choice(self.names)
            return name, 9, lambda m: m[name]
        if kind < 0.3:
            text, level, f = self.expression(depth - 1)
            return f"-{text}" if level > 5 else f"-({text})", 5, lambda m: wrap(-f(m))
        if kind < 0.45:
            text, f = self.element(depth - 1)
            return text, 9, lambda m: f(m)[0][f(m)[1]]
        op = r.choice(list(OPS))
        (lt, ll, lf), (rt, rl, rf) = self.expression(depth - 1), self.expression(depth - 1)
        if op in "/%" and r.random() < 0.99:  # rarely divide by something that may be zero
            inner, inner_level, g = rt, rl, rf
            rt, rl = f"(({inner}) == 0) + 9" if inner_level < 9 else f"(7 + ({inner} < 0))", 3 if inner_level < 9 else 9
            rf = (lambda m: (g(m) == 0) + 9) if inner_level < 9 else (lambda m: 7 + (g(m) < 0))
        # brackets only where the grammar needs them, so precedence is tested too
        left = lt if ll >= LEVEL[op] else f"({lt})"
        right = rt if rl > LEVEL[op] else f"({rt})"

        def value(m):
            a = lf(m)
            return wrap(int(OPS[op](a, rf(m))))
        return f"{left} {op} {right}", LEVEL[op], value

    def element(self, depth):
        name = self.rng.choice(list(ARRAYS))
        size = ARRAYS[name]
        text, level, f = self.expression(depth)
        if self.rng.random() < 0.99:  # mostly keep the index inside the array
            text = f"({text}) % {size}" if level < 4 else f"{text} % {size}"
            text, g = f"({text} + {size}) % {size}", f
            f = lambda m: (g(m) - size * divide(g(m), size) + size) % size

        def place(m):
            i = f(m)
            if not 0 <= i < size:
                raise Stop
            return m[name], i
        return f"{name}[{text}]", place

    def block(self, depth, loops):
        return [self.statement(depth, loops) for _ in range(self.rng.randint(1 if depth < 3 else 4, 4 if depth < 3 else 9))]

    def statement(self, depth, loops):
        r, kind = self.rng, self.rng.random()
        if depth and kind < 0.2 and len(loops) < len(LOOPS):
            v, n = LOOPS[len(loops)], r.randint(1, 5)
            body = self.block(depth - 1, loops + [v])
            step = r.choice([f"{v}++", f"{v} += 1", f"{v} = {v} + 1"])

            def loop(m, out):
                m[v] = 0
                while m[v] < n:
                    try:
                        run(body, m, out)
                    except Break:
                        break
                    m[v] = wrap(m[v] + 1)
            return [f"for ({v} = 0; {v} < {n}; {step}) {{", *indent(body), "}"], loop
        if depth and kind < 0.4:
            text, _, f = self.expression(2)
            yes, no = self.block(depth - 1, loops), self.block(depth - 1, loops) if r.random() < 0.5 else []
            words = r.random() < 0.5
            lines = [f"if ({text}) " + ("then" if words else "{"), *indent(yes)]
            if no:
                lines += ["else" if words else "} else {", *indent(no)]
            return lines + ["endif" if words else "}"], lambda m, out: run(yes if f(m) else no, m, out)
        if loops and kind < 0.45:
            def leave(m, out):
                raise Break
            return ["break;"], leave
        if kind < 0.5:
            name = r.choice(SCALARS)

            def read(m, out):
                m[name] = m["input"].pop(0) if m["input"] else m[name]
            return [f"read({name});"], read
        if kind < 0.7:
            parts = [self.expression(4) for _ in range(r.choice([1, 1, 2]))]

            def write(m, out):
                for _, _, f in parts:
                    out.append(f(m))
            return [f"write({', '.join(p[0] for p in parts)});"], write
        text, _, f = self.expression(4)
        if r.random() < 0.4:
            target, place = self.element(2)
        else:
            name = r.choice(SCALARS)
            target, place = name, lambda m: (m, name)
        op = r.choice(["=", "=", "+=", "-="])

        def assign(m, out):
            value = f(m)
            box, key = place(m)
            box[key] = {"=": value, "+=": wrap(box[key] + value), "-=": wrap(box[key] - value)}[op]
        return [f"{target} {op} {text};"], assign


def indent(body):
    return ["  " + line for lines, _ in body for line in lines]


def run(body, m, out):
    for _, action in body:
        action(m, out)


def main():
    count = int(sys.argv[1]) if len(sys.argv) > 1 else 1000
    shutil.rmtree(OUT, ignore_errors=True)
    OUT.mkdir(parents=True)
    rng, cases = random.Random(2025), []
    for n in range(count):
        p, out, stopped = Program(rng), [], False
        inputs = [rng.randint(-100, 100) for _ in range(400)]
        memory = dict.fromkeys(SCALARS + LOOPS, 0) | {k: [0] * s for k, s in ARRAYS.items()} | {"input": list(inputs)}
        try:
            run(p.body, memory, out)
        except Stop:
            stopped = True
        declared = ", ".join(SCALARS + LOOPS + [f"{k}[{s}]" for k, s in ARRAYS.items()])
        source = OUT / f"{n}.sil"
        source.write_text("\n".join(["decl", f"  integer {declared};", "enddecl", "begin", *indent(p.body), "end", ""]))
        done = subprocess.run(["build/sil", source], capture_output=True, text=True)
        if done.returncode:
            sys.exit(f"{source} did not compile: {done.stderr}")
        source.with_suffix(".s").write_text(done.stdout)
        cases.append({"name": str(n), "input": inputs, "output": out, "stopped": stopped})
    (OUT / "cases.json").write_text(json.dumps(cases))
    print(f"{count} programs written, {sum(c['stopped'] for c in cases)} of which must stop with an error, {sum(len(c['output']) for c in cases)} numbers to check")


main()
