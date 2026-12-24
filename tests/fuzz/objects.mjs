import assert from 'node:assert/strict'
import { run } from './run.mjs'

const properties = String.raw`
// Compare equal names from different strings across the eight-byte boundary.
const words = Object.create(null), values = new Map()
for (let i = 0; i < 4096; i++) {
  const key = 'x'.repeat(i % 12) + i + (i % 2 ? 'é' : '\x01')
  words[key] = i
  values.set(key, i)
}
for (const [key, i] of values) {
  const copy = ('!' + key).slice(1)
  add(words[copy] === i && values.get(copy) === i && !(copy + '\x01' in words))
}
const o = {}
for (let i = 0; i < 60000; i++) {
  const k = pick([rnd(3000), 'p' + rnd(5000), '-' + rnd(9), rnd(9) + '.5', '0' + rnd(99), String(2 ** 32 - rnd(4)), 2 ** 31 + rnd(3),
    ' ' + rnd(5), '', 'constructor', '__proto__', 'toString', 1e21, -0, 'length'])
  switch (rnd(6)) {
    case 0: case 1: case 2: o[k] = i; break
    case 3: add(delete o[k]); break
    case 4: add([o[k], k in o, Object.hasOwn(o, k), o.propertyIsEnumerable(k)].join()); break
    default: Object.defineProperty(o, k, { value: i, enumerable: !rnd(2), configurable: true, writable: !rnd(2) })
  }
  if (i % 5003) continue
  let s = ''
  for (const k in o) s += k + ','
  add(Object.keys(o)), add(s), add(JSON.stringify(o)), add(Object.getOwnPropertyNames(o).length), add(Object.values({ ...o }).length)
}
// The same properties added in different orders.
const names = Array.from({ length: 12 }, (v, i) => pick(['x', 'y', 'z', 'w', '0', '1', 'len']) + (i >> 2))
for (let i = 0; i < 4000; i++) {
  const p = {}
  for (let n = 1 + rnd(12); n--;) { const k = pick(names); rnd(5) ? p[k] = n : delete p[k] }
  if (rnd(9) == 0) Object.freeze(p)
  p.x0 = 1, p.q = 2
  add(JSON.stringify(p) + Object.isFrozen(p) + p.x0)
}
// Long prototype chains with shadowed and hidden names.
let chain = { base: 0 }
for (let i = 1; i <= 2000; i++) {
  chain = Object.create(chain)
  chain['k' + i % 50] = i
  if (i % 7 == 0) Object.defineProperty(chain, 'k' + (i + 1) % 50, { value: i, enumerable: false })
  if (i % 400 == 0) { let s = ''; for (const k in chain) s += k + chain[k]; add(s) }
}
add(chain.base), add(chain.missing), add('base' in chain), add(Object.keys(chain).join())
const wide = {}
for (let i = 0; i < 200000; i++) wide['key' + i] = i
for (let i = 0; i < 200000; i += 3) delete wide['key' + i]
add(Object.keys(wide).length), add(wide.key199999), add(wide.key3), add(Object.entries(wide)[70000])
const symbols = Array.from({ length: 300 }, (v, i) => Symbol(i)), holder = {}
symbols.forEach((s, i) => { holder[s] = i; holder[i] = i; holder['s' + i] = i })
add(Reflect.ownKeys(holder).map(String).join()), add(Object.getOwnPropertySymbols(Object.assign({}, holder)).length)
done()
`

const shapes = String.raw`
// One call site sees many kinds of receivers while prototypes change.
function get(o) { return o.x }
function set(o, v) { o.x = v; return o.x }
function len(o) { return o.length }
function at(o, i) { return o[i] }
function put(o, i, v) { o[i] = v; return o[i] }
function call(o) { return o.m(1) }
function has(o) { return 'x' in o }
class A { x = 1; m(v) { return v + this.x } }
class B extends A { get x() { return 5 } set x(v) { this.y = v } m(v) { return super.m(v) * 2 } }
const frozen = Object.freeze({ x: 9, m: v => v }), many = {}
for (let i = 0; i < 200; i++) many['p' + i] = i
many.x = 3, delete many.p7
const receivers = () => [{ x: 1 }, { y: 1, x: 2 }, Object.create({ x: 3, m(v) { return v * 3 } }), { get x() { return 4 }, m() { return this.x } },
  new Proxy({ x: 5 }, {}), Object.assign([1, 2, 3], { x: 6 }), Object.assign(function (a, b) {}, { x: 7 }), 'abc', 5, null, undefined, true,
  new Uint8Array(4), new Float64Array([1.5, 2.5]), (function () { return arguments })(1, 2), new Map([['x', 1]]), new A, new B, frozen, many,
  Object.create(null), new String('xy'), Symbol.iterator, 10n, /x/g, [1.5, , 'a'], new Array(3), { length: 2, 0: 'a', 1: 'b', m: String }]
for (let round = 0; round < 40; round++) {
  if (round == 10) Object.defineProperty(Object.prototype, 'x', { get() { return 'G' }, set(v) { this.z = v }, configurable: true })
  if (round == 15) Number.prototype.m = function (v) { return this + v }, String.prototype.x = 'S', Array.prototype[7] = 'hole'
  if (round == 20) delete Object.prototype.x, delete String.prototype.x, A.prototype.m = () => 'patched'
  if (round == 25) Object.setPrototypeOf(B.prototype, { m() { return 'moved' } }), delete Array.prototype[7]
  if (round == 30) delete Number.prototype.m, Object.prototype[1] = 'one'
  if (round == 35) delete Object.prototype[1]
  const list = receivers()
  for (let i = 0; i < 20; i++) for (const o of list)
    add([() => get(o), () => set(o, i), () => len(o), () => at(o, i & 7), () => put(o, i & 3, i), () => call(o), () => has(o), () => at(o, 'x'),
      () => at(o, '1'), () => at(o, -1), () => at(o, 1.5), () => put(o, 'length', 2), () => JSON.stringify(o)].map(attempt).join())
}
done()
`

