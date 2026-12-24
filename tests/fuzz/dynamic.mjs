// Objects as operands, computed names and sites that see many layouts.
const conversions = String.raw`
class Base { constructor() { this.a = 1; this.b = 2 } m() {} }
class Node extends Base { constructor() { super(); this.c = 3 } }
const test = (a, b) => attempt(() => [a < b, a > b, a <= b, a >= b, '' + a, ${'`${b}`'}, a == '[object Object]'].join())
let x = new Node, y = new Node
const both = () => { for (let i = 0; i < 40; i++) add(test(x, y)); add(test({ a: 1 }, y)) }
const change = (o, key, value) => {
  const old = Object.getOwnPropertyDescriptor(o, key)
  both()
  Object.defineProperty(o, key, { value, writable: true, configurable: true })
  both()
  o[key] = undefined
  both()
  old ? Object.defineProperty(o, key, old) : delete o[key]
  both()
}
for (const o of [Object.prototype, Base.prototype, Node.prototype]) {
  let n = 0
  change(o, 'toString', () => 'text' + n++)
  change(o, 'valueOf', () => n++)
  change(o, Symbol.toPrimitive, hint => hint)
  change(o, Symbol.toStringTag, 'Tag')
}
// Plain writes do not redefine the methods.
const { toString, valueOf } = Object.prototype
Object.prototype.toString = () => 'w', both()
Object.prototype.toString = toString, both()
Object.prototype.valueOf = () => 9, both()
Object.prototype.valueOf = valueOf, both()
// A prototype with a layout, own methods and new prototypes.
y = Object.assign(Object.create({ z: 1 }), { a: 1 }), both()
Object.getPrototypeOf(y).toString = () => 'direct', both()
y = new Node, y.valueOf = () => 0, both()
y = new Node, y[Symbol.toStringTag] = 'own', both()
y = new Node, both(), Object.setPrototypeOf(y, { valueOf: () => 1 }), both()
y = new Node, both(), Object.setPrototypeOf(Base.prototype, { toString: () => 'far' }), both()
Object.setPrototypeOf(Base.prototype, null), both()
Object.setPrototypeOf(Base.prototype, Object.prototype), both()
y = Object.create(null), y.a = 1, both()
y = Object.freeze(new Node), both()
const table = {}
for (let i = 0; i < 100; i++) table[i % 2 ? x : new Node] = i
add(JSON.stringify(table))
done()
`

// Reads, stores and calls at sites with more layouts than a cache holds.
const megamorphic = String.raw`
let count = 0
const churn = () => { let a; for (let i = 0; i < 300; i++) a = [i, { i }]; return a.length }
const kinds = Array.from({ length: 14 }, (_, i) => {
  const F = Function('v', 'this.a' + i + ' = 1; this.k = v; this.n = null')
  F.prototype.walk = function (d) { return this.k + d + i }
  if (i === 5) Object.defineProperty(F.prototype, 'g', { get() { count++; churn(); return this.k * 2 } })
  else F.prototype.g = i
  if (i === 3) Object.defineProperty(F.prototype, 'bad', { get() { throw new RangeError } })
  if (i === 6) Object.defineProperty(F.prototype, 'w', { get() { return this.k }, set(v) { count++; churn(); if (v === 9) throw new RangeError; this.k = v }, configurable: true })
  return F
})
const inner = o => o.k
const one = (o, d) => o.k + o.g + (o.walk ? o.walk(d) : 0)
const sum = (list, d) => { let s = 0; for (let i = 0; i < list.length; i++) { const o = list[i]; s += inner(o); if (o.g > 3) s -= o.g; s += one(o, d) } return s }
const caught = (o, v) => { let r = 0; try { r = o.k; r += o.bad; r += o.k } catch (e) { r = r + e.name } try { o.w = v; r += '/' + o.w } catch (e) { r += e.name + o?.k } return r }
const setter = (o, v) => { let r = v; if (v > 4) r = -v; o.w = r; if (r < 0) o.w = v; return o.w + r }
const objects = Array.from({ length: 56 }, (_, i) => new kinds[i % 14](i))
const round = n => {
  for (let i = 0; i < n; i++) {
    const o = pick(objects), v = rnd(12)
    add(sum(objects, i & 7)), add(caught(o, v)), add(attempt(() => setter(o, v)))
  }
}
round(300)
kinds[2].prototype.g = 100, round(30)
objects[4].walk = () => 1e6, round(30)
delete kinds[7].prototype.g, round(30)
Object.prototype.g = 5, round(30)
delete Object.prototype.g, round(30)
Object.defineProperty(kinds[6].prototype, 'w', { value: 3, writable: false }), round(30)
Object.setPrototypeOf(kinds[8].prototype, { get g() { return 0.5 } }), round(30)
for (const odd of [null, undefined, 5, 'text', [1], () => 1, Object.create(null), new Proxy({ k: 2 }, {})]) {
  objects[7] = odd
  add(attempt(() => sum(objects, 1))), add(attempt(() => caught(odd, 1))), add(attempt(() => setter(odd, 1)))
}
add(count)
done()
`

