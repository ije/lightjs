// Getters of prototypes, read through objects with no, some or only symbol keys, while warm code
// changes the prototypes, the getters, the closures they call and the own properties.
export default function (r) {
  const names = ['a', 'b', 'c', 'd'], name = () => r.pick(names)
  const body = () => r.any(
    () => 'o => o[S]',
    () => 'o => o[S]?.id',
    () => 'o => { const s = o[S]; if (s == null) return; return item(s)?.item.x }',
    () => 'o => item(o[S] ?? 3)?.id',
    () => `() => shared[k]`,
    () => `() => shared.${name()}`,
    () => `o => o.${name()}`,
    () => `o => o[key] ?? shared?.[k]`,
    () => 'o => Array.isArray(o) ? o.length : o[S]?.id ?? k',
    () => 'o => { count++; return count }',
    () => `() => { if (count++ > ${r.int(900)}) throw new RangeError; return 1 }`,
    () => `o => typeof o === 'object' ? ${r.int(9)} : 'other'`)
  const getter = p => r.any(
    () => `define(${p}, '${name()}', ${body()});`,
    () => `define(${p}, '${name()}', ${body()});`,
    () => `for (const k of ['a', 'b']) define(${p}, k, ${body()});`,
    () => `Object.defineProperty(${p}, '${name()}', { get() { return this[S]?.id }, configurable: true });`,
    () => `Object.defineProperty(${p}, '${name()}', { value: ${r.int(9)}, writable: true, configurable: true });`)
  const proto = () => r.pick(['p0', 'p1', 'p2', 'C.prototype', 'null', 'Object.prototype', '{ a: 5 }', 'list[0]'])
  const change = () => r.any(
    () => `Object.setPrototypeOf(o, ${proto()});`,
    () => `Object.setPrototypeOf(p${r.int(3)}, ${proto()});`,
    () => `Object.setPrototypeOf({ a: i }, ${proto()});`,
    () => `o.__proto__ = ${proto()};`,
    () => getter(`p${r.int(3)}`),
    () => getter('o'),
    () => `delete p${r.int(3)}.${name()};`,
    () => `o[S] = { id: i, item: { x: i } };`,
    () => 'o[S] = undefined;',
    () => 'delete o[S];',
    () => 'o[Symbol()] = i;',
    () => `Object.defineProperty(o, S, { get() { return { id: 'got' } }, configurable: true });`,
    () => `o.${name()} = i;`,
    () => `shared = { ${name()}: i, b: 2 };`,
    () => 'shared = null;',
    () => `key = ${r.pick(['S', '0', "'a'", "'b'", 'T'])};`,
    () => `call = o => ${r.int(9)};`,
    () => `Object.freeze(p${r.int(3)});`,
    () => `list[i % list.length] = make(i);`)
  const make = () => r.any(
    () => `Object.create(${proto()})`,
    () => `Object.create(p${r.int(3)})`,
    () => `tag(Object.create(p${r.int(3)}), i)`,
    () => `tag(Object.create(p${r.int(3)}), i)`,
    () => `tag(tag(Object.create(p0), i, T), i)`,
    () => 'new C(i)',
    () => 'new D(i)',
    () => `{ __proto__: p${r.int(3)}, ${name()}: i }`,
    () => `tag([i], i)`,
    () => `Object.setPrototypeOf([i], p${r.int(3)})`,
    () => `Object.setPrototypeOf(new Map, p0)`)
  const read = () => r.any(
    () => `t = add(t, o.${name()});`,
    () => `t = add(t, o.${name()});`,
    () => `const { ${name()}: x = 4 } = o; t = add(t, x);`,
    () => `if (o.${name()} !== undefined) t++;`,
    () => `t = add(t, o.${name()} ?? 'none');`,
    () => 't = add(t, o[S]?.id);',
    () => 't = add(t, o[key]);',
    () => `t = add(t, o instanceof C);`)
  const makers = r.times(1 + r.int(3), make)
  return `const S = Symbol('s'), T = Symbol('t')
let shared = { a: 1, b: 'x', c: { d: 1 } }, key = S, count = 0, call = (get, o) => get(o)
const add = (t, x) => typeof x === 'number' && typeof t === 'number' ? (t + x) % 65536 : typeof x
const define = (o, k, get) => Object.defineProperty(o, k, { enumerable: true, configurable: ${r.chance(0.7)}, get() { return ${r.chance(0.8) ? 'get(this)' : 'call(get, this)'} } })
const tag = (o, i, key = S) => Object.defineProperty(o, key, { value: { id: i, item: { x: i & 7 } }, writable: true, configurable: true })
const map = new Map(Array.from({ length: 40 }, (_, i) => [i, { id: i, item: { x: i } }])), item = s => map.get(s.id)
const p0 = {}, p1 = ${r.pick(['{}', 'Object.create(p0)', '{ a: 1 }'])}, p2 = ${r.pick(['Object.create(p1)', '{ __proto__: p1, b: 3 }', '{}'])}, k = 'c'
class C { constructor(i) { this.c = i; ${r.chance(0.4) ? 'this[S] = { id: i };' : ''} } get a() { return this.c } ${r.chance(0.5) ? 'get b() { return this[S]?.id }' : ''} }
class D extends C { d = 2; ${r.chance(0.5) ? 'get a() { return super.a }' : ''} }
${r.times(2 + r.int(4), () => getter(`p${r.int(3)}`)).join('\n')}
const makers = [${makers.map(m => `i => (${m})`).join(', ')}], make = i => makers[i % makers.length](i), list = []
${r.times(2, i => `function read${i}(list) { let t = 0; for (let i = 0; i < list.length; i++) { const o = list[i]; ${r.times(1 + r.int(3), () => `{ ${read()} }`).join(' ')} } return t }`).join('\n')}
function one(o) { let t = 0; { ${read()} } return t }
for (let i = 0; i < ${r.pick([1, 5, 30])}; i++) list.push(make(i))
for (let i = 0; i < 400; i++) {
  let t
  try {
    t = [read0(list), read1(list), one(list[i % list.length])]
    if (i % ${r.pick([7, 40, 97])} === ${r.int(7)}) { const o = list[i % list.length]; ${r.times(1 + r.int(2), change).join(' ')} }
  } catch (e) { t = e.constructor.name }
  if (i < 9 || i % 23 === 0 || i > 396) show(t, count)
}
`
}
