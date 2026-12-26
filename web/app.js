import createSil from './sil.js';
import { Machine, assemble } from './mips.js';
import { el, tokens, readTree, at, tree, table, steps, lives, assembly } from './draw.js';

const $ = id => document.getElementById(id);
const INPUT = { start: '4', primes: '50', sort: '5 42 7 19 3 25', gcd: '1071 462', collatz: '27', factorial: '6', queens: '6' };
const REPO = 'https://github.com/Sushan-Adhikari/Compiler-for-Custom-Language/blob/main/src/';
let result = null, program = null, machine = null, before = {}, turn = 0, stage = 'tokens', whole = false, cursor = 1;

/** Runs the C compiler once, in a fresh WebAssembly instance, the way the command line does. */
async function sil(source, ...options) {
  const out = [], err = [];
  const m = await createSil({ print: x => out.push(x), printErr: x => err.push(x) });
  m.FS.writeFile('/program.sil', source);
  const code = m.callMain([...options, '/program.sil']);
  return { ok: code === 0, out, err };
}
/** "@name" starts a section; the rows below it are separated by tabs. */
function sections(lines) {
  const all = {};
  let now = null;
  for (const line of lines) { if (line[0] === '@') now = all[line.slice(1)] = []; else now?.push(line); }
  for (const k in all) if (k !== 'assembly') all[k] = all[k].map(l => l.split('\t'));
  return all;
}
/** Splits rows that belong to several functions: [["fact", rows], ["main part", rows]]. */
function parts(rows) {
  const all = [];
  for (const r of rows) { if (r[0] === '0') all.push([r[1].replace(/:$/, ''), []]); else { if (!all.length) all.push(['main part', []]); all.at(-1)[1].push(r); } }
  return all;
}
const count = rows => rows.filter(([line, text]) => line !== '0' && !/^L\d+:$/.test(text)).length;
const numbers = () => ($('input').value.match(/-?\d+/g) ?? []).map(Number);

/* ---- the stages ---- */

const STATEMENT = /^(=|[+-]=|read|write|if|loop|break|return|call \w+|integer .+|function .+)$/;
function treeView(rows, wanted, label) {
  const nodes = readTree(rows), box = el('label', 'whole', '', Object.assign(el('input'), { type: 'checkbox', checked: whole, onchange: e => { whole = e.target.checked; show(); } }), ' Show the whole program');
  const one = !whole && at(nodes, cursor, wanted), root = whole || !one ? (nodes.length === 1 ? nodes[0] : { text: 'program', line: 0, children: nodes }) : one;
  return [el('p', 'which', '', el('span', '', whole || !one ? 'The whole program.' : `Line ${one.line}. Click another line of your program to see its tree.`), box), tree(root, label)];
}

