import assert from 'node:assert/strict'
import { run } from './run.mjs'

const buffers = String.raw`
// Random resize, grow, transfer and view operations. Arguments shrink the buffer while they convert.
const kinds = [Int8Array, Uint8Array, Uint8ClampedArray, Int16Array, Uint16Array, Int32Array, Uint32Array]
for (let i = 0; i < 6000; i++) {
  const max = 8 * rnd(9), len = Math.min(max, 8 * rnd(9)), views = []
  let b = rnd(5) ? new ArrayBuffer(len, { maxByteLength: max }) : rnd(2) ? new ArrayBuffer(len) : new SharedArrayBuffer(len, { maxByteLength: max }), s = ''
  const size = () => pick([0, 8, 16, 24, 32, 40, 64, 3, 80])
  const resize = n => attempt(() => b.resize ? b.resize(n) : b.grow(n))
  const shrink = () => ({ valueOf() { resize(size()); return rnd(4) } })
  const make = () => {
    const K = pick(kinds), off = K.BYTES_PER_ELEMENT * rnd(5)
    return rnd(2) ? new K(b, off) : rnd(2) ? new K(b, off, rnd(5)) : new DataView(b, off, rnd(2) ? undefined : rnd(9))
  }
  for (let n = 0; n < 16; n++) {
    const v = pick(views), w = pick(views), k = rnd(5), x = rnd(300) - 20, op = rnd(30)
    const r = attempt(() => {
      switch (op) {
        case 0: case 1: case 2: return views.push(make())
        case 3: case 4: return resize(size()), b.byteLength
        case 5: { if (rnd(3)) return 'keep'; const old = b; b = b.transfer(rnd(2) ? undefined : size()); return [old.detached, old.byteLength, b.byteLength, b.resizable, b.maxByteLength] }
        case 6: { if (rnd(3)) return 'keep'; b = b.transferToFixedLength(); return b.byteLength }
        case 7: v[k] = x; return v[k]
        case 8: return v.fill(x, shrink(), k + 3).join()
        case 9: return v.set(w, shrink()), v.join()
        case 10: return v.subarray(k, shrink()).length
        case 11: return v.slice(shrink(), 6).join()
        case 12: return v.copyWithin(k, shrink(), 9).join()
        case 13: return [v.at(-1), v.at(shrink())]
        case 14: return [...v].join()
        case 15: return v.indexOf(x, shrink()) + '' + v.includes(0, shrink()) + v.lastIndexOf(0, shrink())
        case 16: return v.map(e => (resize(8 * k), e + 1)).join()
        case 17: return v.sort((p, q) => (resize(24), p - q)).join()
        case 18: return v.getInt16(shrink(), true)
        case 19: return v.setUint32(k, x, shrink()), v.getUint8(k)
        case 20: return v.getInt8(k)
        case 21: return Object.keys(v).join() + (k in v) + Object.hasOwn(v, k)
        case 22: return v.with(shrink(), x).join()
        case 23: return v.toReversed().join() + v.toSorted().join()
        case 24: return Array.prototype.concat.call([], v).length + '' + JSON.stringify(v).length
        case 25: return new v.constructor(w).join()
        case 26: return b.slice(shrink(), size()).byteLength
        case 27: return Atomics.add(v, shrink(), 1) + ':' + Atomics.load(v, k)
        case 28: return v.entries().next().value + '' + v.reduce((a, e) => a + e, 0) + v.findLast(e => e)
        default: return [v.join && [v.length, v.byteLength, v.byteOffset], b.byteLength, b.maxByteLength, b.resizable ?? b.growable, b.detached]
      }
    })
    s += op + ':' + r + ' '
  }
  // DataView byteLength and byteOffset are left out: the specification changed what they do out of bounds.
  add(s + views.map(v => attempt(() => v.join ? v.join() : v.getInt8(0))).join('|'))
}
done()
`

