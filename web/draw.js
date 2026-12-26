// Draws what the compiler reports about each stage. Nothing here compiles anything.

export function el(tag, cls = '', text = '', ...children) {
  const e = document.createElement(tag);
  if (cls) e.className = cls;
  if (text !== '') e.textContent = text;
  e.append(...children);
  return e;
}
const svg = (tag, attributes, text) => {
  const e = document.createElementNS('http://www.w3.org/2000/svg', tag);
  for (const [k, v] of Object.entries(attributes)) e.setAttribute(k, v);
  if (text !== undefined) e.textContent = text;
  return e;
};

/* ---- tokens ---- */

export function tokens(rows) {
  const lines = new Map();
  for (const [line, text, kind] of rows) { if (!lines.has(line)) lines.set(line, []); lines.get(line).push(el('span', `word ${kind}`, text)); }
  const kinds = [['keyword', 'keywords'], ['name', 'names'], ['number', 'numbers'], ['symbol', 'symbols']];
  const key = el('p', 'key', '', ...kinds.map(([k, many]) => el('span', '', '', el('span', `word ${k}`, rows.filter(r => r[2] === k).length), ` ${many}`)));
  return [key, el('ol', 'lines', '', ...[...lines].map(([line, words]) => { const li = el('li', '', '', el('span', 'n', line), el('span', 'words', '', ...words)); li.dataset.line = line; return li; }))];
}

/* ---- trees ---- */

/** Turns "line <tab> indented text" into nodes. */
export function readTree(rows) {
  const root = { text: '', line: 0, children: [] }, path = [root];
  for (const [line, text] of rows) {
    const depth = text.search(/\S/) / 2, node = { text: text.trim(), line: Number(line), children: [] };
    path.length = depth + 1;
    path[depth].children.push(node);
    path.push(node);
  }
  return root.children;
}
export const size = n => 1 + n.children.reduce((sum, c) => sum + size(c), 0);

/** The outermost statement, declaration or function that starts on a line, or the closest one above it. */
export function at(nodes, line, wanted) {
  let best = null;
  const look = n => {
    if (wanted(n) && n.line <= line && (!best || n.line > best.line)) best = n;
    n.children.forEach(look);
  };
  nodes.forEach(look);
  return best;
}

const HIGH = 46, GAP = 14, BIG = 45, FOLDS = new Set(['list', 'then', 'else', 'do', 'functions', 'declarations']);

/** A tree as a picture. Pressing a node folds or opens what is below it. */
export function tree(root, label) {
  const folded = new Set(), box = el('div', 'tree'), quoted = n => n.text[0] === "'";
  const words = (function any(n) { return quoted(n) || n.children.some(any); })(root); // a parse tree has its tokens in quotes
  if (size(root) > BIG) (function fold(n) { for (const c of n.children) { if ((FOLDS.has(c.text) || c.text.startsWith('function ')) && c.children.length) folded.add(c); fold(c); } })(root);
  const draw = focus => {
    const nodes = [], ends = [];
    const place = (n, depth) => {
      const empty = words && !quoted(n) && !n.children.length, text = n.text.replace(/^'(.*)'$/, '$1') + (empty ? ' (empty)' : ''), wide = text.length * 8.7 + 16;
      const kids = folded.has(n) ? [] : n.children.map(c => place(c, depth + 1));
      let x = kids.length ? (kids[0].x + kids.at(-1).x) / 2 : wide / 2;
      const least = (ends[depth] ?? 0) + wide / 2, shift = Math.max(0, least - x);
      if (shift && kids.length) (function move(list) { for (const k of list) { k.x += shift; ends[k.depth] = Math.max(ends[k.depth], k.x + k.wide / 2 + GAP); move(k.kids); } })(kids);
      x += shift;
      ends[depth] = x + wide / 2 + GAP;
      const p = { n, text, empty, wide, depth, x, kids };
      nodes.push(p);
      return p;
    };
    place(root, 0);
    const width = Math.max(...nodes.map(p => p.x + p.wide / 2)) + 2, height = (Math.max(...nodes.map(p => p.depth)) + 1) * HIGH - 12;
    const picture = svg('svg', { width, height, viewBox: `0 0 ${width} ${height}`, role: 'group', 'aria-label': label });
    const y = p => p.depth * HIGH + 15;
    for (const p of nodes) for (const k of p.kids) picture.append(svg('path', { d: `M${p.x} ${y(p) + 13}L${k.x} ${y(k) - 13}`, class: 'edge' }));
    for (const p of nodes.reverse()) {
      const opens = p.n.children.length > 0, leaf = !opens && !p.empty;
      const g = svg('g', { class: `${leaf ? 'leaf' : opens ? 'inner' : 'empty'}${folded.has(p.n) ? ' folded' : ''}`, 'data-line': p.n.line });
      g.append(svg('rect', { x: p.x - p.wide / 2 + 1, y: y(p) - 13, width: p.wide - 2, height: 26, rx: 3 }), svg('text', { x: p.x, y: y(p) + 5 }, p.text));
      if (opens) {
        const turn = () => { folded.has(p.n) ? folded.delete(p.n) : folded.add(p.n); draw(p.n); };
        g.setAttribute('tabindex', 0); g.setAttribute('role', 'button'); g.setAttribute('aria-expanded', !folded.has(p.n)); g.setAttribute('aria-label', p.text);
        g.onclick = turn;
        g.onkeydown = e => { if (e.key === 'Enter' || e.key === ' ') { e.preventDefault(); turn(); } };
      }
      picture.append(g);
      p.g = g;
    }
    box.replaceChildren(picture);
    if (focus) nodes.find(p => p.n === focus)?.g.focus({ preventScroll: true });
  };
  draw();
  return box;
}

