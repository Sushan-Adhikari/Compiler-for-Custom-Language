import assert from 'node:assert/strict';
import { execFileSync, spawnSync } from 'node:child_process';
import { readFileSync, readdirSync, writeFileSync } from 'node:fs';
import { test } from 'node:test';
import { GAIN, linearScan, shiftReduce } from '../web/method.js';
import { Machine, assemble } from '../web/mips.js';

const run = (assembly, input) => { const m = new Machine(assemble(assembly), input); return { end: m.run(), output: m.output, sp: m.r.$sp, steps: m.steps }; };
const compile = (source, ...options) => { writeFileSync('build/t.sil', source); return spawnSync('build/sil', [...options, 'build/t.sil'], { encoding: 'utf8' }); };
const wrapWith = (functions, body) => `decl\ninteger a, b, x[10];\nenddecl\n${functions}\nbegin\n${body}\nend\n`;
const wrapBody = body => `decl\ninteger a, b, x[10];\nenddecl\nbegin\n${body}\nend\n`;

test('random programs print what they should, with and without the optimiser', () => {
  const total = { O0: 0, O1: 0 };
  for (const c of JSON.parse(readFileSync('build/random/cases.json'))) for (const level of ['O0', 'O1']) {
    const { end, output, sp, steps } = run(readFileSync(`build/random/${c.name}.${level}.s`, 'utf8'), c.input);
    assert.deepEqual(output, c.output, `program ${c.name} ${level}`);
    if (c.stopped) assert.match(end, /outside the array|zero/, c.name);
    else { assert.equal(end, 'Finished', c.name); assert.equal(sp, 0x7ffffff0, `stack of ${c.name}`); }
    total[level] += steps;
  }
  console.log(`instructions run: ${total.O0} plain, ${total.O1} optimised (${Math.round(100 - 100 * total.O1 / total.O0)}% fewer)`);
});

test('what the 2025 version got wrong', () => {
  for (const [body, expected] of [
    ['a = 1 + 2 * 3; write(a);', [7]],
    ['write(10 - (4 - 1));', [7]],
    ['x[0] = 5; write(x[0], x[5]);', [5, 0]],
    ['write(-1 + 3, 17 % 5);', [2, 2]],
    ['if (1 == 1) { write(1); write(2); }', [1, 2]],
    ['for (a = 0; a < 2; a++) { write(a); write(a * 10); }', [0, 0, 1, 10]],
  ]) assert.deepEqual(run(compile(wrapBody(body)).stdout).output, expected, body);
});

test('functions, scope and short circuits', () => {
  const change = 'integer f(integer n) { begin a = a + n; return a; end }';
  for (const [functions, body, expected] of [
    ['integer fact(integer n) { begin if (n < 2) { return 1; } return n * fact(n - 1); end }', 'write(fact(10), fact(13));', [3628800, 1932053504]],
    ['integer fib(integer n) { begin if (n < 2) { return n; } return fib(n - 1) + fib(n - 2); end }', 'write(fib(15));', [610]],
    [change, 'a = 1; write(a + f(5) + a);', [13]], // left to right: 1 + 6 + 6
    [change, 'x[f(1)] += 5; write(a, x[1]);', [1, 5]], // the index is worked out once
    [change, 'if (1 == 2 && f(1) || 0) { write(9); } write(a, 3 || f(1), !0, !7, a);', [0, 1, 1, 0, 0]],
    ['integer g(integer a) { decl integer b; enddecl begin b = a * 2; a = 0; return b; end }', 'a = 3; b = 4; write(g(a), a, b);', [6, 3, 4]],
    ['integer nothing() { begin a = 7; end }', 'nothing(); write(a, nothing());', [7, 0]],
    ['integer sum(integer p, integer q, integer r, integer s) { begin return p - q * r + s; end }', 'write(sum(sum(1, 2, 3, 4), 5, a, 7));', [6]],
    ['integer f(integer n, integer m) { begin if (n > 0) { return 1; } return m; end }', 'write(f(1, 5), f(0, 5));', [1, 5]], // both parameters need a register at once
    ['', 'a = 5; while (a > 0) { a--; if (a == 2) { break; } } write(a);', [2]],
  ]) for (const level of ['-O1', '-O0']) assert.deepEqual(run(compile(wrapWith(functions, body), level).stdout).output, expected, `${body} ${level}`);
});

