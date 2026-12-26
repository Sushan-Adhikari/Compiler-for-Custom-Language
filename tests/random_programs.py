"""Writes random SIL programs with the output each one must print, worked out here without the compiler."""
import json
import pathlib
import random
import shutil
import subprocess
import sys

OUT = pathlib.Path("build/random")
SCALARS, ARRAYS, LOOPS = ["a", "b", "main", "printf"], {"x": 5, "add": 8}, ["i", "j", "k"]
BUDGET = 4000  # statements and calls a program may run


class Stop(Exception):
    """The program divides by zero or uses an index outside an array."""


class Break(Exception):
    pass


class Return(Exception):
    pass


class TooLong(Exception):
    """Throw this program away and write another."""


class Memory:
    """Globals, and on top of them the parameters and locals of the function that is running."""

    def __init__(self, inputs):
        self.globals = dict.fromkeys(SCALARS + LOOPS, 0) | {k: [0] * s for k, s in ARRAYS.items()}
        self.locals, self.input, self.out, self.steps, self.depth = {}, list(inputs), [], 0, 0

    def __getitem__(self, name):
        return self.locals[name] if name in self.locals else self.globals[name]

    def __setitem__(self, name, value):
        (self.locals if name in self.locals else self.globals)[name] = value

    def tick(self):
        self.steps += 1
        if self.steps > BUDGET:
            raise TooLong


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
LEVEL = {"||": -1, "&&": 0, "==": 1, "!=": 1, "<": 2, ">": 2, "<=": 2, ">=": 2, "+": 3, "-": 3, "*": 4, "/": 4, "%": 4}


class Program:
    def __init__(self, rng):
        self.rng, self.functions = rng, []
        for n in range(rng.randint(0, 3)):
            self.functions.append(self.function(f"f{n}" if n else "main"))
        self.targets, self.loops, self.current = SCALARS, LOOPS, None
        self.names = SCALARS + LOOPS
        self.body = self.block(3, [])

    def function(self, name):
        """Its first parameter counts down to 0, so recursion ends. Some names hide globals on purpose."""
        params, own = ["n"] + self.rng.sample(["a", "c", "i"], self.rng.randint(0, 3)), ["p", "q", "b"]
        f = {"name": name, "params": params, "own": own}
        self.targets, self.loops, self.current = [*params[1:], "b", "printf"], ["p", "q"], f
        self.names = list(dict.fromkeys(params + own + SCALARS))
        self.current = None  # the case that ends the recursion must not call the function again
        text, _, value = self.expression(2)
        self.current = f
        f["start"], f["first"] = [f"if (n <= 0) {{ return {text}; }}"], value
        f["body"] = self.block(2, [])
        return f

    def call(self, depth):
        choices = self.functions + ([self.current] * 2 if self.current else [])
        f = self.rng.choice(choices)
        args = [("n - 1", 3, lambda m: wrap(m["n"] - 1))] if f is self.current else []
        if not args:
            text, level, g = self.expression(depth)
            args = [(f"{text} % 4" if level >= 4 else f"({text}) % 4", 4, lambda m: (lambda v: v - 4 * divide(v, 4))(g(m)))]
        args += [self.expression(depth) for _ in f["params"][1:]]

        def value(m):
            values = [a[2](m) for a in args]
            m.tick()
            before, m.locals = m.locals, dict(zip(f["params"], values)) | dict.fromkeys(f["own"], 0)
            m.depth += 1
            try:
                if m["n"] <= 0:
                    return f["first"](m)
                run(f["body"], m, m.out)
                return 0
            except Return as r:
                return r.args[0]
            finally:
                m.locals = before
                m.depth -= 1
        return f"{f['name']}({', '.join(a[0] for a in args)})", 9, value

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
            return text, 9, lambda m: (lambda box, key: box[key])(*f(m))
        if kind < 0.55:
            if kind < 0.5 and (self.functions or self.current):
                return self.call(depth - 1)
            (lt, ll, lf), (rt, rl, rf) = self.expression(depth - 1), self.expression(depth - 1)
            op = r.choice(["&&", "||", "!"])
            if op == "!":
                return f"!{lt}" if ll > 5 else f"!({lt})", 5, lambda m: int(not lf(m))
            left, right = lt if ll >= LEVEL[op] else f"({lt})", rt if rl > LEVEL[op] else f"({rt})"
            return f"{left} {op} {right}", LEVEL[op], (lambda m: int(bool(lf(m)) and bool(rf(m)))) if op == "&&" else (lambda m: int(bool(lf(m)) or bool(rf(m))))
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
            f = lambda m: (lambda v: (v - size * divide(v, size) + size) % size)(g(m))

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
        if depth and kind < 0.2 and len(loops) < len(self.loops):
            v, n = self.loops[len(loops)], r.randint(1, 5)
            body = self.block(depth - 1, loops + [v])
            if r.random() < 0.3:  # counts down, and may stop early
                more, level, f = self.expression(2)
                more = more if level >= 0 else f"({more})"

                def countdown(m, out):
                    m[v] = n
                    while m[v] > 0 and f(m):
                        m.tick()
                        m[v] = wrap(m[v] - 1)
                        try:
                            run(body, m, out)
                        except Break:
                            break
                return [f"{v} = {n};", f"while ({v} > 0 && {more}) {{", f"  {v}--;", *indent(body), "}"], countdown
            step = r.choice([f"{v}++", f"{v} += 1", f"{v} = {v} + 1"])

            def loop(m, out):
                m[v] = 0
                while m[v] < n:
                    m.tick()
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
        if self.current and kind < 0.5:
            text, _, f = self.expression(3)

            def leave_function(m, out):
                raise Return(f(m))
            return [f"return {text};"], leave_function
        if kind < 0.5:
            name = r.choice(self.targets)

            def read(m, out):
                m[name] = m.input.pop(0) if m.input else m[name]
            return [f"read({name});"], read
        if kind < 0.7:
            parts = [self.expression(4) for _ in range(r.choice([1, 1, 2]))]

            def write(m, out):
                for _, _, f in parts:
                    out.append(f(m))
            return [f"write({', '.join(p[0] for p in parts)});"], write
        if kind < 0.75 and self.functions:
            text, _, f = self.call(2)
            return [f"{text};"], lambda m, out: f(m)
        text, _, f = self.expression(4)
        if r.random() < 0.4:
            target, place = self.element(2)
        else:
            name = r.choice(self.targets)
            target, place = name, lambda m: (m, name)
        op = r.choice(["=", "=", "+=", "-="])

        def assign(m, out):
            value = f(m)
            box, key = place(m)
            box[key] = {"=": value, "+=": wrap(box[key] + value), "-=": wrap(box[key] - value)}[op]
        return [f"{target} {op} {text};"], assign


