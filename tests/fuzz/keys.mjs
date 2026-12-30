// Stores and reads with string keys made at run time, while receivers and prototypes get
// setters, read-only properties, other layouts and new names.
export default function (r) {
  const names = ['a', 'b', 'c', 'field7', '__key$x', 'late1', 'late2', 'toString', '0', '12', '01', 'length'], name = () => r.pick(names)
  const proto = () => r.pick(['p0', 'p1', 'C.prototype', 'D.prototype', 'null', 'Object.prototype'])
  const owner = () => r.pick(['p0', 'p1', 'C.prototype', 'D.prototype', 'Object.prototype', 'o', 'o', 'o'])
  // The same name at one address, at a new one, as a rope, as a part of a text and as compiled text.
  const key = () => r.any(() => 'made[i % made.length]', () => 'made[i % 3]', () => `made[${r.int(names.length)}]`, () => 'k', () => 'k',
    () => `'${name()}'`, () => `make('${name()}')`, () => `'fie' + 'ld'.concat(i % 9)`, () => `('__key$' + 'xyz'[i % 3])`, () => 'i % 4', () => 'S')
  const value = () => r.any(() => 'i', () => 'i + 0.5', () => '`v${i}`', () => '{ a: i }', () => 'undefined', () => 'p0', () => '() => i')
  const start = i => r.any(
    () => '{}',
    () => `{ x${i}: ${i}, a: 1, b: 2 }`,
    () => '{ a: 1, b: 2, c: 3, field7: 4 }',
    () => `new C(${i})`,
    () => `new D(${i})`,
    () => `Object.create(${proto()})`,
    () => `Object.assign(Object.create(${proto()}), { a: 1, x${i}: 2 })`,
    () => `Object.${r.pick(['freeze', 'seal', 'preventExtensions'])}({ a: 1, ${r.pick(['b', 'field7'])}: ${i} })`,
    () => `Object.fromEntries(Array.from({ length: ${r.pick([5, 9, 40, 80])} }, (_, i) => ['f' + i, i]))`,
    () => `Object.defineProperty({ a: 1 }, make('${name()}'), { value: 5, configurable: true, writable: ${r.chance(0.5)} })`,
    () => `new Proxy({ a: 1 }, ${r.any(() => '{}', () => '{ set(t, k, v) { log.push(String(k)); t[k] = v; return true } }', () => '{ set: () => false }')})`,
    () => `[${i}]`,
    () => `() => ${i}`,
    () => `${i}`,
    () => `'text'`)
  const store = () => r.any(() => `o[${key()}] = ${value()};`, () => `o[${key()}] = ${value()};`, () => `o[${key()}] += 1;`,
    () => `const t = {}; for (const n of ${r.pick(['made', 'other'])}) t[n] = o[n]; show(typeof t, Object.keys(t).join());`,
    () => `const t = ${r.pick(['{}', 'new C(1)', 'Object.create(p1)'])}; for (const n in o) t[n] = o[n]; return Object.keys(t).join()`)
  const read = () => r.any(() => `o[${key()}]`, () => `typeof o[${key()}]`, () => `Object.hasOwn(o, ${key()})`, () => `Object.keys(o).join()`)
  const change = () => r.any(
    () => `delete ${owner()}[${key()}];`,
    () => `Object.defineProperty(${owner()}, make('${name()}'), { set(v) { log.push(typeof v) }, get() { return this === o }, configurable: true });`,
    () => `Object.defineProperty(${owner()}, make('${name()}'), { value: i, configurable: true, writable: ${r.chance(0.3)} });`,
    () => `Object.setPrototypeOf(${r.pick(['o', 'p1', 'C.prototype'])}, ${proto()});`,
    () => `Object.${r.pick(['freeze', 'seal', 'preventExtensions'])}(${r.pick(['o', 'o', 'p1'])});`,
    () => `made[i % made.length] = make('${name()}');`,
    () => `k = ${key()};`,
    () => `k = ''; for (const c of '${name()}') k += c;`,
    () => `(0, eval)("({ late1: 1, late${r.int(4)}: 2, new" + i + ": 3 })");`,
    () => 'gc();')
  const fns = 1 + r.int(3), strict = () => r.chance(0.3) ? `'use strict'; ` : ''
  return `const S = Symbol('s'), log = [], make = t => (t + '!').slice(0, -1), gc = globalThis.gc ?? (() => {});
const made = [${r.times(3 + r.int(6), () => `make('${name()}')`).join(', ')}], other = ['a', 'b', 'c', 'field7'];
let k = made[0], i = 0, o;
const p0 = { a: 1 }, p1 = Object.create(p0);
class C { constructor(i) { this.nodeType = i; this.parent = null; this.first = null; this.next = null } }
class D extends C { constructor(i) { super(i); this.c = i; this.d = 1; this.e = 2; this.f = 3; this.g = 4; this.h = 5; if (i % 2) this.field7 = i } }
const starts = [${r.times(3 + r.int(7), n => `() => (${start(n)})`).join(', ')}], list = starts.map(f => f());
const run = f => { try { return f(o, k) } catch (e) { return e.name } };
const text = v => typeof v === 'object' && v ? 'object' : typeof v === 'function' ? 'function' : String(v);
${r.times(fns, n => `const f${n} = (o, k) => { ${strict()}${r.times(1 + r.int(2), () => `{ ${store()} }`).join(' ')} return ${read()} };`).join('\n')}
for (i = 0; i < ${r.pick([60, 200, 900])}; i++) {
  const at = i % list.length;
  ${r.chance(0.5) ? `if (i % ${r.pick([3, 20])} === 0) list[at] = starts[at]();` : ''}
  o = list[at];
  ${r.times(fns, n => `const r${n} = run(f${n});`).join(' ')}
  if (i % ${r.pick([7, 13, 50])} === 0) show(i, ${r.times(fns, n => `text(r${n})`).join(', ')});
${r.times(1 + r.int(4), () => `  if (i % ${r.pick([11, 37, 90, 170])} === ${r.int(11)}) try { ${change()} } catch (e) { show(e.name) }`).join('\n')}
}
show(log.length, log.slice(-20).join());
for (const o of list) if (Object(o) === o) show(Reflect.ownKeys(o).map(k => { const d = Object.getOwnPropertyDescriptor(o, k); return String(k) + ':' + (d ? text(d.value) + d.writable + d.enumerable + d.configurable : d) }).join());
`
}
