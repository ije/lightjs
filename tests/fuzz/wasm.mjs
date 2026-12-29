// Typed Wasm modules: numbers, SIMD, memories, tables, exceptions and GC objects.
// Then damaged copies, which both engines must accept or reject, and sometimes a module
// that fills its heap with objects while JS keeps some of them, or one that keeps
// changing a graph of old and new objects.
const I32 = 0x7f, I64 = 0x7e, F32 = 0x7d, F64 = 0x7c, V = 0x7b
const BOX = 0, BYTES = 1, WORDS = 2 // types of GC objects: a struct and two arrays
const numbers = [I32, I64, F32, F64], types = [...numbers, V, BOX, BYTES, WORDS]
const isRef = t => t <= WORDS
const valtype = t => isRef(t) ? [0x63, t] : [t]
const range = (a, b) => Array.from({ length: b - a + 1 }, (_, i) => a + i)
const signed = n => {
  const out = []
  for (n = BigInt(n); ; n >>= 7n) {
    const b = Number(n & 127n)
    if (n >> 6n === 0n || n >> 6n === -1n) return [...out, b]
    out.push(b | 128)
  }
}
const leb = n => {
  const out = []
  for (; n > 127; n = Math.floor(n / 128)) out.push(n % 128 | 128)
  return [...out, n]
}
const float = (t, x) => [...new Uint8Array((t === F32 ? new Float32Array([x]) : new Float64Array([x])).buffer)]
const simd = n => [0xfd, ...leb(n)]

// First opcodes of [bytes, opcode] for loads and stores
const loads = {
  [I32]: [[4, 0x28], [1, 0x2c], [1, 0x2d], [2, 0x2e], [2, 0x2f]],
  [I64]: [[8, 0x29], [1, 0x30], [1, 0x31], [2, 0x32], [2, 0x33], [4, 0x34], [4, 0x35]],
  [F32]: [[4, 0x2a]], [F64]: [[8, 0x2b]]
}
const stores = { [I32]: [[4, 0x36], [1, 0x3a], [2, 0x3b]], [I64]: [[8, 0x37], [1, 0x3c], [2, 0x3d], [4, 0x3e]], [F32]: [[4, 0x38]], [F64]: [[8, 0x39]] }
const atomics = { [I32]: [[4, 0], [1, 2], [2, 3]], [I64]: [[8, 1], [1, 4], [2, 5], [4, 6]] }
const unary = { [I32]: [0x67, 0x68, 0x69, 0xc0, 0xc1], [I64]: [0x79, 0x7a, 0x7b, 0xc2, 0xc3, 0xc4], [F32]: range(0x8b, 0x91), [F64]: range(0x99, 0x9f) }
const binary = { [I32]: range(0x6a, 0x78), [I64]: range(0x7c, 0x8a), [F32]: range(0x92, 0x97), [F64]: range(0xa0, 0xa5) }
const compares = { [I32]: range(0x46, 0x4f), [I64]: range(0x51, 0x5a), [F32]: range(0x5b, 0x60), [F64]: range(0x61, 0x66) }
// [source, opcode]
const converts = {
  [I32]: [[I64, 0xa7], [F32, 0xa8], [F32, 0xa9], [F64, 0xaa], [F64, 0xab], ...[F32, F32, F64, F64].map((t, i) => [t, 0xfc, i])],
  [I64]: [[I32, 0xac], [I32, 0xad], [F32, 0xae], [F32, 0xaf], [F64, 0xb0], [F64, 0xb1], ...[F32, F32, F64, F64].map((t, i) => [t, 0xfc, i + 4])],
  [F32]: [[I32, 0xb2], [I32, 0xb3], [I64, 0xb4], [I64, 0xb5], [F64, 0xb6], [I32, 0xbe]],
  [F64]: [[I32, 0xb7], [I32, 0xb8], [I64, 0xb9], [I64, 0xba], [F32, 0xbb], [I64, 0xbf]]
}
const vectorUnary = [77, ...range(96, 98), ...range(124, 129), ...range(135, 138), 160, 161, ...range(167, 170), 192, 193, ...range(199, 202), 224, 225, 236, 237, 248, 249, 252, 253]
const vectorBinary = [14, ...range(35, 76), ...range(78, 81), 101, 102, ...range(110, 115), ...range(118, 121), 123, 130, 133, 134, ...range(142, 147), 149, ...range(150, 153), ...range(155, 159),
  174, 177, 181, ...range(182, 186), ...range(188, 191), 206, 209, 213, ...range(214, 219), ...range(220, 223), 234, 235, 246, 247]
const vectorShifts = [107, 108, 109, 139, 140, 141, 171, 172, 173, 203, 204, 205]
const vectorTests = [83, 99, 100, 131, 132, 163, 164, 195, 196]
// The results can be NaN: [opcode, operands, F32 or F64]
const vectorFloats = [...[...range(103, 106), 227, 250, 251, 94].map(o => [o, 1, F32]), ...[116, 117, 122, 148, 239, 254, 255, 95].map(o => [o, 1, F64]),
  ...range(228, 233).map(o => [o, 2, F32]), ...range(240, 245).map(o => [o, 2, F64])]
const lanes = { [I32]: [[21, 16], [22, 16], [24, 8], [25, 8], [27, 4]], [I64]: [[29, 2]], [F32]: [[31, 4]], [F64]: [[33, 2]] }
const replaces = [[23, 16, I32], [26, 8, I32], [28, 4, I32], [30, 2, I64], [32, 4, F32], [34, 2, F64]]
const splats = [[15, I32], [16, I32], [17, I32], [18, I64], [19, F32], [20, F64]]
// Integers as floats: without NaN, -0 and rounding, relaxed operations have one result.
const small = (code, bits) => [code, 0x41, 32 - bits, simd(172), simd(bits === 24 ? 254 : 250)]
const vector = byte => [simd(12), Array(16).fill(byte)]
const fields = [I32, I64, F64, F32] // of a BOX
const items = { [BYTES]: I32, [WORDS]: I64 }
// Imports of the module that link() makes, and JS values for them. Type 0 is a function type.
const links = [[1, 0x64, 0x70, 0, 0], [1, 0x64, 0x70, 0, 3], [1, 0x70, 0, 1], [1, 0x64, 0, 0, 1],
  ...[...numbers, V, 0x70, 0x6f, 0x6c, 0x69, [0x64, 0x70], [0x64, 0x6f], [0x63, 0], [0x64, 0]].map(t => [3, t, 0]), [0, 0], [2, 0, 0], [4, 0, 0]]
