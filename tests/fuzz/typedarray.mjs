const typedarray = String.raw`
const types = [Int8Array, Uint8Array, Uint8ClampedArray, Int16Array, Uint16Array, Int32Array, Uint32Array, Float16Array, Float32Array, Float64Array,
  BigInt64Array, BigUint64Array]
const buffer = new ArrayBuffer(256), shared = new SharedArrayBuffer(256), grow = new ArrayBuffer(64, { maxByteLength: 256 })
// NaN bit patterns differ between engines, so float arrays do not share bytes and never store NaN.
const float = v => v.constructor.name.startsWith('Float'), finite = x => Number(x) === Number(x) ? x : -0
const views = types.flatMap(T => float(T.prototype) ? [new T(12), new T(new ArrayBuffer(64, { maxByteLength: 256 })), new T(6)]
  : [new T(buffer, T.BYTES_PER_ELEMENT * rnd(4), 4 + rnd(12)), new T(shared, 8, 8), new T(grow), new T(grow, 16, 2), new T(6)])
const data = new DataView(buffer, 3, 200)
const values = [0, -0, 1, -1, 0.5, 1.5, 2.5, -0.5, -1.5, 127, 128, 255, 256, 254.5, 255.5, 32767, 32768, 65535, 65536, 2 ** 31 - 1, 2 ** 31, 2 ** 32, 2 ** 32 + 1,
  -(2 ** 31) - 1, 2 ** 53, 1e10, -1e10, 1e300, 5e-324, 65504, 65519.99, 65520, 1e-45, 2 ** -25, 3.4028235677973366e38, NaN, Infinity, -Infinity, '7', null, undefined,
  true, 1.0000001, 2 ** 63, -(2 ** 63), 123456789.123]
const number = v => { const x = rnd(4) ? pick(values) : rnd(1e6) / 8 - 6e4; return float(v) ? finite(x) : x }
const value = v => v instanceof BigInt64Array || v instanceof BigUint64Array ? BigInt(rnd(2 ** 32)) * BigInt(rnd(2 ** 32)) * BigInt(rnd(5) - 2) : number(v)
const names = ['Int8', 'Uint8', 'Int16', 'Uint16', 'Int32', 'Uint32', 'Float16', 'Float32', 'Float64', 'BigInt64', 'BigUint64']
for (let i = 0; i < 40000; i++) {
  const v = pick(views), w = pick(views), n = v.length, p = rnd(n + 3) - 1, q = rnd(n + 3) - 1
  add(attempt(() => {
    switch (rnd(24)) {
      case 0: case 1: case 2: return v[p] = value(v)
      // V8 copies overlapping shared memory of another type without a temporary.
      case 3: return v.set(v.buffer == shared ? w.slice(0, rnd(4)) : w.subarray(0, rnd(4)), rnd(n))
      case 4: return v.set([value(v), value(v)], p)
      case 5: return v.copyWithin(p, q, rnd(n + 1)).length
      case 6: return v.fill(value(v), p, q).length
      case 7: return v.subarray(p, q).fill(value(v)).join()
      case 8: return v.slice(p, q).reverse().join()
      case 9: return v.reverse().length
      case 10: return v.sort().length
      // V8 does not find negative numbers in a Float16Array.
      case 11: return v instanceof Float16Array ? v.at(p) : [v.indexOf(v[q]), v.lastIndexOf(v[p]), v.includes(NaN), v.at(p), v.findLast(x => x > 5), v.toSorted().at(-1), v.with(n >> 1, value(v))[0]]
      case 12: { const name = pick(names); return data['set' + name](rnd(200), name[0] == 'B' ? BigInt(rnd(1e9)) << BigInt(rnd(60)) : finite(pick(values)), !rnd(2)) }
      case 13: { const name = pick(names); return data['get' + name](rnd(200), !rnd(2)) }
      case 14: return Atomics[pick(['add', 'sub', 'and', 'or', 'xor', 'exchange', 'store'])](v, p, value(v))
      case 15: return [Atomics.compareExchange(v, p, v[p], value(v)), Atomics.load(v, q)]
      case 16: return grow.resize(8 * rnd(33))
      case 17: return new w.constructor(v).join()
      case 18: return pick(types).from(v, x => x).join()
      case 19: return [v.length, v.byteLength, v.byteOffset, Object.keys(v).length, JSON.stringify(v).length, v.toLocaleString().length]
      case 20: return v.map(x => x).filter((x, k) => k & 1).reduce((a, x) => a + String(x), '')
      case 21: return new Uint8Array(v.buffer.slice(p, q * 3)).toHex()
      case 22: return Array.prototype.concat.call([], Array.from(v)).length + [...v.entries()].length
      default: return v[p]
    }
  }))
  add(attempt(() => v.join() + Object.is(v[0], -0)))
}
// Typed arrays in hot loops with indexes that leave the array.
function loop(a, b, n) { let s = 0; for (let i = -2; i < n; i++) { a[i] = b[i + 1] + i; s += a[i >> 1] | 0 } return s }
for (const A of types.slice(0, 10)) for (const B of types.slice(0, 10)) {
  const a = new A(64), b = B.from({ length: 64 }, (v, i) => i * 37.25 - 900)
  add(loop(a, b, 70) + loop(a, a, 64) + loop(b, a, 60)), add(a.join()), add(b.join())
}
const bytes = Uint8Array.from({ length: 1000 }, (v, i) => i * 7)
add(bytes.toBase64()), add(Uint8Array.fromBase64(bytes.toBase64({ alphabet: 'base64url', omitPadding: true }), { alphabet: 'base64url' }).join() == bytes.join())
add(Uint8Array.fromHex(bytes.toHex()).length), add(attempt(() => Uint8Array.fromBase64('a=b'))), add(new Uint8Array(8).setFromBase64('AQIDBAUG', { lastChunkHandling: 'strict' }).written)
const large = new Float64Array(1000000)
for (let i = 0; i < large.length; i++) large[i] = i / 3
add(large.reduce((a, b) => a + b) + new Float32Array(large).at(-1))
done()
`