// Enumerate prototypes, proxies and objects that change during the loop.
const forin = String.raw`
const list = (o, f) => { const r = []; for (const k in o) { r.push(k); if (f) f(o, k) } return r.join() }
class A { constructor() { this.x = 1 } }
A.prototype.inh = 1
class B extends A { constructor() { super(); this.y = 2; this.w = 3 } }
B.prototype.w = 2
const log = []
const spy = (t, n) => new Proxy(t, {
  ownKeys(t) { log.push(n + 'k'); return Reflect.ownKeys(t) },
  getPrototypeOf(t) { log.push(n + 'p'); return Reflect.getPrototypeOf(t) },
  getOwnPropertyDescriptor(t, k) { log.push(n + String(k)); return Reflect.getOwnPropertyDescriptor(t, k) }
})
for (let round = 0; round < 300; round++) {
  add(list({ __proto__: { a: 1, c: 1 }, a: 1, b: 1 }, (o, k) => { delete o[k] }))
  add(list(new B, o => { delete o.w }))
  add(list(Object.create(new B, { hid: { value: 1 }, vis: { value: 1, enumerable: true }, x: { value: 2 } })))
  add(list({ __proto__: [7, 8, 9], 1: 5, k: 1 }) + list({ __proto__: new Uint8Array(2), 1: 5, k: 1 }))
  add(list(Object.assign([1, , 3], { n: 1 }), (o, k) => { if (k == 0) o.length = 1 }))
  add(list('abc') + list(null) + list(5) + list(class extends (class { static a = 1 }) { static b = 2 }))
  add(list({ a: 1, b: 2, c: 3 }, (o, k) => { if (k == 'a') { delete o.b; o.b = 4 } }))
  add(list(spy({ a: 1, b: 2, [Symbol()]: 1 }, 1)) + list(Object.create(spy({ a: 1, b: 2 }, 2), { b: { value: 1 } })))
}
add(log.join())
Object.prototype.bar = 1
add(list({ a: 1 }) + list('a') + list([1]))
delete Object.prototype.bar
add(list({ a: 1 }))
// A cycle through a proxy ends with an error in every walk that V8 also ends.
const t = {}, p = new Proxy(t, {}), o = Object.create(p)
Object.setPrototypeOf(t, o)
for (const f of [() => o.x, () => 'x' in o, () => { o.x = 1 }, () => { p.y = 1 }, () => Reflect.set(o, 'z', 1, {})]) add(attempt(f))
done()
`

const builders = String.raw`
// Every way to add a run-time key, then reads and writes through hot sites.
const names = ['a', 'b', 'id', 'v', 'name', 'length', '__proto__', 'toString', '0', '7', '', 'long'.repeat(20), 'é', Symbol.iterator, 'set', 'ro']
const parent = { set set(v) { log.push(v) }, get got() { return this.v } }, log = []
Object.defineProperty(parent, 'ro', { value: 5 })
const key = k => typeof k == 'symbol' ? k : ('!' + k).slice(1)
const adders = [
  (o, k, v) => { o[k] = v; return o },
  (o, k, v) => Object.defineProperty(o, k, { value: v, writable: true, enumerable: true, configurable: true }),
  (o, k, v) => Object.defineProperty(o, k, { value: v, enumerable: true, configurable: true }),
  (o, k, v) => ({ ...o, [k]: v }),
  (o, k, v) => { const { v: gone, ...rest } = o; rest[k] = v; return rest },
  (o, k, v) => Object.assign(o, { [k]: v }),
  (o, k, v) => { delete o[k]; return o },
  (o, k, v) => { Reflect.set(o, k, v); return o },
  (o, k, v) => Object.fromEntries([...Object.entries(o), [k, v]]),
  o => structuredClone(o),
  o => JSON.parse(JSON.stringify(o)),
  (o, k, v) => { o.v = v; return o },
]
const starts = [() => ({}), () => ({ a: 1, v: 2 }), () => Object.create(parent), () => Object.create(null), () => JSON.parse('{"id":1,"v":[2]}'),
  () => new (class { v = 1 }), () => ({ get a() { return 1 }, v: 1 }), () => Object.assign(Object.create({ __proto__: parent }), { b: 1 })]
const show = o => Reflect.ownKeys(o).map(k => { const d = Object.getOwnPropertyDescriptor(o, k); return String(k) + ':' + JSON.stringify(d.value) + d.writable + d.enumerable }).join()
const read = o => { let s = ''; for (let i = 0; i < 3; i++) s += JSON.stringify([o.v, o.id, o.a, o.name]); return s }
const write = (o, v) => { try { o.v = v; o.id = v } catch {} }
for (let i = 0; i < 12000; i++) {
  let o = pick(starts)()
  for (let n = rnd(24); n--;) {
    try { o = pick(adders)(o, key(pick(names)), n) } catch {}
    if (!rnd(6)) write(o, n)
    if (!rnd(40)) pick([Object.freeze, Object.seal, Object.preventExtensions])(o)
  }
  add(read(o)), add(show(o)), add(attempt(() => JSON.stringify([Object.entries(o), Object.values(o)]))), add(names.map(k => String(k in o) + typeof o[key(k)]).join())
}
add(log.length), add(log.join())
const Stamp = class extends (class { constructor(o) { return o } }) { #tag = 1; static has(o) { return #tag in o } }
for (const o of [{}, { a: 1 }, Object.create(parent), JSON.parse('{"a":1}')]) {
  add(attempt(() => Stamp.has(new Stamp(o)))), add(show(o))
  Object.freeze(o), add(attempt(() => Stamp.has(new Stamp(Object.assign({}, o))))), add(Object.isFrozen(o))
}
// Objects used as maps leave the layouts.
let maps = 0
for (let i = 0; i < 3000; i++) {
  const o = {}
  for (let j = 0; j < 40; j++) o['m' + (i * 7 + j * j)] = j
  maps += Object.keys(o).length + o['m' + (i * 7 + 4)]
}
add(maps)
// Records with many run-time keys around each size limit, also after a
// named store that throws in a setter.
const trap = { set col3(v) { throw v } }
class Row { constructor(keys, v) { for (const k of keys) this[k] = v++; this.last = v } }
for (const size of [7, 8, 9, 16, 17, 32, 33, 40, 65]) {
  const keys = Array.from({ length: size }, (v, i) => 'col' + (i % 5 ? i : i + size)), text = JSON.stringify(Object.fromEntries(keys.map((k, i) => [k, i])))
  let sum = 0
  for (let i = 0; i < 600; i++) {
    try { trap.col3 = i } catch (e) { sum += e }
    const rows = [new Row(keys, i), JSON.parse(text), Object.assign({}, new Row(keys, i)), Object.fromEntries(keys.map(k => [k, i]))]
    if (i % 3 == 0) rows[1]['extra' + i] = i
    rows[2].col3 = 2, rows[2].added = i
    for (const o of rows) for (const k of ['col1', keys[size - 1], 'added', 'none']) sum += o[k] ?? 1
    for (const o of rows) sum += o.col3 + (o.last ?? 0)
    if (i % 299 == 0) add(rows.map(o => Object.keys(o).join()).join('|'))
  }
  add(sum)
}
done()
`