const linked = ['x.f', 'x.t', 'x.g', '() => 1', 'null', 'undefined', '5', '5n', '"x"', '{}', 'new WebAssembly.Table({ element: "anyfunc", initial: 2 })', 'new WebAssembly.Global({ value: "i64" }, 5n)']

export default function (r) {
  const memories = r.pick([1, 1, 2]), FUEL = 0
  const globals = [I32, ...numbers, V]
  const host = [{ params: [I32, F64], results: [F64] }, { params: [I64], results: [I64] }, { params: [I32], results: [] }]
  const functions = [...host, ...r.times(5, i => ({
    params: r.times(r.int(4), () => r.pick(i < 3 ? numbers : types)),
    results: r.times(r.pick([0, 1, 1, 1, 2, 3, 3, 12]), () => r.pick(i < 3 ? numbers : types))
  }))]
  const tags = [[I32], [I64, F64]]
  const FIRST = 3 // type of the first function
  const signature = ({ params, results }) => [0x60, params.length, params.map(valtype), results.length, results.map(valtype)].flat(Infinity)
  let f, labels, locals, budget

  // Most programs end at the first trap, so traps must be rare.
  const rare = () => r.chance(0.01)
  // The last three locals are for fixed().
  const local = t => r.pick(locals.flatMap((x, i) => x === t && i < locals.length - 3 ? [i] : []))
  const scratch = t => locals.lastIndexOf(t)
  const constant = t => t === I32 ? [0x41, signed(r.pick([0, 1, -1, 2, 7, 31, 255, 65535, 0x7fffffff, -0x80000000, r.int(1e6)]))] :
    t === I64 ? [0x42, signed(r.pick([0n, 1n, -1n, 63n, 255n, 1n << 31n, 1n << 32n, (1n << 63n) - 1n, -(1n << 63n), BigInt(r.int(1e9)) * 12345678n]))] :
    t === V ? [simd(12), r.times(16, () => r.pick([0, 255, 128, 127, 1, r.int(256)]))] :
    isRef(t) ? rare() ? [0xd0, t] : object(t) :
    [t === F32 ? 0x43 : 0x44, float(t, r.pick([0, -0, 1, -1.5, 0.1, 2147483648, -2147483649, 4294967295.5, 9223372036854775807, 1e30, 1e-40, Infinity, -Infinity, NaN, r.int(1000)]))]
  const object = t => t === BOX ? [0xfb, 1, t] : [0x41, 32, 0xfb, 7, t]
  // Give a NaN fixed bits before something can read them.
  const fixed = (t, code) => {
    const s = scratch(t)
    return [code, 0x22, s, t === F32 ? [0x43, float(t, NaN)] : [0x44, float(t, NaN)], 0x20, s, 0x20, s, t === F32 ? 0x5b : 0x61, 0x1b]
  }
  const fixedVector = (t, code) => {
    const s = scratch(V), nan = float(t, NaN)
    return [code, 0x22, s, simd(12), t === F32 ? [nan, nan, nan, nan] : [nan, nan], 0x20, s, 0x20, s, simd(t === F32 ? 65 : 71), simd(82)]
  }
  const bits = (t, d) => t === F32 || t === F64 ? fixed(t, expression(t, d)) : expression(t, d)
  const address = d => rare() ? expression(I32, d) : [expression(I32, d), 0x41, signed(r.pick([255, 4095, 32760])), 0x71]
  const memarg = (size, exact) => {
    const align = exact ? Math.log2(size) : r.int(Math.log2(size) + 1), offset = leb(rare() ? r.pick([65530, 0xffffffff]) : r.pick([0, 0, 1, 8, 100, 20000]))
    return memories > 1 && r.chance(0.4) ? [align | 64, 1, offset] : [align, offset]
  }
  const length = d => [expression(I32, d), 0x41, 31, 0x71]
  const same = i => r.pick(functions.flatMap((g, j) => signature(g).join() === signature(functions[i]).join() ? [j] : []))
  // A reference to a function with the type of function i
  const reference = (i, d) => rare() ? [0xd0, FIRST + i] : r.any(
    () => [0xd2, same(i)],
    () => [0x41, i, 0x25, 0, 0xfb, r.pick([22, 23]), FIRST + i],
    () => d > 0 ? [reference(i, d - 1), reference(i, d - 1), expression(I32, d - 1), 0x1c, 1, 0x63, FIRST + i] : [0xd2, i])
  const slot = () => rare() ? length(0) : [0x41, r.int(8)]
  const call = (i, d) => {
    const args = functions[i].params.map(t => expression(t, d))
    const k = r.int(8)
    return r.pick([
      [args, 0x10, i], [args, 0x10, i],
      [args, rare() ? length(0) : [0x41, i], 0x11, FIRST + i, 0],
      [0x41, k, reference(i, 1), 0x26, 2, args, 0x41, k, 0x11, FIRST + i, 2],
      [args, reference(i, 1), 0x14, FIRST + i]
    ])
  }

  function expression(t, d) {
    if (d <= 0 || budget-- <= 0) return r.chance(0.7) ? [0x20, local(t)] : constant(t)
    const a = t => expression(t, d - 1)
    const list = [
      () => [0x20, local(t)],
      () => constant(t),
      () => [a(t), 0x22, local(t)],
      () => [a(t), a(t), a(I32), isRef(t) || r.chance(0.3) ? [0x1c, 1, valtype(t)] : 0x1b],
      () => { labels.unshift(t); const x = [0x02, valtype(t), a(t), a(I32), 0x0d, 0, r.chance(0.5) ? [0x1a, a(t)] : [], 0x0b]; labels.shift(); return x },
      () => { const c = a(I32); labels.unshift(t); const x = [c, 0x04, valtype(t), a(t), 0x05, a(t), 0x0b]; labels.shift(); return x },
      () => { const l = labels.indexOf(t); return l < 0 ? a(t) : [a(t), a(I32), 0x0d, l] },
      () => { const i = r.pick(functions.flatMap((g, i) => g.results.length === 1 && g.results[0] === t ? [i] : [])); return i === undefined ? a(t) : call(i, d - 1) }
    ]
    if (isRef(t)) {
      list.push(...t === BOX ? [
        () => [fields.map(a), 0xfb, 0, t],
        () => [0xfb, 1, t],
        () => { const get = [slot(), 0x25, 1]; return [object(t), get, get, 0xd1, 0x1c, 1, valtype(t)] }
      ] : [
        () => [a(items[t]), 0x41, 32, 0xfb, 6, t],
        () => object(t),
        () => { const n = rare() ? r.int(4) : 32; if (n === 32) return [r.times(n, () => constant(items[t])), 0xfb, 8, t, n]; return [r.times(n, () => a(items[t])), 0xfb, 8, t, n] },
        () => t === BYTES ? [0x41, 0, 0x41, 32, 0xfb, 9, t, 1] : object(t)
      ], () => [a(t), 0xfb, 23, t])
    } else {
      const g = globals.flatMap((x, i) => x === t && i !== FUEL ? [i] : [])
      list.push(() => [0x23, r.pick(g)])
    }
    if (numbers.includes(t)) {
      const load = () => { const [size, op] = r.pick(loads[t]); return [address(d - 1), op, memarg(size)] }
      const operation = () => {
        const op = r.pick(binary[t]), divides = op >= 0x6d && op <= 0x70 || op >= 0x7f && op <= 0x82
        // An odd positive divisor
        return [a(t), a(t), divides && !rare() ? t === I32 ? [0x41, 255, 0, 0x71, 0x41, 1, 0x72] : [0x42, 255, 0, 0x83, 0x42, 1, 0x84] : [], op]
      }
      const convert = () => {
        const [from, ...op] = r.pick(converts[t]), traps = op[0] >= 0xa8 && op[0] <= 0xab || op[0] >= 0xae && op[0] <= 0xb1
        return traps && !rare() ? [a(I32), from === F32 ? 0xb2 : 0xb7, from === F32 ? 0x91 : 0x9f, op] : [a(from), op]
      }
      const lane = () => { const [op, n] = r.pick(lanes[t]); return [a(V), simd(op), r.int(n)] }
      const field = () => {
        const i = fields.indexOf(t)
        return [a(BOX), 0xfb, 2, BOX, i]
      }
      list.push(load, load, operation, operation, operation, () => [a(t), r.pick(unary[t])], convert, convert, lane, field)
    }
    if (t === F32 || t === F64) list.push(() => [a(t), fixed(t, a(t)), t === F32 ? 0x98 : 0xa6])
    if (t === I32 || t === I64) {
      list.push(
        () => [bits(t === I32 ? F32 : F64, d - 1), t === I32 ? 0xbc : 0xbd],
        () => {
          const [size, k] = r.pick(atomics[t]), at = [address(d - 1), 0x41, signed(rare() ? -1 : -8), 0x71]
          const op = r.int(7)
          return [at, a(t), op === 6 ? a(t) : [], 0xfe, 0x1e + 7 * op + k, memarg(size, true).with(-1, leb(r.pick([0, 8, 64])))]
        })
    }
    if (t === I64) list.push(() => [a(WORDS), length(0), 0xfb, 11, WORDS])
    if (t === I32) {
      const compare = () => { const x = r.pick(numbers); return [a(x), a(x), r.pick(compares[x])] }
      const ref = () => r.pick([BOX, BYTES, WORDS])
      list.push(compare, compare, compare,
        () => [a(I32), 0x45], () => [a(I64), 0x50],
        () => [a(V), simd(r.pick(vectorTests))],
        () => [0x3f, r.int(memories)],
        () => [a(I32), 0x41, 1, 0x71, 0x40, r.int(memories)],
        () => [0xfc, 16, r.int(3)],
        () => [a(BOX), r.chance(0.1) ? a(I32) : [0x41, r.int(4)], 0xfc, 15, 1],
        () => { const i = r.int(functions.length); return [reference(i, 1), [0x41, r.int(4)], 0xfc, 15, r.pick([0, 2])] },
        () => [slot(), 0x25, r.int(3), 0xd1],
        () => [slot(), 0x25, 2, 0xfb, r.pick([20, 21]), FIRST + r.int(functions.length)],
        () => [a(BYTES), length(0), 0xfb, r.pick([12, 13]), BYTES],
        () => [a(r.pick([BYTES, WORDS])), 0xfb, 15],
        () => [a(ref()), 0xd1],
        () => [a(ref()), a(ref()), 0xd3],
        () => [a(ref()), 0xfb, r.pick([20, 21]), r.pick([0x6b, 0x6a, 0x6d])],
        () => [a(I32), 0xfb, 28, r.pick([[], [0xfb, 27, 0xfb, 26, 0xfb, 23, 0x6c], [0xd4]]), 0xfb, r.pick([29, 30])],
        () => { const t = ref(); return [a(t), 0xd4, 0xd1] })
    }
    if (t === V) {
      const operation = () => [a(V), a(V), simd(r.pick(vectorBinary))]
      const relaxed = () => {
        const k = r.int(4), float = k < 2 ? 10 : 24
        return r.any(
          () => [a(V), a(V), vector(0x8f), simd(78), simd(0x100)],
          () => [a(V), [[0x41, 8, simd(172), simd(250)], [0x41, 8, simd(173), simd(251)], simd(254), simd(255)][k], simd(0x101 + k)],
          () => [small(a(V), float), small(a(V), float), small(a(V), float), simd(0x105 + k)],
          () => [a(V), a(V), a(V), a(V), simd(r.pick([range(35, 44), range(45, 54), range(55, 64), range(214, 219)][k])), simd(0x109 + k)],
          () => [small(a(V), float), small(a(V), float), simd(0x10d + k)],
          () => [a(V), a(V), 0x41, 1, simd(140), simd(0x111)],
          () => [a(V), a(V), vector(0x7f), simd(78), k < 2 ? simd(0x112) : [a(V), simd(0x113)]])
      }
      list.push(operation, operation, operation, relaxed, relaxed,
        () => [a(V), simd(r.pick(vectorUnary))], () => [a(V), simd(r.pick(vectorUnary))],
        () => [a(V), a(I32), simd(r.pick(vectorShifts))],
        () => { const [op, n, x] = r.pick(vectorFloats); return fixedVector(x, [r.times(n, () => a(V)), simd(op)]) },
        () => { const [op, n, x] = r.pick(vectorFloats); return fixedVector(x, [r.times(n, () => a(V)), simd(op)]) },
        () => { const [op, x] = r.pick(splats); return [bits(x, d - 1), simd(op)] },
        () => { const [op, n, x] = r.pick(replaces); return [a(V), bits(x, d - 1), simd(op), r.int(n)] },
        () => [a(V), a(V), simd(13), r.times(16, () => r.int(32))],
        () => [a(V), a(V), a(V), simd(82)],
        () => { const [op, size] = r.pick([[0, 16], ...range(1, 6).map(o => [o, 8]), [7, 1], [8, 2], [9, 4], [10, 8], [92, 4], [93, 8]]); return [address(d - 1), simd(op), memarg(size)] },
        () => { const k = r.int(4); return [address(d - 1), a(V), simd(84 + k), memarg(1 << k), r.int(16 >> k)] })
    }
    return r.pick(list)()
  }

  // Loops and functions return early after too many steps. The reducer must not remove
  // this alone: V8 can't stop endless tail calls.
  const fuel = n => [0x23, FUEL, 0x41, n, 0x6b, 0x24, FUEL]
  const empty = [0x23, FUEL, 0x41, 0, 0x48]
  const more = [empty, 0x45, 0x71]
  const line = code => JSON.stringify(code.flat(Infinity)) + ','
  const nest = (type, open, body, close) => {
    labels.unshift(type)
    const text = `[${open.flat(Infinity)},\n${body()}\n${close.flat(Infinity)}],`
    labels.shift()
    return text
  }
  const block = d => r.times(1 + r.int(3), () => statement(d)).join('\n')
  const setAll = results => results.toReversed().map(t => [0x21, local(t)])
  function statement(d) {
    const e = t => expression(t, 3)
    const set = () => { const t = r.pick(types); return line([e(t), 0x21, local(t)]) }
    const store = () => {
      const t = r.pick(numbers), [size, op] = r.pick(stores[t])
      return line([address(1), bits(t, 2), op, memarg(size)])
    }
    const list = [set, set, set, store, store,
      () => { const i = 1 + r.int(globals.length - 1); return line([e(globals[i]), 0x24, i]) },
      () => r.chance(0.5) ? line([address(1), e(V), simd(11), memarg(16)]) : (k => line([address(1), e(V), simd(88 + k), memarg(1 << k), r.int(16 >> k)]))(r.int(4)),
      () => { const i = r.int(functions.length); return line([call(i, 2), setAll(functions[i].results)]) },
      () => { const l = labels.findIndex(t => t === null); return l < 0 ? set() : line([e(I32), 0x0d, l]) },
      () => { const i = r.int(fields.length); return line([e(BOX), e(fields[i]), 0xfb, 5, BOX, i]) },
      () => { const t = r.pick([BYTES, WORDS]); return line([e(t), length(1), e(items[t]), 0xfb, 14, t]) },
      () => { const t = r.pick([BYTES, WORDS]); return line([e(t), 0x41, r.int(16), e(items[t]), 0x41, r.int(rare() ? 40 : 17), 0xfb, 16, t]) },
      () => { const t = r.pick([BYTES, WORDS]); return line([e(t), 0x41, r.int(16), e(t), 0x41, r.int(16), 0x41, r.int(rare() ? 40 : 17), 0xfb, 17, t, t]) },
      () => { const m = r.int(memories); return line([address(0), e(I32), length(0), 0xfc, 11, m]) },
      () => line([address(0), address(0), length(0), 0xfc, 10, r.int(memories), r.int(memories)]),
      () => line([address(0), rare() ? length(0) : [0x41, r.int(9)], [0x41, r.int(rare() ? 40 : 20)], 0xfc, 8, 1, r.int(memories)]),
      () => line([rare() ? length(0) : [0x41, 8], [0x41, r.int(9)], [0x41, r.int(3)], 0xfc, 14, 0, 0]),
      () => rare() ? line([0xfc, r.pick([9, 13]), 1]) : set(),
      () => line([slot(), e(BOX), 0x26, 1]),
      // Table 0 keeps the types of its functions.
      () => { const i = r.int(functions.length); return line(r.chance(0.5) ? [0x41, i, reference(i, 2), 0x26, 0] : [slot(), reference(i, 2), 0x26, 2]) },
      () => r.chance(0.5) ? line([slot(), e(BOX), 0x41, r.int(4), 0xfc, 17, 1]) : line([slot(), reference(r.int(functions.length), 1), 0x41, r.int(4), 0xfc, 17, 2]),
      () => line([slot(), slot(), 0x41, r.int(4), 0xfc, 14, r.pick([[1, 1], [2, 2], [2, 0]])]),
      () => line([slot(), 0x41, r.int(3), 0x41, r.int(3), 0xfc, 12, 1, 2])]
    if (d > 0) list.push(...r.times(2, () => [
      () => nest(null, [0x02, 0x40], () => block(d - 1), [0x0b]),
      () => { const c = e(I32); return nest(null, [c, 0x04, 0x40], () => block(d - 1), [0x0b]) },
      () => { const c = e(I32); return nest(null, [c, 0x04, 0x40], () => `${block(d - 1)}\n5,\n${block(d - 1)}`, [0x0b]) },
      () => nest(undefined, [0x03, 0x40, fuel(1)], () => { const text = block(d - 1); return `${text}\n${line([e(I32), more, 0x0d, 0])}` }, [0x0b]),
      // A loop that counts, as compilers emit it
      () => {
        const i = local(I32)
        return nest(undefined, [0x41, 0, 0x21, i, 0x03, 0x40, fuel(1)], () => block(d - 1), [0x20, i, 0x41, 1 + r.int(3), 0x6a, 0x22, i, 0x41, 1 + r.int(60), 0x48, more, 0x0d, 0, 0x0b])
      },
      () => nest(null, [0x02, 0x40], () => nest(null, [0x02, 0x40], () => {
        const targets = labels.flatMap((t, i) => t === null ? [i] : [])
        const n = r.int(5)
        return line([e(I32), 0x0e, n, r.times(n + 1, () => r.pick(targets))])
      }, [0x0b]) + '\n' + block(d - 1), [0x0b]),
      () => {
        const t = r.int(2), sets = setAll(tags[t])
        return nest(-1, [0x02, t ? FIRST + functions.length + 2 : I32], () => nest(null, [0x1f, 0x40, 1, 0, t, 0], () => block(d - 1), [0x0b]) + '\n' + line(tags[t].map(constant)), [0x0b, sets])
      },
      () => nest(null, [0x02, 0x40], () => nest(null, [0x1f, 0x40, 1, 2, 0], () => block(d - 1), [0x0b]), [0x0b]),
      () => { const t = r.int(2); return line([e(I32), 0x04, 0x40, tags[t].map(x => expression(x, 1)), 0x08, t, 0x0b]) },
      () => {
        const targets = functions.flatMap((g, i) => i >= host.length && g.results.join() === f.results.join() ? [i] : [])
        const i = r.pick(targets), args = functions[i].params.map(t => expression(t, 1))
        return line([e(I32), 0x04, 0x40, args, r.pick([[0x12, i], [0x41, i, 0x13, FIRST + i, 0], [reference(i, 1), 0x15, FIRST + i]]), 0x0b])
      },
      () => line([e(I32), 0x04, 0x40, f.results.map(t => expression(t, 1)), 0x0f, 0x0b])
    ]).flat())
    return r.pick(list)()
  }

  const bodies = functions.slice(host.length).map(g => {
    f = g
    labels = []
    budget = 500
    // Operands above many locals are not in registers.
    const own = [...types, ...r.times(r.pick([r.int(8), r.int(8), 40]), () => r.pick(types)), F32, F64, V]
    locals = [...g.params, ...own]
    const text = `body(${JSON.stringify(own.map(t => [1, ...valtype(t)]))}, [${line([fuel(20), empty, 0x04, 0x40, g.results.map(constant), 0x0f, 0x0b, own.flatMap((t, i) => isRef(t) ? [object(t), 0x21, g.params.length + i] : [])])}
${r.times(3 + r.int(6), () => statement(3)).join('\n')}
${g.results.map(t => line(expression(t, 3))).join('\n')}
])`
    return text
  })
  const typeList = [
    [0x5f, fields.length, fields.map(t => [t, 1])], [0x5e, 0x78, 1], [0x5e, I64, 1],
    ...functions.map(signature), ...tags.map(params => signature({ params, results: [] })), signature({ params: [], results: tags[1] })
  ].map(t => t.flat(Infinity))
  const tagType = FIRST + functions.length, elements = r.pick([3, 5000])
  const exported = functions.flatMap((g, i) => i >= host.length && ![...g.params, ...g.results].some(t => !numbers.includes(t)) ? [i] : [])
  const js = t => t === I64 ? r.pick(['0n', '1n', '-1n', '2n ** 63n', '123456789012n']) : t === I32 ? r.pick(['0', '1', '-1', '2147483647', '65536', '77']) : r.pick(['0', '-0', '1.5', 'NaN', '-1e10', 'Infinity', '3e9'])
  return `const leb = n => { const out = []; for (; n > 127; n = Math.floor(n / 128)) out.push(n % 128 | 128); return [...out, n] };
const section = (id, list) => { const b = [leb(list.length), list].flat(Infinity); return [id, leb(b.length), b] };
const body = (locals, code) => { const b = [leb(locals.length), locals, code, 11].flat(Infinity); return [leb(b.length), b] };
const name = s => [s.length, [...s].map(c => c.charCodeAt())];
const head = new Uint8Array([0, 97, 115, 109, 1, 0, 0, 0,
section(1, ${JSON.stringify(typeList)}),
section(2, [${host.map((_, i) => `[name('m'), name('h${i}'), 0, ${FIRST + i}]`).join(', ')}]),
section(3, ${JSON.stringify(functions.slice(host.length).map((_, i) => FIRST + host.length + i))}),
section(4, [[0x70, 1, 10, 40], [0x40, 0, 0x63, ${BOX}, 1, 10, 40, 0xfb, 1, ${BOX}, 0x0b], [0x70, 1, 10, 40]]),
section(5, ${JSON.stringify(r.times(memories, () => [1, 1, 3]))}),
section(13, [[0, ${tagType}], [0, ${tagType + 1}]]),
section(6, ${JSON.stringify(globals.map((t, i) => [t, 1, i === FUEL ? [0x41, 0] : t === V ? [simd(12), Array(16).fill(i)] : constant(t), 0x0b].flat(Infinity)))}),
section(7, [${[...exported.map(i => `[name('f${i}'), 0, ${i}]`), ...range(0, memories - 1).map(i => `[name('m${i}'), 2, ${i}]`), ...range(0, 4).map(i => `[name('g${i}'), 3, ${i}]`), ...range(0, 2).map(i => `[name('t${i}'), 1, ${i}]`)].join(', ')}]),
section(9, [[0, 0x41, 0, 0x0b, ${functions.length}, ${range(0, functions.length - 1)}], [1, 0, 4, ${r.times(4, () => r.int(functions.length))}]]),
[12, 1, 2]
].flat(Infinity)), start = head.length;
const bytes = new Uint8Array([...head, ...[
section(10, [
${bodies.join(',\n')}
]),
section(11, [[0, 0x41, 8, 0x0b, 16, ${r.times(16, () => r.int(256))}], [1, 32, ${r.times(32, () => r.int(256))}]])
].flat(Infinity)]);
let calls = 0, instance;
const kind = e => e instanceof WebAssembly.Exception ? 'exception' : e.name;
const m = {
h0(a, b) { if (calls++ < 20) show('h0', a, b); return a + b },
h1(a) { if (calls++ < 20) show('h1', a); return a ^ 5n },
h2(a) { if (calls++ < 20) show('h2', a); if ((a & 15) === 3) throw new RangeError; const { m0, t0, t1, t2 } = instance.exports;
try { [() => m0.grow(1), () => t2.grow(1), () => t0.grow(2, t0.get(3)), () => t1.set(1, t1.get(2)), () => t2.set(a >> 4 & 7, t0.get(a >> 7 & 7)), () => t1.grow(1, t1.get(0))][(a & 15) - 4]?.() } catch (e) { show(e.name) } }
};
const sum = memory => { const v = new Uint32Array(memory.buffer); let h = v.length; for (let i = 0; i < v.length; i++) h = Math.imul(h ^ v[i], 16777619); return h };
const names = t => Array.from({ length: t.length }, (_, i) => t.get(i)?.name).join();
const run = (name, ...args) => {
const x = instance.exports;
x.g0.value = 3000;
let v;
try { v = x[name](...args) } catch (e) { v = kind(e) }
show(name, v, x.g0.value, x.g1.value, x.g2.value, x.g3.value, x.g4.value, sum(x.m0), names(x.t0), names(x.t2), x.t1.length, x.t1.get(1) === null${memories > 1 ? ', sum(x.m1)' : ''});
};
try { instance = new WebAssembly.Instance(new WebAssembly.Module(bytes), {m}) } catch (e) { show(kind(e)) }
if (instance) {
${r.times(exported.length && 12, () => { const i = r.pick(exported); return `run(${[`'f${i}'`, ...functions[i].params.map(js)].join(', ')});` }).join('\n')}
}
const make = (...sections) => new WebAssembly.Module(new Uint8Array([0, 97, 115, 109, 1, 0, 0, 0, sections].flat(Infinity)));
const x = new WebAssembly.Instance(make(section(1, [[0x60, 0, 0], [0x5e, 0x7f, 0]]), section(3, [0]), section(4, [[0x40, 0, 0x64, 0x70, 0, 2, 0xd2, 0, 0x0b]]),
section(6, [[0x64, 0x70, 0, 0xd2, 0, 0x0b], [0x64, 1, 0, Array(${elements}).fill([0x41, 1]), 0xfb, 8, 1, leb(${elements}), 0x0b]]),
section(7, [[name('f'), 0, 0], [name('t'), 1, 0], [name('g'), 3, 0]]), section(10, [[2, 0, 0x0b]]))).exports;
const link = (type, v) => { try { new WebAssembly.Instance(make(section(1, [[0x60, 0, 0]]), section(2, [[name('m'), name('v'), type]])), { m: { v } }); show('linked') } catch (e) { show(kind(e)) } };
${r.times(8, () => `link(${JSON.stringify(r.pick(links))}, ${r.pick(linked)});`).join('\n')}
// V8 accepts wrong operands of ref.eq, br_on_null and the like in unreachable code,
// and the old exceptions: 6, 7, 9, 24 and 25.
const lax = [0, 6, 7, 8, 9, 10, 12, 14, 15, 18, 19, 21, 24, 25, 0xd3, 0xd4, 0xd5, 0xd6];
const damage = (at, value) => { const b = bytes.slice(); at = Math.floor(at * b.length); if (at >= start && lax.includes(value)) return; b[at] = value; show(at, value, WebAssembly.validate(b)) };
${r.times(30, () => `damage(${r.next()}, ${r.pick([0, 1, 0x0b, 0x1a, 0x40, 0x7f, 0x20, r.int(256)])});`).join('\n')}
${r.chance(0.4) ? heap(r) : ''}${r.chance(0.3) ? graph(r) : ''}${r.chance(0.3) ? texts(r) : ''}`
}

