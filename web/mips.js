// Runs the MIPS32 assembly that the compiler writes. It handles those instructions only, including branch delay slots.

const REGISTERS = '$zero $at $v0 $v1 $a0 $a1 $a2 $a3 $t0 $t1 $t2 $t3 $t4 $t5 $t6 $t7 $s0 $s1 $s2 $s3 $s4 $s5 $s6 $s7 $t8 $t9 $k0 $k1 $gp $sp $fp $ra'.split(' ');
const DATA = 0x10010000, STACK = 0x7ffffff0, HALT = -1;
export const STOPS = { 6: 'The index is outside the array', 7: 'Division by zero' };

export function assemble(text) {
  const code = [], labels = {}, variables = [];
  let address = DATA, section = '', source = 0, held = {}; // held: which register or stack place has each variable
  text.split('\n').forEach((raw, row) => {
    const line = raw.match(/^\t# (?:line (\d+)|end)/);
    if (line) { source = Number(line[1] ?? 0); if (!line[1]) held = {}; return; }
    const move = raw.match(/^\t# (hold|drop) (\w+) ?(.*)$/);
    if (move) { held = { ...held }; if (move[1] === 'hold') held[move[2]] = move[3]; else delete held[move[2]]; return; }
    const [, label, rest] = raw.match(/^(?:([$\w]+):)?\s*(.*)$/);
    if (['.bss', '.rdata', '.text'].includes(rest)) { section = rest; return; }
    if (label) labels[label] = section === '.text' ? code.length : address;
    const space = rest.match(/^\.space\t(\d+)$/);
    if (space) { variables.push({ name: label.slice(2), address, places: space[1] / 4 }); address += Number(space[1]); }
    if (section === '.rdata' && label) address += 4;
    if (section === '.text' && rest && !rest.startsWith('.')) {
      const [op, args = ''] = rest.split('\t');
      code.push({ op, args: args ? args.split(',') : [], row, source, held });
    }
  });
  return { code, labels, variables };
}

export class Machine {
  constructor(program, input = []) {
    Object.assign(this, program);
    this.input = [...input]; this.output = []; this.steps = 0; this.stopped = null;
    this.r = Object.fromEntries(REGISTERS.map(x => [x, 0]));
    this.r.$sp = STACK; this.r.$ra = HALT; this.hi = this.lo = 0;
    this.memory = new Map(); this.pc = this.labels.main; this.next = this.pc + 1;
  }
  value(x) {
    if (x in this.r) return this.r[x];
    const half = x.match(/^%(hi|lo)\((.+)\)$/);
    if (!half) { const n = Number(x); if (Number.isNaN(n)) throw new Error(`cannot read ${x}`); return n; }
    const [name, plus = 0] = half[2].split('+'), a = this.labels[name] + Number(plus), low = (a << 16) >> 16;
    if (Number.isNaN(a)) throw new Error(`no such name ${half[2]}`);
    return half[1] === 'lo' ? low : (a - low) >>> 16;
  }
  place(x) { const [, offset, base] = x.match(/^(.+)\((\$\w+)\)$/); return (this.value(offset) + this.r[base]) >>> 0; }
  load(a) { if (a % 4) throw new Error('unaligned address'); return this.memory.get(a) ?? 0; }

  /** Runs one instruction. Returns false once the program has stopped. */
  step() {
    if (this.stopped) return false;
    const { op, args: [a, b, c] } = this.code[this.pc], v = x => this.value(x), set = n => { if (a !== '$zero') this.r[a] = n | 0; };
    let jump = null;
    switch (op) {
      case 'nop': break;
      case 'li': case 'move': set(v(b)); break;
      case 'lui': set(v(b) << 16); break;
      case 'ori': set(v(b) | v(c)); break;
      case 'xor': case 'xori': set(v(b) ^ v(c)); break;
      case 'addu': case 'addiu': set(v(b) + v(c)); break;
      case 'subu': set(v(b) - v(c)); break;
      case 'mul': set(Math.imul(v(b), v(c))); break;
      case 'div': this.lo = (v(b) / v(c)) | 0; this.hi = (v(b) % v(c)) | 0; break;
      case 'mflo': set(this.lo); break;
      case 'mfhi': set(this.hi); break;
      case 'sll': set(v(b) << v(c)); break;
      case 'slt': case 'slti': set(v(b) < v(c)); break;
      case 'sltu': case 'sltiu': set(v(b) >>> 0 < v(c) >>> 0); break;
      case 'lw': set(this.load(this.place(b))); break;
      case 'sw': { const to = this.place(b); this.load(to); this.memory.set(to, v(a)); break; }
      case 'teq': if (v(a) === v(b)) { this.stopped = STOPS[c]; return false; } break;
      case 'b': jump = this.labels[a]; break;
      case 'beq': if (v(a) === v(b)) jump = this.labels[c]; break;
      case 'bne': if (v(a) !== v(b)) jump = this.labels[c]; break;
      case 'bltz': if (v(a) < 0) jump = this.labels[b]; break;
      case 'blez': if (v(a) <= 0) jump = this.labels[b]; break;
      case 'bgtz': if (v(a) > 0) jump = this.labels[b]; break;
      case 'bgez': if (v(a) >= 0) jump = this.labels[b]; break;
      case 'jr': jump = v(a); break;
      case 'jal':
        if (a in this.labels) {
          if (STACK - this.r.$sp > 1 << 20) { this.stopped = 'Too many calls inside each other'; return false; }
          jump = this.labels[a]; this.r.$ra = this.pc + 2;
          break;
        }
        if (a === 'printf') this.output.push(this.r.$a1);
        else if (a === 'scanf') {
          if (!this.input.length) { this.stopped = 'The program is waiting for another number'; return false; }
          this.memory.set(this.r.$a1 >>> 0, this.input.shift() | 0);
        } else throw new Error(`unknown function ${a}`);
        // a real call may leave anything in these
        for (const x of REGISTERS) if (/^\$([vat]\w)$/.test(x)) this.r[x] = 0x5eadbeef;
        break;
      default: throw new Error(`unknown instruction ${op}`);
    }
    this.steps++;
    this.pc = this.next;
    this.next = jump ?? this.pc + 1;
    if (this.pc === HALT) this.stopped = 'Finished';
    return !this.stopped;
  }
  /** Where a variable is right now: its value, and the register or stack place that has it. */
  held() {
    const { held } = this.code[this.pc] ?? { held: {} };
    return Object.entries(held).map(([name, at]) => ({ name, at, value: at in this.r ? this.r[at] : this.memory.get(this.place(at)) ?? 0 }));
  }
  run(limit = 5e6) { for (let n = 0; n < limit; n++) if (!this.step()) return this.stopped; return null; }
}