const absent = String.raw`
// Hot reads of missing names must notice each later definition.
const sym = Symbol('s'), list = [1, , 3], leaf = Object.create(Object.create(Object.create({ deep: 1 })))
const mid = Object.getPrototypeOf(leaf), top = Object.getPrototypeOf(mid), fn = function () {}
const names = ['nothing', 'late'], text = k => ('!' + k).slice(1)
const probe = () => {
  let s = ''
  for (let i = 0; i < 400; i++) {
    const r = [list[sym], list.nothing, 1 in list, 5 in list, list[1], leaf.deep, leaf[sym], leaf[text(names[i & 1])], text(names[i & 1]) in leaf,
      fn[sym], (5)[sym], 'a'.nothing, Array[sym], leaf[7], 7 in leaf].map(String).join()
    if (r + (i & 1) != s) add(s = r + (i & 1))
  }
}
const steps = [
  () => { mid.other = 1 }, () => { mid.deep = 2 }, () => { delete mid.deep }, () => { top[text('late')] = 3 }, () => { leaf.x = 1 }, () => { leaf.deep = 4 },
  () => { delete leaf.deep }, () => { Object.defineProperty(top, 'deep', { get() { return this.x }, configurable: true }) },
  () => { Object.setPrototypeOf(mid, { deep: 5, [sym]: 6 }) }, () => { Function.prototype[sym] = 7 }, () => { Object.prototype[sym] = 8 },
  () => { Array.prototype.nothing = 9 }, () => { Object.prototype.nothing = 10 }, () => { Object.prototype[1] = 11 }, () => { Array.prototype[7] = 12 },
  () => { Object.prototype[7] = 13 }, () => { delete Object.prototype[sym] }, () => { delete Object.prototype[1] }, () => { list.length = 1 }, () => { list[1] = 2 },
]
probe()
for (const step of steps) step(), probe()
delete Object.prototype.nothing, delete Object.prototype[7], delete Array.prototype[7], delete Array.prototype.nothing
// An arguments object can hold many names beside its mapped parameters.
const many = function (x, y) {
  for (let i = 0; i < 20000; i++) arguments[text('k' + i)] = i
  x = 9, arguments[1] = 8
  return [x, y, arguments[0], arguments[1], arguments.length, delete arguments.k3, arguments.k3, arguments.k19999, Object.keys(arguments).length].join()
}
add(many(1, 2, 3)), add(many())
done()
`

const adds = String.raw`
// Stores that add fields stay correct when a prototype has the key and then changes.
const show = o => JSON.stringify(o) + Object.keys(o)
const setter = name => ({ set(v) { this['_' + name] = v }, get() { return 5 }, configurable: true })
const changes = [
  P => Object.defineProperty(P, 'x', { writable: false }), P => Object.defineProperty(P, 'x', setter('x')), P => { delete P.x },
  (P, G) => { delete P.x, Object.defineProperty(G, 'x', { value: 3, configurable: true }) }, P => Object.freeze(P),
  P => Object.defineProperty(P, 'z', setter('z')), (P, G) => Object.defineProperty(G, 'z', setter('z')),
  P => Object.setPrototypeOf(P, { set z(v) { this._p = v } }), P => { P.x = 9, P.y = {} },
  (P, G) => { delete P.y, G.y = 1, Object.defineProperty(G, 'y', { writable: false }) },
  () => Object.defineProperty(Object.prototype, 'z', setter('z'))
]
for (const change of changes) for (const strict of [false, true]) {
  const G = { g: 1 }, P = Object.create(G)
  P.x = 0, P.y = 0
  const C = Function('a', 'b', (strict ? '"use strict";' : '') + 'this.x = a; this.y = b; this.z = a + b')
  C.prototype = P
  for (let i = 0; i < 300; i++) {
    if (i == 200) change(P, G)
    let r
    try { r = show(new C(i, 1)) } catch (e) { r = e.name }
    if (i % 50 == 0 || i > 195 && i < 205) add(r)
  }
  delete Object.prototype.z
}
// A setter appears between the object and the prototype with the key.
const top = { k: 1 }, middle = Object.create(top), low = Object.create(middle)
middle.q = 1, low.r = 1
for (let i = 0; i < 300; i++) {
  if (i == 150) Object.defineProperty(middle, 'k', setter('k'))
  if (i == 220) delete middle.k
  const o = Object.create(low)
  o.k = 2
  if (i % 25 == 0 || i == 151 || i == 221) add(show(o))
}
done()
`

