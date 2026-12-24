import assert from 'node:assert/strict'
import { run } from './run.mjs'

const sort = String.raw`
for (const n of [0, 1, 2, 3, 5, 10, 11, 16, 17, 32, 33, 100, 1000, 20000, 300000]) {
  const a = Array.from({ length: n }, () => rnd(n)), saw = a.map((v, i) => i % 100), by = (x, y) => x - y
  add(a.slice().sort(by).join()), add(a.slice().sort().join()), add(a.toSorted((x, y) => y - x).join())
  add(a.map((v, i) => ({ v: v % 10, i })).sort((x, y) => x.v - y.v).map(o => o.i).join())
  add(saw.sort(by).join()), add(saw.sort(by).reverse().sort(by).join()), add(saw.fill(1).sort(by).join())
  add(new Float64Array(a.map(v => v % 9 ? v / 3 - n / 6 : pick([-0, 0, NaN, -Infinity]))).sort().map(v => 1 / v).join())
  add(Int32Array.from(a).sort((x, y) => y - x).join()), add(Uint8Array.from(a).sort().join())
  add(BigInt64Array.from(a, v => BigInt(v - (n >> 1))).sort().join())
  if (n > 1000) continue
  // The order is not defined for these comparators, but the elements must survive.
  for (const bad of [(x, y) => x < y, () => NaN, () => 1, () => -1, (x, y) => (x * 7 + y) % 3 - 1, (x, y) => (x & 1) - (y & 1) || y - x])
    add(a.slice().sort(bad).sort(by).join())
  add(attempt(() => a.slice().sort(() => { throw new RangeError }).length))
  const b = a.slice()
  add(attempt(() => b.sort((x, y) => { (x ^ y) & 4 ? b.push(1) : b.pop(); return x - y }).length >= 0))
  const c = a.slice()
  add(attempt(() => c.sort((x, y) => { c.length = 0; return x - y }).length >= 0))
}
// Runs that are sorted, reversed, nearly sorted or equal, and the text order of numbers.
for (let r = 0; r < 2000; r++) {
  const n = rnd(rnd(4) ? 12 : 90)
  const make = pick([i => i, i => n - i, i => rnd(5), i => i % 9 ? i : rnd(n), i => rnd(1e6) / 8, i => pick([0, -0, NaN, Infinity, -5, 1e21, 1e-7]), i => i >> 1, i => (n - i) >> 1, i => i % 7])
  const a = Array.from({ length: n }, (_, i) => make(i)), show = a => a.map(x => Object.is(x, -0) ? '-0' : x).join()
  // NaN has no consistent order with a comparator.
  add(show(a.map((v, i) => ({ v: v == v ? v : 0, i })).sort((x, y) => x.v < y.v ? -1 : x.v > y.v ? 1 : 0).map(o => o.i))), add(show(a.toSorted()))
  if (n > 3) a[1] = undefined, delete a[2]
  add(show(a.sort())), add(Object.keys(a).length)
}
const mixed = [3, 'b', undefined, , null, NaN, -0, 0, 'a', 10, 9, 1n, {}, [2], true, 'B', '10', , undefined, 1e21, -1]
add(mixed.slice().sort().map(String).join()), add(Object.keys(mixed.slice().sort()).join())
add(mixed.slice().sort((x, y) => String(y) < String(x) ? -1 : 1).map(String).join())
add(attempt(() => [1, Symbol()].sort()))
const like = { length: 6, 0: 'c', 2: 'a', 4: 'b', 9: 'z' }
add(JSON.stringify(Array.prototype.sort.call(like)))
const sparse = []
sparse[1e6] = 1, sparse[5] = 3, sparse[70000] = 2
add(Object.keys(sparse.sort()).join())
const words = Array.from({ length: 3000 }, () => String.fromCharCode(...Array.from({ length: rnd(4) }, () => pick([97, 98, 0xe9, 0xd83d, 0xde00, 0xffff, 0x4e2d, 0]))))
add(words.slice().sort().map(escape).join()), add(words.sort((x, y) => x.localeCompare(y, 'en')).length)
done()
`