// Keyed access with every kind of receiver, key and value.
const keyed = String.raw`
let calls = 0
const churn = () => { let a; for (let i = 0; i < 200; i++) a = [i, { i }]; return a.length }
class Setter { get v() { calls++; return this.u } set v(x) { if (x === 77) throw new RangeError; calls++; this.u = x } }
const mix = (o, k, v, n) => {
  let s = 0
  if (n > 2) s = s + n | 0
  const old = o[k]
  o[k] = v
  if (typeof old === 'number') s = s + old
  o.v = s
  return [s, view(o[k]), view(o.v)].join('/')
}
const strict = (o, k, v) => { 'use strict'; const r = o[k]; o[k] = v; return [view(r), view(o[k])].join('/') }
const caught = (o, k, v) => { let y = 1, z = v; try { y = 2; o[k] = v; y = 3; z = o[k]; o.v = z } catch (e) { return [y, view(z), e.name].join() } return [y, view(z)].join() }
const inner = (o, k) => o[k]
const outer = (a, k, n) => { let r = 0; for (let i = 0; i < n; i++) r = r + inner(a[i & 7], k) + 1; return view(r) }
const fill = (a, n, v) => { const r = []; for (let i = 0; i < n; i++) { r[i] = v; a[a.length] = i & 1 ? v : i } return r.length + view(a[a.length - 1]) + a.length }
const key = { toString() { calls++; churn(); return 'kk' } }, bad = { toString() { throw new EvalError } }, symbol = Symbol('q')
const make = [
  () => new Setter, () => ({ a: 1 }), () => [1, 2, 3], () => [1.5, , 2.5, -0], () => ['a', {}, null], () => Object.freeze([1, 2]),
  () => Object.seal([1, 2]), () => Object.preventExtensions([1]), () => Object.freeze({ a: 1, k3: 4 }), () => Object.assign(Object.create(null), { b: 2 }),
  () => new Float64Array(4), () => new Uint8Array(4), () => new Map, () => () => 1, () => { const a = [1, 2]; a[5000] = 3; return a },
  () => Object.create({ set zz(v) { calls += 2 }, get zz() { return 9 } }), () => Object.setPrototypeOf([1, 2, , 4], { __proto__: Array.prototype, 2: 'far' }),
  () => 'text', () => 5, () => null, () => undefined,
  () => new Proxy({ a: 3 }, { get(t, k) { calls++; return t[k] }, set(t, k, v) { calls++; t[k] = v; return k !== 'a' } })
]
const keys = ['a', 'b', 'zz', 0, 1, 2, 3, 2.5, -0, -1, 'k3', 'x' + 1, '1', 100, 4294967295, key, symbol, NaN, undefined, null, bad, 'v', true]
const values = [1, 7, -0, NaN, 0.5, 2 ** 31, 'text', undefined, null, 77, { q: 1 }, true]
const round = (n, makes, some, few) => {
  for (let i = 0; i < n; i++) {
    const o = make[rnd(makes)](), k = keys[rnd(some)], v = values[rnd(few)]
    add(attempt(() => mix(o, k, v, i & 7))), add(attempt(() => strict(o, k, v))), add(attempt(() => caught(o, k, v)))
    if (i % 50 === 0) add(attempt(() => outer(Array.from({ length: 8 }, () => make[rnd(makes)]()), k, 100))), add(attempt(() => fill([1, 2], rnd(40), v)))
  }
}
round(3000, 3, 6, 4)
round(6000, 7, 12, 8)
round(6000, make.length, keys.length, values.length)
Object.prototype[3] = 'proto', round(1000, 8, 12, 12), delete Object.prototype[3]
Object.defineProperty(Object.prototype, 'b', { get() { calls++; return 8 }, set(v) { calls += 3 }, configurable: true })
round(1000, make.length, keys.length, values.length)
delete Object.prototype.b
round(1000, make.length, keys.length, values.length)
add(calls)
done()
`