def indent(body):
    return ["  " + line for lines, _ in body for line in lines]


def source_of(p):
    declared = ", ".join(SCALARS + LOOPS + [f"{k}[{s}]" for k, s in ARRAYS.items()])
    lines = ["decl", f"  integer {declared};", "enddecl"]
    for f in p.functions:
        lines += [f"integer {f['name']}({', '.join('integer ' + x for x in f['params'])}) {{", f"  decl integer {', '.join(f['own'])}; enddecl", "  begin"]
        lines += ["  " + line for line in [*("  " + x for x in f["start"]), *indent(f["body"])]] + ["  end", "}"]
    return "\n".join([*lines, "begin", *indent(p.body), "end", ""])


def run(body, m, out):
    for _, action in body:
        m.tick()
        action(m, out)


def main():
    count = int(sys.argv[1])
    shutil.rmtree(OUT, ignore_errors=True)
    OUT.mkdir(parents=True)
    rng, cases = random.Random(2025), []
    while len(cases) < count:
        p, n, stopped = Program(rng), len(cases), False
        inputs = [rng.randint(-100, 100) for _ in range(200)]
        memory = Memory(inputs)
        try:
            run(p.body, memory, memory.out)
        except Stop:
            stopped = True
        except TooLong:
            continue
        source = OUT / f"{n}.sil"
        source.write_text(source_of(p))
        for level in ("O0", "O1"):
            done = subprocess.run(["build/sil", f"-{level}", source], capture_output=True, text=True)
            if done.returncode:
                sys.exit(f"{source} did not compile: {done.stderr}")
            (OUT / f"{n}.{level}.s").write_text(done.stdout)
        cases.append({"name": str(n), "input": inputs, "output": memory.out, "stopped": stopped})
    (OUT / "cases.json").write_text(json.dumps(cases))
    print(f"{count} programs written, {sum(c['stopped'] for c in cases)} of which must stop with an error, {sum(len(c['output']) for c in cases)} numbers to check")


main()
