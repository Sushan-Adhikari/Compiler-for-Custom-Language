import { GAIN, linearScan, shiftReduce } from './method.js';

const $ = (id) => document.getElementById(id), esc = (s) => s.replace(/&/g, '&amp;').replace(/</g, '&lt;');

function parse() {
  try {
    const { steps } = shiftReduce($('formula').value);
    $('moves').innerHTML = steps.map((s) => `<tr><td>${s.stack.map(esc).join(' ') || '(empty)'}</td><td>${s.rest.map(esc).join(' ')}</td><td>${esc(s.action)}</td></tr>`).join('');
    $('formula-says').textContent = '';
  } catch (e) { $('formula-says').textContent = `${e.message}.`; }
}
$('formula').oninput = parse; parse();

const VALUES = [['n', 0, 9], ['a', 1, 4], ['b', 2, 5], ['t1', 4, 7], ['sum', 5, 10], ['t2', 7, 9]].map(([name, from, to]) => ({ name, from, to }));
function lives() {
  const k = +$('many').value, where = linearScan(VALUES, k), out = VALUES.filter((v) => where.get(v.name) === null).map((v) => v.name), y = (t) => 34 + t * 28;
  $('lives').innerHTML = Array.from({ length: 11 }, (_, i) => `<path class="grid" d="M34 ${y(i)}H436"/><text x="16" y="${y(i) + 5}">${i || ''}</text>`).join('') + VALUES.map((v, i) => {
    const w = where.get(v.name), x = 42 + i * 66;
    return `<rect class="${w === null ? 'out' : `r${w}`}" x="${x}" y="${y(v.from)}" width="56" height="${y(v.to) - y(v.from)}" rx="3"/><text x="${x + 28}" y="${y(v.from) + 20}">${v.name}</text><text x="${x + 28}" y="${y(v.from) + 40}">${w === null ? 'stack' : `$t${w}`}</text>`;
  }).join('') + '<text x="16" y="20">step</text>'.replace('x="16"', 'class="left" x="0"');
  $('many-out').value = k;
  $('lives-say').textContent = out.length ? `${out.join(', ').replace(/, ([^,]*)$/, ' and $1')} ${out.length > 1 ? 'go' : 'goes'} to the stack.` : `Six values fit into ${new Set(where.values()).size} registers.`;
}
$('many').oninput = lives; lives();

function frames() {
  const n = +$('deep').value; $('deep-out').value = n;
  $('frames').innerHTML = `<div><span>main part</span><span>24 bytes</span></div>` + Array.from({ length: n }, (_, i) => `<div><span>factorial(${n - i})</span><span>${n - i > 1 ? `${n - i} × ?` : 'returns 1'}</span></div>`).join('');
  const ways = Array.from({ length: n }, (_, i) => i + 1), result = ways.reduce((a, b) => a * b, 1);
  $('deep-says').textContent = `At the deepest point there are ${n} ${n > 1 ? 'frames' : 'frame'}, ${32 * n} bytes. On the way back they multiply: ${ways.join(' × ')} = ${result}.`;
}
$('deep').oninput = frames; frames();

$('gain').innerHTML = GAIN.map(([name, , plain, better]) => `<tr><td>${name}</td><td>${plain.toLocaleString('en-GB')}</td><td>${better.toLocaleString('en-GB')}</td><td>${Math.round(100 - 100 * better / plain)}%</td></tr>`).join('');