const arrays = String.raw`
// Warm a fresh loop for each nonnumeric lane and scalar tail.
const warm = Array(70000).fill(1.25)
for (let i = 0; i < 16; i++) {
  const total = Function('a', 'let s = ' + i + '; for (let j = 0; j < a.length; j++) s += a[j]; return s')
  add(total(warm))
  const a = Array(56 + (i & 7)).fill(1.25)
  a[i < 8 ? 48 + i : a.length - 1] = { valueOf() { return 7 } }
  add(total(a))
}
// Random operations on arrays with holes, mixed element types and an indexed prototype.
const value = () => pick([rnd(100), rnd(100), rnd(1000) / 8, -0, 'k' + rnd(5), undefined, null, NaN, 2 ** 31, true, [rnd(3)]])
const shape = a => a.length + '|' + Object.keys(a) + '|' + a.join()
for (let round = 0; round < 120; round++) {
  let a = rnd(2) ? [] : Array.from({ length: rnd(40) }, value)
  if (round == 80) Array.prototype[2] = 'P', Object.prototype[5] = 'Q'
  if (round == 100) delete Array.prototype[2], delete Object.prototype[5]
  for (let i = 0; i < 80; i++) {
    const n = a.length, p = rnd(n + 3) - 1, q = rnd(n + 3) - 1
    add(attempt(() => {
      switch (rnd(30)) {
        case 0: return a.push(value(), value())
        case 1: return a.pop()
        case 2: return a.shift()
        case 3: return a.unshift(value(), value())
        case 4: return a.splice(p, rnd(4), value(), value())
        case 5: return a.splice(p, rnd(4))
        case 6: return a.reverse().length
        case 7: return a.length = rnd(n + 10)
        case 8: return a[rnd(n + 20)] = value()
        case 9: return delete a[p]
        case 10: return a.fill(value(), p, q).length
        case 11: return a.copyWithin(p, q, rnd(n + 1)).length
        case 12: return a.sort().length
        case 13: return (a = a.concat(value(), [value(), , value()], a.slice(p, q))).length > 300 ? a.length = 40 : 0
        case 14: return (a = a.slice(p, q)).length
        case 15: return [a.indexOf(value()), a.lastIndexOf(value(), p), a.includes(undefined, p), a.indexOf(a[q])]
        case 16: return [a.at(p), a.find(x => x > 50), a.findLastIndex(x => x === undefined), a.some(x => x === null), a.every(x => x !== 'k1')]
        case 17: return (a = a.flat()).length
        case 18: return shape(a.with(p, value()))
        case 19: return (a = a.toSpliced(p, 1, value())).length
        case 20: return (a = rnd(2) ? a.toSorted() : a.toReversed()).length
        case 21: return [a.map(x => x).length, shape(a.filter(x => x)), a.reduce((s, x) => s + x, ''), a.reduceRight((s, x) => s + x, '')]
        case 22: return [[...a.keys()].length, [...a].join(), Array.from(a.entries()).join(), Object.entries(a).length]
        case 23: return JSON.stringify(a)
        case 24: return (a = pick([Array.from(a), [...a], Array.of(...a), a.concat()])).length
        case 25: return a.length = pick([0, n >> 1, n])
        case 26: return a[n] = value()
        case 27: { let s = ''; for (const v of a) s += v; a.forEach((v, k) => s += k); return s + Object.keys(a) }
        case 28: return rnd(40) ? 0 : Object.defineProperty(a, n >> 1, { get: () => 7, set(v) {}, configurable: true, enumerable: true }).length
        default: return a.flatMap((x, k) => k & 1 ? [x, k] : []).join()
      }
    }))
    add(shape(a))
  }
}
// Queue and stack patterns at scale.
const queue = []
let sum = 0
for (let i = 0; i < 20000; i++) { queue.push(i, i + 0.5); sum += queue.shift() }
add(sum), add(queue.length)
for (let i = 0; i < 2000; i++) queue.unshift(i)
add(queue.length), add(queue[0] + queue[2000])
const big = Array.from({ length: 200000 }, (v, i) => i)
add(big.splice(1000, 150000).length), add(big.length), add(big.indexOf(199999)), add(big.lastIndexOf(0)), add(big.reverse()[0])
add(big.concat(big, big).length), add(big.slice(-5).join()), add(big.join('').length), add(big.flatMap(x => [x, [x]]).length)
big.length = 3, add(big.join()), add(new Array(5).concat([, 1], new Array(3)).length)
// Exercise short and overlapping moves, both with and without spare capacity.
function expand(a, i, item) {
  a.splice(i, 1, item, i, item)
}
for (let i = 0; i < 10000; i++) expand([0, 1, 2], 1, i)
for (let n = 1; n <= 65; n++) {
  const a = Array.from({ length: n }, (_, i) => i)
  if (n > 3) delete a[3]
  expand(a, 0, 'x')
  expand(a, 1, 'y')
  add(shape(a))
}
// Even a discarded splice must observe both constructor and species changes.
const batch = [1, 2, 3], species = Object.getOwnPropertyDescriptor(Array, Symbol.species)
let reads = 0
function edit(n) {
  for (let i = 0; i < n; i++) batch.splice(1, 1, i)
  add(reads)
}
edit(50000)
Array.prototype.constructor = { get [Symbol.species]() { reads++; return Array } }
edit(20)
Array.prototype.constructor = Array
edit(20)
Object.defineProperty(Array, Symbol.species, { configurable: true, get() { reads++; return Array } })
edit(20)
Object.defineProperty(Array, Symbol.species, species)
edit(20)
delete Array.prototype.constructor
Object.defineProperty(Array.prototype, 'constructor', { get() { reads++; return Array } })
edit(20)
done()
`

