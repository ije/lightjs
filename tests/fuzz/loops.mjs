// Hot loops over short lists: patterns, swaps, for-of, Math, arguments and nested
// loops. Then the lists, the callees or the built-ins change.
const numbers = ['1', '2.5', '-0', '0', 'NaN', '7', '-3', '1e10', '2147483647', '-Infinity']
const others = ['undefined', '"s"', 'null', 'true', '{q: 3}', '[4]']

// Small functions with loops that a hot loop calls: early returns, nested loops, numbers
// that swap places or turn into other values, and passes that suddenly take long.
function helpers(r) {
  const names = ['f0', 'f1', 'f2', 'f3'].slice(0, 2 + r.int(3))
  const number = () => r.pick(numbers)
  // Texts may not double their length in each pass.
  const small = () => r.pick(['i', 'i', 'n', 'l[i]', 'l.length', 'o.k', number(), number()])
  const atom = () => r.any(small, () => r.pick(['a', 'b', 'c', 's']))
  const expression = () => r.any(atom, atom, () => `${atom()} + ${small()}`, () => `${atom()} ${r.pick(['-', '*', '|', '&', '%'])} ${atom()}`, () => `(${atom()} ${r.pick(['<', '===', '>='])} ${atom()} ? ${atom()} : ${atom()})`)
  const test = () => `${atom()} ${r.pick(['<', '>', '===', '!==', '=='])} ${atom()}`
  const helper = k => {
    const call = () => k ? r.any(() => `f${r.int(k)}(l, ${atom()}, o)`, () => `f${r.int(k)}(l, i)`, () => `o.sum(${atom()})`, () => 'o.size', () => 'new C(i).k') : atom()
    const step = d => r.any(
      () => `s += ${small()};`, () => `s += ${small()} * ${atom()};`, () => `s = mix(s, ${expression()});`,
      () => `${r.pick(['a', 'b', 'c'])} = ${expression()};`,
      () => `{ const t = a; a = b; b = t; }`, () => `{ const t = a; a = b; b = c; c = t; }`, () => `{ const t = a; a = b; b = t + 1; c = a; }`,
      () => `[a, b] = [b, a];`, () => `if (${test()}) return ${expression()};`, () => `if (${test()}) return ${expression()};`,
      () => `if (${test()}) ${r.pick(['break', 'continue'])};`, () => `if (${test()}) { ${step(0)} } else { ${step(0)} }`,
      () => `if (i === ${r.pick([3, 40])}) ${r.pick(['a', 'b', 's'])} = ${r.pick(others)};`, () => `s = mix(s, ${call()});`, () => `s = mix(s, ${call()});`,
      () => `l[i] = ${expression()};`, () => `o.k = ${expression()};`, () => `G += ${r.pick(['1', 'i'])};`,
      () => d ? loop(d - 1) : 'b = b + 1;')
    let depth = 0
    const loop = d => {
      const body = r.times(1 + r.int(3), () => step(d)).join(' '), v = 'v' + depth++
      return r.any(
        () => `for (let i = 0; i < ${r.pick(['l.length', 'l.length', 'n', '3', 'l.length - 1'])}; i++) { ${body} }`,
        () => `for (let i = l.length; i-- > 0;) { ${body} }`,
        () => `{ let i = 0, ${v} = ${r.pick(['n', '4'])}; while (${v} > 0 && i < 300) { ${v}--; i++; ${body.replaceAll('continue', 'break')} } }`,
        () => `{ let i = 0; do { ${body} } while (++i < ${r.pick(['n', '3', 'l.length'])} && i < 300); }`,
        () => `for (let i = 0, j = 9; i < j; i++, j--) { ${body} }`)
    }
    const code = `let s = ${r.pick(['0', '0', '0', '""', '1.5', 'undefined'])}, a = ${number()}, b = ${number()}, c = ${r.pick([number(), number(), 'n', 'undefined'])}, i = 1; ${loop(1)} ${r.chance(0.3) ? loop(0) : ''} return ${r.pick(['s', 's', 'mix(s, a)', '[s, a, b, c]', 's - b'])};`
    return r.any(() => `function f${k}(l, n = 2, o = p) { ${code} }`, () => `function f${k}(l, n, o) { o = o || p; ${code} }`, () => `const f${k} = (l, n, o = p) => { ${code} };`)
  }
  const list = n => `[${r.times(n, number).join(', ')}]`
  const use = () => r.any(() => `${r.pick(names)}(${r.pick(['q', 'q', 'w'])}, ${r.pick(['i & 3', '2', '4', 'i % 9'])}, p)`, () => `${r.pick(names)}(q, 3)`, () => 'p.sum(i & 3)', () => 'new C(i & 3).k', () => 'p.size', () => `[1, 2].reduce((h, v) => { for (let i = 0; i < v; i++) h += i; return h }, 0)`)
  const change = () => r.any(
    () => `q = Array.from({length: ${r.pick([30, 200])}}, (_, i) => i);`, () => `q = ${list(r.int(5))};`, () => `q = [1, , 3];`, () => `w = [${r.times(3, () => r.pick(others)).join(', ')}];`,
    () => `q.push(${r.pick(others)});`, () => `p = {__proto__: P, k: ${r.pick(others)}};`, () => `p = {__proto__: P, z: 1, k: 2};`, () => `P.sum = () => 'other';`,
    () => 'q = null;', () => 'w = new Float64Array([1, NaN, -0, 5]);', () => 'G = "text";', () => 'Object.defineProperty(P, "size", {get() { return 5 }});', () => 'P.sum = function () { return this.sum2(3) };')
  return `let G = 0;
const mix = (s, v) => typeof v === 'number' && typeof s === 'number' ? (s + v) % 1000003 : String(s).length + 1;
const P = {sum(n) { let s = 0; for (let i = 0; i < n; i++) s += this.k; return s }, sum2(n) { let s = 0, i = 0; while (i < n) s += i++; return s }, get size() { let i = 0; for (const x of [1, 2]) i += x; for (let j = 0; j < 3; j++) i += j; return i }};
class C { constructor(n) { this.k = 0; for (let i = 0; i < n; i++) this.k += i } }
let p = {__proto__: P, k: 2}, q = ${list(1 + r.int(5))}, w = ${list(4)};
${names.map((_, k) => helper(k)).join('\n')}
function run(m) {
let h = 0, x = 1, y = 2, z = ${r.pick(['3', 'NaN', '"z"'])};
for (let i = 0; i < m; i++) {
h = mix(h, ${use()});
${r.pick(['', '', 'const t = x; x = y; y = z; z = t;', `if (i % 3) h = mix(h, ${use()});`, `x = ${use()};`, `y = h; ${r.chance(0.5) ? 'x = y;' : ''}`])}
}
return [h, x, y, z];
}
const go = m => { try { show(run(m)) } catch (e) { show(e.name) } show(p, q, w, G) };
go(${r.pick([700, 3000])});
go(${r.pick([20, 1500])});
${r.times(1 + r.int(3), () => `${change()}\ngo(${r.pick([5, 60, 1500])});`).join('\n')}
`
}