// A module that allocates structs and arrays of many sizes in loops, from register and
// stack operands. JS holds objects over collections and passes them back.
function heap(r) {
  const EQ = 0x6d, I8 = 0x78, I16 = 0x77, SLOTS = 64
  const kinds = [I8, I16, ...numbers, V, EQ]
  const list = r.times(3 + r.int(5), () => r.chance(0.5) ? r.times(r.pick([0, 1, 2, 3, 4, 7, 12, 40]), () => r.pick(kinds)) : r.pick(kinds))
  const count = list.length, MAKE = 0, HASH = count, CHURN = 2 * count, WALK = CHURN + 1, ECHO = WALK + 1
  const type = t => [t, 1]
  const get = i => [0x20, i], int = n => [0x41, signed(n)]
  // The value of field I from the number in local 0, or the reference in local 1
  const value = (t, i) => {
    const x = [get(0), int(i * 7 + 1), 0x6c]
    return t === EQ ? get(1) : t === I64 ? [x, 0xac] : t === F32 ? [x, 0xb2] : t === F64 ? [x, 0xb7] : t === V ? [x, simd(17)] : x
  }
  // The object in local 0 is on the stack. Add its element to the i64 in local HASHED.
  const add = (t, load, hashed) => [get(hashed), [0x42, 31], 0x7e, load(t === I8 || t === I16 ? r.int(2) + 1 : 0),
    t === I64 ? [] : t === F32 ? [0xfc, 4] : t === F64 ? [0xfc, 6] : t === V ? [simd(29), r.int(2)] : t === EQ ? [0xd1, 0xad] : 0xad, 0x7c, 0x21, hashed]
  const create = (t, k) => Array.isArray(t) ?
    r.chance(0.9) ? [t.map(value), 0xfb, 0, k] : [0xfb, 1, k] :
    r.any(
      () => [value(t, 3), r.pick([int(r.int(70)), [get(0), int(r.pick([7, 31, 255])), 0x71]]), 0xfb, 6, k],
      () => [r.pick([int(r.int(70)), [get(0), int(63), 0x71]]), 0xfb, 7, k],
      () => { const n = r.pick([0, 1, 2, 3, 5, 9, 33]); return [r.times(n, i => value(t, i)), 0xfb, 8, k, n] })
  // Locals and operands below the object decide what is in registers.
  const make = k => {
    const locals = [[1, 0x63, k], ...r.times(r.pick([0, 0, 5, 11, 30]), () => valtype(r.pick([I32, F64, V])))].map(t => t.length > 1 && t[0] === 1 ? t : [1, ...t])
    const below = r.pick([0, 0, 1, 4, 13])
    return [locals, [r.times(below, int), create(list[k], k), 0x21, 2, r.times(below, () => 0x1a), get(2)]]
  }
  const hash = k => {
    const t = list[k]
    if (Array.isArray(t)) return [[[1, I64]], [t.map((x, i) => add(x, sign => [get(0), 0xfb, x === I8 || x === I16 ? 2 + sign : 2, k, i], 1)), get(1)]]
    return [[[1, I64], [1, I32]], [0x03, 0x40, get(2), get(0), 0xfb, 15, 0x49, 0x04, 0x40,
      add(t, sign => [get(0), get(2), 0xfb, 11 + sign, k], 1), get(2), 0x41, 1, 0x6a, 0x21, 2, 0x0c, 1, 0x0b, 0x0b, get(1), get(2), 0xad, 0x7c]]
  }
  // Allocate in a loop and keep an object in the table now and then.
  const keep = r.pick([1, 15, 255, 4095])
  const churn = [[[1, EQ]], [0x03, 0x40, r.times(1 + r.int(4), () => {
    const k = r.int(count)
    return [r.chance(0.7) ? create(list[k], k) : [get(0), get(1), 0x10, MAKE + k], 0x21, 1]
  }), get(0), int(keep), 0x71, 0x45, 0x04, 0x40, get(0), int(Math.log2(keep + 1)), 0x76, int(SLOTS - 1), 0x71, get(1), 0x26, 0, 0xd0, EQ, 0x21, 1, 0x0b,
  r.chance(0.8) ? [0xd0, EQ, 0x21, 1] : [get(0), int(63), 0x71, 0x45, 0x04, 0x40, 0xd0, EQ, 0x21, 1, 0x0b],
  get(0), 0x41, 1, 0x6b, 0x22, 0, 0x0d, 0, 0x0b]]
  const walk = [[[1, I64], [1, EQ]], [0x03, 0x40, get(0), 0x25, 0, 0x21, 2, r.times(count, k => [
    get(2), 0xfb, 20, k, 0x04, 0x40, get(1), get(2), 0xfb, 22, k, 0x10, HASH + k, 0x7c, 0x21, 1, 0x0b]),
  get(0), 0x41, 1, 0x6a, 0x22, 0, int(SLOTS), 0x48, 0x0d, 0, 0x0b, get(1)]]
  const all = [...r.times(count, make), ...r.times(count, hash), churn, walk, [[], get(0)]]
  const functionTypes = [...r.times(count, k => [0x60, 2, I32, EQ, 1, 0x63, k]), ...r.times(count, k => [0x60, 1, 0x63, k, 1, I64]), [0x60, 1, I32, 0], [0x60, 1, I32, 1, I64], [0x60, 1, EQ, 1, EQ]]
  const objects = r.pick([50, 1000, 5000]), every = r.pick([1, 3, 50]), garbage = r.pick([1000, 30000, 100000])
  return `const heap = new WebAssembly.Instance(new WebAssembly.Module(new Uint8Array([0, 97, 115, 109, 1, 0, 0, 0,
section(1, ${JSON.stringify([...list.map(t => Array.isArray(t) ? [0x5f, t.length, t.map(type)] : [0x5e, type(t)]), ...functionTypes].map(t => t.flat(Infinity)))}),
section(3, ${JSON.stringify(all.map((_, i) => count + i))}),
section(4, [[${EQ}, 0, ${SLOTS}]]),
section(7, [${r.times(count, k => `[name('make${k}'), 0, ${MAKE + k}], [name('hash${k}'), 0, ${HASH + k}]`)}, [name('churn'), 0, ${CHURN}], [name('walk'), 0, ${WALK}], [name('echo'), 0, ${ECHO}], [name('table'), 1, 0]]),
section(10, [
${all.map(([locals, code]) => `body(${JSON.stringify(locals)}, ${JSON.stringify([code].flat(Infinity))})`).join(',\n')}
])].flat(Infinity)))).exports;
const kept = [], sums = [];
let wrong = 0;
const same = (o, k, sum) => { if (heap['hash' + k](o) !== sum || heap.echo(o) !== o) wrong++ };
for (let round = 0; round < 3; round++) {
for (let i = 1; i <= ${objects}; i++) {
const k = i % ${count}, o = heap['make' + k](i * 77, i % 3 ? kept[i * 31 % (kept.length + 1)] ?? null : i & 255);
if (i % ${every} === 0) { kept.push(o); sums.push(heap['hash' + k](o)) }
if (i % 100 === 0) { heap.table.set(i % ${SLOTS}, o); if (heap.table.get(i % ${SLOTS}) !== o) wrong++ }
}
heap.churn(${garbage});
show('heap', heap.walk(0), wrong, sums.reduce((a, b) => a * 31n + b & 0xffffffffffffn, 0n));
let at = 0;
for (let r = 0; r < round + 1; r++) for (let i = 1; i <= ${objects}; i++) if (i % ${every} === 0) { same(kept[at], i % ${count}, sums[at]); at++ }
show(at, wrong);
}
`
}