const STAGES = {
  tokens: {
    name: 'Tokens', file: 'sil.l',
    text: 'The scanner reads the program character by character and groups the characters into words, called tokens. Spaces and comments are dropped here. Flex builds the scanner from a list of patterns.',
    draw: r => tokens(r.words),
  },
  parse: {
    name: 'Parse tree', file: 'sil.y',
    text: 'The parser checks that the tokens form a program. Each box is a grammar rule and the boxes under it are what the rule matched, so the tokens are along the bottom. Bison builds it from the bottom up: it waits until the last tokens complete a rule, then replaces them with that rule. In 7 - 2 * 3, the rule for * completes first.',
    draw: r => treeView(r.parse, n => ['statement', 'declaration', 'function'].includes(n.text), 'Parse tree'),
  },
  ast: {
    name: 'Syntax tree', file: 'ast.c',
    text: 'The abstract syntax tree (AST) keeps only what matters. Brackets, semicolons and the names of the rules are gone, because the shape of the tree already says what belongs to what. An operator is above the two values it needs.',
    draw: r => treeView(r.tree, n => STATEMENT.test(n.text), 'Syntax tree'),
  },
  names: {
    name: 'Symbol table', file: 'ast.c',
    text: 'The compiler looks up every name: is it declared, is it an array or a number, does the function take that many values? A name inside a function hides the same name outside. Then it can decide where each variable is kept.',
    draw: r => {
      const place = Object.fromEntries(r.registers.map(([, owner, name, where]) => [`${owner} ${name}`, where]));
      const used = new Set(r.program.variables.map(v => v.name));
      const rows = r.names.map(([line, name, kind, scope]) => ({ line, cells: [name, kind, scope, kind === 'function' ? `label f_${name}`
        : (scope === 'the whole program' || (scope === 'the main part only' && used.has(name)) ? used.has(name) && 'memory' : place[`${scope === 'the main part only' ? 'main part' : scope} ${name}`]) || 'nowhere, it was optimised away', line] }));
      return [rows.length ? table(['Name', 'What it is', 'Known in', 'Kept in', 'Line'], rows) : el('p', '', 'This program has no names.')];
    },
  },
  steps: {
    name: 'Three-address code', file: 'ir.c',
    text: 'The tree becomes a flat list of small steps, each with one operation and at most three addresses: two inputs and a result. Results in between get names such as t1. Loops and conditions turn into jumps, drawn on the left. A purple line goes back up, so it is a loop.',
    draw: r => [el('p', 'which', `${count(r.steps)} steps.`), steps(r.steps)],
  },
  better: {
    name: 'Optimised', file: 'optimise.c',
    text: 'Three passes repeat until nothing changes. The first works out what is already known and reuses earlier results, the second removes results nobody needs, and the third removes jumps and code that is never reached. The program must still do exactly the same.',
    draw: r => {
      if (!$('optimise').checked) return [el('p', 'which', 'The optimiser is off. Tick Optimise above your program to turn it on.'), steps(r.better)];
      const out = [el('p', 'which', `${count(r.steps)} steps became ${count(r.better)}.`), steps(r.better)], saved = measure(r);
      if (saved) out.splice(1, 0, el('p', 'which', saved));
      if (r.notes.length) out.push(el('h2', '', 'What changed'), table(['Line', 'Step', 'Why'], r.notes.map(([line, step, why]) => ({ line, cells: [line, step, why] }))));
      return out;
    },
  },
  registers: {
    name: 'Registers', file: 'mips.c',
    text: 'The steps use as many names as they like, but the machine has a fixed set of registers. A bar shows how long a value is needed. Values whose bars do not overlap can share a register. This method is called linear scan. Values needed after a function call go in $s registers, which calls leave alone. If the registers run out, the value needed for longest goes to the stack.',
    draw: r => parts(r.better).map(([name, code]) => {
      const held = r.registers.filter(x => x[1] === name).map(([, , n, place, from, to]) => ({ name: n, place, from: Number(from), to: Number(to) }));
      return held.length ? lives(name === 'main part' ? 'Main part' : name, code, held) : el('p', 'which', `${name} needs no registers for its values.`);
    }),
  },
  mips: {
    name: 'MIPS', file: 'mips.c',
    text: 'Each step becomes a few MIPS instructions, shown here with the same shading for the same line of your program. The instruction after a branch always runs, so there is a nop there. Press Next instruction to go through them. The same file also runs on real MIPS Linux.',
    draw: r => [assembly(r.assembly.join('\n'), r.program)],
  },
};

/** Runs the same program and input with and without the optimiser. */
function measure(r) {
  const ran = [r.plain, r.assembly.join('\n')].map(text => { const m = new Machine(assemble(text), numbers()); m.run(4e5); return m; });
  if (ran.some(m => m.stopped !== 'Finished') || !ran[0].steps) return '';
  return `With your input, the machine runs ${ran[1].steps.toLocaleString()} instructions instead of ${ran[0].steps.toLocaleString()}, ${Math.round(100 - 100 * ran[1].steps / ran[0].steps)}% fewer.`;
}

function show(next = stage) {
  const moved = next !== stage;
  stage = next;
  for (const b of $('stages').querySelectorAll('button')) b.setAttribute('aria-current', b.dataset.stage === stage ? 'step' : 'false');
  const s = STAGES[stage], all = Object.keys(STAGES), after = all[all.indexOf(stage) + 1];
  const link = Object.assign(el('a', '', `Read ${s.file}`), { href: REPO + s.file });
  $('about').replaceChildren(el('p', '', s.text), el('p', 'more', '', ...(after ? [Object.assign(el('button', '', `Next: ${STAGES[after].name.replace(/^[A-Z](?=[a-z])/, c => c.toLowerCase())}`), { onclick: () => show(after) })] : []), link));
  if (result) $('view').replaceChildren(...s.draw(result));
  $('view').classList.toggle('stale', !program);
  if (moved) $('view').scrollTop = $('view').scrollLeft = 0;
  point();
}
$('stages').append(...Object.entries(STAGES).map(([key, s], i) => { const b = el('button', '', '', el('span', '', i + 1), s.name); b.dataset.stage = key; b.onclick = () => show(key); return el('li', '', '', b); }));

/* ---- compiling ---- */

async function compile() {
  const mine = ++turn, source = $('source').value, level = $('optimise').checked ? '-O1' : '-O0';
  const [full, plain] = await Promise.all([sil(source, level, '--stages'), sil(source, '-O0')]);
  if (mine !== turn) return; // something newer was typed meanwhile
  const bad = Number(full.err[0]?.match(/^line (\d+)/)?.[1]);
  $('problem').textContent = full.err[0]?.replace(/^line/, 'Line') ?? '';
  drawNumbers(bad);
  if (full.ok) { result = { ...sections(full.out), plain: plain.out.join('\n') }; program = result.program = assemble(result.assembly.join('\n')); }
  else program = null;
  restart();
  show();
}
function drawNumbers(bad) {
  $('numbers').replaceChildren(...$('source').value.split('\n').flatMap((_, i) => [el('span', i + 1 === bad ? 'bad' : '', i + 1), '\n']));
  $('numbers').scrollTop = $('source').scrollTop;
}