/* ---- tables and listings ---- */

export function table(head, rows) {
  const body = el('tbody', '', '', ...rows.map(({ line, cells }) => { const tr = el('tr', '', '', ...cells.map(c => el('td', '', c))); if (line) tr.dataset.line = line; return tr; }));
  return el('div', 'wide', '', el('table', '', '', el('thead', '', '', el('tr', '', '', ...head.map(h => el('th', '', h)))), body));
}

const ROW = 25;
/** Three-address code, with every jump drawn as a line in the margin from where it leaves to where it lands. */
export function steps(rows) {
  const labels = new Map(), jumps = [];
  let part = 0;
  rows.forEach(([line, text], i) => {
    if (line === '0') part++;
    const label = text.match(/^(L\d+):$/), jump = text.match(/go to (L\d+)$/);
    if (label) labels.set(`${part} ${label[1]}`, i);
    if (jump) jumps.push([i, `${part} ${jump[1]}`]);
  });
  const lanes = [];
  const drawn = jumps.map(([from, name]) => ({ from, to: labels.get(name) })).sort((a, b) => Math.abs(a.from - a.to) - Math.abs(b.from - b.to)).map(j => {
    const top = Math.min(j.from, j.to), end = Math.max(j.from, j.to);
    let lane = lanes.findIndex(l => l.every(([a, b]) => end < a || top > b));
    if (lane < 0) lane = lanes.push([]) - 1;
    lanes[lane].push([top, end]);
    return { ...j, lane };
  });
  const width = lanes.length * 9 + 14, margin = svg('svg', { class: 'jumps', width, height: rows.length * ROW, 'aria-hidden': 'true' });
  for (const { from, to, lane } of drawn) {
    const x = width - 12 - lane * 9, a = from * ROW + ROW / 2, b = to * ROW + ROW / 2;
    margin.append(svg('path', { d: `M${width - 2} ${a}H${x}V${b}H${width - 6}`, class: to < from ? 'back' : '' }), svg('path', { d: `M${width - 6} ${b - 4}l5 4l-5 4z`, class: `tip${to < from ? ' back' : ''}` }));
  }
  let last = 0, band = false;
  const list = el('ol', 'steps', '', ...rows.map(([line, text]) => {
    if (line !== last) { band = !band; last = line; }
    const li = el('li', line === '0' ? 'part' : (/^L\d+:$/.test(text) ? 'label ' : '') + (band ? 'band' : ''), '', el('span', '', text.trim()));
    li.dataset.line = line;
    return li;
  }));
  const box = el('div', 'flow', '', margin, list);
  box.style.setProperty('--margin', `${width}px`);
  return box;
}

/** Which variable is in which register at every step. Two that are never needed at once can share one. */
export function lives(name, code, held) {
  const places = [...new Set(held.map(h => h.place))].sort((a, b) => a.startsWith('$') !== b.startsWith('$') ? (a.startsWith('$') ? -1 : 1) : a.localeCompare(b, 'en', { numeric: true }));
  const grid = el('div', 'lives');
  grid.style.gridTemplateColumns = `${Math.max(...code.map(([, t]) => t.trim().length)) + 3}ch repeat(${places.length}, minmax(3.4rem, 1fr))`;
  grid.style.gridTemplateRows = `auto repeat(${code.length * 2}, 12.5px)`;
  const put = (e, row, column) => { e.style.gridRow = row; e.style.gridColumn = column; grid.append(e); };
  put(el('b', '', name), 1, 1);
  places.forEach((p, i) => put(el('b', '', p), 1, i + 2));
  code.forEach(([line, text], i) => { const e = el('span', i % 2 ? 'code' : 'code band', text.trim()); e.dataset.line = line; put(e, `${i * 2 + 2} / span 2`, '1 / -1'); });
  for (const h of held) {
    // needed from the second half of the step that sets it to the first half of the last step that reads it
    const from = h.from < 0 ? 0 : h.from * 2 + 1, to = Math.min(code.length * 2, Math.max(from + 1, h.to * 2 + 1));
    const e = el('span', /^t\d+$/.test(h.name) ? 'life' : 'life named', h.name);
    e.title = `${h.name} is in ${h.place}`;
    put(e, `${from + 2} / ${to + 2}`, places.indexOf(h.place) + 2);
  }
  return el('div', 'wide', '', grid);
}

/** The assembly, with the row of every instruction so that the machine can point at it. */
export function assembly(text, program) {
  const rows = new Map(program.code.map((c, i) => [c.row, { ...c, i }]));
  let band = false, last = -1;
  return el('ol', 'mips', '', ...text.split('\n').flatMap((raw, row) => {
    const c = rows.get(row);
    if (!c) return /^(main|f_\w+|\$[LE]\d+):/.test(raw) ? [el('li', 'label', raw)] : [];
    if (c.source !== last) { band = !band; last = c.source; }
    const li = el('li', band ? 'band' : '', '', el('span', 'n', c.i), el('span', '', c.op), el('span', '', c.args.join(', ')));
    li.dataset.i = c.i; li.dataset.line = c.source;
    return [li];
  }));
}