// The string builtins copy text through an array, at positions in and out of its range.
function texts(r) {
  const ARRAY = [0x63, 0], TEXT = 0x6f, INTO = 0, FROM = 1, get = i => [0x20, i]
  const code = [get(1), 0xfb, 7, 0, 0x21, 5, get(0), get(5), get(2), 0x10, INTO, 0x1a, get(5), get(3), get(4), 0x10, FROM]
  const calls = r.times(12, () => {
    const text = r.pick(['', 'a', 'text', '\u00e9\u4e2d\ud800', 'x'.repeat(70)]), n = text.length + r.pick([0, 0, 1, 3])
    const near = () => r.pick([0, 0, 1, n - 1, n, n + 1, -1])
    return `round(${[JSON.stringify(text), n, r.pick([0, 0, 1, -1]), near(), near()]});`
  })
  return `
const texts = new WebAssembly.Instance(new WebAssembly.Module(new Uint8Array([0, 97, 115, 109, 1, 0, 0, 0,
section(1, ${JSON.stringify([[0x5e, 0x77, 1], [0x60, 3, TEXT, ARRAY, I32, 1, I32], [0x60, 3, ARRAY, I32, I32, 1, 0x64, TEXT], [0x60, 5, TEXT, I32, I32, I32, I32, 1, TEXT]])}),
section(2, [[name('wasm:js-string'), name('intoCharCodeArray'), 0, 1], [name('wasm:js-string'), name('fromCharCodeArray'), 0, 2]]),
section(3, [3]),
section(7, [[name('round'), 0, 2]]),
section(10, [body(${JSON.stringify([[1, ...ARRAY]])}, ${JSON.stringify(code.flat(Infinity))})])
].flat(Infinity)), {builtins: ['js-string']})).exports;
function round(...a) { try { show('text', texts.round(...a)) } catch (e) { show('text', e instanceof WebAssembly.RuntimeError) } }
${calls.join('\n')}
`
}

