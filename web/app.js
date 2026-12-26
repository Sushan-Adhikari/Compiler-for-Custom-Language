import createSil from './sil.js';
import { Machine, assemble } from './mips.js';

const $ = id => document.getElementById(id);
const INPUT = { primes: '50', sort: '5 42 7 19 3 25', gcd: '1071 462', collatz: '27' };
const SHOWN = ['$t0', '$t1', '$t2', '$a0', '$a1', '$sp', '$ra'];
let program = null, machine = null, before = {}, turn = 0;

/** Runs the C compiler once, in a fresh WebAssembly instance, the way the command line does. */
async function sil(source, ...options) {
  const out = [], err = [];
  const m = await createSil({ print: x => out.push(x), printErr: x => err.push(x) });
  m.FS.writeFile('/program.sil', source);
  const code = m.callMain([...options, '/program.sil']);
  return { ok: code === 0, out: out.join('\n'), err };
}

async function compile() {
  const mine = ++turn, source = $('source').value;
  const [assembly, tree] = await Promise.all([sil(source), sil(source, '--tree')]);
  if (mine !== turn) return; // something newer was typed meanwhile
  const bad = Number(assembly.err[0]?.match(/^line (\d+)/)?.[1]);
  $('problem').textContent = assembly.err[0]?.replace(/^line/, 'Line') ?? '';
  drawNumbers(bad);
  program = assembly.ok ? assemble(assembly.out) : null;
  $('tree').textContent = tree.ok ? tree.out : '';
  if (program) drawCode(assembly.out);
  $('code').style.opacity = program ? 1 : 0.35;
  restart();
}

function drawNumbers(bad) {
  $('numbers').replaceChildren(...$('source').value.split('\n').flatMap((_, i) => { const s = document.createElement('span'); s.textContent = i + 1; if (i + 1 === bad) s.className = 'bad'; return [s, '\n']; }));
  $('numbers').scrollTop = $('source').scrollTop;
}
function drawCode(text) {
  let index = 0, band = false, last = 0;
  const rows = new Map(program.code.map((c, i) => [c.row, { ...c, i }]));
  $('code').replaceChildren(...text.split('\n').flatMap((raw, row) => {
    const li = document.createElement('li'), c = rows.get(row), add = (cls, t) => { const s = document.createElement('span'); s.className = cls; s.textContent = t; li.append(s); };
    if (c) {
      if (c.source !== last) { band = !band; last = c.source; }
      add('n', index++); add('', c.op); add('', c.args.join(', '));
      li.dataset.i = c.i;
    } else if (/^(main|\$L\d+):/.test(raw)) add('label', raw);
    else return [];
    if (band) li.className = 'band';
    return [li];
  }));
}

function restart() {
  machine = program && new Machine(program, ($('input').value.match(/-?\d+/g) ?? []).map(Number));
  before = {};
  draw();
}
const words = m => Object.fromEntries([
  ...m.variables.map(v => [v.name, Array.from({ length: Math.min(v.places, 60) }, (_, i) => m.memory.get(v.address + 4 * i) ?? 0).join(' ') + (v.places > 60 ? ' …' : '')]),
  ...SHOWN.map(r => [r, r === '$sp' || r === '$ra' ? `0x${(m.r[r] >>> 0).toString(16)}` : m.r[r]]),
]);
function list(where, names, now) {
  where.replaceChildren(...names.flatMap(n => {
    const dt = document.createElement('dt'), dd = document.createElement('dd');
    dt.textContent = n; dd.textContent = now[n];
    if (n in before && before[n] !== now[n]) dd.className = 'new';
    return [dt, dd];
  }));
}
function draw() {
  document.querySelector('#code .now')?.classList.remove('now');
  const going = machine && !machine.stopped, c = going ? machine.code[machine.pc] : null;
  for (const b of ['run', 'line', 'step']) $(b).disabled = !going;
  $('restart').disabled = !machine;
  $('state').textContent = !machine ? 'Fix the program to run it.' : machine.stopped ? `${machine.stopped} after ${machine.steps.toLocaleString()} instructions.` : machine.steps ? `${machine.steps.toLocaleString()} instructions so far.` : 'Ready.';
  $('output').textContent = machine?.output.join(' ') ?? '';
  const now = machine ? words(machine) : {};
  list($('variables'), machine ? machine.variables.map(v => v.name) : [], now);
  list($('registers'), machine ? SHOWN : [], now);
  before = now;
  const li = c && $('code').querySelector(`[data-i="${machine.pc}"]`), box = document.querySelector('.listing');
  if (li) { li.classList.add('now'); if (li.offsetTop < box.scrollTop + 40 || li.offsetTop > box.scrollTop + box.clientHeight - 60) box.scrollTop = li.offsetTop - box.clientHeight / 3; }
  $('band').hidden = !c?.source;
  if (c?.source) $('band').style.top = `calc(.6rem + ${c.source - 1} * 1.6em - ${$('source').scrollTop}px)`;
}

$('run').onclick = () => {
  const end = machine.run(3e6);
  draw();
  if (!end) $('state').textContent = 'Still running after 3 million more instructions. Press Run to continue, or check that every loop ends.';
};
$('step').onclick = () => { machine.step(); draw(); };
$('line').onclick = () => {
  const line = machine.code[machine.pc].source;
  for (let n = 0; n < 3e6 && machine.step() && machine.code[machine.pc].source === line; n++);
  draw();
};
$('restart').onclick = restart;
$('input').oninput = restart;
let timer;
$('source').oninput = () => { drawNumbers(); clearTimeout(timer); timer = setTimeout(compile, 200); };
$('source').onscroll = () => { $('numbers').scrollTop = $('source').scrollTop; if (machine) { const c = machine.code[machine.pc]; if (c?.source) $('band').style.top = `calc(.6rem + ${c.source - 1} * 1.6em - ${$('source').scrollTop}px)`; } };
$('example').onchange = async () => {
  const name = $('example').value;
  $('source').value = await (await fetch(`examples/${name}.sil`)).text();
  $('input').value = INPUT[name]; $('source').scrollTop = 0;
  await compile();
};
$('example').onchange();