/* ---- running ---- */

function restart() {
  machine = program && new Machine(program, numbers());
  before = {};
  draw();
}
const hex = n => `0x${(n >>> 0).toString(16)}`;
function list(where, now) {
  where.replaceChildren(...Object.entries(now).flatMap(([n, [value, place]]) => {
    const dd = el('dd', before[n] !== undefined && before[n] !== value && value !== 'left over' ? 'new' : '', value);
    if (value === 'left over') dd.title = 'A call may leave anything in this register';
    if (place) dd.append(el('small', '', ` in ${place}`));
    return [el('dt', '', n), dd];
  }));
}
function draw() {
  const going = machine && !machine.stopped;
  for (const b of ['run', 'line', 'step']) $(b).disabled = !going;
  $('restart').disabled = !machine;
  $('state').textContent = !machine ? 'Fix the program to run it.' : machine.stopped ? `${machine.stopped} after ${machine.steps.toLocaleString()} instructions.` : machine.steps ? `${machine.steps.toLocaleString()} instructions so far.` : 'Ready.';
  $('output').textContent = machine?.output.join(' ') ?? '';
  const variables = {}, registers = {};
  if (machine) {
    for (const v of machine.variables) variables[v.name] = [Array.from({ length: Math.min(v.places, 60) }, (_, i) => machine.memory.get(v.address + 4 * i) ?? 0).join(' ') + (v.places > 60 ? ' …' : ''), 'memory'];
    if (going) for (const v of machine.held()) variables[v.name] = [String(v.value), v.at.startsWith('$') ? v.at : 'the stack'];
    const used = new Set(machine.code.flatMap(c => c.args.flatMap(a => a.match(/\$[a-z]\w/g) ?? [])));
    for (const r of Object.keys(machine.r)) if (used.has(r) && r !== '$zero') registers[r] = [r === '$sp' || r === '$ra' || (machine.r[r] >>> 16) === 0x5ead ? (machine.r[r] === 0x5eadbeef ? 'left over' : hex(machine.r[r])) : String(machine.r[r])];
  }
  list($('variables'), variables);
  list($('registers'), registers);
  before = Object.fromEntries([...Object.entries(variables), ...Object.entries(registers)].map(([n, [v]]) => [n, v]));
  point();
}
/** Marks the line and the instruction that come next. */
function point(line) {
  const c = machine && !machine.stopped && machine.steps ? machine.code[machine.pc] : null, box = $('view');
  box.querySelector('.now')?.classList.remove('now');
  const li = machine && !machine.stopped && stage === 'mips' && box.querySelector(`[data-i="${machine.pc}"]`);
  if (li) {
    li.classList.add('now');
    const top = li.getBoundingClientRect().top - box.getBoundingClientRect().top;
    if (machine.steps && (top < 40 || top > box.clientHeight - 60)) box.scrollTop += top - box.clientHeight / 3;
  }
  const mark = line || c?.source;
  $('band').hidden = !mark;
  if (mark) $('band').style.top = `calc(.6rem + ${mark - 1} * 1.6em - ${$('source').scrollTop}px)`;
}

$('run').onclick = () => {
  const end = machine.run(3e6);
  draw();
  if (!end) $('state').textContent = 'Still running after 3 million more instructions. Press Run to continue, or check that every loop ends.';
};
$('step').onclick = () => { if (stage !== 'mips') show('mips'); machine.step(); draw(); };
$('line').onclick = () => {
  if (stage !== 'mips') show('mips');
  const line = machine.code[machine.pc].source;
  for (let n = 0; n < 3e6 && machine.step() && machine.code[machine.pc].source === line; n++);
  draw();
};
$('restart').onclick = restart;
$('input').oninput = () => { restart(); if (stage === 'better') show(); };
$('optimise').onchange = compile;

/* ---- the editor ---- */

let timer;
$('source').oninput = () => { drawNumbers(); clearTimeout(timer); timer = setTimeout(compile, 200); };
$('source').onscroll = () => { $('numbers').scrollTop = $('source').scrollTop; point(); };
const moved = () => {
  const line = $('source').value.slice(0, $('source').selectionStart).split('\n').length;
  if (line === cursor) return;
  cursor = line;
  if (program && !whole && (stage === 'parse' || stage === 'ast')) show();
};
$('source').onclick = $('source').onkeyup = moved;
$('view').onpointerover = e => point(Number(e.target.closest('[data-line]')?.dataset.line));
$('view').onpointerleave = () => point();
$('example').onchange = async () => {
  const name = $('example').value;
  $('source').value = await (await fetch(`examples/${name}.sil`)).text();
  $('input').value = INPUT[name]; $('source').scrollTop = 0;
  // start the trees at the first statement that calculates something
  cursor = $('source').value.split('\n').findIndex(l => /[-+*/%].*;/.test(l) && !l.startsWith('//')) + 1 || 1;
  await compile();
};
$('example').onchange();