const wide = String.raw`
// Objects past the inline fields. Constructors differ in starting capacity
// and prototype, and later objects gain, lose or reorder fields.
const names = Array.from({ length: 90 }, (v, i) => 'f' + i)
const sources = [0, 1, 5, 20, 63, 64, 65].map(n => '{' + names.slice(0, n).map((k, i) => k + ':' + i) + '}')
const starts = sources.map(s => Function('return () => (' + s + ')')())
function Big() { for (let i = 0; i < 20; i++) this[names[i]] = i }
Big.prototype.f70 = 'inherited', Big.prototype.method = function (n) { return this.f3 + n }
starts.push(() => new Big)
const fill = (o, count, skip, late) => {
  for (let i = 0; i < count; i++) if (i != skip) o[names[i]] = i
  if (late) o.late = late
  o.table = [x => x.f1, x => x.f66 | 0, x => x.f70], o.bytes = new Uint8Array(8), o.count = 0
  return o
}
// The loop stays hot while the layouts change under it.
const hot = (o, n) => {
  let sum = 0
  for (let i = 0; i < n; i++) {
    o.count += 1
    o.bytes[i & 7] = o.f66 + i
    sum += o.f1 + o.f65 + o.table[i & 1](o) + o.bytes[i + 1 & 7]
    if (o.late) sum += o.late
    if (o.count > n) sum += o.f2
  }
  return sum + ',' + o.count + ',' + o.f70 + ',' + o.method?.(sum)
}
const seen = []
for (let round = 0; round < 60; round++) {
  const o = fill(pick(starts)(), pick([64, 65, 67, 71, 90]), pick([-1, -1, 2, 70, 40]), pick([0, 0, 1, 2.5, 'x']))
  seen.push(o)
  add(hot(o, pick([3, 200, 3000])))
  if (round % 7 == 0) o.instructions = round, add(hot(o, 2000))
  if (round % 9 == 5) delete o[pick(names)], add(hot(o, 500))
  if (round % 11 == 7) Object.defineProperty(o, pick(['f65', 'f1', 'late']), { get() { return ++this.f3 }, configurable: true }), add(hot(o, 500))
  if (round % 13 == 9) Object.setPrototypeOf(o, pick([null, { f70: 1.5 }, Big.prototype])), add(attempt(() => hot(o, 500)))
  if (round % 10 == 3) add(hot(pick(seen), 1000))
  if (round == 40) Big.prototype.f66 = -1, Big.prototype.f70 = { valueOf: () => 7 }
}
for (const o of seen) add(Object.keys(o)), add(view(o))
// One getter runs once for each read, also at the first read of a layout.
let calls = 0
const late = o => o.f80
for (let i = 0; i < 400; i++) {
  const o = fill({}, 66 + i % 3, i % 5)
  if (i % 4 == 0) Object.defineProperty(o, 'f80', { get() { calls++; return i } })
  else if (i % 4 == 1) o.f80 = -0
  add(Object.is(late(o), -0) + ',' + late(o) + ',' + calls)
}
// More wide layouts than there is room for.
let last
for (let i = 0; i < 3000; i++) {
  const o = fill({}, 64)
  o['k' + i] = i, o['m' + i % 7] = i, o.end = i
  if (i % 100 == 0) add(o['k' + i] + o.end + o.f63 + hot(o, 5)), last = o
}
add(Object.keys(last))
done()
`

const mixed = String.raw`
// One store adds the same field to several layouts while collections run.
// Records of short prototype chains outlive them. Changes of a prototype,
// setters, frozen receivers and recycled prototypes must still be seen.
let garbage
const collect = () => { for (let i = 0; i < 300; i++) garbage = new Array(20000).fill(i) }
const layouts = [o => o, o => { o.a = 1; return o }, o => { o.b = 1; o.a = 2; return o }, o => { o.c = 1.5; return o },
  o => { o.d = 0; o.e = 1; return o }, o => { o.e = 'x'; return o }]
const family = (depth, count) => {
  let proto = { count: 0, name: 'p' }
  while (depth--) proto = Object.create(proto)
  const add_ = Function('o', 'v', 'o.count = v; return o')
  const make = i => layouts[i % count](Object.create(proto))
  const loop = (n, v) => {
    let sum = 0
    for (let i = 0; i < n; i++) { const o = add_(make(i), i + v); sum += o.count + (o.a | 0) + Object.keys(o).length }
    return sum
  }
  return { proto, make, loop, add: add_ }
}
for (const depth of [0, 1, 2]) for (const count of [2, 3, 4, 6]) {
  const f = family(depth, count)
  for (let round = 0; round < 5; round++) { add(f.loop(1500, round)); collect() }
  const top = pick([f.proto, Object.getPrototypeOf(f.proto)])
  const kind = rnd(5)
  if (kind == 0) Object.defineProperty(f.proto, 'count', { set(v) { this.seen = v }, get() { return this.seen }, configurable: true })
  if (kind == 1) Object.defineProperty(top, 'count', { value: 5, writable: false, configurable: true })
  if (kind == 2) Object.setPrototypeOf(f.proto, { set count(v) { this.other = v }, get count() { return -1 } })
  if (kind == 3) delete f.proto.count
  if (kind == 4) f.proto.extra = 1
  add(kind + ',' + attempt(() => f.loop(1500, 7)))
  collect()
  add(attempt(() => f.loop(1500, 8)))
  for (const change of [Object.freeze, Object.preventExtensions, Object.seal, o => new Proxy(o, {})]) {
    const o = f.make(rnd(count))
    add(attempt(() => JSON.stringify(f.add(change(o), 3))) + o.count)
  }
  if (kind == 1) delete top.count
}
// Prototypes that die and may get the address of an earlier one.
const store = Function('o', 'v', 'o.late = v; return o.late')
for (let i = 0; i < 60; i++) {
  const proto = i % 3 ? { x: i } : { set late(v) { this.kept = v + 1 }, get late() { return this.kept } }
  let sum = 0
  for (let j = 0; j < 400; j++) sum += store(layouts[j % 3](Object.create(proto)), j)
  add(sum)
  if (i % 4 == 0) collect()
}
const g = family(0, 3)
add(g.loop(3000, 1)), collect(), add(g.loop(3000, 1))
Object.defineProperty(Object.prototype, 'late', { set(v) { this.hidden = v }, get() { return 9 }, configurable: true })
for (let j = 0; j < 400; j++) add(store(layouts[j % 3]({}), j))
delete Object.prototype.late
for (let j = 0; j < 400; j++) add(store(layouts[j % 3]({}), j))
done()
`

export default { wide, mixed, properties, shapes, forin, builders, absent, adds }