export default function (r) {
  if (r.chance(0.5)) return helpers(r)
  const number = () => r.pick(numbers)
  const value = () => r.chance(0.85) ? number() : r.pick(others)
  const list = () => `[${r.times(r.int(5), () => r.chance(0.1) ? '' : value()).join(', ')}]`
  const plain = () => `[${r.times(1 + r.int(4), number).join(', ')}]`
  const atom = () => r.pick(['i', 's', 'x', 'y', 'p.length', 'p[0]', 'p[1]', number()])
  const math = () => `Math.${r.pick(['max', 'min'])}(${atom()}, ${atom()})`
  const one = () => `Math.${r.pick(['sqrt', 'floor', 'ceil', 'abs', 'trunc', 'round', 'sign'])}(${atom()})`
  const pass = () => r.times(r.int(5), atom).join(', ')
  const statement = d => r.any(
    () => `[x, y] = p;`,
    () => `[x, y] = [y, x];`,
    () => `[p[0], p[1]] = [p[1], p[0]];`,
    () => `{ const [a, , b = ${atom()}] = p; s = mix(s, a); x = b }`,
    () => `{ const [a, ...b] = p; s = mix(s, b.length); y = a }`,
    () => `for (const v of p) s = mix(s, v);`,
    () => `for (const v of p) { if (v === x) ${r.pick(['break', 'continue'])}; s = mix(s, v) }`,
    () => `for (const [a, b] of q) { s = mix(s, a); x = b }`,
    () => `for (const v of p) { ${r.pick(['if (p.length < 20 && i % 7 === 0) p.push(v)', 'if (i % 50 === 9) p.pop()', 'if (i % 50 === 8) p.shift()', 'if (i === 200) p.length = 0', 'if (i === 200) delete p[0]', 'if (i === 200) p = [3, 4]', 'if (i === 200) Object.freeze(p)', 'if (i === 200) p[9] = 1', 'p[0] = i'])}; s = mix(s, v) }`,
    () => `for (const a of q) { for (const v of a) { if (v === ${atom()}) ${r.pick(['break', 'continue', 'return s'])}; s = mix(s, v) } }`,
    () => `for (const v of p) ${d ? `{ ${statement(d - 1)} }` : `s += v;`}`,
    () => `for (let j = 0; j < p.length; j++) s = mix(s, p[j]);`,
    () => `for (let j = 0; j < p.length; j++) s += p[j];`,
    () => `for (let j = 0; j < ${1 + r.int(4)}; j++) ${d ? statement(d - 1) : `s += i * j;`}`,
    () => `s = mix(s, ${math()});`,
    () => `x = ${one()};`,
    () => `for (let j = 0, a = 0, b = ${value()}; j < ${r.pick([3, 40])}; j++) { const c = a * 0.5 + ${atom()}; a = ${r.pick(['b', 'c'])}; b = ${r.pick(['c', '1.5', atom()])}; if (j % 3 === 0) s = mix(s, a) }`,
    () => `x = Math.imul(${atom()}, ${atom()});`,
    () => `s = mix(s, ${r.pick(['all', 'first', 'rest', 'few', 'pick'])}(${pass()}));`,
    () => `s = mix(s, f(${pass()}));`)
  const change = () => r.any(
    () => `p = ${list()};`,
    () => `p = ${list()};`,
    () => `p.push(${value()});`,
    () => `p = 'text';`,
    () => `q = [[1], [2, 3, 4], ${list()}];`,
    () => `f = ${r.pick(['all', 'first', 'rest', 'few', 'pick'])};`,
    () => `x = ${value()};`,
    () => `p.length = 0;`,
    () => `delete p[0];`,
    () => `p[p.length + 3] = 1;`,
    () => `Object.freeze(p);`,
    () => `p = new ${r.pick(['Set', 'Float64Array', 'Uint8Array'])}(${plain()});`,
    () => `Math.max = (a, b) => a + b;`,
    () => `Object.prototype[1] = 5;`,
    () => `Array.prototype[Symbol.iterator] = function* () { yield 4; yield this.length };`,
    () => `{ const proto = Object.getPrototypeOf([][Symbol.iterator]()), next = proto.next; proto.next = function () { count++; return next.call(this) } }`)
  const body = r.times(1 + r.int(4), () => statement(1)).join('\n')
  return `let count = 0;
const mix = (s, v) => typeof v === 'number' ? (s + v) % 1000003 : s + 1;
function all() { let s = 0; for (let i = 0; i < arguments.length; i++) s = mix(s, arguments[i]); return s }
function first() { return arguments.length + arguments[0] }
function rest(a, ...b) { let s = b.length; for (const v of b) s = mix(s, v); return s }
function few(a, b = 2, c) { return c === undefined ? b : a }
function pick() { return arguments[arguments[0]] }
let p = ${plain()}, q = [[1, 2], [3, 4]], f = ${r.pick(['all', 'first', 'rest', 'few', 'pick'])}, x = 1, y = 2;
function run(n) {
let s = 0;
for (let i = 0; i < n; i++) {
${body}
}
return s;
}
const go = n => { try { show(run(n)) } catch (e) { show(e.name) } show(x, y, p, count) };
go(${r.pick([300, 3000])});
go(${r.pick([20, 3000])});
${r.times(1 + r.int(3), () => `${change()}\ngo(${r.pick([5, 3000])});`).join('\n')}
`
}
