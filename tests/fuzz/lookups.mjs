// Reads and `in` with many layouts at one site, while names appear and go on receivers and prototypes.
export default function (r) {
  const names = ['a', 'b', 'c', 'ref', 'toString', 'hasOwnProperty', '0', 'length'], name = () => r.pick(names)
  const proto = () => r.pick(['p0', 'p1', 'p2', 'C.prototype', 'D.prototype', 'null', 'Object.prototype', 'Array.prototype'])
  const owner = () => r.pick(['p0', 'p1', 'p2', 'C.prototype', 'D.prototype', 'Object.prototype', 'Object.prototype', 'o', 'o'])
  const value = () => r.any(() => 'i', () => 'undefined', () => `'s' + i`, () => `() => ${r.int(9)}`, () => '{ a: i }')
  const make = i => r.any(
    () => `{ x${i}: ${i} }`,
    () => `{ x${i}: ${i}, ${name()}: ${r.int(9)} }`,
    () => `{ ${name()}: 1, x${i}: ${i}, y: 2 }`,
    () => `new C(${i})`,
    () => `new D(${i})`,
    () => `Object.assign(Object.create(${proto()}), { x${i}: 1 })`,
    () => `Object.create(${proto()})`,
    () => `Object.freeze({ z${i}: 1, ${name()}: 3 })`,
    () => `[${i}]`,
    () => `() => ${i}`,
    () => `new Proxy({ a: ${i} }, {})`,
    () => `new Map`)
  const access = () => r.any(
    () => `o.${r.pick(['a', 'b', 'c', 'ref', 'toString', 'hasOwnProperty', 'length'])}`,
    () => `o.${r.pick(['a', 'b', 'ref'])} === undefined`,
    () => `o.hasOwnProperty?.('${name()}')`,
    () => `'${name()}' in o`,
    () => `!('${name()}' in o)`,
    () => 'k in o',
    () => 'keys[i % keys.length] in o',
    () => 'o[k]')
  const change = () => r.any(
    () => `${owner()}.${r.pick(['a', 'b', 'c', 'ref'])} = ${value()};`,
    () => `delete ${owner()}.${r.pick(['a', 'b', 'c', 'ref'])};`,
    () => `Object.defineProperty(${owner()}, '${r.pick(['a', 'b', 'ref'])}', { get() { return this === o }, configurable: true });`,
    () => `Object.defineProperty(${owner()}, '${r.pick(['a', 'b', 'ref'])}', { value: ${value()}, configurable: true, writable: ${r.chance(0.5)} });`,
    () => `Object.setPrototypeOf(${r.pick(['o', 'p0', 'p1', 'p2', 'C.prototype'])}, ${proto()});`,
    () => `o['n' + i] = i;`,
    () => `k = ${r.any(() => `'${name()}'`, () => `['a', 'b'].join('')`, () => `'re' + 'f'.repeat(i % 2)`, () => 'i % 3', () => 'S')};`,
    () => 'gc();')
  const body = () => r.any(
    () => `return ${access()}`,
    () => `return [${access()}, ${access()}]`,
    () => `let t = 0; for (const o of list) if (${access()}) t++; return t`,
    () => `if (${access()}) return ${access()}; return ${access()}`,
    () => `for (const k in o) if (!(k in p1)) return k; return ${access()}`)
  const fns = r.int(3) + 1
  return `const S = Symbol('s'), keys = ['a', 'b', 'ref', 'x1'];
let k = 'a', i = 0, o, gc = globalThis.gc ?? (() => {});
const p0 = { a: 1 }, p1 = Object.create(p0), p2 = Object.create(p1);
class C { constructor(i) { this.i = i } b() { return 1 } }
class D extends C { constructor(i) { super(i); if (i % 2) this.c = i } get ref() { return 'got' } }
const list = [${r.times(5 + r.int(8), make).join(', ')}];
const run = f => { try { return f(o, k) } catch (e) { return e.name } };
${r.times(fns, n => `const f${n} = ${r.chance(0.3) ? `(o, k) => [...(function* () { yield (() => { ${body()} })() })()]` : `(o, k) => { ${body()} }`};`).join('\n')}
for (i = 0; i < ${r.pick([60, 200, 900])}; i++) {
  o = list[i % list.length];
  ${r.times(fns, n => `const r${n} = run(f${n});`).join(' ')}
  if (i % ${r.pick([7, 13, 50])} === 0) show(i, ${r.times(fns, n => `r${n}`).join(', ')});
${r.times(1 + r.int(4), () => `  if (i % ${r.pick([11, 37, 90, 170])} === ${r.int(11)}) try { ${change()} } catch (e) { show(e.name) }`).join('\n')}
}
show(${r.times(fns, n => `list.map(x => (o = x, run(f${n})))`).join(', ')});
`
}