export function checks() {
  // Two small parsed objects of one size have different keys.
  assert.equal(run(`
  function id(o) { return o.id }
  const a = JSON.parse('{"x":1,"v":2}'), b = JSON.parse('{"id":1,"v":2}')
  for (let i = 0; i < 3000; i++) id(a)
  print(id(a), id(b))
`), 'undefined 1')

  // Reflect.set over exotic targets and receivers matches OrdinarySet.
  assert.equal(run(`
  var S = Symbol('s');
  function mk(i) {
    switch (i) {
      case 0: return {};
      case 1: return [];
      case 2: return [1, 2];
      case 3: return Object.freeze([3]);
      case 4: return new Uint8Array(2);
      case 5: return function f() {};
      case 6: return Object.defineProperty({}, 'x', { value: 1, writable: false, configurable: true });
      case 7: return Object.defineProperty([], 'x', { get() { return 1 }, set(v) { this.y = v }, configurable: true });
      case 8: return Object.setPrototypeOf([], { set x(v) { this.z = v } });
      case 9: return (function () { return arguments })(1, 2);
      case 10: return Object.preventExtensions([1]);
      case 11: var a = [1]; Object.defineProperty(a, 'length', { writable: false }); return a;
      case 12: return new String('ab');
      case 13: return Object.seal({ x: 1 });
      case 14: return Object.create(Object.defineProperty({}, 0, { value: 1, writable: false }));
      case 15: return Object.defineProperty([], 0, { value: 9, writable: false, configurable: true });
    }
  }
  function d(o) { return Reflect.ownKeys(o).map(k => String(k) + ':' + JSON.stringify(Object.getOwnPropertyDescriptor(o, k))).join(';') }
  var keys = ['x', 'length', 0, 1, 5, '0', S, 'y'];
  var out = [];
  for (var t = 0; t < 16; t++) for (var r = 0; r < 16; r++) for (var k = 0; k < keys.length; k++) {
    var T = mk(t), R = r === t ? T : mk(r), res;
    try { res = Reflect.set(T, keys[k], 7, R) } catch (e) { res = 'E' + e.name }
    out.push(t + ',' + r + ',' + String(keys[k]) + '=' + res + ' T{' + d(T) + '} R{' + d(R) + '}');
  }
  var h = 0, j = out.join('\\n'); for (var i = 0; i < j.length; i++) h = (h * 31 + j.charCodeAt(i)) | 0; print(out.length, h);
`), `2048 810067890`)

  assert.equal(run(`
  function read(o) { return o.extra }
  function check(o, value) {
    for (let i = 0; i < 2000; i++) if (read(o) !== value) throw i
  }
  const base = { key: 1 }, mid = { __proto__: base, id: 2 }
  const o = { __proto__: mid, id: 3 }
  check(o, undefined)
  base.extra = 8
  check(o, 8)
  delete base.extra
  check(o, undefined)
  Object.defineProperty(mid, 'extra', { get() { return this.id }, configurable: true })
  check(o, 3)
  delete mid.extra
  check(o, undefined)
  Object.setPrototypeOf(mid, { extra: 12 })
  check(o, 12)
  Object.setPrototypeOf(o, null)
  check(o, undefined)
  o.extra = 17
  check(o, 17)
  function slot(o) { return o.value }
  const a = {}, b = {}
  Object.defineProperty(a, 'value', { value: 1, configurable: true })
  Object.defineProperty(b, 'value', { value: 2, configurable: true })
  for (let i = 0; i < 2000; i++) if (slot(a) !== 1) throw i
  for (let i = 0; i < 2000; i++) if (slot(b) !== 2) throw i
  let count = 0
  Object.defineProperty(b, 'value', { get() { return ++count } })
  print(slot(b), slot(a), slot(b))
`), '1 1 2')

  // Train numeric keys, then change the live slots and their owners.
  const numericKeys = `
  const base = { 7: 400 }
  const a = Object.create(base)
  for (let i = 99; i >= 0; i--) a[i] = i
  function read(o, i) { return o[i] }
  function write(o, i, x) { o[i] = x }
  for (let i = 0; i < 5000; i++) {
    const k = i % 100
    write(a, k, read(a, k) + 1)
  }
  print(a[0], a[7], a[99], a[100])
  delete a[7]
  print(read(a, 7))
  base[7] = 410
  print(read(a, 7))
  write(a, 7, 12)
  let calls = 0
  Object.defineProperty(a, 7, {
    get() { calls++; return this[99] },
    set(x) { calls++; this[99] = x }
  })
  write(a, 7, 101)
  print(read(a, 7), calls)
  for (const k of [-0, -1, 1.25, 99, 100, 4294967303, Infinity, NaN]) {
    write(a, k, String(k))
    print(read(a, k), a[String(k)])
  }
`
  const numericOut = []
  Function('print', numericKeys)((...args) => numericOut.push(args.map(String).join(' ')))
  assert.equal(run(numericKeys), numericOut.join('\n'))

  // Compare copied keys before and after a dictionary gains a hash index.
  assert.equal(run(String.raw`
  const o = Object.create(null), s = Symbol('shared')
  const keys = ['', 'a', 'a\x01', 'pre', 'prefix', 'prefix!', 'prefix!!',
                'a\0b', 'ééé', '中😀', 'x'.repeat(4095), 'x'.repeat(8193)]
  keys.forEach((k, i) => { o[k] = i })
  o[s] = 42
  function check() {
    for (let i = 0; i < keys.length; i++) {
      const key = ('!' + keys[i]).slice(1)
      if (o[key] !== i || key + '?' in o) throw i
    }
    if (o[s] !== 42) throw 42
  }
  check()
  for (let i = 0; i < 100; i++) o['long-name-' + i] = i
  check()
  for (let i = 0; i < 100; i += 2) delete o['long-name-' + i]
  check()
  print(o.prefix, o[s])
`), '4 42')

  // Train only the second shape after the prototype gains a method.
  assert.equal(run(`
  function Box(id) { this.id = id; if (id) this.extra = true }
  const base = { read() { return this.id + 1 } }
  const proto = Box.prototype = Object.create(base)
  proto.marker = 1
  const a = new Box(0), b = new Box(1)
  function read(o) { return o.read() }
  function check(x, y) {
    for (let i = 0; i < 2000; i++) {
      if (read(i & 1 ? a : b) !== (i & 1 ? x : y)) throw i
    }
  }
  read(a)
  Object.defineProperty(proto, 'read', {
    configurable: true, writable: true, value() { return this.id + 3 }
  })
  for (let i = 0; i < 200; i++) if (read(b) !== 4) throw i
  check(3, 4)
  proto.read = () => 5
  check(5, 5)
  delete proto.read
  check(1, 2)
  Object.defineProperty(proto, 'read', { get() { return () => this.id + 7 } })
  check(7, 8)
  Object.setPrototypeOf(b, { read() { return 9 } })
  check(7, 9)
  Object.defineProperty(a, 'read', { value() { return 10 } })
  check(10, 9)
  print(read(a), read(b))
`), '10 9')

  // The same field site can alternate between a value vector and inline slots.
  assert.equal(run(`
  function Cell(x, first) {
    if (first) this.y = 1
    this.x = x
    if (!first) this.y = 2
  }
  Cell.prototype.read = function() { return this.x }
  function bump(o) { o.x = o.x + 1; return o.read() }
  const a = new Cell(0, true), b = new Cell(10, false), c = new Cell(20, false)
  c.a = c.b = c.c = c.d = c.e = c.f = c.g = c.h = 0
  for (let i = 0; i < 100; i++) bump(c)
  for (let i = 0; i < 200; i++) bump(i & 1 ? a : b)
  print(bump(a), bump(b), bump(c))
  const copy = { ...a, z: 3 }
  copy.w = 4
  print(Object.keys(copy).join(), copy.x, copy.z, copy.w)
  Cell.prototype.read = function() { return this.y }
  print(bump(a), bump(b))
  Object.defineProperty(Cell.prototype, 'read', { get() { return () => -this.x } })
  print(bump(a), bump(b))
`), `101 111 121
y,x,z,w 101 3 4
1 2
-103 -113`)

  // The second arm of a polymorphic call exits after a real call in the first.
  assert.equal(run(`
class P{constructor(){this.z=0}m(){if(v)this;return this.z%lim}}
function S(){} S.prototype={m(){o=this;for(i=0;i<3;i++)o.z=1;return o.z}}
function b(p,c){c+=p.m()}
function k(p,n){for(let i=0;i<n;i++)b(p,1)}
for(v=0;v<7;v++){k(new S,400);lim=1.5;try{k(new P,400)}catch{}}print("ok")
`), 'ok')

  // Cached reads of functions and regular expressions must see own properties.
  assert.equal(run(String.raw`
  Function.prototype.zz = RegExp.prototype.zz = 1
  Function.prototype.make = () => 'inherited'
  const make = c => c.make(), length = f => f.length, out = []
  class A { static other() {} }
  class B { static make() { return 'own' } }
  for (let i = 0; i < 100; i++) make(A)
  out.push(make(B))
  const cut = (a, b) => a
  delete cut.length
  for (let i = 0; i < 100; i++) length(cut)
  out.push(length((a, b, c) => a))
  for (const create of [() => () => 1, () => /a/]) {
    const read = f => f.zz, all = []
    for (let i = 0; i < 100; i++) {
      const f = create()
      if (i < 90) f.q = 2
      else f.zz = 2
      all.push(f)
    }
    let r
    for (const f of all) r = read(f)
    out.push(r)
  }
  print(out.join(' '))
`), 'own 3 2 2')

  // Built-in functions have a prototype and enumerable properties.
  assert.equal(run(String.raw`
  const keys = o => { let r = ''; for (const k in o) r += k + ' '; return r }
  const fails = f => { try { f(); return false } catch (e) { return e instanceof TypeError } }
  const o = { x: 3 }, a = []
  Object.setPrototypeOf(parseInt, o)
  print(parseInt.x, Object.getPrototypeOf(parseInt) === o, fails(() => Object.setPrototypeOf(o, parseInt)),
    Reflect.setPrototypeOf(o, parseInt), Object.setPrototypeOf(parseInt, null) === parseInt, parseInt.x)
  Object.setPrototypeOf(a, o)
  print(fails(() => Object.setPrototypeOf(o, a)))
  Object.preventExtensions(isNaN)
  print(fails(() => Object.setPrototypeOf(isNaN, o)))
  Array.own = Function.prototype.up = 1
  print(keys(Array) + '|' + keys(Object.create(Array)))
`), '3 true true false true undefined\ntrue\ntrue\nown up |own up')

  // An inherited index property must not see the keys of a proxy.
  assert.equal(run(String.raw`
  let calls = 0, r = ''
  Object.defineProperty(Object.prototype, '2', { get() { return 1 }, set() { calls++ } })
  Object.defineProperty(Array.prototype, '1', { value: 0, writable: false })
  for (const k in new Proxy({ a: 1, b: 2 }, {})) r += k
  print(r, calls)
`), 'ab 0')

  // Descriptors made by the engine ignore Object.prototype.
  assert.equal(run(String.raw`
  const P = Object.prototype, r = []
  P.get = () => 1
  const o = { x: 0 }
  new Proxy(o, {}).x = 1
  r.push(o.x, Object.isFrozen(Object.freeze(new Proxy({ x: 1 }, {}))))
  delete P.get
  P.value = 1
  const g = {}
  g.__defineGetter__('x', () => 2)
  r.push(g.x)
  delete P.value
  const self = new Proxy({}, { getPrototypeOf: () => self })
  r.push(self.isPrototypeOf(self))
  const keys = Array.from({ length: 262144 }, (_, i) => 'k' + i)
  r.push(Reflect.ownKeys(new Proxy({}, { ownKeys: () => keys })).length)
  print(r.join())
`), '1,true,2,true,262144')

  // Cached getters, native methods and @@hasInstance follow every later change.
  assert.equal(run(`
  const def = Object.defineProperty, link = Object.setPrototypeOf
  function check(source, make, ...changes) {
    const f = Function('o', 'C', 'let r; for (let i = 0; i < 2000; i++) r = ' + source + '; return r')
    print(changes.map(change => {
      const [o, C, P] = make()
      f(o, C)
      change(o, C, P)
      return f(o, C)
    }).join())
  }
  function classes() {
    class A { constructor() { this.x = 1 } get v() { return this.x } }
    class B extends A {}
    class C extends B {}
    return [new C, C, A]
  }
  const get = { get() { return 2 }, configurable: true }, no = { value: () => false, configurable: true }
  check('o.v', classes,
    (o, C, A) => def(A.prototype, 'v', get), (o, C, A) => def(A.prototype, 'v', { value: 3 }),
    (o, C, A) => delete A.prototype.v, (o, C) => def(C.prototype, 'v', get),
    (o, C) => def(Object.getPrototypeOf(C.prototype), 'v', { value: 4 }), o => def(o, 'v', { value: 5 }),
    o => link(o, { v: 6 }), (o, C) => link(C.prototype, { v: 7 }), o => o.x = 8, o => o.y = 9)
  check('o.v', () => [{ get v() { return 1 } }], o => def(o, 'v', get), o => delete o.v, o => def(o, 'v', { value: 3 }))
  check('o.v', () => [class { static get v() { return 1 } }], o => def(o, 'v', get), o => delete o.v)
  for (const [make, name] of [[() => new Map([[1, 1]]), 'get'], [() => new Set([1]), 'has'],
      [() => new DataView(new ArrayBuffer(8)), 'getInt8'], [() => new Date(1), 'getTime']]) {
    const proto = Object.getPrototypeOf(make()), old = Object.getOwnPropertyDescriptor(proto, name)
    check('Number(o.' + name + '(1))', () => [make()], () => 0, o => o[name] = () => 2,
      o => link(o, { [name]: () => 3 }), () => proto[name] = () => 4, () => def(proto, name, { get: () => () => 5 }),
      () => { delete proto[name]; Object.prototype[name] = () => 6 })
    delete Object.prototype[name]
    def(proto, name, old)
  }
  check('o instanceof C', classes, () => 0, (o, C) => def(C, Symbol.hasInstance, no),
    (o, C, A) => def(A, Symbol.hasInstance, no), (o, C) => link(C, { [Symbol.hasInstance]: () => false }),
    o => link(o, null), (o, C) => C.y = 1)
  check('o instanceof C', () => [[], Array], () => 0, o => link(o, null),
    (o, C) => def(C, Symbol.hasInstance, no) && 0)
`), `2,3,,2,4,5,6,7,8,1
2,,3
2,
1,2,3,4,5,6
1,2,3,4,5,6
0,2,3,4,5,6
1,2,3,4,5,6
true,false,false,false,false,true
true,false,false`)

  // The same caches in a for-of body and in a generator that suspends between uses.
  assert.equal(run(`
  const def = Object.defineProperty, link = Object.setPrototypeOf
  const forms = [
    e => 'const l = Array(6000).fill(0); return (o, C, c) => { let i = 0, r = [], v; for (const x of l) { v = ' + e +
      '; if (!i || i === 5999) r.push(v); if (++i === 3000) c(o, C) } return r.join(":") }',
    e => 'function* g(o, C) { let v; while (1) { v = ' + e + '; yield v; yield ' + e + ' } } return (o, C, c) => {' +
      'const it = g(o, C), r = []; for (let i = 0; i < 6000; i++) { const { value } = it.next();' +
      'if (!i || i === 5999) r.push(value); if (i === 3000) c(o, C) } return r.join(":") }'
  ]
  class A { constructor() { this.x = 3 } get v() { return this.x } }
  function sub() { class P extends A {} class B extends P {} return [new B, B] }
  function check(source, make, ...changes) {
    print(source, forms.map(form => {
      const f = Function(form(source))()
      return changes.map(change => { const [o, C] = make(); f(o, C, () => 0); return f(o, C, change) }).join()
    }).join(' '))
  }
  check('o.v', sub, (o, C) => def(Object.getPrototypeOf(C.prototype), 'v', { get: () => 4 }), o => def(o, 'v', { value: 5 }))
  check('o.v', () => [{ get v() { return 1 } }], o => def(o, 'v', { get: () => 2 }))
  check('({ v } = o).x + v', sub, (o, C) => { o.x = 4 }, o => link(o, { v: 1 }))
  check('o instanceof C', sub, (o, C) => link(C, { [Symbol.hasInstance]: () => false }), o => link(o, null))
  check('o instanceof C', () => [[], Array], o => link(o, null))
  check('o.get(1)', () => [new Map([[1, 2]])], o => o.set(1, 3), o => o.get = () => 4, o => link(o, { get: () => 5 }))
  check('o.has(1)', () => [new Set([1])], o => o.delete(1), o => link(o, { has: () => 6 }))
  check('o.getInt8(0)', () => [new DataView(new ArrayBuffer(1))], o => o.setInt8(0, 7), o => o.getInt8 = () => 8)
  check('({ ...o, z: 1 }).x', () => [{ x: 1 }], o => def(o, 'x', { get: () => 2 }), o => delete o.x)
  check('o.x ** 2', () => [{ x: 3 }], o => o.x = '4')
`), `o.v 3:4,3:5 3:4,3:5
o.v 1:2 1:2
({ v } = o).x + v 6:8,6:4 6:8,6:4
o instanceof C true:false,true:false true:false,true:false
o instanceof C true:false true:false
o.get(1) 2:3,2:4,2:5 2:3,2:4,2:5
o.has(1) true:false,true:6 true:false,true:6
o.getInt8(0) 0:7,0:8 0:7,0:8
({ ...o, z: 1 }).x 1:2,1: 1:2,1:
o.x ** 2 9:16 9:16`)

  // Getter sites with many shapes, and the pattern getters, follow later changes.
  assert.equal(run(`
  const def = Object.defineProperty, out = []
  class A { get v() { return 1 } }
  class B { constructor() { this.a = 1 } get v() { return 1 + this.a } }
  class C extends B { constructor() { super(); this.b = 1 } }
  const all = [new A, new B, new C, { get v() { return 4 } }, { v: 5 }, { q: 1, v: 6 }]
  const read = o => o.v
  const sum = () => { let s = 0; for (let i = 0; i < 6000; i++) s += read(all[i % 6]); out.push(s / 1000) }
  sum()
  def(B.prototype, 'v', { get() { return 10 }, configurable: true }), sum()
  def(C.prototype, 'v', { get() { return 20 }, configurable: true }), sum()
  delete C.prototype.v, sum()
  def(all[1], 'v', { value: 7 }), sum()
  def(A.prototype, 'v', { get() { this.z = 1; throw 1 } })
  try { read(all[0]) } catch (e) { out.push('throw' + all[0].z) }
  print(out.join())
  const flags = r => r.flags, source = r => r.source, global = r => r.global, order = []
  const r = /a/dgimsuy, own = /b/g, all2 = () => {
    let s
    for (let i = 0; i < 500; i++) s = [r, own, /c/v].map(r => [flags(r), source(r), global(r)].join(':')).join()
    print(s)
  }
  all2()
  def(own, 'global', { value: 0, configurable: true }), all2()
  delete own.global, all2()
  const names = ['hasIndices', 'global', 'ignoreCase', 'multiline', 'dotAll', 'unicode', 'unicodeSets', 'sticky']
  for (const n of names) def(RegExp.prototype, n, { get() { order.push(n); return n === 'dotAll' } })
  print(flags(r), order.join() === names.join(), flags({ __proto__: RegExp.prototype }))
`), `20,36,46,36,33,throw1
dgimsuy:a:true,g:b:true,v:c:false
dgimsuy:a:true,:b:0,v:c:false
dgimsuy:a:true,g:b:true,v:c:false
s true s`)

  // Built-in objects take thousands of properties in order.
  assert.equal(run(`
  for (const o of [Math, Array, Array.prototype, parseInt]) {
    const own = () => Reflect.ownKeys(o).filter(k => /^q/.test(String(k)))
    const start = performance.now()
    for (let i = 0; i < 40000; i++) o['q' + i] = i
    for (let i = 0; i < 40000; i += 2) delete o['q' + i]
    for (let i = 1; i < 40000; i += 4) Object.defineProperty(o, 'q' + i, { get: () => -i, configurable: true })
    o.q0 = 'last'
    let sum = 0
    for (let i = 1; i < 40000; i++) sum += o['q' + i] ?? 0
    const keys = own()
    print(sum, keys.length, keys[0], keys[19999], keys[20000], performance.now() - start < 1000)
    for (const k of keys) delete o[k]
    print(own().length)
  }
`), Array(4).fill('20000 20001 q1 q39999 q0 true\n0').join('\n'))

  // Getter sites with many shapes in eval code follow later changes.
  assert.equal(run(`
  const source = \`
    const def = Object.defineProperty, out = []
    class A { get v() { return 1 } }
    class B { constructor() { this.a = 1 } get v() { return 1 + this.a } }
    class C extends B {}
    class D extends C {}
    class E extends A {}
    const all = [new A, new B, new C, new D, new E, { get v() { return 6 } }, { v: 7 }, new D]
    const read = o => o.v
    const sum = () => { let s = 0; for (let i = 0; i < 8000; i++) s += read(all[i % 8]); out.push(s / 1000) }
    sum()
    def(C.prototype, 'v', { get() { return 10 }, configurable: true }), sum()
    def(D.prototype, 'v', { value: 20, configurable: true }), sum()
    delete C.prototype.v, delete D.prototype.v, sum()
    def(all[3], 'v', { value: 30, configurable: true }), sum()
    delete all[3].v, sum()
    Object.setPrototypeOf(C.prototype, A.prototype), sum()
    Object.setPrototypeOf(all[2], { get v() { return 40 } }), sum()
    delete A.prototype.v, A.prototype.v = 50, sum()
    return out.join()\`
  print(new Function(source)(), eval('(() => {' + source + '})()'))
  let sum = 0
  for (let i = 0; i < 3000; i++) sum += new Function('n', \`
    class A { get g() { return 1 } }
    class B extends A {}
    const all = [new A, new B, { get g() { return \${i} } }]
    let s = 0
    for (let i = 0; i < n; i++) s += all[i % 3].g
    return s\`)(30)
  print(sum)
`), Array(2).fill('23,47,67,23,51,23,20,59,255').join(' ') + '\n45045000')

  // Code from eval shares names and literal shapes between runs. Added and
  // deleted fields, prototype changes and dead classes must not reuse old caches.
  assert.equal(run(String.raw`
  const read = o => o.ea + o.eb + o.g + o.m(1)
  let sum = 0
  const hot = os => { for (let i = 0; i < 3000; i++) sum = (sum + read(os[i % os.length])) % 1e9 }
  for (const make of [s => eval(s), s => (0, eval)(s), s => new Function('return ' + s)()]) {
    const A = make('(class A { #p = 3; constructor(x) { this.ea = x; this.eb = 2 } get g() { return this.ea + this.#p } m(k) { return this.eb + k } })')
    const B = make('(A => class extends A { ec = 5; m(k) { return super.m(k) + this.ec } })')(A)
    const os = Array.from({ length: 30 }, (_, i) => i % 3 ? new A(i) : new B(i))
    hot(os)
    for (let i = 0; i < 10; i++) os[i]['late' + i % 3] = 1
    delete os[1].eb
    A.prototype.eb = 100
    hot(os)
    Object.defineProperty(A.prototype, 'g', { get() { return 7 } })
    B.prototype.m = () => 1
    hot(os)
    const lit = make('(i => { const o = { ea: i, eb: 1 }; o.g = 2; if (i & 1) o.more = 3; return o })')
    for (let i = 0; i < 3000; i++) { const o = lit(i); sum += o.ea + o.g + (o.more || 0) }
    let seen = 0
    const F = make('(function (x) { this.ea = x })')
    for (let i = 0; i < 4000; i++) {
      if (i === 3000) Object.defineProperty(F.prototype, 'eb', { set(v) { seen += v } })
      new F(i).eb = 1
    }
    print(sum, seen, Object.keys(os[4]).join(), JSON.stringify(lit(1)))
  }
  sum = 0
  for (let r = 0; r < 9000; r++) {
    const C = (0, eval)('(class { constructor(x) { ' + (r & 1 ? 'this.ea = x; this.eb = 1' : 'this.eb = 1; this.ea = x') +
      ' } m() { return ' + r % 5 + ' } get g() { return this.' + (r & 1 ? 'ea' : 'eb') + ' } })')
    const o = (0, eval)('({ n' + r + ': 1, ' + (r % 3 ? 'ea: 1, eb: 2' : 'eb: 2, ea: 1') + ' })')
    for (let i = 0; i < 5; i++) sum += read(new C(i))
    sum += o['n' + r] + o.ea * 3 + o.eb
  }
  print(sum)
`), `4857700 1000 ea,eb,late1 {"ea":1,"eb":1,"g":2,"more":3}
9715400 1000 ea,eb,late1 {"ea":1,"eb":1,"g":2,"more":3}
14573100 1000 ea,eb,late1 {"ea":1,"eb":1,"g":2,"more":3}
346500`)
}