test('mistakes are reported with their line', () => {
  for (const [body, message] of [
    ['c = 1;', "line 5: 'c' is not declared"], ['x = 1;', "line 5: 'x' is an array, so it needs an index"], ['a[1] = 1;', "line 5: 'a' is not an array"],
    ['break;', 'line 5: break outside a loop'], ['a = 1\nb = 2;', 'line 6: unexpected a name'], ['a = 99999999999;', 'line 5: 99999999999 is too big for an integer'], ['a = 1 & 2;', "line 5: '&' is not part of the language"], ['return 1;', 'line 5: return outside a function'], ['a = f(1);', "line 5: there is no function called 'f'"],
  ]) { const r = compile(wrapBody(body)); assert.equal(r.status, 1, body); assert.ok(r.stderr.startsWith(message), r.stderr); assert.equal(r.stdout, ''); }
});

test('examples', () => {
  const expected = { primes: [[30], [2, 3, 5, 7, 11, 13, 17, 19, 23, 29]], sort: [[5, 42, 7, 19, 3, 25], [3, 7, 19, 25, 42]], gcd: [[1071, 462], [21]], collatz: [[6], [6, 3, 10, 5, 16, 8, 4, 2, 1]], factorial: [[5], [120]], start: [[3], [24, 16, 8]], queens: [[6], [4]] };
  assert.deepEqual(readdirSync('examples').sort(), Object.keys(expected).map(x => `${x}.sil`).sort());
  for (const [name, [input, output]] of Object.entries(expected)) {
    const r = run(execFileSync('build/sil', [`examples/${name}.sil`], { encoding: 'utf8' }), input), plain = run(execFileSync('build/sil', ['-O0', `examples/${name}.sil`], { encoding: 'utf8' }), input);
    assert.deepEqual([r.end, r.output, plain.output], ['Finished', output, output], name);
    console.log(`${name}: ${plain.steps} instructions plain, ${r.steps} optimised`);
  }
});

test('the parse tree and the syntax tree have the right shape', () => {
  const show = option => { writeFileSync('build/t.sil', 'decl integer a; enddecl begin a = 7 - 2 * 3; end'); return execFileSync('build/sil', [option, 'build/t.sil'], { encoding: 'utf8' }).split('\n').map(l => l.split('\t')[1]); };
  const parse = show('--parse'), words = parse.filter(l => l?.includes("'")).map(l => l.trim().slice(1, -1));
  assert.equal(words.join(' '), 'decl integer a ; enddecl begin a = 7 - 2 * 3 ; end'); // the leaves are the program
  const depth = word => parse.find(l => l.trim() === `'${word}'`).search(/\S/);
  assert.ok(depth('*') > depth('-'), '* is matched first, so it is lower down');
  assert.deepEqual(show('--tree').slice(1, -1), ['=', '  a', '  -', '    7', '    *', '      2', '      3']);
});

/* ---- the methods on how.html ---- */
test('the parser on the page builds the same tree as JavaScript would', () => {
  const value = t => (Array.isArray(t) ? { '+': (a, b) => a + b, '-': (a, b) => a - b, '*': (a, b) => a * b, '<': (a, b) => +(a < b) }[t[0]](value(t[1]), value(t[2])) : Number(t));
  for (const f of ['7 - 2 * 3', '1 + 2 * 3 - 4', '(1 + 2) * 3', '9 - 3 - 2', '2 * (3 + 4) < 5 * 3', '8']) assert.equal(value(shiftReduce(f).tree), Number(eval(f)), f);
  for (const f of ['1 +', '(2', '3 4', '', '5 $ 2']) assert.throws(() => shiftReduce(f), f);
});
test('the registers on the page never hold two values at once', () => {
  let seed = 3; const random = n => (seed = (seed * 48271) % 2147483647) % n;
  for (let i = 0; i < 500; i++) {
    const values = Array.from({ length: 2 + random(8) }, (_, k) => { const from = random(12); return { name: `v${k}`, from, to: from + 1 + random(8) }; }), k = 1 + random(5), where = linearScan(values, k);
    for (const a of values) for (const b of values) if (a !== b && where.get(a.name) !== null && where.get(a.name) === where.get(b.name)) assert.ok(a.to <= b.from || b.to <= a.from);
    const alive = Math.max(...values.map(v => values.filter(w => w.from <= v.from && w.to > v.from).length));
    if (alive <= k) assert.ok([...where.values()].every(p => p !== null), 'nothing goes to the stack without need');
  }
});
test('the numbers of instructions on the page are right', () => {
  const input = { start: [4], primes: [50], sort: [5, 42, 7, 19, 3, 25], gcd: [1071, 462], collatz: [27], factorial: [6], queens: [6] };
  for (const [name, file, plain, better] of GAIN) assert.deepEqual([['-O0'], []].map(o => run(spawnSync('build/sil', [...o, `examples/${file}.sil`], { encoding: 'utf8' }).stdout, input[file]).steps), [plain, better], name);
});
