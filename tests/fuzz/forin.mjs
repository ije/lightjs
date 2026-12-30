// for-in over many layouts with changes during the loop, except those that each engine handles in its own way, and strict comparisons of mixed values with its key.
export default function (r) {
  const name = () => r.pick(['a', 'b', 'c', 'd', 'x1', 'long', '7', '#h', 'é', 'hidden', 'hasOwnProperty'])
  const text = () => JSON.stringify(name())
  const make = i => r.any(
    () => `{ ${r.times(r.int(6), n => `${r.pick(['a', 'b', 'c', 'd', 'x'])}${r.int(12)}: ${n}`).join(', ')} }`,
    () => `{ ${r.times(1 + r.int(5), n => `${text()}: ${n}`).join(', ')} }`,
    () => `Object.assign({}, ...Array.from({ length: ${r.pick([5, 12, 40, 90])} }, (_, j) => ({ ['k' + j]: j })))`,
    () => `Object.assign(Object.create({ e: 1, p${i}: 2 }), { b: 1, z${i}: 1 })`,
    () => `{ a: 1, [S]: 2, c${i}: 3 }`,
    () => `{ get a() { return ${i} }, b: 1 }`,
    () => `new C(${i})`,
    () => `Object.freeze({ a: 1, b${i}: 2 })`,
    () => `[${i}, , 2]`, () => `'ab'`, () => 'null', () => `Object.assign(() => 1, { a: 1, b: 2 })`,
    () => `new Proxy({ a: 1, b: 2 }, {})`)
  const key = () => r.any(text, text, () => 'k', () => 'last', () => `'n' + n`)
  // V8 still visits a deleted key that a prototype has.
  const gone = () => { const k = key(); return k === '"hasOwnProperty"' ? '"hidden"' : k }
  // The engines differ in which changes a loop with keys of prototypes notices.
  const roots = r.chance(0.3)
  const change = () => roots ? r.pick(['o = list[(i + 1) % list.length];', 'gc();']) : r.any(
    () => `delete o[${gone()}];`, () => `delete o[${gone()}];`, () => `o[${key()}] = n;`,
    () => `{ const q = ${gone()}, v = o[q]; delete o[q]; o[q] = v; }`,
    () => `Object.defineProperty(o, ${key()}, { value: n, enumerable: true, configurable: true, writable: true });`,
    () => `Object.setPrototypeOf(o, { up: 1 });`,
    () => `Object.preventExtensions(o);`,
    () => `Object.setPrototypeOf(o, null);`,
    () => `Object.prototype.hasOwnProperty = q => 'own' + q;`,
    () => `Object.defineProperty(Object.prototype, 'hasOwnProperty', { get() { return () => this === o }, configurable: true });`,
    () => `delete Object.prototype.hasOwnProperty;`,
    () => `for (let j = 0; j < ${r.pick([3, 20, 70])}; j++) o['m' + j] = j;`,
    () => `o = list[(i + 1) % list.length];`, () => 'gc();')
  const root = () => r.pick(['Object.prototype.up = 1;', 'delete Object.prototype.up;', `Object.defineProperty(Object.prototype, 'up', { value: 2, enumerable: ${r.chance(0.5)}, configurable: true, writable: true });`])
  const value = () => r.pick(['o', 'k', 'last', 'n', 'undefined', 'null', 'true', '1', 'NaN', '5n', 'BigInt(n)', 'S', 'list', 'C', 'parseInt', '"a"', "'' + k", 'list[0]'])
  const body = () => r.any(
    () => `if (n === ${r.int(4)} && i % ${r.pick([1, 3, 17])} === 0) { ${change()} }`,
    () => `if (n === ${r.int(4)} && i % ${r.pick([1, 3, 17])} === 0) { ${change()} ${change()} }`,
    () => `if (${value()} ${r.pick(['===', '!=='])} ${value()}) out.push(${r.int(9)});`,
    () => `out.push(${value()} ${r.pick(['===', '!=='])} ${value()});`,
    () => `if (Object.prototype.hasOwnProperty.call(o, k)) out.push(o[k]);`,
    () => `if (o.hasOwnProperty(k)) out.push(typeof o[k]);`,
    () => `out.push(o.hasOwnProperty(k), o[k]);`,
    () => `out.push(${r.pick(['o', 'list[0]', 'list[(i + n) % list.length]', 'null'])}.hasOwnProperty(${r.pick(['k', 'last', "'a'", 'n'])}));`,
    () => `try { out.push(o.hasOwnProperty(k)) } catch (e) { out.push(e.name) }`,
    () => `out.push(o[last], k in o);`,
    () => `if (n === 3) ${r.pick(['break', 'continue'])};`,
    () => `for (const j in list[${r.int(4)}]) if (j === k) out.push('same');`)
  const loop = () => `let n = 0, last = 'a'; const out = []; for (const k in o) { if (n > 200) break; out.push(k); ${r.times(1 + r.int(3), body).join(' ')} last = k; n++ } return out`
  const fns = 1 + r.int(3)
  return `const S = Symbol('s'), gc = globalThis.gc ?? (() => {});
const own = { value: Object.prototype.hasOwnProperty, configurable: true, writable: true };
class C { constructor(i) { this.i = i; if (i % 2) this.c = i } m() {} }
let i = 0;
const makers = [${r.times(4 + r.int(9), i => `() => (${make(i)})`).join(', ')}];
let list = makers.map(f => f());
const run = f => { Object.defineProperty(Object.prototype, 'hasOwnProperty', own); try { return f(list[i % list.length]) } catch (e) { return e.name } };
${r.times(fns, n => `const f${n} = ${r.chance(0.25) ? `o => { const it = (function* () { ${loop().replace('last = k;', 'last = k; yield n;')} })(); let s; do s = it.next(); while (!s.done); return s.value }` : `o => { ${loop()} }`};`).join('\n')}
for (i = 0; i < ${r.pick([60, 200, 600])}; i++) {
  if (i % ${r.pick([5, 23, 61])} === 0) list = makers.map(f => f());
  Object.defineProperty(Object.prototype, 'hasOwnProperty', own);
  ${roots ? `if (i % ${r.pick([7, 40, 90])} === 5) { ${root()} }` : ''}
  ${r.times(fns, n => `const r${n} = run(f${n});`).join(' ')}
  if (i % ${r.pick([3, 7, 13])} === 0) show(i, ${r.times(fns, n => `r${n}`).join(', ')});
}
`
}
