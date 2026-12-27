// Two methods of the compiler, written again in small, so that how.html can show them step by step.

const LEVEL = { '||': 1, '&&': 2, '<': 4, '>': 4, '+': 5, '-': 5, '*': 6, '/': 6, '%': 6 };

/** Reads a formula from left to right with a stack, as a Bison parser does. Returns every step, and the tree. */
export function shiftReduce(text) {
  const rest = text.match(/\d+|[a-z]\w*|\|\||&&|[-+*/%<>()]/gi) ?? [], stack = [], steps = [];
  if (rest.join('') !== text.replace(/\s/g, '')) throw new Error('Use numbers, names, brackets and + - * / % < > && ||');
  const show = (action) => steps.push({ stack: stack.map((s) => s.tree ? 'expr' : s.word), rest: [...rest], action });
  show('Start');
  while (true) {
    const [c, b, a] = [stack.at(-1), stack.at(-2), stack.at(-3)], next = rest[0];
    if (c && !c.tree && /^\w+$/.test(c.word)) { stack.splice(-1, 1, { tree: c.word }); show(`${c.word} is an expr`); continue; }
    if (a?.word === '(' && b?.tree && c?.word === ')') { stack.splice(-3, 3, { tree: b.tree }); show('The brackets are done'); continue; }
    if (a?.tree && LEVEL[b?.word] && c?.tree && !(LEVEL[next] > LEVEL[b.word])) {
      stack.splice(-3, 3, { tree: [b.word, a.tree, c.tree] });
      show(`expr ${b.word} expr becomes one expr${LEVEL[next] ? (LEVEL[next] === LEVEL[b.word] ? ', from left to right' : `, because ${b.word} binds tighter than ${next}`) : ''}`); continue;
    }
    if (next === undefined) break;
    const wait = a?.tree && LEVEL[b?.word] && c?.tree && LEVEL[next] > LEVEL[b.word];
    stack.push({ word: rest.shift() });
    show(wait ? `${next} binds tighter than ${b.word}, so ${b.word} has to wait` : `Take ${next}`);
  }
  if (stack.length !== 1 || !stack[0].tree) throw new Error('This is not a complete formula');
  return { steps, tree: stack[0].tree };
}

/** Gives each value a register for as long as it is needed. If none is left, the one needed for longest goes to the stack. */
export function linearScan(values, registers) {
  const holder = Array(registers).fill(null), where = new Map();
  for (const v of [...values].sort((a, b) => a.from - b.from)) {
    holder.forEach((h, i) => { if (h && h.to <= v.from) holder[i] = null; });
    let place = holder.indexOf(null);
    if (place < 0) {
      const longest = [...holder, v].reduce((a, b) => (b.to > a.to ? b : a));
      if (longest !== v) place = holder.indexOf(longest);
      where.set(longest.name, null);
    }
    if (place >= 0) { holder[place] = v; where.set(v.name, place); }
  }
  return where;
}

/** Instructions that the simulator runs for each example, plain and optimised, with the inputs that the compiler page starts with. */
export const GAIN = [['First look', 'start', 103, 57], ['Primes', 'primes', 2450, 1241], ['Sorting', 'sort', 977, 488], ['Common divisor', 'gcd', 92, 54], ['Halve or triple', 'collatz', 3050, 1940], ['Factorial', 'factorial', 137, 127], ['Queens', 'queens', 65946, 59067]];
