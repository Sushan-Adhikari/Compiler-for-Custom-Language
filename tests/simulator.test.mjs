import assert from 'node:assert/strict';
import { execFileSync, spawnSync } from 'node:child_process';
import { readFileSync, readdirSync, writeFileSync } from 'node:fs';
import { test } from 'node:test';
import { Machine, assemble } from '../web/mips.js';

const run = (assembly, input) => { const m = new Machine(assemble(assembly), input); return { end: m.run(), output: m.output, sp: m.r.$sp }; };
const compile = source => { writeFileSync('build/t.sil', source); return spawnSync('build/sil', ['build/t.sil'], { encoding: 'utf8' }); };
const wrapBody = body => `decl\ninteger a, b, x[10];\nenddecl\nbegin\n${body}\nend\n`;

test('random programs print what they should', () => {
  const cases = JSON.parse(readFileSync('build/random/cases.json'));
  for (const c of cases) {
    const { end, output, sp } = run(readFileSync(`build/random/${c.name}.s`, 'utf8'), c.input);
    assert.deepEqual(output, c.output, `program ${c.name}`);
    if (c.stopped) assert.match(end, /outside the array|zero/, c.name);
    else { assert.equal(end, 'Finished', c.name); assert.equal(sp, 0x7ffffff0, `stack of ${c.name}`); }
  }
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

test('mistakes are reported with their line', () => {
  for (const [body, message] of [
    ['c = 1;', "line 5: 'c' is not declared"], ['x = 1;', "line 5: 'x' is an array, so it needs an index"], ['a[1] = 1;', "line 5: 'a' is not an array"],
    ['break;', 'line 5: break outside a loop'], ['a = 1\nb = 2;', 'line 6: unexpected a name'], ['a = 99999999999;', 'line 5: 99999999999 is too big for an integer'], ['a = 1 & 2;', "line 5: '&' is not part of the language"],
  ]) { const r = compile(wrapBody(body)); assert.equal(r.status, 1, body); assert.ok(r.stderr.startsWith(message), r.stderr); assert.equal(r.stdout, ''); }
});

test('examples', () => {
  const expected = { primes: [[30], [2, 3, 5, 7, 11, 13, 17, 19, 23, 29]], sort: [[5, 42, 7, 19, 3, 25], [3, 7, 19, 25, 42]], gcd: [[1071, 462], [21]], collatz: [[6], [6, 3, 10, 5, 16, 8, 4, 2, 1]] };
  assert.deepEqual(readdirSync('examples').sort(), Object.keys(expected).map(x => `${x}.sil`).sort());
  for (const [name, [input, output]] of Object.entries(expected)) assert.deepEqual(run(execFileSync('build/sil', [`examples/${name}.sil`], { encoding: 'utf8' }), input), { end: 'Finished', output, sp: 0x7ffffff0 }, name);
});