// Names made at run time on objects that grow, shrink and change prototype.
const names = String.raw`
const name = n => pick(['a', 'b', 'key', 'длинный', 'x'.repeat(20)]) + n
const get = (o, k) => o[k]
const has = (t, k) => { if (t[k] !== undefined) return false; t[k] = k.length; return true }
for (let n = 0; n < 60; n++) {
  const proto = pick([Object.prototype, null, { a1: 'far', get b2() { return this.a3 } }]), o = Object.create(proto), size = pick([3, 7, 8, 9, 40, 300])
  for (let i = 0; i < 400; i++) {
    const k = name(rnd(size))
    add(view(attempt(() => get(o, k)))), add(has(o, name(rnd(size))))
    if (!rnd(9)) add(delete o[name(rnd(size))])
    if (!rnd(40)) Object.defineProperty(o, name(rnd(size)), pick([{ get() { return size }, configurable: true }, { value: i, configurable: true }, { value: i, writable: true, enumerable: true, configurable: true }]))
    if (i === 200 && !rnd(3)) Object.setPrototypeOf(o, { a1: 'new', key2: 2 })
  }
  if (!rnd(4)) Object.prototype.b3 = n
  add(Object.keys(o).join())
}
done()
`

// Short-circuit conditions that share arms, and comparisons as values.
const conditions = String.raw`
let calls = 0
const o1 = { k: 1 }, o2 = { k: 2 }, truthy = x => { calls++; return x > 3 }
class Test { isSet() { return this.t != null } same(o) { return this == o } }
const set = new Test, unset = new Test
set.t = {}, unset.t = null
const leaf = () => pick(['a', 'b', 'c', 'a == b', 'a != c', 'b === c', 'a !== b', 'a == null', 'c != undefined', '!a', '!b', 'truthy(c)', 'n > 3', 'n < i', 'a < b'])
const test = d => d && rnd(4) ? (rnd(5) ? '' : '!') + '(' + test(d - 1) + pick([' || ', ' && ']) + test(d - 1) + ')' : leaf()
const step = d => {
  switch (rnd(d ? 8 : 4)) {
    case 0: return 'r = r + ' + (1 + rnd(9)) + ' | 0;'
    case 1: return 'v = ' + test(2) + ';'
    case 2: return 'n++;'
    case 3: return 'o1.k = r;'
    case 4: return 'if (' + test(2) + ') { if (n > 90) break; ' + block(d - 1) + '}'
    default: return 'if (' + test(2) + ') { ' + block(d - 1) + '} else { ' + block(d - 1) + '}'
  }
}
const block = d => { let r = ''; for (let n = 1 + rnd(3); n--;) r += step(d) + ' '; return r }
const values = [o1, o2, 0, 1, 4, -0, NaN, '', 'a', 'ab', '4', null, undefined, true, false, [], 2n, 0n, Symbol.iterator, set, unset]
for (let n = 0; n < 250; n++) {
  const body = 'let r = 0, v = 0, i = 5; do { ' + block(2) + '} while (' + (rnd(2) ? 'false' : 'i-- > 0') + '); return [r, n, typeof v, typeof v === "object" ? 0 : String(v)].join()'
  add(body)
  const f = Function('truthy', 'o1', 'return function (a, b, c, n) { ' + body + ' }')(truthy, o1)
  for (let i = 0; i < 700; i++) {
    const few = i < 200 ? 2 : i < 400 ? 6 : values.length
    add(attempt(() => f(values[rnd(few)], values[rnd(few)], values[rnd(few)], rnd(8))))
  }
  const x = rnd(2) ? set : unset, y = pick([set, unset, null])
  add(attempt(() => [x.isSet(), y.isSet(), x.same(y), x.isSet() && !y.isSet()].join()))
}
add(calls)
done()
`

export default { conversions, megamorphic, keyed, names, conditions }