const collections = String.raw`
const objects = Array.from({ length: 50 }, (v, i) => ({ i })), m = new Map, s = new Set
const key = () => pick([rnd(5000), rnd(100) / 4, -0, NaN, 'k' + rnd(3000), String(rnd(100)), 'a'.repeat(rnd(4)) + 'b', null, undefined,
  true, BigInt(rnd(50)), pick(objects), 2 ** 31 + rnd(9), -rnd(99), 1e300, Symbol.iterator, rnd(9) + 0.0])
const show = k => typeof k == 'object' && k ? 'o' + k.i : typeof k + String(k)
for (let i = 0; i < 300000; i++) {
  const k = key()
  switch (rnd(8)) {
    case 0: case 1: case 2: case 3: m.set(k, i), s.add(k); break
    case 4: add(m.delete(k)), add(s.delete(k)); break
    case 5: add(m.get(k)), add(s.has(k)); break
    case 6: {
      let n = 0
      for (const [k] of m) { if (n++ > 60) break; n % 3 ? n % 5 || m.set('new' + i + n, 1) : m.delete(k) }
      for (const k of s) { if (n-- < 30) break; n % 4 ? s.add(n + i) : s.delete(k) }
      break
    }
    default: rnd(30000) || (m.clear(), s.clear())
  }
  if (i % 10007 == 0) add(m.size + ' ' + s.size + Array.from(m, ([k, v]) => show(k) + v) + Array.from(s, show))
}
const ints = new Map, strings = new Set
for (let i = 0; i < 1000000; i++) ints.set(i * 7919 % 1000003, i)
for (let i = 0; i < 1000000; i += 2) ints.delete(i)
let sum = 0
for (const [k, v] of ints) sum += k ^ v
add(sum), add(ints.size), add(ints.get(999999)), add(ints.keys().next().value)
for (let i = 0; i < 200000; i++) strings.add('s' + i % 150000), strings.add(('s' + i).slice(0, 4))
add(strings.size), add(strings.has('s' + 149999)), add(strings.has(['s', '14'].join('')))
const sets = Array.from({ length: 30 }, () => new Set(Array.from({ length: rnd(60) }, () => rnd(40))))
for (const a of sets) for (const b of sets) add([[...a.union(b)], [...a.intersection(b)], [...a.difference(b)],
  [...a.symmetricDifference(b)], a.isSubsetOf(b), a.isSupersetOf(b), a.isDisjointFrom(b)].join('|'))
add(JSON.stringify(Object.groupBy(objects, o => o.i % 7))), add([...Map.groupBy(objects, o => o.i % 3 ? -0 : NaN).keys()].join())
const weak = new WeakMap, refs = objects.map(o => [o, {}])
for (let i = 0; i < 200000; i++) weak.set(i % 3 ? {} : pick(refs)[0], i)
add(refs.filter(([o]) => weak.has(o)).length)
done()
`