// Hot DataView methods check the receiver, offset and byte order in place.
const dataview = String.raw`
const kinds = ['Int8', 'Uint8', 'Int16', 'Uint16', 'Int32', 'Uint32', 'Float32', 'Float64', 'BigInt64', 'BigUint64']
const buffer = new ArrayBuffer(64, { maxByteLength: 128 }), bytes = new Uint8Array(buffer), views = [new DataView(buffer), new DataView(buffer, 3), new DataView(buffer, 5, 20), new DataView(new ArrayBuffer(24))]
const values = [0, -0, 1, -1, 127, 128, 255, 256, 32768, 65535, -32769, 2 ** 31, -(2 ** 31), 2 ** 32 + 5, 2 ** 53, 1.5, -1.5, 0.1, NaN, Infinity, -Infinity, 1e300]
const offsets = [0, 1, 7, 8, 12, 16, 19, 23, 56, 60, 61, 63, 64, 127, 128, -1, -0.5, 1.9, NaN, 2 ** 32, 2 ** 31, '4', undefined, null, { valueOf() { return 2 } }]
const same = x => Object.is(x, -0) ? '-0' : String(x)
// The bytes of a stored NaN can differ.
const solid = (kind, x) => kind[0] === 'F' && Number(x) !== Number(x) ? 3 : x
for (const kind of kinds) {
  const big = kind[0] === 'B'
  const make = (...body) => new Function('v', 'o', 'x', 'e', 'let r; for (let i = 0; i < 3; i++) { ' + body.join('') + ' } return r')
  const get = [make('r = v.get', kind, '(o)'), make('r = v.get', kind, '(o, true)'), make('r = v.get', kind, '(o, false)'), make('r = v.get', kind, '(o, e)'), make('r = v.get', kind, '(o + i - i, e)')]
  const set = [make('r = v.set', kind, '(o, x)'), make('r = v.set', kind, '(o, x, true)'), make('r = v.set', kind, '(o, x, e)')]
  for (let i = 0; i < 2000; i++) {
    const v = views[i % 4], o = i % 13, x = big ? BigInt(i * 7919) : solid(kind, values[i % values.length]), e = i % 3 === 0
    set[i % 3](v, o, x, e)
    add(get.map(f => same(f(v, o, 0, e))).join())
  }
  add(bytes.join())
  // Then the same code meets offsets, values and flags of other types.
  for (const o of offsets) for (const e of [true, false, undefined, null, 0, 1, '', 'x', {}]) {
    const v = views[rnd(4)], x = big ? pick([1n, -1n, 2n ** 70n, true, '12']) : pick([...values, '7', null, undefined, true, { valueOf() { return 9 } }].map(x => solid(kind, x)))
    for (const f of set) add(attempt(() => same(f(v, o, x, e))))
    for (const f of get) add(attempt(() => same(f(v, o, 0, e))))
  }
  add(bytes.join())
  for (const v of [{}, null, bytes, Object.create(views[0]), new Proxy(views[0], {}), 5]) for (const f of [...get, ...set]) add(attempt(() => same(f(v, 0, big ? 1n : 1, true))))
}
// Resizing, detaching and a replaced method.
const read = (v, o) => v.getInt32(o, true), write = (v, o, x) => v.setInt32(o, x, true)
const track = new DataView(buffer), fixed = new DataView(buffer, 40, 16)
for (let i = 0; i < 3000; i++) write(track, i % 60, i), add(read(track, i % 60) + read(fixed, i % 12))
for (const size of [128, 50, 40, 64, 0, 4, 64]) {
  buffer.resize(size)
  for (const v of [track, fixed]) for (const o of [0, 12, 36, 46, 60, 124]) add(attempt(() => read(v, o))), add(attempt(() => write(v, o, size + o)))
}
const order = []
write(track, 0, { valueOf() { order.push('value'); return 1 } }), add(attempt(() => write(track, { valueOf() { order.push('offset'); buffer.resize(2); return 0 } }, 7))), add(order)
buffer.resize(64)
const moved = new DataView(new ArrayBuffer(32))
write(moved, 4, 99), add(read(moved, 4)), structuredCloneOrTransfer(moved.buffer)
function structuredCloneOrTransfer(b) { b.transfer() }
add(attempt(() => read(moved, 4))), add(attempt(() => write(moved, 4, 1)))
const special = new DataView(new ArrayBuffer(16))
const nan = i => { special.setUint32(0, 0xfff80000 + i), special.setUint32(4, i); return special.getFloat64(0) }
for (let i = 0; i < 3000; i++) { const x = nan(i * 97 & 0x7ffff); add(typeof x + x) }
const nan32 = i => { special.setUint32(0, 0xffc00000 + i); return special.getFloat32(0) }
for (let i = 0; i < 3000; i++) { const x = nan32(i * 97 & 0x3fffff); add(typeof x + x) }
const original = DataView.prototype.getInt32
DataView.prototype.getInt32 = function (o) { return 'patched' + o }
add(read(track, 4)), DataView.prototype.getInt32 = original, add(read(track, 4))
done()
`

export default { buffers, dataview }