// Long arrays use native loops for conversion, search and sort.
const typedNative = String.raw`
const types = [Int8Array, Uint8Array, Uint8ClampedArray, Int16Array, Uint16Array, Int32Array, Uint32Array, Float32Array, Float64Array]
const edges = [0, -0, 1, -1, NaN, Infinity, -Infinity, .5, 1.5, 2.5, -.5, 127, 128, -128, 255, 256, 254.5, 32767, 65535, 65536, 2 ** 31 - 1, 2 ** 31, -(2 ** 31),
  2 ** 32, 2 ** 53, 2 ** 63, -(2 ** 63), 2 ** 64, 1e300, 1.1, 16777217]
const value = () => rnd(3) ? rnd(300) - 100 : pick(edges)
const show = a => Array.from(a, x => Object.is(x, -0) ? '-0' : x)
for (let i = 0; i < 1500; i++) {
  const A = pick(types), B = pick(types), a = A.from({ length: rnd(i % 20 ? 40 : 2000) }, value), at = rnd(4), b = new B(a.length + at + rnd(4))
  b.set(a, at), add(show(b)), add(show(new B(a)))
  const from = rnd(50) - 10, part = a.subarray(rnd(9))
  for (const v of [value(), a[rnd(a.length + 1)], undefined, '1', 1n]) add([a.indexOf(v), a.includes(v), a.lastIndexOf(v), a.indexOf(v, from), a.includes(v, from), part.indexOf(v)])
  add(show(part.slice().sort())), part.sort(), add(show(a)), a.sort(), add(show(a))
}
for (const T of [BigInt64Array, BigUint64Array]) for (const n of [3, 30, 500]) add(T.from({ length: n }, () => BigInt(rnd(2 ** 32) - 2 ** 31) * BigInt(rnd(2 ** 32))).sort())
// The last block of a search can end in the next page.
const page = new Uint8Array(4096 * 3)
for (let i = 4000; i < 4200; i++) page[i] = 9, add([page.subarray(5, i + (i & 7)).indexOf(9), page.indexOf(9), page.subarray(0, i).includes(9)]), page[i] = 0
done()
`

export default { typedarray, typedNative }