const queues = String.raw`
// Move the start of an array and compare it with a plain copy.
const values = [i => i, i => i / 2, i => ({ toString: () => 'o' + i }), i => 's' + i, i => i % 7 ? i : undefined]
for (let r = 0; r < 300; r++) {
  const make = values[r % 5], a = Array.from({ length: rnd(80) }, (_, i) => make(i))
  if (r % 7 == 3) delete a[5]
  for (let i = 0; i < 300; i++) {
    const n = rnd(9)
    if (n < 3) add(String(a.shift()))
    else if (n < 5) a.push(make(i))
    else if (n == 5) a.unshift(make(i))
    else if (n == 6 && a.length > 3) a[rnd(3)] = make(i + 9)
    else if (n == 7) a.splice(rnd(9), 2, make(i), make(i), make(i))
    else if (n == 8) {
      let s = 0
      for (let j = 0; j < a.length; j++) s += typeof a[j] == 'number' ? a[j] : 1
      add(s), a.reverse()
      if (rnd(5) == 0) a.length >>= 1
    }
  }
  add(a.join()), add(Object.keys(a).length)
}
const literal = () => [1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18]
const moved = literal()
moved.shift(), moved.shift(), moved[0] = 50
add(moved.join()), add(literal().join()), add(attempt(() => Object.freeze(moved).shift()))
const queue = Array.from({ length: 30000 }, (_, i) => i)
let sum = 0
for (let i = 0; i < 100000; i++) queue.push({ i }), sum += typeof queue.shift() == 'number' ? 1 : 2
add(sum), add(queue[0].i)
// Copy whole arrays in spreads and Array.from.
const show = a => a.length + ':' + a.map(x => typeof x + Object.is(x, -0) + x).join() + Object.keys(a).length
const ints = Array.from({ length: 300 }, (_, i) => i)
for (let k = 0; k < 200; k++) for (let i = 0; i < 300; i++) sum += ints[i] | 0
const sources = [[], [1], [1.5, -0, NaN], [, 1, ,], ['a', {}, null, undefined], Array(70), ints, ints.map(x => x / 4)]
for (let r = 0; r < 50; r++) for (const s of sources) {
  const c = [...s]
  c.push(1.5, 't'), c[0] = 7
  add([[...s], [1, ...s, 2], [...s, ...s, 'x'], Array.from(s), c, s].map(show).join())
}
Array.prototype[1] = 'P', add(show([...sources[3]])), delete Array.prototype[1]
class Sub extends Array {}
add(Sub.from([1, 2]) instanceof Sub), add((function (...a) { return a.length })(...ints, ...sources[2]))
done()
`

const steps = String.raw`
// Iterate with built-in, replaced and removed iterator methods.
const show = x => add(typeof x == 'object' ? JSON.stringify(x) : x)
const proto = Object.getPrototypeOf([].values()), next = proto.next, method = Array.prototype[Symbol.iterator]
let calls = 0
const all = () => {
  const [x, , y = 5, ...rest] = [1, 2, undefined, 4, 5]
  let p = 1, q = 2;
  [p, q] = [q, p]
  show([x, y, rest, p, q]), show([...[1, 2].entries()]), show(Array.from(new Map([[1, 2]]).entries())), show([...new Set([3]).entries()])
  for (const [k, v] of ['a', 'b'].entries()) show([k, v])
  for (const k of new Uint8Array(3).keys()) show(k)
  show([1, 2, 3].values().map(x => x * 2).filter(x => x > 2).take(5).toArray())
  show(calls)
}
all()
proto.next = function () { calls++; return next.call(this) }, all(), proto.next = next, all()
Array.prototype[Symbol.iterator] = function () { calls++; return method.call(this) }, all(), Array.prototype[Symbol.iterator] = method, all()
delete Array.prototype[Symbol.iterator], show(attempt(() => { const [x] = [1] }))
Object.defineProperty(Array.prototype, Symbol.iterator, { get() { calls++; return method }, configurable: true }), all()
Object.defineProperty(Array.prototype, Symbol.iterator, { value: method, writable: true, configurable: true }), all()
const own = [1, 2]
own[Symbol.iterator] = function* () { yield 9 }
show([...own]), show(own.map(x => x))
const it = [1, 2, 3].values()
for (const x of it) { show(x); break }
show(it.next())
const helper = [1, 2].values().map(x => { if (x == 2) throw RangeError(); return x })
show(attempt(() => { for (const x of helper) show(x) })), show(helper.next())
const again = [1].values().map(() => { show(attempt(() => again.next())); return 1 })
show([...again])
const list = [1, 2, 3], entries = list.entries()
for (const [i, v] of entries) { show([i, v]); if (i == 0) list.shift(); if (i == 1) list.push(7, 8) }
list.push(1), show(entries.next())
done()
`