export function checks() {
  assert.equal(run(`
  const clone = globalThis.structuredClone
  print(clone.name, clone.length, clone === structuredClone)
  const item = { value: 1 }, list = [item, , undefined, item]
  list.self = list
  const copy = clone(list)
  copy[0].value++
  print(copy !== list, copy.self === copy, copy[0] === copy[3], item.value, copy[3].value)
  print(copy.length, 1 in copy, 2 in copy, copy[2])
  for (const v of [null, undefined, false, true, NaN, -0, Infinity, 42n, 'abc']) {
    if (!Object.is(clone(v), v)) throw 1
  }
  class Point { x = 3 }
  const point = new Point()
  Object.defineProperty(point, 'hidden', { value: () => {} })
  point[Symbol()] = Symbol()
  const p = clone(point)
  print(Object.getPrototypeOf(p) === Object.prototype, Object.keys(p), p.x)
  const obj = { get first() { delete this.last; return 4 }, last: 5, ['__proto__']: item }
  const o = clone(obj)
  print(Object.keys(o), o.first, o.__proto__.value, Object.getPrototypeOf(o) === Object.prototype)
`), `structuredClone 1 true
true true true 1 2
4 false true undefined
true x 3
first,__proto__ 4 1 true`)

  assert.equal(run(`
  const key = {}, map = new Map(), set = new Set([map, key])
  map.set(key, set)
  map.set(map, { get x() { map.clear(); return 7 } })
  map.set('end', key)
  const re = /abc/gi
  re.lastIndex = 2
  const error = new TypeError('oops', { cause: key })
  const c = structuredClone({ key, map, set, re, error, date: new Date(42), box: Object(42n) })
  print(c.key !== key, c.map.get(c.key) === c.set, c.set.has(c.map), c.set.has(c.key))
  print(c.map.get(c.map).x, c.map.get('end') === c.key, map.size)
  print(c.re.source, c.re.flags, c.re.lastIndex, c.date.getTime(), c.box.valueOf() === 42n)
  print(c.error instanceof TypeError, c.error.message, c.error.cause === c.key)
`), `true true true true
7 true 0
abc gi 0 42 true
true oops true`)

  assert.equal(run(`
  const b = new ArrayBuffer(12, { maxByteLength: 32 })
  const a = new Uint8Array(b, 2), d = new DataView(b, 2, 4)
  a[0] = 15
  const c = structuredClone({ a, d, b })
  print(c.a.buffer === c.b, c.d.buffer === c.b, c.a.byteOffset, c.d.getUint8(0))
  c.b.resize(20)
  c.a[0]++
  print(c.a.length, c.d.byteLength, c.d.getUint8(0), a[0])
  const extra = new ArrayBuffer(1)
  const moved = structuredClone({ a, b, get tail() {
    b.resize(16)
    a[0] = 42
    return new Uint8Array(b, 12)
  } }, { transfer: new Set([b, extra]) })
  print(moved.a.buffer === moved.b, moved.a[0], moved.b.maxByteLength, moved.tail.length)
  print(a.length, b.detached, extra.detached)
  const shared = new Uint8Array(new SharedArrayBuffer(4))
  const other = structuredClone(shared)
  other[0] = 9
  print(shared.buffer !== other.buffer, shared[0])
`), `true true 2 15
18 4 16 15
true 42 32 4
0 true true
true 9`)

  assert.equal(run(`
  const b = new ArrayBuffer(4)
  function fails(fn) {
    try { fn() } catch (e) {
      if (e instanceof DOMException && e.name === 'DataCloneError' && e.code === 25 && !b.detached) return
      throw e
    }
    throw 1
  }
  const detached = new ArrayBuffer(1)
  detached.transfer()
  for (const v of [Symbol(), () => {}, print, Object(Symbol()), new WeakSet(), new WeakMap(),
    Promise.resolve(), new Proxy({}, {}), detached]) {
    fails(() => structuredClone({ b, v }, { transfer: [b] }))
  }
  for (const transfer of [[b, b], [b, {}], [new Uint8Array(b)], [new SharedArrayBuffer(4)]]) {
    fails(() => structuredClone(b, { transfer }))
  }
  try { structuredClone({ get x() { throw 42 } }, { transfer: [b] }) } catch (e) { print(e, b.byteLength) }
  for (const args of [[], [1, { transfer: 1 }], [1, { transfer: [1] }]]) {
    try { structuredClone(...args) } catch (e) { print(e.name) }
  }
  const e = structuredClone(new DOMException('bad', 'DataCloneError'))
  print(e instanceof DOMException, e.message, e.code === DOMException.DATA_CLONE_ERR)
`), `42 4
TypeError
TypeError
TypeError
true bad true`)
}