// Old objects get references to new ones in all ways, between many collections. The
// roots are in an array, and JS holds some of the objects and changes them. SMALLS is an
// array of i31ref, which needs no write barrier. REACH stores beyond the end, too.
function graph(r) {
  const EQ = 0x6d, NODE = 0, LIST = 1, NEXT = 0, HASH = 1, STEP = 2, TOTAL = 3, TAKE = 4, POKE = 5, INIT = 6, REACH = 7, SMALLS = 10
  const size = r.pick([8, 200, 4096])
  const get = i => [0x20, i], set = i => [0x21, i], int = n => [0x41, signed(n)]
  const next = [0x10, NEXT], root = [0x23, 1], index = [next, int(size), 0x70], nothing = [0xd0, EQ]
  const pick = [root, index, 0xfb, 11, LIST]
  const node = (a, b) => [a, b, next, 0xad, 0xfb, 0, NODE]
  const list = () => [pick, int(r.pick([0, 1, 5, 40, 300])), 0xfb, 6, LIST]
  const small = [next, 0xfb, 28]
  const smalls = () => [small, int(r.pick([1, 5, 40])), 0xfb, 6, SMALLS]
  const any = () => r.pick([nothing, small, pick, pick, node(nothing, small), node(pick, nothing)])
  const store = value => [root, index, value, 0xfb, 14, LIST]
  // Local 1 holds an object. CODE runs if it has the type.
  const when = (type, code) => [get(1), 0xfb, 20, type, 0x04, 0x40, code, 0x0b]
  const self = type => [get(1), 0xfb, 22, type], length = [self(LIST), 0xfb, 15]
  const change = () => r.any(
    () => when(NODE, [self(NODE), any(), 0xfb, 5, NODE, r.int(2)]),
    () => when(SMALLS, [self(SMALLS), next, self(SMALLS), 0xfb, 15, 0x70, small, 0xfb, 14, SMALLS]),
    () => when(LIST, [length, 0x04, 0x40, self(LIST), next, length, 0x70, any(), 0xfb, 14, LIST, 0x0b]),
    () => when(LIST, [self(LIST), int(0), any(), length, 0xfb, 16, LIST]),
    () => when(LIST, [length, int(size), 0x4d, 0x04, 0x40, self(LIST), int(0), root, int(0), length, 0xfb, 17, LIST, LIST, 0x0b]),
    () => when(LIST, [length, int(4), 0x4b, 0x04, 0x40, self(LIST), int(1), int(0), int(3), 0xfb, 19, LIST, 0, 0x0b]))
  const operations = r.times(2 + r.int(5), () => {
    const code = r.any(
      () => store(any()),
      () => store(node(pick, pick)),
      () => store(list()),
      () => store(smalls()),
      () => [node(nothing, nothing), 0x1a],
      () => [list(), 0x1a],
      () => [pick, set(1), change()])
    return r.chance(0.6) ? code : [get(0), int(r.pick([3, 63, 1023])), 0x71, 0x45, 0x04, 0x40, code, 0x0b]
  })
  const step = [[[1, EQ]], [0x03, 0x40, operations, store(nothing), get(0), 0x41, 1, 0x6b, 0x22, 0, 0x0d, 0, 0x0b]]
  const child = code => [get(2), [0x42, 31], 0x7e, code, get(1), 0x41, 1, 0x6b, 0x10, HASH, 0x7c, set(2)]
  // The hash of the object in local 0 down to the depth in local 1
  const hash = [[[1, I64], [1, I32]], [[0x42, 7], set(2), get(1), 0x45, 0x04, 0x40, [0x42, 3], 0x0f, 0x0b,
    get(0), 0xfb, 20, NODE, 0x04, 0x40, get(0), 0xfb, 22, NODE, 0xfb, 2, NODE, 2, set(2),
    r.int(2) ? [child([get(0), 0xfb, 22, NODE, 0xfb, 2, NODE, 0]), child([get(0), 0xfb, 22, NODE, 0xfb, 2, NODE, 1])] : child([get(0), 0xfb, 22, NODE, 0xfb, 2, NODE, 1]), 0x0b,
    get(0), 0xfb, 20, LIST, 0x04, 0x40, 0x03, 0x40, get(3), get(0), 0xfb, 22, LIST, 0xfb, 15, 0x49, get(3), int(6), 0x49, 0x71, 0x04, 0x40,
    child([get(0), 0xfb, 22, LIST, get(3), 0xfb, 11, LIST]), get(3), 0x41, 1, 0x6a, set(3), 0x0c, 1, 0x0b, 0x0b, 0x0b,
    get(0), 0xfb, 20, SMALLS, 0x04, 0x40, get(0), 0xfb, 22, SMALLS, int(0), 0xfb, 11, SMALLS, 0xfb, 29, 0xac, set(2), 0x0b,
    get(0), 0xfb, 20, 0x6c, 0x04, 0x40, get(0), 0xfb, 22, 0x6c, 0xfb, 29, 0xac, set(2), 0x0b, get(2)]]
  const total = [[[1, I64]], [0x03, 0x40, get(1), [0x42, 31], 0x7e, root, get(0), 0xfb, 11, LIST, int(4), 0x10, HASH, 0x7c, set(1),
    get(0), 0x41, 1, 0x6a, 0x22, 0, int(size), 0x48, 0x0d, 0, 0x0b, get(1)]]
  const all = [[[], [0x23, 0, int(1103515245), 0x6c, int(12345), 0x6a, 0x24, 0, 0x23, 0, int(8), 0x76]], hash, step, total,
    [[], [root, get(0), 0xfb, 11, LIST]], [[[1, EQ]], [get(0), set(1), r.times(1 + r.int(3), change)]], [[], [int(size), 0xfb, 7, LIST, 0x24, 1]],
    [[], [root, get(0), node(small, nothing), 0xfb, 14, LIST]]]
  const functionTypes = [[0x60, 0, 1, I32], [0x60, 2, EQ, I32, 1, I64], [0x60, 1, I32, 0], [0x60, 1, I32, 1, I64], [0x60, 1, I32, 1, EQ], [0x60, 1, EQ, 0], [0x60, 0, 0], [0x60, 1, I32, 0]]
  const exports = { hash: HASH, step: STEP, total: TOTAL, take: TAKE, poke: POKE, init: INIT, reach: REACH }
  return `
const graph = new WebAssembly.Instance(new WebAssembly.Module(new Uint8Array([0, 97, 115, 109, 1, 0, 0, 0,
section(1, ${JSON.stringify([[0x5f, 3, EQ, 1, EQ, 1, I64, 1], [0x5e, EQ, 1], ...functionTypes, [0x5e, 0x6c, 1]])}),
section(3, ${JSON.stringify(all.map((_, i) => 2 + i))}),
section(6, [[${I32}, 1, 0x41, 1, 0x0b], [0x63, ${LIST}, 1, 0xd0, ${LIST}, 0x0b]]),
section(7, [${Object.entries(exports).map(([n, i]) => `[name('${n}'), 0, ${i}]`)}]),
section(9, [[5, ${EQ}, 3, [0xd0, ${EQ}, 0x0b], [0x41, 5, 0xfb, 28, 0x0b], [0x41, 9, 0xfb, 28, 0x0b]]]),
section(10, [
${all.map(([locals, code]) => `body(${JSON.stringify(locals)}, ${JSON.stringify([code].flat(Infinity))})`).join(',\n')}
])].flat(Infinity)))).exports;
graph.init();
const held = [];
for (let round = 0; round < ${r.pick([3, 20])}; round++) {
graph.step(${r.pick([100, 3000, 20000])});
for (let i = 0; i < ${r.pick([0, 3, 300])}; i++) {
const o = graph.take(i % ${size});
if (i % 3) held[i * 7 % 100] = o;
graph.poke(held[i * 11 % 100] ?? null);
}
for (const i of [${size}, ${size - 1}, -1, 0, ${size + 1}]) try { graph.reach(i) } catch (e) { show(i, e instanceof WebAssembly.RuntimeError) }
show('graph', graph.total(0), held.reduce((a, o) => a * 31n + graph.hash(o, 3) & 0xffffffffffffn, 0n));
}
`
}