const promises = String.raw`
// Species, combinators and thenables that call back more than once.
const show = (...x) => add(x.join()), key = Symbol.species
const combine = async () => {
  show(await Promise.all([1, Promise.resolve(2), { then(r) { r(3), r(4) } }, new Promise(r => setTimeout(r, 1, 4))]))
  show(JSON.stringify(await Promise.allSettled([1, Promise.reject(2)]))), show(await Promise.any([Promise.reject(1), 5]), await Promise.race([7, 8]))
  show(await Promise.all([1, Promise.reject('x')]).catch(e => e), await Promise.any([Promise.reject('q')]).catch(e => e.name + e.errors))
}
(async () => {
  await combine()
  class P extends Promise {}
  const p = Promise.resolve(1), q = Promise.resolve(2), species = Object.getOwnPropertyDescriptor(Promise, key), test = p => show(p.then(x => x) instanceof P)
  test(p), test(P.resolve(1))
  Object.defineProperty(Promise, key, { get: () => P, configurable: true }), test(p), Object.defineProperty(Promise, key, species), test(p)
  Promise.prototype.constructor = P, test(p), Promise.prototype.constructor = Promise, test(p)
  q.constructor = { [key]: P }, test(q), delete Promise[key], test(p), Object.defineProperty(Promise, key, species)
  Object.setPrototypeOf(q, P.prototype), delete q.constructor, test(q)
  const pairs = [], twice = v => ({ then(a, b) { pairs.push([a, b]), a(v), a(v + 1) } })
  class C { constructor(f) { return new Promise(f) } static resolve(x) { return x } }
  show(await Promise.all.call(C, [twice(1), twice(2)]), pairs[0][0] === pairs[1][0], pairs[0][1] === pairs[1][1], pairs[0][0].length)
  await combine()
  done()
})()
`

export default { sort, arrays, collections, queues, steps, promises }

export function checks() {
  const builtins = `
  const a = [1, 2, NaN, -0, 'ab', 'x' + 'y', , undefined, null, true, {}]
  print(a.indexOf(NaN), a.includes(NaN), a.indexOf(0), a.lastIndexOf(-0), a.indexOf('a' + 'b'), a.indexOf(undefined), a.includes(undefined), a.lastIndexOf(undefined), a.indexOf(a[10]), a.indexOf(1n), [1n, 2n].indexOf(2n), [, 1].includes(undefined))
  const s = [1, 2, 3]
  print(s.indexOf(3, { valueOf() { s.length = 0; return 0 } }), [1, 2].includes(undefined, { valueOf() { return 0 } }))
  for (const T of [Int8Array, Uint8ClampedArray, Int16Array, Float32Array, Float64Array, BigInt64Array]) {
    const t = new T(9), v = T === BigInt64Array ? -5n : 300.5
    t.fill(v, 2, 7)
    print(T.name, Array.from(t).join(), Array.from(t.reverse()).join())
  }
  const ab = new ArrayBuffer(16, { maxByteLength: 32 }), u = new Uint8Array(ab)
  u.fill(7, 0, { valueOf() { ab.resize(4); return 16 } })
  print(u.join(), [1, , 3, 4].fill(9, 1, 3).join(), [1, , 3].reverse().hasOwnProperty(1))
  try { Object.freeze([1, 2]).fill(0) } catch (e) { print(e.name) }
  const o = { a: 1, b: 2, c: 3 }
  print(o.hasOwnProperty('b'), 'c' in o, 'toString' in o, o.propertyIsEnumerable('z'), Object.keys(o).join(), Object.values(o).join(), JSON.stringify({ ...o, d: 4 }))
  function F() { this.p = 1; this['3'] = 2; this.q = 3 }
  const f = new F(), r = []
  for (const k in f) r.push(k)
  for (const k in o) { r.push(k); if (k === 'a') delete o.b }
  print(r.join(), Object.keys({ ...f }).join(), JSON.stringify(Object.assign({}, f)))
  const c = { ...o }
  c.x = 1
  print(JSON.stringify(c), JSON.stringify(o))
  const sparse = [1]
  sparse[4294967294] = 2
  const cat = [].concat(sparse), holes = [0].concat([1, , 3], [4])
  print(cat.length, cat[4294967294], holes.length, 2 in holes, holes[4])
  try { [0].concat(sparse) } catch (e) { print(e.name) }
  const g = [1]
  Object.defineProperty(g, 3, { get() { return 'g' }, enumerable: true })
  print([].concat(g).join())
  print(Array.from([1, , 3]).join(), Array.from('a\u{1F600}').length, Array.from(new Set([1, 2]), x => x * 2).join())
  const m = new Map([[1, 'a'], [2, 'b']])
  const out = []
  for (const [k, v] of m) { out.push(k + v); if (k === 1) m.set(3, 'c') }
  print(out.join(), [...new Set([1, 2, 2])].join(), JSON.stringify([...m.entries()]))
  const P = Object.getPrototypeOf(''[Symbol.iterator]()), next = P.next
  P.next = () => ({ done: true })
  print([...'ab'].length, Array.from('ab').length)
  P.next = next
`
  const seen = []
  Function('print', builtins)((...args) => seen.push(args.join(' ')))
  assert.equal(run(builtins), seen.join('\n'))

  assert.equal(run(`
  print(new Uint8Array(5000000).length, new Int8Array(4194305).length, new Float64Array(1000000).byteLength)
`), '5000000 4194305 8000000')

  const arrays = `
  const a = []
  for (let i = 4000000; i-- > 0;) a[i] = i
  const b = []
  for (let i = 0; i < 20000000; i++) b.push(i)
  const c = []
  c[100] = 1
  for (let i = 99; i >= 0; i--) c[i] = i
  c.x = 1
  const d = new Array(3000000).fill(7)
  let s = 0
  for (let i = 0; i < a.length; i += 99991) s += a[i]
  print(a.length, s, b.length, b[19999999], c.length, c.join('').length, Object.keys(c).length, d[2999999])
`
  const arrayOut = []
  Function('print', arrays)((...args) => arrayOut.push(args.join(' ')))
  assert.equal(run(arrays), arrayOut.join('\n'))

  // Move overlapping tails with holes, first through growth, then in place.
  assert.equal(run(`
  function insert(a, at, x) { a.splice(at, 0, x) }
  const left = {}, right = {}
  for (let n = 0; n < 1100; n++) {
    const at = n % 5
    const a = new Array(at + n)
    for (let j = 0; j < a.length; j++) if (j % 7) a[j] = j
    insert(a, at, right)
    insert(a, at, left)
    if (a[at] !== left || a[at + 1] !== right || a.length !== n + at + 2) throw n
    for (let j = 0; j < n + at; j++) {
      const k = j < at ? j : j + 2
      if (j % 7 ? a[k] !== j : k in a) throw n
    }
  }
  print('ok')
`), 'ok')

  // Values of integer arrays are falsy only when zero.
  assert.equal(run(`
  function count(a) { let r = 0, s = 0; for (let i = 0; i < 300; i++) { const x = a[i]; s ^= x; if (x) r++ } return r }
  const zeros = [], out = []
  for (let i = 0; i < 300; i++) zeros.push(0)
  for (let i = 0; i < 8; i++) out.push(count(zeros))
  print(out.join(''))
`), '00000000')

  // A shorter array length drops the removed values, also next to named and
  // fixed elements. Growing the array again reads holes.
  assert.equal(run(`
  const held = [], refs = []
  function cut(length, prepare) {
    const a = Array.from({ length: 50 }, () => ({}))
    refs.push(a.map(o => new WeakRef(o)))
    prepare?.(a)
    try { a.length = length } catch {}
    held.push(a)
  }
  cut(0)
  cut(10)
  cut(0, a => { a.name = 1 })
  cut(0, a => { a[1e9] = 1 })
  cut(0, a => Object.defineProperty(a, 20, { value: a[20], configurable: false }))
  let turns = 0, junk = []
  function turn() {
    for (let i = 0; i < 1e6; i++) junk[i & 63] = [i, i]
    if (turns++ < 5) return setTimeout(turn, 0)
    print(refs.map(r => r.filter(w => w.deref()).length).join(), held.map(a => a.length).join())
    held[1].length = 12
    print(11 in held[1], held[1][11], 9 in held[1])
    const n = [1, 2, 3]
    n.length = 1
    n.length = 3
    print(JSON.stringify(n), JSON.stringify([1, 2, 3]))
  }
  turn()
`), `0,10,0,0,21 0,10,0,0,21
false undefined true
[1,null,null] [1,2,3]`)

  // Iterator windows use a private copy, not Array's public species.
  assert.equal(run(`
  Object.defineProperty(Array, Symbol.species, { value: function() { return new Proxy([], {}) } })
  print([1, 2, 3, 4].values().windows(2).toArray().join('|'))
  try { Iterator.zip([[1]], { mode: 'x'.repeat(300) + 'y'.repeat(300) }) } catch (e) { print(e.name) }
`), '1,2|2,3|3,4\nTypeError')

  // Typed arrays: array constructors, a fake length and a null prototype.
  assert.equal(run(String.raw`
  const u = new Uint8Array([1, 2, 3])
  u.constructor = []
  const buffer = new ArrayBuffer(4)
  buffer.constructor = []
  print(u.slice(1).join(), buffer.slice(1).byteLength)
  const source = new Uint8Array(buffer, 0, 2), target = new Uint16Array(buffer)
  source.set([1, 2])
  Object.defineProperty(source, 'length', { value: 1 })
  target.set(source)
  print(target.join())
  const a = Object.setPrototypeOf(new Int8Array(2), null)
  function store(i) { a.y = i; a[5] = i }
  for (let i = 0; i < 3000; i++) store(i)
  print(a.y, Object.hasOwn(a, 'y'), a[5])
  let calls = 0
  Object.defineProperty(String.prototype, '0', { set() { calls++ }, configurable: true })
  for (let i = 0; i < 3000; i++) 'ab'[0] = 1
  print(calls)
  const sparse = [3, 1, 2]
  sparse.length = 2e7
  print(sparse.sort().slice(0, 3).join(), sparse.length)
`), `2,3 3
1,2
2999 true undefined
0
1,2,3 20000000`)

  // Array and string loops step in place until a script changes the protocol.
  assert.equal(run(`
  const array = [][Symbol.iterator]().__proto__, string = ''[Symbol.iterator]().__proto__, base = array.__proto__
  const log = [], { next } = array
  const step = name => {
    let s = name
    for (const x of [1, 2]) s += x
    for (const x of 'ab') { s += x; break }
    const [y] = [3, 4], [z] = 'cd'
    log.push(s + y + z + [...[5, 6]])
  }
  step('plain ')
  array.next = function() { const r = next.call(this); if (!r.done) r.value *= 2; return r }
  step('next ')
  array.next = next
  Object.defineProperty(array, 'next', { get: () => next, configurable: true })
  step('getter ')
  Object.defineProperty(array, 'next', { value: next, writable: true, configurable: true })
  for (const owner of [array, string, base, Object.prototype]) {
    owner.return = function() { log.push('return ' + [...this]); return {} }
    step('')
    delete owner.return
  }
  const seen = []
  Object.setPrototypeOf(array, new Proxy(base, { get(t, k) { seen.push(String(k)); return t[k] } }))
  step('proxy ')
  Object.setPrototypeOf(array, base)
  step('end ')
  print(log.join('|'), seen.join())
`), 'plain 12a3c5,6|next 24a6c10,12|getter 12a3c5,6|return 4|12a3c5,6|return b|return d|12a3c5,6|' +
    'return b|return 4|return d|12a3c5,6|return b|return 4|return d|12a3c5,6|proxy 12a3c5,6|end 12a3c5,6 return')

  // Loops that need integers or doubles share arrays with every kind of write.
  assert.equal(run(`
  function sum(a, s, e) { let t = 0; for (let i = s; i < e; i++) t += a[i]; return t }
  function xor(a, s, e) { let h = 0; for (let i = s; i < e; i += 2) h ^= a[i]; return h }
  const writes = [(a, v) => a.push(v), (a, v) => a[a.length] = v, (a, v) => a[3] = v, (a, v) => a.unshift(v),
    (a, v) => a.splice(2, 1, v), (a, v) => a.fill(v, 1, 3), a => a.pop(), a => a.shift(), a => a.reverse()]
  const out = []
  for (const length of [40, 300]) for (const v of [7, -0, 1.5, 2 ** 31, 'x', undefined]) for (const write of writes) {
    let last
    for (let k = 0; k < 20; k++) {
      const a = Array.from({ length }, (_, i) => i)
      for (let j = 0; j < k % 12; j++) { sum(a, 0, length); xor(a, 0, length) }
      if (k & 1) sum(a, 0, length)
      const r = write(a, v)
      sum(a, 5, 10)
      xor(a, 5, 10)
      const now = a.concat(r).map(x => Object.is(x, -0) ? '-0' : typeof x === 'number' ? x : typeof x).join()
      if (last && last !== now) out.push(write + v)
      last = now
    }
    out.push(last.length)
  }
  print(out.length, out.reduce((a, b) => a + b))
`), '108 79870')

  // A pattern longer than its array reads undefined in compiled code.
  assert.equal(run(`
  const two = it => { const [a, b] = it; return [a, b].join() }
  let bad = 0
  for (let i = 0; i < 1e4; i++) if (two([]) !== ',' || two([i]) !== i + ',' || two('x') !== 'x,') bad++
  print(bad)
`), '0')

  // Array.prototype can be unused when a cached test sees the first array.
  assert.equal(run('const f = x => x instanceof Object; print(f(JSON.parse("{}")), f(JSON.parse("[]")))'), 'true true')

  // Named loads of a pattern keep the null check and the order of its targets.
  assert.equal(run(`
  const log = [], t = { set x(v) { log.push('x' + v) } }
  const source = { get a() { log.push('a') }, get b() { log.push('b'); return 2 } }
  ;({ a: (log.push(1), t).x = (log.push('d'), 9), b: (log.push(2), t).x } = source)
  print(log.join())
  let calls = 0
  for (const f of [({ a }) => a, ({ a: b = 1 }) => b, v => { ({ a: (calls++, t).x } = v) }, ({}) => 0]) try { f(null) } catch (e) { print(e.name) }
  const { 0: first, '-0': minus, length, ...rest } = { 0: 1, '-0': 2, length: 3, z: 4 }
  print(calls, first, minus, length, JSON.stringify(rest))
  const o = { a: 1, b: 2 }, copy = { ...o, c: 3 }
  copy.a = 5
  print(JSON.stringify(o), JSON.stringify(copy))
`), `1,a,d,x9,2,b,x2
TypeError
TypeError
TypeError
TypeError
0 1 2 3 {"z":4}
{"a":1,"b":2} {"a":5,"b":2,"c":3}`)

  // An array that is already being joined gives an empty string. A throw ends the join.
  assert.equal(run(`
  const cycle = [1]
  cycle.push([cycle, 2])
  const again = [1, { toString() { return '<' + again.join() + again + '>' } }, 3]
  const fail = [1, { toString() { throw 5 } }]
  const own = [0, 1]
  own[0] = own
  own.toString = () => 'own'
  let deep = 1, caught = 0
  for (let i = 0; i < 500; i++) deep = [deep]
  for (let i = 0; i < 2000; i++) {
    if (cycle.join('-') !== '1-,2') throw 1
    try { fail.join() } catch { caught++ }
  }
  fail[1] = 2
  print(String(cycle), cycle.toLocaleString(), String(again), String(fail), own.join(), String(deep), [cycle, cycle].join('|'), caught)
`), '1,,2 1,,2 1,<>,3 1,2 own,1 1 1,,2|1,,2 2000')
}
