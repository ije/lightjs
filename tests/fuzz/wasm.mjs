import assert from 'node:assert/strict'
import { agents, exec, run } from './run.mjs'

const exportF = [3, 2, 1, 0, 7, 5, 1, 1, 102, 0, 0]
const instance = 'const m = new W.Module(bytes), i = new W.Instance(m), f = i.exports.f;'
const invalid = 'check(!W.validate(bytes)); throws(W.CompileError, () => new W.Module(bytes))'

function test(data, code) {
  const input = Buffer.from([0, 97, 115, 109, 1, 0, 0, 0, ...data])
  const source = `
    import bytes from 'test.wasm' with { type: 'bytes' }
    const W = WebAssembly
    function check(ok) { if (!ok) throw Error() }
    function throws(type, fn) {
      try { fn() } catch (e) { check(e instanceof type); return }
      throw Error()
    }
    ${code}
    print('ok')
  `
  assert.equal(exec([source, 'test.wasm'], input), 'ok\nok\n', code)
}

const add = [
  1, 7, 1, 96, 2, 127, 127, 1, 127, ...exportF,
  10, 9, 1, 7, 0, 32, 0, 32, 1, 106, 11
]
test(add, `
  const a = new Uint8Array(bytes.length + 4)
  a.set(bytes, 2)
  const b = new DataView(a.buffer, 2, bytes.length)
  check(W.validate(b) && !W.validate(a))
  const m = new W.Module(b)
  a.fill(0)
  const i = new W.Instance(m), f = i.exports.f
  check(m instanceof W.Module && i instanceof W.Instance)
  check(Object.isFrozen(i.exports) && Object.getPrototypeOf(i.exports) === null)
  check(f.length === 2 && f(20, 22) === 42 && !i.exports.x)
  check(f(20) === 20 && f('20', 22.9, 1) === 42 && f(2147483647, 1) === -2147483648)
  check(f(20, {valueOf() { return f(11, 11) }}) === 42)
  check(f.call(null, 1, 2) === 3 && f.bind(null, 20)(22) === 42)
  a.buffer.transfer()
  throws(TypeError, () => W.validate(a))
  throws(TypeError, () => W.Module(bytes))
  throws(TypeError, () => new W.Module([]))
  throws(TypeError, () => new W.Instance(bytes))
  throws(TypeError, () => new f())
`)
test(add, `
  const pair = await W.instantiate(bytes.buffer)
  check(pair.module instanceof W.Module && pair.instance.exports.f(20, 22) === 42)
  const i = await W.instantiate(await W.compile(bytes))
  check(i.exports.f(1, 2) === 3)
  const e = await W.instantiate(new Uint8Array()).catch(e => e)
  check(e instanceof W.CompileError)
`)

// A trapping start function only runs during instantiation.
test([
  1, 4, 1, 96, 0, 0, 3, 2, 1, 0, 5, 4, 1, 1, 0, 1,
  8, 1, 0, 10, 10, 1, 8, 0, 65, 0, 40, 2, 0, 26, 11
], `
  check(W.validate(bytes))
  const m = new W.Module(bytes)
  throws(W.RuntimeError, () => new W.Instance(m))
  check((await W.instantiate(m).catch(e => e)) instanceof W.RuntimeError)
`)
test([1, 4, 1, 96, 0, 0, ...exportF, 8, 1, 0, 10, 4, 1, 2, 0, 11],
  instance + 'check(f() === undefined)')

// Start reads the last overlapping data segment and writes the second global.
test([
  1, 8, 2, 96, 0, 0, 96, 0, 1, 127, 3, 3, 2, 0, 1, 5, 4, 1, 1, 1, 1,
  6, 12, 2, 127, 0, 65, 0xbf, 0x7f, 11, 127, 1, 65, 0, 11,
  7, 5, 1, 1, 102, 0, 1, 8, 1, 0, 12, 1, 2,
  10, 19, 2, 12, 0, 35, 0, 65, 0, 40, 2, 0, 106, 36, 1, 11, 4, 0, 35, 1, 11,
  11, 13, 2, 0, 65, 0, 11, 1, 7, 0, 65, 0, 11, 1, 107
], instance + 'check(f() === 42 && new W.Instance(m).exports.f() === 42)')

test([], `
  check(W.validate(new Uint32Array(bytes.buffer)))
  check(!W.validate(bytes.subarray(1)))
`)

// These names share a hash slot, including the empty name.
test([
  1, 5, 1, 96, 0, 1, 127, 3, 3, 2, 0, 0,
  7, 12, 3, 0, 0, 0, 1, 97, 0, 1, 1, 105, 0, 0,
  10, 11, 2, 4, 0, 65, 42, 11, 4, 0, 65, 7, 11
], instance + `
  const e = i.exports
  check(e['']() === 42 && e.a() === 7 && e.i === e[''] && !e.q)
  check(Object.keys(e).join() === ',a,i')
  const dup = bytes.slice()
  dup[31] = 97
  check(!W.validate(dup))
  dup[31] = 0
  check(new W.Instance(new W.Module(dup)).exports['\\0']() === 42)
`)

test([
  1, 6, 1, 96, 1, 127, 1, 127, ...exportF,
  10, 30, 1, 28, 1, 1, 127, 3, 64, 32, 1, 65, 17, 108, 32, 0, 107, 33, 1,
  32, 0, 65, 1, 107, 34, 0, 13, 0, 11, 32, 1, 11
], instance + `
  for (let n = 1; n < 69; n++) {
    let x = 0
    for (let i = n; i; i--) x = (x * 17 - i) | 0
    check(f(n) === x)
  }
`)
test([
  1, 6, 1, 96, 1, 127, 1, 127, 3, 2, 1, 0,
  5, 4, 1, 1, 1, 1, 7, 5, 1, 1, 102, 0, 0,
  10, 69, 1, 67, 1, 2, 127, 32, 0, 33, 2, 3, 64, 32, 0, 65, 1, 107,
  65, 2, 116, 32, 0, 54, 2, 0, 32, 0, 65, 1, 107, 34, 0, 13, 0, 11,
  32, 2, 33, 0, 3, 64, 32, 1, 32, 0, 65, 1, 107, 65, 2, 116, 40, 2, 0,
  106, 33, 1, 32, 0, 65, 1, 107, 34, 0, 13, 0, 11, 32, 1, 11
], instance + `
  for (let n = 1; n <= 23; n++) check(f(n) === n * (n + 1) / 2)
  throws(W.RuntimeError, () => f(16385))
  check(f(16384) === 134225920)
`)

test([
  1, 6, 1, 96, 1, 127, 1, 127, 3, 2, 1, 0,
  5, 4, 1, 1, 1, 2, 7, 5, 1, 1, 102, 0, 0,
  10, 9, 1, 7, 0, 32, 0, 40, 2, 0, 11,
  11, 7, 1, 0, 65, 20, 11, 1, 42
], instance + `
  throws(W.RuntimeError, () => f(65535))
  check(f(20) === 42)
  for (let j = 0; j < bytes.length; j++) W.validate(bytes.subarray(0, j))
`)

test([
  1, 5, 1, 96, 0, 1, 127, 3, 2, 1, 0,
  6, 6, 1, 127, 1, 65, 41, 11, 7, 5, 1, 1, 102, 0, 0,
  10, 13, 1, 11, 0, 35, 0, 65, 1, 106, 36, 0, 35, 0, 11
], instance + `
  check(f() === 42 && f() === 43)
  check(new W.Instance(m).exports.f() === 42 && f() === 44)
`)

test([
  1, 6, 1, 96, 1, 127, 1, 127, 3, 3, 2, 0, 0,
  7, 5, 1, 1, 102, 0, 0, 10, 22, 2,
  6, 0, 32, 0, 16, 1, 11,
  13, 1, 1, 127, 32, 0, 65, 2, 106, 33, 1, 32, 1, 11
], instance + 'check(f(20) === 22)')

test([
  1, 7, 1, 96, 2, 124, 124, 1, 124, ...exportF,
  10, 9, 1, 7, 0, 32, 0, 32, 1, 162, 11
], instance + 'check(f(2, 3) === 6 && Number.isNaN(f()))')

test([
  1, 7, 1, 96, 2, 126, 126, 1, 126, ...exportF,
  10, 9, 1, 7, 0, 32, 0, 32, 1, 124, 11
], instance + `
  check(f(-3n, 2n) === -1n && f(9007199254740993n, 1n) === 9007199254740994n)
  throws(TypeError, () => f(1, 2))
`)

test([
  1, 6, 1, 96, 1, 125, 1, 125, ...exportF,
  10, 6, 1, 4, 0, 32, 0, 11
], instance + 'check(f(16777217) === 16777216 && Object.is(f(-0), -0))')

test([
  1, 6, 1, 96, 1, 127, 1, 127, ...exportF,
  10, 9, 1, 7, 0, 32, 0, 65, 0, 108, 11
], `
  const b = bytes.slice()
  for (let n = 0; n < 64; n++) {
    b[b.length - 3] = n
    const f = new W.Instance(new W.Module(b)).exports.f
    check(f(0x80000003) === (0x80000003 * n | 0))
  }
`)

// A function and its memory, exported as f and m.
const shared = [5, 4, 1, 3, 1, 2]
const privateMem = [5, 4, 1, 1, 1, 2]
const imported = [2, 9, 1, 1, 97, 1, 98, 2, 3, 1, 2]
function memoryFn(params, results, body, memory = shared, data = []) {
  return [
    1, 4 + params.length + results.length, 1, 96, params.length, ...params, results.length, ...results,
    ...(memory[0] === 2 ? [...memory, 3, 2, 1, 0] : [3, 2, 1, 0, ...memory]),
    7, 9, 2, 1, 102, 0, 0, 1, 109, 2, 0,
    ...(data.length ? [12, 1, 1] : []),
    10, body.length + 4, 1, body.length + 2, 0, ...body, 11, ...data
  ]
}

test(memoryFn([127], [127], [32, 0, 64, 0]), instance + `
  const mem = i.exports.m, b = mem.buffer
  check(mem instanceof W.Memory && b instanceof SharedArrayBuffer && Object.isFrozen(b))
  check(b === mem.buffer && b.byteLength === 65536)
  const a = new Int32Array(b)
  Atomics.store(a, 0, 42)
  check(f(1) === 1 && f(1) === -1 && f(-1) === -1)
  check(b.byteLength === 65536 && mem.buffer.byteLength === 131072)
  check(Atomics.add(new Int32Array(mem.buffer), 0, 1) === 42 && a[0] === 43)
  check(new W.Instance(m).exports.m.buffer.byteLength === 65536)
  throws(RangeError, () => mem.grow(1))
  throws(TypeError, () => new W.Memory({initial: 1, shared: true}))
  throws(TypeError, () => new W.Memory({maximum: 1}))
  throws(RangeError, () => new W.Memory({initial: 2, maximum: 1}))
`)

test(memoryFn([], [127], [63, 0], privateMem), instance + `
  const mem = i.exports.m, b = mem.buffer, a = new Uint8Array(b)
  a[0] = 42
  throws(TypeError, () => b.transfer())
  check(mem.grow(1) === 1 && f() === 2)
  check(b.detached && a.length === 0 && new Uint8Array(mem.buffer)[0] === 42)
  const old = mem.buffer
  check(mem.grow(0) === 2 && old.detached)
`)

// The sizes of a 32-bit and a grown 64-bit memory.
test([
  1, 5, 1, 96, 0, 1, 126, 3, 2, 1, 0, 5, 5, 2, 0, 1, 4, 3, 7, 5, 1, 1, 102, 0, 0,
  10, 18, 1, 16, 0, 66, 1, 64, 1, 26, 63, 1, 66, 16, 126, 63, 0, 173, 124, 11
], instance + 'check(f() === 65n && f() === 81n)')

test(memoryFn([127], [127], [32, 0, 65, 1, 254, 30, 2, 0], imported), `
  const mem = new W.Memory({initial: 1, maximum: 2, shared: true})
  const imports = {a: {b: mem}}, m = new W.Module(bytes)
  const a = new W.Instance(m, imports).exports
  const b = (await W.instantiate(bytes, imports)).instance.exports
  check(a.m === mem && b.m === mem)
  check(a.f(0) === 0 && b.f(0) === 1 && new Int32Array(mem.buffer)[0] === 2)
  throws(W.RuntimeError, () => a.f(65536))
  check(mem.grow(1) === 1 && b.f(65536) === 0 && a.f(65536) === 1)
  throws(TypeError, () => new W.Instance(m))
  throws(W.LinkError, () => new W.Instance(m, {a: {}}))
  throws(W.LinkError, () => new W.Instance(m, {a: {b: new W.Memory({initial: 1, maximum: 2})}}))
  throws(W.LinkError, () => new W.Instance(m, {a: {b: new W.Memory({initial: 1, maximum: 3, shared: true})}}))
`)

// Exercise all nine families at every result and access width.
for (let op = 0; op < 63; op++) {
  const family = Math.floor(op / 7), variant = op % 7
  const align = [2, 3, 0, 1, 0, 1, 2][variant]
  const type = [127, 126, 127, 127, 126, 126, 126][variant]
  const params = [127], body = [32, 0]
  if (family) {
    params.push(type)
    body.push(32, 1)
  }
  if (family === 8) {
    params.push(type)
    body.push(32, 2)
  }
  body.push(254, 16 + op, align, 8, 254, 3, 0)
  const suffix = type === 126 ? 'n' : ''
  const expected = [21, 7, 28, 14, 5, 23, 18, 7, 7][family]
  const value = family === 8 ? 21 : 7
  test(memoryFn(params, family === 1 ? [] : [type], body), instance + `
    const a = new Uint8Array(i.exports.m.buffer)
    a[8] = 21
    check(f(0, ${value}${suffix}, 7${suffix}) === ${family === 1 ? 'undefined' : '21' + suffix})
    check(a[8] === ${expected})
    ${family === 8 ? 'check(f(0, 21' + suffix + ', 9' + suffix + ') === 7' + suffix + ' && a[8] === 7)' : ''}
    ${align ? 'throws(W.RuntimeError, () => f(1, 0' + suffix + ', 0' + suffix + '))' : ''}
    throws(W.RuntimeError, () => f(65528, 0${suffix}, 0${suffix}))
  `)
}

for (const wide of [0, 1]) {
  test(memoryFn([127, 127 - wide, 126], [127], [32, 0, 32, 1, 32, 2, 254, 1 + wide, 2 + wide, 0]), instance + `
    check(f(0, ${wide ? '1n' : '1'}, -1n) === 1)
    check(f(0, ${wide ? '0n' : '0'}, 0n) === 2)
    throws(W.RuntimeError, () => f(1, ${wide ? '0n' : '0'}, 0n))
    throws(W.RuntimeError, () => f(65536, ${wide ? '0n' : '0'}, 0n))
  `)
}
// The worker sees the old shared view while Wasm waits on the grown memory.
{
  const data = memoryFn([126], [127], [65, 0, 65, 0, 32, 0, 254, 1, 2, 0])
  const source = `
    const bytes = new Uint8Array([0,97,115,109,1,0,0,0,${data}])
    const {f,m} = new WebAssembly.Instance(new WebAssembly.Module(bytes)).exports
    agent.start("agent.receiveBroadcast(b => { " +
      "const a = new Int32Array(b); Atomics.add(a, 2, 42); " +
      "while (!Atomics.notify(a, 0, 1)) agent.sleep(1); agent.leaving() })")
    agent.broadcast(m.buffer)
    m.grow(1)
    print(f(1500000000n))
    print(new Int32Array(m.buffer)[2])
  `
  const input = '0 ' + source.length + ' 0 0\n' + source
  assert.equal(exec(['.', ''], input, { file: agents }), '0\n42\n')
}
test(memoryFn([127], [127], [32, 0, 65, 1, 254, 0, 2, 4]), instance + `
  const a = new Int32Array(i.exports.m.buffer)
  const waiter = Atomics.waitAsync(a, 1, 0, 1000)
  check(waiter.async && f(0) === 1 && f(0) === 0 && await waiter.value === 'ok')
  throws(W.RuntimeError, () => f(-1))
`)
test(memoryFn([], [127], [65, 0, 65, 0, 66, 0, 254, 1, 2, 0], privateMem),
  instance + 'throws(W.RuntimeError, () => f())')
test(memoryFn([], [127], [65, 0, 65, 1, 254, 0, 2, 0], privateMem), instance + 'check(f() === 0)')
test(memoryFn([], [127], [65, 0, 254, 16, 1, 0]), invalid)
test(memoryFn([], [], [254, 3, 1]), invalid)
test([5, 3, 1, 2, 1], invalid)
test([5, 4, 1, 3, 2, 1], invalid)
test([5, 3, 1, 6, 1], invalid)

test(memoryFn([127], [127], [
  32, 0, 65, 0, 65, 3, 252, 8, 0, 0, 252, 9, 0, 32, 0, 45, 0, 2
], shared, [11, 6, 1, 1, 3, 11, 22, 33]), instance + `
  throws(W.RuntimeError, () => f(65534))
  check(f(5) === 33 && new Uint8Array(i.exports.m.buffer)[5] === 11)
  throws(W.RuntimeError, () => f(5))
  check(new W.Instance(m).exports.f(0) === 33)
`)

test(memoryFn([127], [127], [
  65, 0, 65, 42, 65, 8, 252, 11, 0,
  32, 0, 65, 0, 65, 8, 252, 10, 0, 0, 32, 0, 45, 0, 7
]), instance + `
  check(f(3) === 42 && f(65528) === 42)
  throws(W.RuntimeError, () => f(65529))
`)

test(memoryFn([126], [126], [32, 0, 64, 0], [5, 4, 1, 7, 1, 3]), instance + `
  check(f(1n) === 1n && f(-1n) === -1n)
  check(i.exports.m.grow(1n) === 2n && i.exports.m.buffer.byteLength === 196608)
  throws(TypeError, () => i.exports.m.grow(1))
  const mem = new W.Memory({address: 'i64', initial: 1n, maximum: 2n, shared: true})
  check(mem.grow(1n) === 1n && mem.buffer instanceof SharedArrayBuffer)
  throws(TypeError, () => mem.grow(-1n))
  throws(TypeError, () => mem.grow(1n << 64n))
`)

// Import matching uses the declared maximum even above the allocation limit.
test([2, 12, 1, 1, 97, 1, 98, 1, 112, 1, 0, 128, 128, 128], invalid)
test([2, 13, 1, 1, 97, 1, 98, 1, 112, 1, 0, 128, 128, 128, 1], `
  const m = new W.Module(bytes)
  const table = {element: 'anyfunc', initial: 0}
  new W.Instance(m, {a: {b: new W.Table({...table, maximum: 2097152})}})
  throws(W.LinkError, () => new W.Instance(m, {a: {b: new W.Table({...table, maximum: 2097153})}}))
  throws(W.LinkError, () => new W.Instance(m, {a: {b: new W.Table(table)}}))
`)

test(memoryFn([126], [126], [32, 0, 66, 5, 254, 31, 67, 1, 0],
  [5, 7, 2, 1, 1, 1, 7, 1, 2], [11, 8, 1, 2, 1, 66, 0, 11, 1, 37]), instance + `
  check(f(0n) === 37n && f(0n) === 42n && new Uint8Array(i.exports.m.buffer)[0] === 0)
  throws(W.RuntimeError, () => f(4294967296n))
  throws(W.RuntimeError, () => f(-1n))
`)

test(memoryFn([], [127], [
  65, 0, 65, 42, 58, 64, 1, 0,
  65, 0, 65, 0, 65, 1, 252, 10, 0, 1, 65, 0, 45, 0, 0
], [5, 7, 2, 1, 1, 1, 3, 1, 2]), instance + 'check(f() === 42)')
test(memoryFn([], [127], [65, 0, 40, 66, 1, 0]), invalid)
test(memoryFn([], [127], [65, 0, 40, 2, 128, 128, 128, 128, 16]), invalid)

test(memoryFn([127, 126], [126, 127], [32, 1, 32, 0]), instance + `
  const r = f(42, -2n)
  check(Array.isArray(r) && r.length === 2 && r[0] === -2n && r[1] === 42)
`)
test(memoryFn([127], [127], [32, 0, 4, 127, 65, 7, 5, 65, 9, 11]),
  instance + 'check(f(1) === 7 && f(0) === 9)')
test(memoryFn([], [127], [3, 127, 65, 42, 11]), instance + 'check(f() === 42)')
test(memoryFn([], [], [2, 124, 2, 125, 0, 65, 1, 14, 1, 0, 1, 11, 26, 68,
  0, 0, 0, 0, 0, 0, 0, 0, 11, 26]), instance + 'throws(W.RuntimeError, f)')
test(memoryFn([127], [127], [65, 7, 65, 9, 32, 0, 27]),
  instance + 'check(f(1) === 7 && f(0) === 9)')
test(memoryFn([127], [127], [2, 127, 65, 42, 32, 0, 13, 0, 26, 65, 17, 11]),
  instance + 'check(f(1) === 42 && f(0) === 17)')
test(memoryFn([127], [127], [2, 64, 2, 64, 32, 0, 14, 1, 0, 1, 11, 65, 7, 15, 11, 65, 9]),
  instance + 'check(f(0) === 7 && f(1) === 9 && f(-1) === 9)')
test(memoryFn([], [127], [0]), instance + 'throws(W.RuntimeError, () => f())')
test(memoryFn([], [127], [65, 7, 2, 64, 26, 11]), invalid)
test([
  1, 7, 1, 96, 1, 127, 2, 127, 126, 3, 3, 2, 0, 0,
  7, 5, 1, 1, 102, 0, 0, 10, 15, 2,
  6, 0, 32, 0, 18, 1, 11, 6, 0, 32, 0, 66, 1, 11
], instance + 'check(f(42).join() === "42,1")')

// Compare scalar opcodes with Node, including both trapping and saturating casts.
const scalarTypes = [
  [69, 69, 127, 127], [70, 79, 127, 127, 2], [80, 80, 126, 127], [81, 90, 126, 127, 2],
  [91, 96, 125, 127, 2], [97, 102, 124, 127, 2],
  [103, 105, 127, 127], [106, 120, 127, 127, 2], [121, 123, 126, 126], [124, 138, 126, 126, 2],
  [139, 145, 125, 125], [146, 152, 125, 125, 2], [153, 159, 124, 124], [160, 166, 124, 124, 2],
  [167, 167, 126, 127], [168, 169, 125, 127], [170, 171, 124, 127], [172, 173, 127, 126],
  [174, 175, 125, 126], [176, 177, 124, 126], [178, 179, 127, 125], [180, 181, 126, 125],
  [182, 182, 124, 125], [183, 184, 127, 124], [185, 186, 126, 124], [187, 187, 125, 124],
  [188, 188, 125, 127], [189, 189, 124, 126], [190, 190, 127, 125], [191, 191, 126, 124],
  [192, 193, 127, 127], [194, 196, 126, 126],
  [197, 198, 125, 127], [199, 200, 124, 127], [201, 202, 125, 126], [203, 204, 124, 126]
]
function literal(x) {
  if (typeof x === 'bigint') return x + 'n'
  return Object.is(x, -0) ? '-0' : String(x)
}
for (const [first, last, type, result, arity = 1] of scalarTypes) {
  for (let op = first; op <= last; op++) {
    const params = Array(arity).fill(type)
    const body = arity === 1 ? [32, 0] : [32, 0, 32, 1]
    body.push(...(op > 196 ? [252, op - 197] : [op]))
    const data = memoryFn(params, [result], body)
    const binary = new Uint8Array([0, 97, 115, 109, 1, 0, 0, 0, ...data])
    const { f } = new WebAssembly.Instance(new WebAssembly.Module(binary)).exports
    const cases = type === 126 ? [[-19n, 5n], [0n, 0n], [-9223372036854775808n, -1n], [9007199254740993n, 33n]]
      : type === 127 ? [[-19, 5], [0, 0], [-2147483648, -1], [257, 33]]
      : [[-3.5, 1.25], [-0, 0], [0, -0], [NaN, 1], [Infinity, -Infinity], [2 ** 63, 2], [2 ** 64, 3]]
    let checks = instance
    for (const pair of cases) {
      const args = pair.slice(0, arity)
      const call = 'f(' + args.map(literal).join() + ')'
      try {
        checks += 'check(Object.is(' + call + ',' + literal(f(...args)) + '));'
      } catch (e) {
        assert(e instanceof WebAssembly.RuntimeError)
        checks += 'throws(W.RuntimeError, () => ' + call + ');'
      }
    }
    test(data, checks)
  }
}

// Exercise every SIMD opcode with deterministic inputs, including the relaxed
// operations on lanes where their permitted results agree.
const vector = bytes => [253, 12, ...bytes]
const va = vector([1, 17, 19, 64, 11, 21, 18, 64, 35, 25, 13, 64, 7, 8, 9, 64])
const vb = vector([16, 2, 8, 63, 8, 19, 4, 63, 14, 9, 3, 63, 7, 6, 5, 63])
const vc = vector(Array(16).fill(0))
for (const op of [232, 233, 244, 245]) {
  const wide = op > 233
  const nan = vector(wide ? [0, 0, 0, 0, 0, 0, 248, 127, ...Array(8).fill(0)]
    : [0, 0, 192, 127, ...Array(12).fill(0)])
  test(memoryFn([], [wide ? 126 : 127], [...nan, ...vc, 253, op, 1, 253, wide ? 29 : 27, 0]),
    instance + (wide ? 'check((f() & 0x7fffffffffffffffn) === 0x7ff8000000000000n)'
      : 'check((f() & 0x7fffffff) === 0x7fc00000)'))
}
const simdUnary = new Set([
  77, 83, 94, 95, 96, 97, 98, 99, 100, 103, 104, 105, 106, 116, 117, 122, 124, 125, 126, 127,
  128, 129, 131, 132, 135, 136, 137, 138, 148, 160, 161, 163, 164, 167, 168, 169, 170,
  192, 193, 195, 196, 199, 200, 201, 202, 224, 225, 227, 236, 237, 239,
  248, 249, 250, 251, 252, 253, 254, 255, 257, 258, 259, 260
])
const simdGaps = new Set([154, 162, 165, 166, 175, 176, 178, 179, 180, 187, 194, 197, 198,
  207, 208, 210, 211, 212, 226, 238])
for (let op = 0; op <= 275; op++) {
  if (simdGaps.has(op)) continue
  const ins = [253, ...(op < 128 ? [op] : [(op & 127) | 128, op >> 7])]
  const args = []
  let result = [83, 99, 100, 131, 132, 163, 164, 195, 196].includes(op) ? 127 : 0
  let store = true
  if (op < 12 || (op >= 84 && op <= 93)) {
    store = !(op === 11 || (op >= 88 && op <= 91))
    if (store) args.push(65, 16, ...va, 253, 11, 0, 0)
    args.push(65, store ? 16 : 0)
    if (op === 11 || (op >= 84 && op <= 91)) args.push(...vb)
    ins.push(0, 0)
    if (op >= 84 && op <= 91) ins.push(1)
  } else if (op === 12) {
    ins.push(...va.slice(2))
  } else if (op >= 15 && op <= 34) {
    const type = op <= 20 ? [127, 127, 127, 126, 125, 124][op - 15]
      : op < 29 ? 127 : op < 31 ? 126 : op < 33 ? 125 : 124
    if (op > 20) {
      args.push(...va)
      ins.push(1)
    }
    if (op <= 20 || [23, 26, 28, 30, 32, 34].includes(op)) {
      args.push(...(type >= 126 ? [192 - type, 42] : [192 - type, ...vb.slice(2, type === 125 ? 6 : 10)]))
    } else result = type
  } else {
    args.push(...va)
    if ([107, 108, 109, 139, 140, 141, 171, 172, 173, 203, 204, 205].includes(op)) args.push(65, 5)
    else if (!simdUnary.has(op)) args.push(...(op === 256 ? vc : vb))
    if (op === 13) ins.push(...Array.from({length: 16}, (_, i) => 23 - i))
    if (op === 82 || (op >= 261 && op <= 268) || op === 275) args.push(...vc)
  }
  const body = [...args, ...ins]
  if (!result && store) {
    body.unshift(65, 0)
    body.push(253, 11, 0, 0)
  }
  const data = memoryFn([], result ? [result] : [], body)
  const bytes = new Uint8Array([0, 97, 115, 109, 1, 0, 0, 0, ...data])
  assert(WebAssembly.validate(bytes), 'SIMD ' + op)
  const { f, m } = new WebAssembly.Instance(new WebAssembly.Module(bytes)).exports
  const value = f()
  const code = result ? 'check(Object.is(f(),' + literal(value) + '))'
    : 'f(); check(new Uint8Array(i.exports.m.buffer, 0, 16).join() === "' + new Uint8Array(m.buffer, 0, 16).join() + '")'
  test(data, instance + '/* SIMD ' + op + ' */' + code)
}

for (const op of [17, 19]) {
  test([
    1, 14, 3, 96, 1, 127, 1, 127, 96, 0, 1, 127, 96, 0, 1, 127,
    3, 3, 2, 0, 1, 4, 4, 1, 112, 0, 3,
    7, 5, 1, 1, 102, 0, 0, 9, 8, 1, 0, 65, 0, 11, 2, 1, 0,
    10, 14, 2, 7, 0, 32, 0, op, 2, 0, 11, 4, 0, 65, 42, 11
  ], instance + `
    check(f(0) === 42)
    throws(W.RuntimeError, () => f(1))
    throws(W.RuntimeError, () => f(2))
    throws(W.RuntimeError, () => f(3))
  `)
}

function tableFn(ops, table = [112, 1, 3, 4]) {
  return [
    1, 5, 1, 96, 0, 1, 127, 3, 3, 2, 0, 0, 4, table.length + 1, 1, ...table,
    7, 5, 1, 1, 102, 0, 0, 9, 5, 1, 1, 0, 1, 1,
    10, ops.length + 9, 2, ops.length + 2, 0, ...ops, 11, 4, 0, 65, 42, 11
  ]
}

function gcFn(type, ops, locals = [0]) {
  const n = locals.length + ops.length + 1
  return [
    1, type.length + 5, 2, ...type, 96, 0, 1, 127,
    3, 2, 1, 1, 7, 5, 1, 1, 102, 0, 0, 10, n + 2, 1, n, ...locals, ...ops, 11
  ]
}

const struct = [95, 1, 127, 1], array = [94, 127, 1], refLocal = [1, 1, 99, 0]
const returns42 = instance + 'check(f() === 42)'
const trap = instance + 'throws(W.RuntimeError, () => f())'
for (const op of [20, 21]) {
  test(tableFn([210, 1, op, 0]), returns42)
  test(tableFn([208, 0, op, 0]), trap)
}
test(tableFn([65, 1, 210, 1, 38, 0, 65, 1, 37, 0, 251, 22, 0, 20, 0]), returns42)
test(tableFn([210, 1, 251, 20, 0]), instance + 'check(f() === 1)')
test(tableFn([210, 1, 251, 20, 110]), invalid)
test(tableFn([65, 0, 210, 1, 65, 2, 252, 17, 0, 65, 1, 17, 0, 0]), returns42)
test(tableFn([210, 1, 65, 1, 252, 15, 0, 17, 0, 0]), returns42)
test(tableFn([208, 112, 65, 2, 252, 15, 0]), instance + 'check(f() === -1)')
test(tableFn([252, 16, 0]), instance + 'check(f() === 3)')
test(tableFn([65, 0, 65, 0, 65, 1, 252, 12, 0, 0, 252, 13, 0,
  65, 2, 65, 0, 65, 1, 252, 14, 0, 0, 65, 2, 17, 0, 0]), returns42)
test(tableFn([65, 3, 37, 0, 209]), trap)
test(tableFn([65, 0, 37, 0, 209], [111, 0, 1]), instance + 'check(f() === 1)')
test(tableFn([65, 0, 210, 1, 38, 0, 65, 0], [111, 0, 1]), invalid)
test(tableFn([66, 0, 210, 1, 38, 0, 66, 0, 17, 0, 0], [112, 4, 1]), returns42)
test(gcFn(struct, [65, 42, 251, 0, 0, 251, 2, 0, 0]), returns42)
test(gcFn(struct, [251, 1, 0, 34, 0, 65, 42, 251, 5, 0, 0, 32, 0, 251, 2, 0, 0], refLocal), returns42)
test(gcFn([95, 1, 120, 0], [65, 127, 251, 0, 0, 251, 3, 0, 0]), instance + 'check(f() === -1)')
test(gcFn([95, 1, 119, 0], [65, 127, 251, 0, 0, 251, 4, 0, 0]), instance + 'check(f() === 65535)')
test(gcFn(struct, [208, 0, 251, 2, 0, 0]), trap)
test(gcFn(struct, [251, 1, 0, 251, 2, 0, 1]), invalid)
test(gcFn([95, 1, 127, 0], [251, 1, 0, 65, 1, 251, 5, 0, 0, 65, 0]), invalid)
test(gcFn(array, [65, 42, 65, 3, 251, 6, 0, 65, 2, 251, 11, 0]), returns42)
test(gcFn(array, [65, 42, 251, 7, 0, 251, 15]), returns42)
test(gcFn(array, [65, 1, 65, 42, 251, 8, 0, 2, 65, 1, 251, 11, 0]), returns42)
test(gcFn(array, [65, 1, 251, 7, 0, 65, 1, 251, 11, 0]), trap)
test(gcFn(array, [
  65, 3, 251, 7, 0, 34, 0, 65, 0, 65, 42, 65, 2, 251, 16, 0,
  32, 0, 65, 1, 32, 0, 65, 0, 65, 2, 251, 17, 0, 0, 32, 0, 65, 2, 251, 11, 0
], refLocal), returns42)
test(gcFn(array, [65, 42, 251, 7, 0, 251, 22, 0, 251, 15]), returns42)
test(gcFn(array, [65, 42, 251, 7, 0, 251, 20, 106]), instance + 'check(f() === 1)')
test(gcFn(array, [208, 110, 251, 21, 0]), instance + 'check(f() === 1)')
test(gcFn(array, [208, 0, 251, 22, 0, 251, 15]), trap)
test(gcFn(array, [65, 127, 251, 28, 251, 29]), instance + 'check(f() === -1)')
test(gcFn(array, [65, 127, 251, 28, 251, 30]), instance + 'check(f() === 2147483647)')
test(gcFn([78, 1, 95, 1, 99, 0, 1], [
  251, 1, 0, 34, 0, 32, 0, 251, 5, 0, 0, 32, 0, 32, 0, 251, 2, 0, 0, 211
], refLocal), instance + 'check(f() === 1)')

// Packed elements of each type: array.new_fixed, new_data, init_data, fill and copy.
for (const [type, get, size, value] of [
  [120, 13, 1, [65, 0xc8, 1]], [119, 13, 2, [65, 0xc8, 1]], [127, 11, 4, [65, 0xc8, 1]], [126, 11, 8, [66, 0xc8, 1]]
]) {
  const at = i => [32, 0, 65, i, 251, get, 0, ...type === 126 ? [167] : []]
  const five = [0, 1, 2, 3, 4], section = (id, data) => [id, data.length, ...data]
  const next = [65, 31, 108]
  const body = [1, 1, 99, 0,
    ...value, ...value, 251, 8, 0, 2, 34, 0, 65, 1, 251, get, 0, ...type === 126 ? [167] : [],
    65, 1, 65, 5, 251, 9, 0, 0, 33, 0, ...five.flatMap(i => [...next, ...at(i), 106]),
    32, 0, 65, 1, ...value, 65, 3, 251, 16, 0, ...five.flatMap(i => [...next, ...at(i), 106]),
    32, 0, 65, 2, 65, 3, 65, 2, 251, 18, 0, 0, ...five.flatMap(i => [...next, ...at(i), 106]),
    32, 0, 65, 1, 32, 0, 65, 0, 65, 4, 251, 17, 0, 0, ...five.flatMap(i => [...next, ...at(i), 106]), 11]
  const bytes = Array.from({ length: 48 }, (_, i) => i * 37 & 255), view = new DataView(new Uint8Array(bytes).buffer)
  const load = at => size === 1 ? view.getUint8(at) : size === 2 ? view.getUint16(at, true) : view.getInt32(at, true)
  let sum = 200, a = five.map(i => load(1 + i * size))
  const add = () => { for (const x of a) sum = Math.imul(sum, 31) + x | 0 }
  add()
  a.fill(200, 1, 4), add()
  a[2] = load(3), a[3] = load(3 + size), add()
  a.copyWithin(1, 0, 4), add()
  const u = n => n < 128 ? [n] : [n & 127 | 128, n >> 7]
  test([
    ...section(1, [2, 94, type, 1, 96, 0, 1, 127]), 3, 2, 1, 1, 7, 5, 1, 1, 102, 0, 0, 12, 1, 1,
    10, ...u(body.length + u(body.length).length + 1), 1, ...u(body.length), ...body,
    ...section(11, [1, 1, bytes.length, ...bytes])
  ], instance + `check(f() === ${sum})`)
}

for (const type of [111, 110]) {
  test(memoryFn([type], [type], [32, 0]), instance + `
    const x = {}
    check(f(x) === x && f(f) === f && f(null) === null && f() === undefined)
    check(f('wasm') === 'wasm' && f(-20) === -20 && Object.is(f(-0), -0))
    check(f(1073741824) === 1073741824 && f(123n) === 123n)
  `)
}
test(memoryFn([112], [112], [32, 0]), instance + `
  check(f(null) === null && f(f) === f)
  throws(TypeError, () => f(() => 1))
`)
test(memoryFn([], [112], [210, 0]), instance + 'check(f() === f)')
test(memoryFn([111], [111], [32, 0, 251, 26, 251, 27]), instance + `
  const x = {}
  check(f(x) === x && f(null) === null && f(-42) === -42)
`)
test(memoryFn([108], [108], [32, 0]), instance + `
  check(f(-1073741824) === -1073741824 && f(1073741823) === 1073741823)
  throws(TypeError, () => f(1073741824))
  throws(TypeError, () => f({}))
`)
test([
  1, 21, 4, ...struct, 96, 0, 1, 100, 0, 96, 1, 100, 0, 1, 127, 96, 1, 110, 1, 110,
  3, 4, 3, 1, 2, 3, 7, 13, 3, 1, 102, 0, 0, 1, 103, 0, 1, 1, 104, 0, 2,
  10, 23, 3, 7, 0, 65, 42, 251, 0, 0, 11, 8, 0, 32, 0, 251, 2, 0, 0, 11, 4, 0, 32, 0, 11
], instance + `
  const x = f()
  check(Object.getPrototypeOf(x) === null && !Object.isExtensible(x))
  check(i.exports.g(x) === 42 && i.exports.h(x) === x && f() !== x)
  throws(TypeError, () => i.exports.g(null))
  throws(TypeError, () => i.exports.g({}))
`)

test([
  1, 5, 1, 96, 0, 1, 127, 3, 2, 1, 0,
  6, 17, 2, 127, 0, 65, 6, 11, 127, 0, 35, 0, 65, 9, 108, 65, 12, 107, 11,
  7, 5, 1, 1, 102, 0, 0, 10, 6, 1, 4, 0, 35, 1, 11
], returns42)
test([
  1, 5, 1, 96, 0, 1, 126, 3, 2, 1, 0,
  6, 15, 1, 126, 0, 66, 5, 66, 2, 124, 66, 7, 126, 66, 7, 125, 11,
  7, 5, 1, 1, 102, 0, 0, 10, 6, 1, 4, 0, 35, 0, 11
], instance + 'check(f() === 42n)')
test([
  1, 10, 2, ...struct, 96, 0, 1, 100, 0, 3, 2, 1, 1,
  6, 10, 1, 100, 0, 0, 65, 42, 251, 0, 0, 11,
  7, 5, 1, 1, 102, 0, 0, 10, 6, 1, 4, 0, 35, 0, 11
], instance + 'check(f() === f() && f() !== new W.Instance(m).exports.f())')
test(tableFn([65, 0, 37, 0, 20, 0], [64, 0, 100, 0, 0, 1, 210, 1, 11]), returns42)
test([6, 9, 1, 127, 0, 65, 0, 66, 0, 106, 11], invalid)

test([], `
  const g = new W.Global({value: 'i32', mutable: true}, 42)
  check(g instanceof W.Global && g.value === 42 && g.valueOf() === 42)
  g.value = -3.5
  check(g.value === -3)
  const h = new W.Global({value: 'i64'})
  check(h.value === 0n)
  throws(TypeError, () => h.value = 1n)
  const x = new W.Global({value: 'externref', mutable: true})
  check(x.value === undefined)
  x.value = g
  check(x.value === g)
`)
test([], `
  const t = new W.Table({element: 'externref', initial: 2, maximum: 4})
  check(t instanceof W.Table && t.length === 2 && t.get(0) === undefined)
  t.set(0, t)
  check(t.get(0) === t && t.grow(2, 'wasm') === 2 && t.get(3) === 'wasm')
  throws(RangeError, () => t.get(4))
  throws(RangeError, () => t.grow(1))
  const u = new W.Table({element: 'anyfunc', initial: 1})
  check(u.get(0) === null)
  throws(TypeError, () => u.set(0, () => 42))
`)
test([
  1, 5, 1, 96, 0, 1, 127, 3, 2, 1, 0,
  6, 6, 1, 127, 1, 65, 1, 11,
  7, 13, 3, 1, 102, 0, 0, 1, 103, 3, 0, 1, 104, 3, 0,
  10, 6, 1, 4, 0, 35, 0, 11
], instance + `
  const g = i.exports.g
  check(g === i.exports.h && g.value === 1)
  g.value = 42
  check(f() === 42)
`)
test([
  1, 5, 1, 96, 0, 1, 127, 3, 3, 2, 0, 0, 4, 5, 1, 112, 1, 1, 2,
  7, 13, 3, 1, 102, 0, 0, 1, 116, 1, 0, 1, 103, 0, 1,
  10, 14, 2, 7, 0, 65, 0, 17, 0, 0, 11, 4, 0, 65, 42, 11
], instance + `
  const t = i.exports.t
  check(t instanceof W.Table && t.get(0) === null)
  t.set(0, i.exports.g)
  check(f() === 42 && t.get(0) === i.exports.g)
  check(t.grow(1, f) === 1 && t.get(1) === f)
  t.set(0, null)
  throws(W.RuntimeError, () => f())
`)

test(memoryFn([110], [127], [2, 64, 32, 0, 213, 0, 26, 65, 42, 15, 11, 65, 0]),
  instance + 'check(f(123) === 42 && f(null) === 0)')
test(memoryFn([110], [127], [2, 110, 32, 0, 214, 0, 65, 0, 15, 11, 26, 65, 42]),
  instance + 'check(f(123) === 42 && f(null) === 0)')
test(memoryFn([110], [127], [2, 108, 32, 0, 251, 24, 1, 0, 110, 108, 26, 65, 0, 15, 11, 251, 29]),
  instance + 'check(f(42) === 42 && f({}) === 0 && f(null) === 0)')
test(memoryFn([110], [127], [2, 110, 32, 0, 251, 25, 1, 0, 110, 108, 251, 29, 15, 11, 26, 65, 0]),
  instance + 'check(f(42) === 42 && f({}) === 0 && f(null) === 0)')

function exceptionFn(ops) {
  return [
    1, 9, 2, 96, 0, 1, 127, 96, 1, 127, 0,
    3, 3, 2, 0, 0, 13, 5, 2, 0, 1, 0, 1,
    7, 5, 1, 1, 102, 0, 0, 10, ops.length + 11, 2,
    ops.length + 2, 0, ...ops, 11, 6, 0, 65, 42, 8, 0, 11
  ]
}
for (const ops of [[65, 42, 8, 0], [16, 1, 26]]) {
  test(exceptionFn([2, 127, 31, 64, 1, 0, 0, 0, ...ops, 11, 65, 0, 11]), returns42)
}
test(exceptionFn([2, 127, 31, 64, 2, 0, 1, 0, 0, 0, 0, 16, 1, 26, 11, 65, 0, 11]), returns42)
test(exceptionFn([2, 64, 31, 64, 1, 2, 0, 16, 1, 26, 11, 0, 11, 65, 42]), returns42)
test(exceptionFn([2, 127, 31, 64, 1, 0, 0, 0,
  2, 105, 31, 64, 1, 3, 0, 16, 1, 26, 11, 0, 11, 10, 11, 0, 11]), returns42)
test(exceptionFn([2, 64, 31, 64, 1, 0, 0, 0, 11, 11, 65, 0]), invalid)
test(exceptionFn([208, 105, 10]), trap)

const v42 = [65, 42, 253, 17], lane3 = [253, 27, 3]
test(gcFn([95, 2, 123, 0, 127, 1], [...v42, 65, 42, 251, 0, 0, 251, 2, 0, 1]), returns42)
test(gcFn([95, 1, 123, 1], [251, 1, 0, 34, 0, ...v42, 251, 5, 0, 0,
  32, 0, 251, 2, 0, 0, ...lane3], refLocal), returns42)
test(gcFn([94, 123, 1], [...v42, 65, 3, 251, 6, 0, 65, 2, 251, 11, 0, ...lane3]), returns42)
test(gcFn([94, 123, 1], [65, 3, 251, 7, 0, 34, 0, 65, 1, ...v42, 65, 2, 251, 16, 0,
  32, 0, 65, 2, 251, 11, 0, ...lane3], refLocal), returns42)
test([
  1, 12, 2, 96, 0, 1, 127, 96, 3, 127, 123, 127, 1, 123, 3, 3, 2, 0, 1,
  7, 5, 1, 1, 102, 0, 0, 10, 28, 2,
  15, 0, 65, 1, ...v42, 65, 2, 16, 1, ...lane3, 11,
  10, 1, 1, 123, 32, 1, 33, 3, 32, 3, 11
], returns42)

const importFn = [
  1, 6, 1, 96, 1, 127, 1, 127, 2, 7, 1, 1, 97, 1, 98, 0, 0,
  3, 2, 1, 0, 7, 5, 1, 1, 102, 0, 1,
  10, 11, 1, 9, 0, 32, 0, 16, 0, 32, 0, 106, 11
]
test([0, 4, 1, 120, 1, 2, ...importFn, 0, 3, 1, 120, 3], `
  const m = new W.Module(bytes)
  const a = W.Module.imports(m), b = W.Module.exports(m)
  check(a.length === 1 && a[0].module === 'a' && a[0].name === 'b' && a[0].kind === 'function')
  check(b.length === 1 && b[0].name === 'f' && b[0].kind === 'function')
  const s = W.Module.customSections(m, 'x')
  check(s.length === 2 && new Uint8Array(s[0]).join() === '1,2' && new Uint8Array(s[1])[0] === 3)
  check(W.Module.customSections(m, 'missing').length === 0)
  new Uint8Array(s[0])[0] = 0
  check(new Uint8Array(W.Module.customSections(m, 'x')[0])[0] === 1)
`)
test(importFn, `
  const m = new W.Module(bytes)
  throws(W.LinkError, () => new W.Instance(m, {a: {b: 3}}))
  const other = new W.Instance(new W.Module(new Uint8Array([0,97,115,109,1,0,0,0,${add}]))).exports.f
  throws(W.LinkError, () => new W.Instance(m, {a: {b: other}}))
  const f = new W.Instance(m, {a: {b(n) {return n + 2}}}).exports.f
  check(f(20) === 42)
`)
test(importFn, `
  const f = new W.Instance(new W.Module(bytes), {a: {b(n) {
    if (n < 0) throw TypeError()
    return n === 0 ? 1 : f(n - 1)
  }}}).exports.f
  throws(TypeError, () => f(-1))
  check(f(9) === 46)
`)
test(importFn, `
  const obj = { delta: 2, add(x) { return this.delta + x } }, values = [5, 7]
  const f = new W.Instance(new W.Module(bytes), {a: {b(n) {
    return obj.add(values[n]) + (n === 1)
  }}}).exports.f
  check(f(1) === 11)
  check(f(0) === 7)
`)
test([
  1, 7, 1, 96, 1, 127, 2, 127, 126, 2, 7, 1, 1, 97, 1, 98, 0, 0,
  7, 5, 1, 1, 102, 0, 0
], `
  const { f } = new W.Instance(new W.Module(bytes), {a: {b(n) {return [n, 42n]}}}).exports
  check(f(7).join() === '7,42')
`)
test([
  1, 5, 1, 96, 0, 1, 127, 2, 8, 1, 1, 97, 1, 98, 3, 127, 1, 3, 2, 1, 0,
  7, 9, 2, 1, 102, 0, 0, 1, 103, 3, 0,
  10, 13, 1, 11, 0, 35, 0, 65, 1, 106, 36, 0, 35, 0, 11
], `
  const g = new W.Global({value: 'i32', mutable: true}, 41)
  const i = new W.Instance(new W.Module(bytes), {a: {b: g}})
  check(i.exports.g === g && i.exports.f() === 42 && g.value === 42)
  g.value = 0
  check(i.exports.f() === 1)
`)
test([
  1, 5, 1, 96, 0, 1, 127, 2, 8, 1, 1, 97, 1, 98, 3, 127, 0, 3, 2, 1, 0,
  6, 9, 1, 127, 0, 35, 0, 65, 1, 106, 11,
  7, 5, 1, 1, 102, 0, 0, 10, 6, 1, 4, 0, 35, 1, 11
], `
  const { f } = new W.Instance(new W.Module(bytes), {a: {b: 41}}).exports
  check(f() === 42)
`)

test([
  1, 6, 1, 96, 1, 127, 1, 127,
  2, 10, 1, 1, 97, 1, 98, 1, 112, 1, 1, 2,
  3, 3, 2, 0, 0, 7, 13, 3, 1, 102, 0, 0, 1, 103, 0, 1, 1, 116, 1, 0,
  10, 19, 2, 9, 0, 32, 0, 65, 0, 17, 0, 0, 11, 7, 0, 32, 0, 65, 2, 106, 11
], `
  const t = new W.Table({element: 'anyfunc', initial: 1, maximum: 2})
  const m = new W.Module(bytes)
  const a = new W.Instance(m, {a: {b: t}}).exports
  const b = new W.Instance(m, {a: {b: t}}).exports
  check(a.t === t && b.t === t)
  t.set(0, a.g)
  check(b.f(40) === 42 && a.f(40) === 42 && b.t.get(0) === a.g)
  t.set(0, b.g)
  check(a.f(40) === 42)
  t.grow(1)
  check(b.t.length === 2)
`)

test([], `
  const t = new W.Tag({parameters: ['i32', 'i64', 'externref']})
  const e = new W.Exception(t, [42, 7n, t])
  check(e instanceof W.Exception && t instanceof W.Tag && e.is(t))
  check(e.getArg(t, 0) === 42 && e.getArg(t, 1) === 7n && e.getArg(t, 2) === t)
  throws(RangeError, () => e.getArg(t, 3))
  throws(TypeError, () => e.getArg(new W.Tag({parameters: []}), 0))
`)
test([
  1, 9, 2, 96, 0, 1, 127, 96, 1, 127, 0,
  3, 2, 1, 0, 13, 3, 1, 0, 1,
  7, 9, 2, 1, 102, 0, 0, 1, 116, 4, 0,
  10, 8, 1, 6, 0, 65, 42, 8, 0, 11
], instance + `
  let caught = false
  try { f() } catch (e) {
    const t = i.exports.t
    check(e instanceof W.Exception && e.is(t) && e.getArg(t, 0) === 42)
    caught = true
  }
  check(caught)
`)

test([
  1, 9, 2, 96, 0, 1, 127, 96, 1, 127, 0,
  2, 14, 2, 1, 97, 1, 98, 0, 0, 1, 97, 1, 116, 4, 0, 1,
  3, 2, 1, 0, 7, 9, 2, 1, 102, 0, 1, 1, 116, 4, 0,
  10, 16, 1, 14, 0, 2, 127, 31, 127, 1, 0, 0, 0, 16, 0, 11, 11, 11
], `
  const t = new W.Tag({parameters: ['i32']})
  const i = new W.Instance(new W.Module(bytes), {a: {t, b() { throw new W.Exception(t, [42]) }}})
  check(i.exports.t === t && i.exports.f() === 42)
`)

// Two aliases of the same JS tag catch callback errors and guest throws.
test([
  1, 9, 2, 96, 0, 1, 111, 96, 1, 111, 0,
  2, 21, 3, 1, 97, 1, 98, 0, 0, 1, 97, 1, 116, 4, 0, 1, 1, 97, 1, 118, 4, 0, 1,
  3, 4, 3, 0, 1, 0, 7, 13, 3, 1, 102, 0, 1, 1, 103, 0, 2, 1, 104, 0, 3,
  10, 40, 3, 14, 0, 2, 111, 31, 111, 1, 0, 0, 0, 16, 0, 11, 11, 11,
  6, 0, 32, 0, 8, 1, 11, 16, 0, 2, 111, 31, 111, 1, 0, 0, 0, 16, 0, 8, 1, 11, 11, 11
], `
  const m = new W.Module(bytes), t = W.JSTag, obj = {}
  check(t instanceof W.Tag)
  throws(TypeError, () => new W.Exception(t, [obj]))
  const a = new W.Instance(m, {a: {t, v: t, b() {throw obj}}}).exports
  check(a.f() === obj)
  let error
  try { a.g(obj) } catch (e) { error = e }
  check(error === obj)
  const v = new W.Tag({parameters: ['externref']})
  const b = new W.Instance(m, {a: {t: v, v, b: () => obj}}).exports
  check(b.h() === obj)
`)

// A vector can cross a Wasm import without being converted to JS.
test([
  1, 10, 2, 96, 1, 123, 1, 123, 96, 0, 1, 127, 2, 7, 1, 1, 97, 1, 118, 0, 0,
  3, 2, 1, 1, 7, 9, 2, 1, 118, 0, 0, 1, 102, 0, 1,
  10, 13, 1, 11, 0, 65, 21, 253, 17, 16, 0, 253, 27, 0, 11
], `
  const a = new W.Instance(new W.Module(new Uint8Array([
    0, 97, 115, 109, 1, 0, 0, 0, 1, 6, 1, 96, 1, 123, 1, 123, 3, 2, 1, 0,
    7, 5, 1, 1, 118, 0, 0, 10, 11, 1, 9, 0, 32, 0, 32, 0, 253, 174, 1, 11
  ]))).exports
  const b = new W.Instance(new W.Module(bytes), {a}).exports
  check(b.v === a.v && b.f() === 42)
`)

// Imported vector globals preserve both halves, including in initializers.
test([
  1, 4, 1, 96, 0, 0, 2, 15, 2, 1, 97, 1, 118, 3, 123, 1, 1, 97, 1, 99, 3, 123, 0,
  3, 2, 1, 0, 6, 6, 1, 123, 0, 35, 1, 11, 7, 5, 1, 1, 102, 0, 0,
  10, 13, 1, 11, 0, 35, 0, 35, 2, 253, 174, 1, 36, 0, 11
], `
  const a = new W.Instance(new W.Module(new Uint8Array([
    0, 97, 115, 109, 1, 0, 0, 0, 1, 5, 1, 96, 0, 1, 127, 3, 2, 1, 0,
    6, 43, 2, 123, 1, 253, 12, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 21, 0, 0, 0, 11,
    123, 0, 253, 12, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 21, 0, 0, 0, 11,
    7, 13, 3, 1, 118, 3, 0, 1, 99, 3, 1, 1, 103, 0, 0, 10, 9, 1, 7, 0, 35, 0, 253, 27, 3, 11
  ]))).exports
  new W.Instance(new W.Module(bytes), {a}).exports.f()
  check(a.g() === 42)
`)

// Only the suspended caller holds a reference during collection.
test([
  1, 17, 4, 95, 1, 127, 0, 96, 0, 1, 100, 0, 96, 0, 0, 96, 0, 1, 127,
  2, 16, 2, 1, 97, 3, 110, 101, 119, 0, 1, 1, 97, 2, 103, 99, 0, 2,
  3, 2, 1, 3, 7, 5, 1, 1, 102, 0, 2, 10, 12, 1, 10, 0, 16, 0, 16, 1, 251, 2, 0, 0, 11
], `
  const a = new W.Instance(new W.Module(new Uint8Array([
    0, 97, 115, 109, 1, 0, 0, 0, 1, 13, 3, 95, 1, 127, 0, 96, 0, 1, 100, 0, 96, 0, 0,
    3, 3, 2, 1, 2, 7, 12, 2, 3, 110, 101, 119, 0, 0, 2, 103, 99, 0, 1,
    10, 38, 2, 7, 0, 65, 42, 251, 0, 0, 11, 28, 1, 1, 127, 65, 144, 206, 0, 33, 0,
    3, 64, 65, 1, 251, 0, 0, 26, 32, 0, 65, 1, 107, 34, 0, 13, 0, 11, 11
  ]))).exports
  check(new W.Instance(new W.Module(bytes), {a}).exports.f() === 42)
`)

// Equivalent recursive groups match even across module instances.
test([
  1, 30, 4, 78, 1, 95, 2, 99, 0, 0, 127, 0, 95, 2, 99, 1, 0, 127, 0,
  96, 1, 99, 1, 1, 100, 0, 96, 1, 100, 0, 1, 127,
  3, 3, 2, 2, 3, 7, 9, 2, 1, 102, 0, 0, 1, 103, 0, 1,
  10, 24, 2, 9, 0, 32, 0, 65, 42, 251, 0, 1, 11, 12, 0, 32, 0, 251, 2, 1, 0, 251, 2, 1, 1, 11
], instance + `
  const b = new W.Instance(new W.Module(bytes)).exports
  check(b.g(f(b.f(null))) === 42)
  throws(TypeError, () => b.f({}))
`)
test([
  1, 13, 3, 96, 0, 0, 96, 0, 1, 100, 0, 96, 0, 1, 112, 3, 4, 3, 0, 1, 2,
  7, 5, 1, 1, 102, 0, 2, 9, 5, 1, 3, 0, 1, 0,
  10, 14, 3, 2, 0, 11, 4, 0, 210, 0, 11, 4, 0, 18, 1, 11
], instance + 'check(typeof f() === "function")')
test([
  1, 14, 2, 96, 1, 99, 0, 0, 96, 2, 99, 0, 99, 0, 1, 112, 3, 2, 1, 0,
  10, 19, 1, 17, 0, 32, 0, 32, 0, 2, 1, 213, 0, 26, 16, 0, 208, 112, 11, 26, 11
], invalid)

const strings = {builtins: ['js-string']}
function stringImport(name, index = 0) {
  return [14, ...Buffer.from('wasm:js-string'), name.length, ...Buffer.from(name), 0, index]
}
for (const [name, params, result, checks] of [
  ['cast', [111], [100, 111], 'check(f("abc") === "abc"); throws(W.RuntimeError, () => f(null))'],
  ['test', [111], [127], 'check(f("x") === 1 && f(null) === 0 && f(42) === 0)'],
  ['length', [111], [127], 'check(f("a🌍") === 3); throws(W.RuntimeError, () => f(42))'],
  ['fromCharCode', [127], [100, 111], 'check(f(65536 + 65) === "A")'],
  ['fromCodePoint', [127], [100, 111], 'check(f(127757) === "🌍"); throws(W.RuntimeError, () => f(-1))'],
  ['charCodeAt', [111, 127], [127], 'check(f("Hi", 1) === 105); throws(W.RuntimeError, () => f("x", 1))'],
  ['codePointAt', [111, 127], [127], 'check(f("a🌍", 1) === 127757)'],
  ['concat', [111, 111], [100, 111], 'check(f("ab", "cd") === "abcd")'],
  ['substring', [111, 127, 127], [100, 111], 'check(f("abc", 1, 9) === "bc" && f("abc", 2, 0) === "")'],
  ['equals', [111, 111], [127], 'check(f(null, null) === 1 && f("a", "a") === 1 && f(null, "a") === 0)'],
  ['compare', [111, 111], [127], 'check(f("x", "y") === -1 && f("x", "x") === 0 && f("y", "x") === 1)']
]) {
  const imp = stringImport(name)
  const data = [
    1, 4 + params.length + result.length, 1, 96, params.length, ...params, 1, ...result,
    2, 1 + imp.length, 1, ...imp, 7, 5, 1, 1, 102, 0, 0
  ]
  const binary = new Uint8Array([0, 97, 115, 109, 1, 0, 0, 0, ...data])
  assert.equal(WebAssembly.Module.imports(new WebAssembly.Module(binary, strings)).length, 0)
  test(data, `
    const opt = {builtins: ['js-string']}
    check(W.validate(bytes, opt))
    const m = new W.Module(bytes, opt), f = new W.Instance(m).exports.f
    check(W.Module.imports(m).length === 0 && W.Module.imports(new W.Module(bytes)).length === 1)
  ` + checks)
}
const arrayStrings = [...stringImport('intoCharCodeArray', 1), ...stringImport('fromCharCodeArray', 2)]
test([
  1, 26, 4, 94, 119, 1,
  96, 3, 111, 99, 0, 127, 1, 127,
  96, 3, 99, 0, 127, 127, 1, 100, 111,
  96, 1, 111, 1, 111,
  2, arrayStrings.length + 1, 2, ...arrayStrings,
  3, 2, 1, 3, 7, 5, 1, 1, 102, 0, 2,
  10, 28, 1, 26, 1, 1, 99, 0, 65, 4, 251, 7, 0, 33, 1,
  32, 1, 65, 0, 32, 0, 32, 1, 65, 0, 16, 0, 16, 1, 11
], `
  const m = new W.Module(bytes, {builtins: ['js-string']})
  const f = new W.Instance(m).exports.f
  check(f("Hi🌍") === "Hi🌍")
  throws(W.RuntimeError, () => f("hello"))
`)
const lengthImport = stringImport('length')
test([1, 5, 1, 96, 0, 1, 127, 2, 1 + lengthImport.length, 1, ...lengthImport], `
  const opt = {builtins: ['js-string']}
  check(W.validate(bytes) && !W.validate(bytes, opt))
  throws(W.CompileError, () => new W.Module(bytes, opt))
`)
test([
  2, 9, 1, 1, 115, 2, 104, 105, 3, 111, 0, 7, 5, 1, 1, 103, 3, 0
], `
  const opt = {importedStringConstants: 's'}
  const m = await W.compile(bytes, opt)
  check(W.Module.imports(m).length === 0 && new W.Instance(m).exports.g.value === 'hi')
  const o = await W.instantiate(bytes, {}, opt)
  check(o.instance.exports.g.value === 'hi')
`)

// Keep one object live through many collections, then read it again.
test(gcFn(array, [
  65, 42, 65, 1, 251, 6, 0, 33, 0, 65, 0xa0, 0x8d, 6, 33, 1,
  3, 64, 65, 0x80, 8, 251, 7, 0, 26, 32, 1, 65, 1, 107, 34, 1, 13, 0, 11,
  32, 0, 65, 0, 251, 11, 0
], [2, 1, 99, 0, 1, 127]), returns42)
test([
  1, 8, 2, 94, 120, 1, 96, 0, 1, 127, 3, 2, 1, 1,
  7, 5, 1, 1, 102, 0, 0, 12, 1, 1,
  10, 17, 1, 15, 0, 65, 0, 65, 2, 251, 9, 0, 0, 65, 1, 251, 13, 0, 11,
  11, 5, 1, 1, 2, 7, 42
], returns42)

// The tenth byte of a signed i64 must extend its sign bit.
test([
  1, 5, 1, 96, 0, 1, 126, ...exportF,
  10, 15, 1, 13, 0, 66, ...Array(9).fill(0x80), 0x7f, 11
], instance + `
  check(f() === -9223372036854775808n)
  const bad = bytes.slice()
  bad[bad.length - 2] = 1
  check(!W.validate(bad))
`)
test([0, 5, 4, 0xf0, 0x9f, 0x8c, 0x8d], 'check(W.validate(bytes))')
test([0, 4, 3, 0xed, 0xa0, 0x80], invalid)
test([0, 3, 2, 0xc0, 0x80], invalid)
test([12, 1, 1, 11, 1, 0], invalid)
test([1, 0x80, 0x80, 0x80, 0x80, 16], invalid)
test([
  1, 5, 1, 96, 0, 1, 127,
  2, 35, 1, 22, ...Buffer.from('wasi_snapshot_preview1'), 8, ...Buffer.from('fd_write'), 0, 0
], 'check(W.validate(bytes)); throws(TypeError, () => new W.Instance(new W.Module(bytes)))')
add[add.length - 2] = 124 // i64.add on i32 operands
test(add, invalid)


// Deep recursion is limited by stack space and throws RangeError.
test([
  1, 6, 1, 96, 1, 127, 1, 127, 3, 3, 2, 0, 0, 7, 9, 2, 1, 102, 0, 0, 1, 103, 0, 1,
  10, 33, 2, 21, 0, 32, 0, 69, 4, 127, 65, 0, 5, 32, 0, 65, 1, 107, 16, 0, 65, 1, 106, 11, 11,
  9, 0, 32, 0, 65, 1, 106, 16, 1, 11
], `
  const e = new W.Instance(new W.Module(bytes)).exports
  check(e.f(50000) === 50000)
  throws(RangeError, () => e.g(0))
  check(e.f(5) === 5)
`)
test([
  1, 6, 1, 96, 1, 127, 1, 127, 2, 8, 1, 1, 109, 2, 106, 115, 0, 0, 3, 2, 1, 0,
  7, 5, 1, 1, 119, 0, 1,
  10, 23, 1, 21, 0, 32, 0, 69, 4, 127, 65, 0, 5, 32, 0, 65, 1, 107, 16, 0, 32, 0, 106, 11, 11
], `
  let e
  e = new W.Instance(new W.Module(bytes), {m: {js: n => e.w(n)}}).exports
  check(e.w(2000) === 2001000)
`)

// Multiple results from JS use the iterator protocol.
test([
  1, 10, 2, 96, 0, 2, 127, 127, 96, 0, 1, 127, 2, 7, 1, 1, 109, 1, 102, 0, 0,
  3, 2, 1, 1, 7, 5, 1, 1, 103, 0, 1, 10, 7, 1, 5, 0, 16, 0, 107, 11
], `
  const g = f => new W.Instance(new W.Module(bytes), {m: {f}}).exports.g()
  check(g(() => [5, 3]) === 2 && g(() => new Set([7, 3])) === 4)
  check(g(function* () { yield 9; yield 3 }) === 6)
  throws(TypeError, () => g(() => [1]))
  throws(TypeError, () => g(() => [1, 2, 3]))
  throws(TypeError, () => g(() => ({length: 2, 0: 1, 1: 2})))
`)

// WebIDL details of the JS API.
test(add, `
  const d = (o, k) => Object.getOwnPropertyDescriptor(o, k)
  check(d(W, 'validate').enumerable && !d(W, 'Module').enumerable)
  check(d(W.Module, 'imports').enumerable && d(W.Table.prototype, 'grow').enumerable)
  check(d(W.Global.prototype, 'valueOf').enumerable && W.Table.prototype.set.length === 1)
  throws(TypeError, () => new W.Memory({initial: 2 ** 32}))
  throws(TypeError, () => new W.Memory({initial: 1}).grow(2 ** 32))
  throws(RangeError, () => new W.Memory({initial: 65537}))
  check(new W.Global({value: {toString() { return 'i32' }}}, 7).value === 7)
  check(new W.Table({element: {toString() { return 'anyfunc' }}, initial: 2}).length === 2)
`)

// The GC heap grows past 256 MiB of live arrays.
test([
  1, 13, 3, 94, 127, 1, 94, 99, 0, 1, 96, 1, 127, 1, 127, 3, 2, 1, 2, 7, 5, 1, 1, 102, 0, 0,
  10, 50, 1, 48, 2, 1, 99, 1, 1, 127, 32, 0, 251, 7, 1, 33, 1, 3, 64, 32, 1, 32, 2,
  65, 128, 128, 192, 0, 251, 7, 0, 251, 14, 1, 32, 2, 65, 1, 106, 34, 2, 32, 0, 73, 13, 0, 11,
  32, 1, 251, 15, 11
], instance + 'check(f(40) === 40)')

// Locals beyond 4096 slots and more than 65536 functions.
test([
  1, 6, 1, 96, 1, 127, 1, 127, ...exportF,
  10, 17, 1, 15, 1, 131, 32, 126, 32, 0, 173, 33, 131, 32, 32, 131, 32, 167, 11
], instance + 'check(f(42) === 42)')
{
  const n = 65537, code = []
  for (let i = 0; i < n; i++) code.push(4, 0, 65, i < n - 1 ? 0 : 42, 11)
  test([
    1, 5, 1, 96, 0, 1, 127, 3, 0x84, 0x80, 4, 129, 128, 4, ...Array(n).fill(0),
    7, 7, 1, 1, 102, 0, 128, 128, 4, 10, 136, 128, 20, 129, 128, 4, ...code
  ], instance + 'check(f() === 42)')
}

// Float locals stay live across calls, traps and caught exceptions.
test([
  1, 16, 3, 96, 1, 124, 0, 96, 2, 124, 125, 1, 124, 96, 1, 124, 1, 124, 3, 4, 3, 1, 2, 2,
  13, 3, 1, 0, 0, 7, 5, 1, 1, 102, 0, 2, 10, 102, 3, 8, 0, 32, 0, 32, 1, 187, 162, 11,
  28, 0, 32, 0, 68, 0, 0, 0, 0, 0, 0, 0, 0, 100, 4, 64, 32, 0, 32, 0, 160, 8, 0, 11,
  32, 0, 170, 183, 11, 62, 3, 1, 124, 1, 125, 1, 124, 68, 0, 0, 0, 0, 0, 0, 248, 63, 33, 1,
  67, 0, 0, 32, 64, 33, 2, 32, 1, 32, 2, 16, 0, 33, 3, 2, 124, 31, 64, 1, 0, 0, 0, 32,
  0, 16, 1, 33, 1, 11, 32, 1, 11, 32, 1, 160, 32, 2, 187, 160, 32, 3, 160, 11
], `
  const f = new W.Instance(new W.Module(bytes)).exports.f
  check(f(2) === 4 + 1.5 + 2.5 + 3.75 && f(-3) === -6 + 2.5 + 3.75)
  throws(W.RuntimeError, () => f(-1e10))
  check(f(0.5) === 1 + 1.5 + 2.5 + 3.75)
`)

// A direct callee tail calls an import with several results.
test([
  1, 13, 2, 96, 2, 127, 124, 2, 127, 124, 96, 1, 127, 1, 124, 2, 7, 1, 1, 109, 1, 106, 0, 0,
  3, 3, 2, 0, 1, 7, 5, 1, 1, 102, 0, 2, 10, 34, 2, 8, 0, 32, 0, 32, 1, 18, 0, 11,
  23, 1, 1, 124, 32, 0, 68, 0, 0, 0, 0, 0, 0, 4, 64, 16, 1, 33, 1, 183, 32, 1, 160, 11
], `
  const f = new W.Instance(new W.Module(bytes), {m: {j: (a, b) => [a * 2, b * 3]}}).exports.f
  check(f(5) === 17.5)
  let n = 0
  for (let i = 0; i < 1000; i++) n += f(i)
  check(n === 999000 + 7500)
`)

// call_indirect and call_ref pass mixed arguments to local, foreign and JS functions.
test([
  1, 17, 2, 96, 3, 127, 124, 125, 2, 124, 127, 96, 4, 127, 127, 124, 125, 1, 124, 2, 15, 2, 1, 109,
  1, 116, 1, 112, 0, 4, 1, 109, 1, 106, 0, 0, 3, 3, 2, 0, 1, 7, 11, 2, 3, 111, 119, 110,
  0, 1, 1, 102, 0, 2, 9, 14, 2, 2, 0, 65, 0, 11, 0, 2, 1, 0, 3, 0, 1, 1, 10, 50,
  2, 13, 0, 32, 1, 32, 2, 187, 161, 32, 0, 65, 1, 106, 11, 34, 1, 1, 124, 32, 1, 32, 2, 32,
  3, 32, 0, 17, 0, 0, 183, 160, 33, 4, 32, 1, 32, 2, 32, 3, 210, 1, 20, 0, 183, 160, 32, 4,
  160, 11
], `
  const t = new W.Table({element: 'anyfunc', initial: 4})
  const j = (a, b, c) => [b + c, a * 10]
  const e = new W.Instance(new W.Module(bytes), {m: {t, j}}).exports
  t.set(2, e.f)
  const own = 15
  check(e.f(0, 6, 1, 0.5) === own && e.f(1, 6, 1, 0.5) === 61.5 + 7.5)
  const o = new W.Instance(new W.Module(bytes), {m: {t: new W.Table({element: 'anyfunc', initial: 4}), j}}).exports
  t.set(3, o.own)
  check(e.f(3, 6, 1, 0.5) === own)
  throws(W.RuntimeError, () => e.f(2, 6, 1, 0.5))
  throws(W.RuntimeError, () => e.f(9, 6, 1, 0.5))
  throws(W.RuntimeError, () => e.f(-1, 6, 1, 0.5))
`)

// Frames with many locals and few parameters are called directly and forward.
test([
  1, 12, 2, 96, 2, 127, 124, 1, 124, 96, 1, 127, 1, 124, 3, 4, 3, 0, 1, 0, 7, 5, 1, 1,
  102, 0, 1, 10, 79, 3, 23, 3, 11, 126, 1, 124, 1, 125, 32, 0, 172, 33, 12, 32, 1, 33, 13, 32,
  12, 185, 32, 13, 162, 11, 29, 0, 32, 0, 68, 0, 0, 0, 0, 0, 0, 248, 63, 16, 0, 32, 0, 68,
  0, 0, 0, 0, 0, 0, 224, 63, 16, 2, 160, 11, 23, 2, 12, 127, 1, 124, 32, 1, 33, 14, 32, 0,
  65, 3, 108, 33, 13, 32, 13, 183, 32, 14, 160, 11
], `
  const f = new W.Instance(new W.Module(bytes)).exports.f
  check(f(4) === 6 + 12.5 && f(-2) === -3 - 5.5)
`)

// Many float and vector results return through registers.
test([
  1, 18, 2, 96, 3, 125, 124, 123, 5, 124, 125, 123, 127, 124, 96, 2, 125, 124, 1, 124, 3, 3, 2, 0,
  1, 7, 5, 1, 1, 102, 0, 1, 10, 55, 2, 15, 0, 32, 1, 32, 0, 32, 2, 32, 0, 168, 32, 0,
  140, 187, 11, 37, 2, 1, 123, 1, 124, 32, 0, 32, 1, 32, 1, 253, 20, 16, 0, 33, 3, 183, 32, 3,
  160, 33, 3, 33, 2, 187, 32, 2, 253, 33, 0, 160, 160, 32, 3, 160, 11
], `
  const f = new W.Instance(new W.Module(bytes)).exports.f
  check(f(1.5, 4) === 4 + 1.5 + 4 - 0.5 && f(-2.5, 8) === 8 - 2.5 + 8 + 0.5)
`)

// Trapping truncations check both bounds.
test([
  1, 21, 4, 96, 1, 124, 1, 127, 96, 1, 125, 1, 127, 96, 1, 124, 1, 126, 96, 1, 125, 1, 126, 3,
  9, 8, 0, 0, 1, 1, 2, 2, 3, 3, 7, 33, 8, 1, 97, 0, 0, 1, 98, 0, 1, 1, 99, 0,
  2, 1, 100, 0, 3, 1, 101, 0, 4, 1, 103, 0, 5, 1, 104, 0, 6, 1, 107, 0, 7, 10, 49, 8,
  5, 0, 32, 0, 170, 11, 5, 0, 32, 0, 171, 11, 5, 0, 32, 0, 168, 11, 5, 0, 32, 0, 169, 11,
  5, 0, 32, 0, 176, 11, 5, 0, 32, 0, 177, 11, 5, 0, 32, 0, 174, 11, 5, 0, 32, 0, 175, 11
], `
  const x = new W.Instance(new W.Module(bytes)).exports
  const p32 = 2 ** 31, p64 = 2 ** 63
  const xs = [0, -0.9, -1, 0.9, NaN, Infinity, -Infinity, p32 - 0.5, p32, -p32 - 0.5, -p32 - 1, 2 * p32 - 0.5,
    2 * p32, p64, -p64, -p64 - 2048, 2 * p64, 2 * p64 - 4096, p64 - 1024, 1e30]
  const cases = [[x.a, -p32, p32, 0, 0], [x.b, 0, 2 * p32, 0, 1], [x.c, -p32, p32, 1, 0], [x.d, 0, 2 * p32, 1, 1],
    [x.e, -p64, p64, 0, 2], [x.g, 0, 2 * p64, 0, 2], [x.h, -p64, p64, 1, 2], [x.k, 0, 2 * p64, 1, 2]]
  for (const [fn, lo, hi, single, kind] of cases) for (let v of xs) {
    if (single) v = Math.fround(v)
    const t = Math.trunc(v)
    if (!(t >= lo && t < hi)) { throws(W.RuntimeError, () => fn(v)); continue }
    const r = fn(v)
    check(kind === 2 ? r === (lo ? BigInt(t) : BigInt.asIntN(64, BigInt(t))) : r === (kind ? t | 0 : t))
  }
`)

// NaN bits survive select, locals, globals, reinterpret and copysign.
test([
  1, 15, 2, 96, 3, 126, 126, 127, 1, 126, 96, 3, 127, 127, 127, 1, 127, 3, 3, 2, 0, 1, 6, 21,
  2, 124, 1, 68, 0, 0, 0, 0, 0, 0, 0, 0, 11, 125, 1, 67, 0, 0, 0, 0, 11, 7, 9, 2,
  1, 100, 0, 0, 1, 115, 0, 1, 10, 65, 2, 31, 1, 1, 124, 32, 0, 191, 36, 0, 35, 0, 32, 1,
  191, 32, 2, 27, 33, 3, 32, 3, 32, 1, 191, 166, 32, 3, 32, 2, 27, 189, 11, 31, 1, 1, 125, 32,
  0, 190, 36, 1, 35, 1, 32, 1, 190, 32, 2, 27, 33, 3, 32, 3, 32, 1, 190, 152, 32, 3, 32, 2,
  27, 188, 11
], `
  const {d, s} = new W.Instance(new W.Module(bytes)).exports
  const n = 0x7ff4000000000001n, m = -0x7ff7fffffffffeddn
  check(d(n, m, 1) === n - 2n ** 63n && d(n, m, 0) === m && d(m, n, 1) === m + 2n ** 63n && d(m, n, 0) === n)
  check(d(0n, -(2n ** 63n), 1) === -(2n ** 63n) && d(-(2n ** 63n), 0n, 1) === 0n)
  check(s(0x7f800001, -0x7fbfff00, 1) === -0x7fffff && s(0x7f800001, -0x7fbfff00, 0) === -0x7fbfff00)
  check(s(-0x400000, 0x7fa00000, 1) === 0x7fc00000)
`)

// Tail calls through the runtime run in constant stack.
test([
  1, 14, 2, 96, 4, 127, 126, 124, 125, 1, 124, 96, 1, 127, 1, 124, 3, 4, 3, 0, 0, 1, 4, 4, 1,
  112, 0, 2, 7, 5, 1, 1, 102, 0, 2, 9, 8, 1, 0, 65, 0, 11, 2, 0, 1, 10, 107, 3, 44, 0, 32, 0,
  69, 4, 64, 32, 2, 32, 3, 187, 160, 15, 11, 32, 0, 65, 1, 107, 32, 1, 66, 1, 124, 32, 2, 68,
  0, 0, 0, 0, 0, 0, 224, 63, 160, 32, 3, 65, 1, 19, 0, 0, 11, 34, 0, 32, 0, 69, 4, 64, 32, 1,
  185, 15, 11, 32, 0, 65, 1, 107, 32, 1, 32, 2, 32, 3, 67, 0, 0, 128, 63, 146, 65, 0, 19, 0, 0,
  11, 25, 0, 32, 0, 66, 0, 68, 0, 0, 0, 0, 0, 0, 0, 0, 67, 0, 0, 0, 0, 65, 0, 17, 0, 0, 11, 0,
  25, 4, 110, 97, 109, 101, 1, 12, 2, 0, 4, 101, 118, 101, 110, 1, 3, 111, 100, 100, 4, 4, 1,
  0, 1, 116
], `
  const f = new W.Instance(new W.Module(bytes)).exports.f
  check(f(0) === 0 && f(1) === 1 && f(7) === 4 && f(1000000) === 750000)
`)

// Results after a tail call and rounding in unreachable code.
test([
  1, 17, 3, 96, 1, 127, 2, 123, 125, 96, 1, 124, 1, 124, 96, 1, 127, 1, 126, 3, 4, 3, 0, 1, 2,
  7, 5, 1, 1, 102, 0, 2, 10, 92, 3, 39, 0, 32, 0, 69, 4, 64, 253, 12, 255, 255, 255, 255, 255,
  255, 255, 255, 251, 255, 255, 255, 255, 255, 255, 255, 67, 0, 0, 0, 128, 15, 11, 32, 0, 65,
  1, 107, 18, 0, 11, 12, 0, 32, 0, 15, 156, 34, 0, 158, 182, 145, 26, 11, 37, 2, 1, 123, 1,
  125, 32, 0, 16, 0, 33, 2, 33, 1, 32, 1, 253, 29, 1, 32, 2, 188, 173, 124, 68, 0, 0, 0, 0, 0,
  0, 4, 64, 16, 1, 176, 124, 11, 0, 14, 4, 110, 97, 109, 101, 1, 7, 2, 0, 1, 103, 1, 1, 104
], `
  const f = new W.Instance(new W.Module(bytes)).exports.f
  check(f(0) === 2147483645n && f(3) === 2147483645n)
`)

// Integer constants and locals as operands, and unsigned conversions.
test([
  1, 13, 2, 96, 2, 127, 126, 1, 126, 96, 2, 127, 126, 1, 124, 3, 3, 2, 0, 1, 7, 9, 2, 1, 97, 0,
  0, 1, 98, 0, 1, 10, 108, 2, 82, 2, 1, 127, 1, 126, 32, 0, 65, 33, 116, 32, 0, 65, 127, 118,
  106, 32, 0, 65, 255, 255, 255, 255, 7, 108, 115, 34, 2, 173, 32, 1, 66, 128, 128, 128, 128,
  16, 124, 66, 125, 126, 32, 1, 66, 193, 0, 137, 133, 124, 33, 3, 2, 64, 32, 2, 65, 126, 72,
  13, 0, 32, 1, 66, 128, 128, 128, 128, 120, 85, 13, 0, 32, 3, 66, 7, 124, 33, 3, 11, 32, 3,
  11, 23, 0, 32, 0, 179, 187, 32, 0, 184, 160, 32, 1, 181, 187, 160, 32, 1, 186, 160, 32, 1,
  185, 160, 11
], `
  const {a, b} = new W.Instance(new W.Module(bytes)).exports
  check(a(0, 0n) === -12884901888n && a(1, 1n) === -10737418244n && a(-1, -1n) === 15032385530n)
  check(a(0x7fffffff, 0x7fffffffffffffffn) === -9223372019674906628n && a(-2, -0x80000001n) === 6442450946n)
  check(a(5, -0x80000000n) === 8589934585n && b(0, 0n) === 0 && b(1, 1n) === 5)
  check(b(-1, -1n) === 36893488156009040000 && b(0x7fffffff, 0x7fffffffffffffffn) === 27670116114859295000)
  check(b(-2, -0x80000001n) === 36893488151714070000 && b(5, -0x80000000n) === 36893488143124136000)
`)

// Indirect calls with many mixed arguments reach JS and Wasm, and memory grows during a call.
test([
  1, 25, 3, 96, 10, 127, 124, 126, 125, 127, 124, 126, 125, 127, 124, 2, 124, 127, 96, 0, 0,
  96, 2, 127, 127, 1, 124, 2, 17, 2, 1, 109, 2, 106, 115, 0, 0, 1, 109, 4, 103, 114, 111, 119,
  0, 1, 3, 3, 2, 0, 2, 4, 4, 1, 112, 0, 2, 5, 3, 1, 0, 1, 7, 11, 2, 3, 109, 101, 109, 2, 0, 1,
  102, 0, 3, 9, 8, 1, 0, 65, 0, 11, 2, 0, 2, 10, 132, 1, 2, 52, 0, 16, 1, 65, 128, 128, 4, 65,
  7, 54, 2, 0, 32, 1, 32, 3, 187, 160, 32, 5, 160, 32, 7, 187, 160, 32, 9, 160, 32, 2, 32, 6,
  124, 185, 160, 32, 0, 32, 4, 106, 32, 8, 106, 65, 128, 128, 4, 40, 2, 0, 106, 11, 77, 2, 1,
  124, 1, 127, 65, 1, 65, 2, 65, 3, 32, 1, 68, 0, 0, 0, 0, 0, 0, 248, 63, 66, 2, 67, 0, 0, 32,
  64, 65, 3, 68, 0, 0, 0, 0, 0, 0, 18, 64, 66, 123, 67, 0, 0, 208, 64, 32, 1, 68, 0, 0, 0, 0,
  0, 0, 33, 64, 32, 0, 17, 0, 0, 33, 3, 33, 2, 106, 106, 32, 3, 106, 183, 32, 2, 160, 11, 0,
  27, 4, 110, 97, 109, 101, 1, 14, 3, 0, 2, 106, 115, 1, 4, 103, 114, 111, 119, 2, 1, 119, 4,
  4, 1, 0, 1, 116
], `
  let mem
  const js = (...a) => [a.reduce((x, y) => x + Number(y), 0), a.length]
  const {f, mem: m} = new W.Instance(new W.Module(bytes), {m: {js, grow: () => mem.grow(1)}}).exports
  mem = m
  check(f(0, 10) === 59.5 && f(1, 10) === 56.5 && m.buffer.byteLength === 131072)
  check(f(1, -3) === 30.5 && f(0, 1) === 41.5)
  throws(W.RuntimeError, () => f(2, 0))
  check(f(1, 0) === 36.5)
`)

// String builtins flatten concatenated and sliced strings.
test([
  1, 65, 10, 94, 119, 1, 96, 2, 111, 127, 1, 127, 96, 1, 111, 1, 127, 96, 2, 111, 111, 1, 100, 111,
  96, 3, 111, 127, 127, 1, 100, 111, 96, 2, 111, 111, 1, 127, 96, 1, 111, 1, 100, 111, 96, 3, 111,
  99, 0, 127, 1, 127, 96, 3, 99, 0, 127, 127, 1, 100, 111, 96, 2, 111, 127, 1, 111, 2, 168, 2, 11,
  14, 119, 97, 115, 109, 58, 106, 115, 45, 115, 116, 114, 105, 110, 103, 10, 99, 104, 97, 114, 67,
  111, 100, 101, 65, 116, 0, 1, 14, 119, 97, 115, 109, 58, 106, 115, 45, 115, 116, 114, 105, 110,
  103, 11, 99, 111, 100, 101, 80, 111, 105, 110, 116, 65, 116, 0, 1, 14, 119, 97, 115, 109, 58,
  106, 115, 45, 115, 116, 114, 105, 110, 103, 6, 108, 101, 110, 103, 116, 104, 0, 2, 14, 119, 97,
  115, 109, 58, 106, 115, 45, 115, 116, 114, 105, 110, 103, 6, 99, 111, 110, 99, 97, 116, 0, 3, 14,
  119, 97, 115, 109, 58, 106, 115, 45, 115, 116, 114, 105, 110, 103, 9, 115, 117, 98, 115, 116,
  114, 105, 110, 103, 0, 4, 14, 119, 97, 115, 109, 58, 106, 115, 45, 115, 116, 114, 105, 110, 103,
  6, 101, 113, 117, 97, 108, 115, 0, 5, 14, 119, 97, 115, 109, 58, 106, 115, 45, 115, 116, 114,
  105, 110, 103, 7, 99, 111, 109, 112, 97, 114, 101, 0, 5, 14, 119, 97, 115, 109, 58, 106, 115, 45,
  115, 116, 114, 105, 110, 103, 4, 116, 101, 115, 116, 0, 2, 14, 119, 97, 115, 109, 58, 106, 115,
  45, 115, 116, 114, 105, 110, 103, 4, 99, 97, 115, 116, 0, 6, 14, 119, 97, 115, 109, 58, 106, 115,
  45, 115, 116, 114, 105, 110, 103, 17, 105, 110, 116, 111, 67, 104, 97, 114, 67, 111, 100, 101,
  65, 114, 114, 97, 121, 0, 7, 14, 119, 97, 115, 109, 58, 106, 115, 45, 115, 116, 114, 105, 110,
  103, 17, 102, 114, 111, 109, 67, 104, 97, 114, 67, 111, 100, 101, 65, 114, 114, 97, 121, 0, 8, 3,
  2, 1, 9, 7, 56, 10, 1, 99, 0, 0, 2, 99, 112, 0, 1, 1, 108, 0, 2, 3, 99, 97, 116, 0, 3, 3, 115,
  117, 98, 0, 4, 2, 101, 113, 0, 5, 3, 99, 109, 112, 0, 6, 4, 116, 101, 115, 116, 0, 7, 4, 99, 97,
  115, 116, 0, 8, 2, 114, 116, 0, 11, 10, 31, 1, 29, 1, 1, 99, 0, 32, 1, 251, 7, 0, 33, 2, 32, 0,
  32, 2, 65, 0, 16, 9, 26, 32, 2, 65, 0, 32, 1, 16, 10, 11
], `
  const s = new W.Instance(new W.Module(bytes, {builtins: ['js-string']}), {}).exports
  const a = 'abcdefghij'.repeat(6), b = a + '\u00e9', c = (a + a).slice(3, 60)
  check(s.l(a) === 60 && s.c(a, 59) === 106 && s.l(b) === 61 && s.c(b, 60) === 233)
  check(s.eq(a, 'abcdefghij'.repeat(6)) === 1 && s.cmp(a, b) === -1)
  check(s.l(c) === 57 && s.sub(c, 1, 5) === 'efgh')
  // Literals, ropes, views and flat strings with one-byte and wide units.
  const long = 'pack my box with five dozen liquor jugs '
  const list = ['', 'a', '\\0', a, b, c, long + a, (b + long).slice(3, 90), (a + b).slice(5, 50), 'x\\ud83d' + '\\ude00' + a,
    a + '\\ud83d', '\\ude00' + a, '\\u4f60\\u597d'.repeat(20), ('\\u{1f30d}' + a).repeat(9), 'ab\\0cd'.repeat(9), '\\uffee' + a]
  for (const x of list) {
    check(s.l(x) === x.length && s.rt(x, x.length) === x)
    for (let i = 0; i < x.length; i++) check(s.c(x, i) === x.charCodeAt(i) && s.cp(x, i) === x.codePointAt(i))
    for (let i = 0; i < x.length; i += 7) check(s.sub(x, i, i + 40) === x.slice(i, i + 40) && s.sub(x, i, i + 3) === x.slice(i, i + 3))
    throws(W.RuntimeError, () => s.c(x, x.length))
    for (const y of list) {
      check(s.cat(x, y) === x + y && s.eq(x, y) === +(x === y))
      check(s.cmp(x, y) === (x < y ? -1 : +(x > y)))
    }
  }
  // Indexed reads do not decode again, and the units do not pile up.
  for (const x of [a.repeat(4000), b.repeat(4000)]) {
    let sum = 0, expected = 0
    for (let i = 0; i < x.length; i++) {
      sum += s.c(x, i)
      expected += x.charCodeAt(i)
    }
    check(sum === expected)
    for (let i = 0; i < 9000; i++) if (s.sub(x, i, x.length).length !== x.length - i) throw Error()
  }
`)

// Exports, references, buffers and frames keep their instance alive.
const second = '0061736d010000000111046000017f60016f0060016f016f600000022705016d01660000016d01680001016d03746167040001016d036d656d020001016d0174017000040307060000000201030606016901d0740b072c060166000201670003046c6f61640004077468726f756768000505636174636800060772657468726f7700070a3906040010000b070041011100000b070041082802000b0900200041021102000b120002691f40010300200010010b0f0b24000b050023000a0b'
test([
  1, 53, 11, 95, 2, 111, 1, 127, 1, 96, 1, 111, 0, 96, 1, 111, 1, 111, 96, 0, 1, 127, 96, 0, 1,
  111, 96, 1, 127, 2, 111, 111, 96, 0, 0, 96, 1, 111, 1, 110, 96, 1, 110, 1, 111, 96, 0, 2, 111,
  111, 96, 1, 112, 1, 127, 2, 16, 2, 1, 109, 2, 99, 98, 0, 2, 1, 109, 3, 116, 119, 111, 0, 5, 3,
  13, 12, 3, 6, 2, 1, 4, 7, 8, 1, 4, 9, 1, 10, 4, 7, 2, 112, 0, 4, 111, 0, 4, 5, 3, 1, 0, 1, 13, 3,
  1, 0, 1, 6, 17, 3, 111, 1, 208, 114, 11, 127, 1, 65, 40, 11, 99, 0, 1, 208, 113, 11, 7, 100, 16,
  1, 103, 3, 0, 1, 116, 1, 0, 3, 109, 101, 109, 2, 0, 3, 116, 97, 103, 4, 0, 1, 102, 0, 2, 4, 105,
  110, 105, 116, 0, 3, 4, 115, 108, 111, 119, 0, 4, 3, 112, 117, 116, 0, 5, 4, 116, 97, 107, 101,
  0, 6, 2, 109, 107, 0, 7, 4, 117, 110, 109, 107, 0, 8, 4, 107, 101, 101, 112, 0, 9, 4, 107, 101,
  112, 116, 0, 10, 4, 112, 97, 105, 114, 0, 11, 5, 116, 104, 114, 111, 119, 0, 12, 4, 99, 97, 108,
  108, 0, 13, 9, 5, 1, 1, 0, 1, 2, 10, 164, 1, 12, 30, 0, 65, 8, 65, 8, 40, 2, 0, 65, 1, 106, 54,
  2, 0, 35, 1, 65, 1, 106, 36, 1, 35, 1, 65, 8, 40, 2, 0, 106, 11, 12, 0, 65, 1, 65, 0, 65, 1, 252,
  12, 0, 0, 11, 31, 0, 65, 16, 65, 205, 0, 54, 2, 0, 32, 0, 16, 0, 33, 0, 65, 16, 40, 2, 0, 65,
  205, 0, 71, 4, 64, 0, 11, 32, 0, 11, 8, 0, 65, 2, 32, 0, 38, 1, 11, 6, 0, 65, 2, 37, 1, 11, 9, 0,
  32, 0, 65, 5, 251, 0, 0, 11, 11, 0, 32, 0, 251, 22, 0, 251, 2, 0, 0, 11, 11, 0, 32, 0, 65, 6,
  251, 0, 0, 36, 2, 11, 8, 0, 35, 2, 251, 2, 0, 0, 11, 6, 0, 65, 1, 16, 1, 11, 6, 0, 32, 0, 8, 0,
  11, 13, 0, 65, 0, 32, 0, 38, 0, 65, 0, 17, 3, 0, 11
], `
  const second = Uint8Array.from('${second}'.match(/../g), x => parseInt(x, 16))
  function churn() {
    for (let i = 0; i < 600; i++) new W.Memory({ initial: 1 })
    for (let i = 0, o; i < 1e5; i++) o = { i }
  }
  // Overwrite old stack slots before each collection.
  function drop(depth = 40) { return depth ? drop(depth - 1) + [depth, depth].length : churn() }
  const box = n => ({ n: [n] })
  const module = new W.Module(bytes), tag = new W.Tag({ parameters: ['externref'] })
  const make = (cb = x => (churn(), x)) => new W.Instance(module, { m: { cb, two: () => [box(1), box(2)] } }).exports
  const link = (e, h, t = e.t) => new W.Instance(new W.Module(second), { m: { f: e.f, mem: e.mem, t, h, tag: e.tag } }).exports
  const table = new W.Table({ element: 'anyfunc', initial: 4 })
  const held = (() => {
    const [a, b, c, d, e, f, g] = Array.from({ length: 7 }, () => make())
    table.set(1, a.f)
    b.init()
    c.g.value = box(3)
    d.f()
    e.put(box(5))
    e.keep(box(6))
    return [make().f, b.t, c.g, new Int32Array(d.mem.buffer), e, f.mk(box(7)), g.tag,
      new W.Global({ value: 'anyfunc' }, make().f), new W.Global({ value: 'anyref' }, make().mk(box(8)))]
  })()
  drop()
  drop()
  check(held[0]() === 42 && table.get(1)() === 42 && held[1].get(1)() === 42 && held[7].value() === 42)
  check(held[2].value.n[0] === 3 && held[3][2] === 1 && held[4].take().n[0] === 5 && held[4].kept().n[0] === 6)
  const e = make()
  check(e.unmk(held[5]).n[0] === 7 && e.unmk(held[8].value).n[0] === 8)
  check(new W.Exception(held[6], [box(9)]).getArg(held[6], 0).n[0] === 9)
  check(e.pair().map(x => x.n[0]).join() === '1,2')
  // The callee drops the last reference to its own instance.
  table.set(2, make(x => { table.set(2, null); drop(); return x }).slow)
  check(link(e, () => {}, table).through(box(10)).n[0] === 10)
  // Exceptions keep their identity across the guest.
  for (const v of [box(11), 0, new W.Exception(e.tag, [box(12)]), new W.Exception(tag, [box(13)])]) {
    const c = link(e, () => { throw v })
    c.catch(1)
    drop()
    try { c.rethrow(); check(false) } catch (x) { check(Object.is(x, v)) }
  }
`)

// Dead modules, instances, memories and guest objects are released.
test([
  1, 14, 3, 94, 127, 1, 96, 1, 111, 0, 96, 1, 127, 1, 100, 0, 3, 3, 2, 1, 2, 7, 11, 2, 1, 101, 0, 0,
  3, 98, 105, 103, 0, 1, 10, 12, 2, 2, 0, 11, 7, 0, 32, 0, 251, 7, 0, 11
], `
  for (let i = 0; i < 4e4; i++) new W.Memory({ initial: 1 })
  for (let i = 0; i < 5e3; i++) new W.Instance(new W.Module(bytes))
  const x = new W.Instance(new W.Module(bytes)).exports
  for (let i = 0; i < 6e3; i++) x.big(50000)
  for (let i = 0; i < 3e6; i++) x.e({ i })
`)

// An undefined initial table value counts as missing.
test(add, `
  for (const element of ['anyfunc', 'anyref', 'eqref', 'i31ref', 'structref', 'arrayref']) {
    check(new W.Table({ element, initial: 1 }, undefined).get(0) === null)
  }
  check(new W.Table({ element: 'externref', initial: 1 }, undefined).get(0) === undefined)
  check(new W.Table({ element: 'externref', initial: 1e7 }).length === 1e7)
`)

// Deep blocks and long element segments.
const leb = n => n < 128 ? [n] : [n & 127 | 128, ...leb(n >>> 7)]
const deep = Array(5e4).fill(0)
test([
  1, 5, 1, 96, 0, 1, 127, 3, 2, 1, 0, 4, 6, 1, 112, 0, ...leb(5e4), 7, 9, 2, 1, 102, 0, 0, 1, 116, 1, 0,
  9, ...leb(5e4 + 8), 1, 0, 65, 0, 11, ...leb(5e4), ...deep,
  10, ...leb(15e4 + 12), 1, ...leb(15e4 + 8), 0, ...deep.flatMap(() => [2, 64]), 12, ...leb(5e4 - 1), ...deep.map(() => 11), 65, 7, 11
], `
  const e = new W.Instance(new W.Module(bytes)).exports
  check(e.f() === 7 && e.t.get(49999) === e.f)
`)

// Dropped memories must return their 64 GB of address space, also when they are
// shared, and in scripts with several realms.
test([], `
  const drop = shared => {
    for (let i = 0; i < 3000; i++) new W.Memory({ address: 'i64', initial: 1n, maximum: 1048576n, shared })
  }
  drop(true)
  const realm = new ShadowRealm()
  drop(false)
  realm.evaluate('const W = WebAssembly; (' + drop + ')(false); 0')
`)
// A pending waiter keeps the address of its dropped memory.
test([], `
  const view = () => new Int32Array(new W.Memory({ initial: 1, maximum: 65536, shared: true }).buffer)
  const result = Atomics.waitAsync(view(), 0, 0, 800).value
  let woken = 0
  for (let i = 0; i < 6000; i++) woken += Atomics.notify(view(), 0)
  check(woken === 0 && await result === 'timed-out')
`)
{
  const host = (source, expected) => {
    const input = `0 ${source.length} 0 0\n${source}`
    assert.equal(exec(['.', 'globalThis'], input, { file: agents }), expected)
  }
  // Another agent still uses the memories and buffers that this one dropped.
  host(`
    const make = [
      () => new WebAssembly.Memory({ initial: 1, maximum: 65536, shared: true }).buffer,
      () => new SharedArrayBuffer(65536)
    ]
    agent.start("agent.receiveBroadcast(b => { const x = new Int32Array(b); agent.sleep(100); " +
      "agent.receiveBroadcast(b => { agent.report(x[5] + ',' + new Int32Array(b)[5]); agent.leaving() }) })")
    for (const f of make) {
      const b = f()
      new Int32Array(b)[5] = 42
      agent.broadcast(b)
    }
    for (let i = 0; i < 5000; i++) for (const f of make) new Int32Array(f())[5] = 1
    let r
    while ((r = agent.getReport()) === null) agent.sleep(1)
    print(r)
  `, '42,42\n')

  const str = s => [s.length, ...Buffer.from(s)]
  const section = (id, ...items) => [id, items.flat().length + 1, items.length, ...items.flat()]
  const body = (...code) => [code.length + 2, 0, ...code, 11]
  const binary = (...sections) => JSON.stringify([0, 97, 115, 109, 1, 0, 0, 0, ...sections.flat()])
  const read = [32, 0, 251, 22, 0, 251, 2, 0, 0]
  // s(i, x) stores a new struct in the imported table, c(n) makes garbage and v(s) reads the field.
  const structs = binary(
    section(1, [95, 1, 127, 1], [96, 2, 127, 127, 0], [96, 1, 127, 0], [96, 1, 110, 1, 127]),
    section(2, [...str('a'), ...str('t'), 1, 110, 0, 1]), section(3, [1], [2], [3]),
    section(7, [...str('s'), 0, 0], [...str('c'), 0, 1], [...str('v'), 0, 2]),
    section(10, body(32, 0, 32, 1, 251, 0, 0, 38, 0),
      body(3, 64, 65, 127, 251, 0, 0, 26, 32, 0, 65, 1, 107, 34, 0, 13, 0, 11), body(...read)))
  // The first type here is a struct with an externref.
  const other = binary(section(1, [95, 1, 111, 1], [96, 1, 110, 1, 111]), section(3, [1]),
    section(7, [...str('v'), 0, 0]), section(10, body(...read)))
  // Only another realm refers to these structs.
  host(`
    const realms = [globalThis, createRealm()]
    const make = (r, code, imports) =>
      new r.WebAssembly.Instance(new r.WebAssembly.Module(new r.Uint8Array(code)), imports).exports
    for (const A of realms) for (const B of realms) {
      const t = new B.WebAssembly.Table({ element: 'anyref', initial: 40 })
      const a = make(A, ${structs}, { a: { t } }), held = []
      for (let i = 0; i < 40; i++) a.s(i, i + 1000)
      a.c(100000)
      for (let i = 0; i < 40; i += 2) {
        held[i] = t.get(i)
        t.set(i, null)
      }
      A.gc()
      a.c(100000)
      B.gc()
      A.gc()
      a.c(1500000)
      for (let i = 0; i < 40; i++) if (a.v(i & 1 ? t.get(i) : held[i]) !== i + 1000) throw Error()
      try {
        make(B, ${other}).v(held[0])
        print('no trap')
      } catch (e) {
        if (e.name !== 'RuntimeError') print(e.name)
      }
    }
    print('ok')
  `, 'ok\n')
}

// An unreachable select leaves an unknown type for the next one.
test([1, 4, 1, 96, 0, 0, 3, 2, 1, 0, 10, 9, 1, 7, 0, 0, 27, 65, 1, 27, 11],
  'check(!W.validate(bytes))')
test([1, 4, 1, 96, 0, 0, 3, 2, 1, 0, 10, 10, 1, 8, 0, 0, 27, 65, 1, 27, 26, 11],
  'check(W.validate(bytes))')
// JS cannot call a function with v128. Report that before any conversion.
test([
  1, 11, 2, 96, 2, 127, 123, 0, 96, 1, 127, 1, 123, 3, 3, 2, 0, 1, 7, 9, 2, 1, 102, 0, 0, 1, 103, 0, 1,
  10, 8, 2, 2, 0, 11, 3, 0, 0, 11
], instance + `
  let converted = 0
  const x = {valueOf() { return converted++ }}
  throws(TypeError, () => f(x, 0))
  throws(TypeError, () => i.exports.g(x))
  check(!converted)
`)
// Numbers take a short path in hot calls. Other values convert in order.
test([1, 8, 1, 96, 3, 127, 124, 125, 1, 124, 3, 2, 1, 0, 7, 5, 1, 1, 102, 0, 0,
  10, 14, 1, 12, 0, 32, 0, 183, 32, 1, 160, 32, 2, 187, 160, 11
], instance + `
  const values = [0, -0, 1, -1, 2.5, 2147483647, 2147483648, -2147483649, 1e300, NaN, Infinity, true, null, undefined, '7', {valueOf() { return 3 }}]
  for (let n = 0; n < 3000; n++) {
    const a = values[n % 16], b = values[n * 7 % 11], c = values[n * 5 % 11]
    check(Object.is(f(a, b, c), (a | 0) + b + Math.fround(c)))
  }
  check(Object.is(f(-0, -0, -0), 0))
`)

// Random modules, dense in constants and same-type operations. Both engines
// build and run them. Each line describes one module.
function modules(seed, count) {
  const rnd = n => { seed ^= seed << 13; seed ^= seed >>> 17; seed ^= seed << 5; return (seed >>> 0) % n }
  const pick = a => a[rnd(a.length)]
  const [I, L, F, D, V] = [127, 126, 125, 124, 123], types = [I, L, F, D, V]
  const u = n => n < 128 ? [n] : [n & 127 | 128, ...u(n >>> 7)]
  const s = n => n >= -64n && n < 64n ? [Number(n & 127n)] : [Number(n & 127n) | 128, ...s(n >> 7n)]
  const raw = (A, x) => [...new Uint8Array(new A([x]).buffer)]
  const range = (a, b) => Array.from({ length: b - a + 1 }, (_, i) => a + i)
  const ops = [], NaNs = { [F]: [67, ...raw(Uint32Array, 0x7fc00000), 91], [D]: [68, ...raw(BigUint64Array, 0x7ff8000000000000n), 97] }
  const add = (list, ins, out, prefix = []) => { for (const n of list) ops.push({ code: [...prefix, ...u(n)], ins, out }) }
  const alu = [1, 1, 1, 2, 2, 3, 8, 9, 10, 11, 12, 13, 14, 15]
  for (const [t, base, compare, unary] of [[I, 0x69, 0x45, 0x67], [L, 0x7b, 0x50, 0x79]]) {
    add([compare], [t], I)
    add(range(compare + 1, compare + 10), [t, t], I)
    add(range(unary, unary + 2), [t], t)
    add(alu.map(n => base + n), [t, t], t)
  }
  for (const [t, compare, base] of [[F, 0x5b, 0x8b], [D, 0x61, 0x99]]) {
    add(range(compare, compare + 5), [t, t], I)
    add(range(base, base + 6), [t], t)
    add(range(base + 7, base + 12), [t, t], t)
  }
  for (const [n, from, to] of [[0xa7, L, I], [0xac, I, L], [0xad, I, L], [0xb2, I, F], [0xb3, I, F], [0xb4, L, F], [0xb5, L, F], [0xb6, D, F],
    [0xb7, I, D], [0xb8, I, D], [0xb9, L, D], [0xba, L, D], [0xbb, F, D], [0xc0, I, I], [0xc1, I, I], [0xc2, L, L], [0xc3, L, L], [0xc4, L, L]]) add([n], [from], to)
  add(range(0, 3), [F], I, [252]); ops.at(-1).ins = ops.at(-2).ins = [D]
  const simd = (list, ins, out) => add(list, ins, out, [253])
  simd([14, ...range(35, 64), 78, 79, 80, 81, 101, 102, 110, 111, ...range(112, 115), ...range(118, 121), 123, 133, 134, ...range(142, 147), ...range(149, 153), 155,
    156, 158, 174, 177, 181, 182, 186, 188, 190, 206, 209, 213, 214, 220, 222], [V, V], V)
  simd([77, 96, 97, 98, 128, 129, 135, 136, 137, 138, 160, 161, 167, 170, 192, 193, 199, 202], [V], V)
  simd([83, 99, 100, 131, 132, 163, 164, 195, 196], [V], I)
  simd([107, 108, 109, 139, 140, 141, 171, 172, 173, 203, 204, 205], [V, I], V)
  simd([82], [V, V, V], V)
  simd([15, 16, 17], [I], V); simd([18], [L], V); simd([19], [F], V); simd([20], [D], V)
  const lanes = [[21, 16, [V], I], [22, 16, [V], I], [23, 16, [V, I], V], [24, 8, [V], I], [26, 8, [V, I], V], [27, 4, [V], I], [28, 4, [V, I], V],
    [29, 2, [V], L], [30, 2, [V, L], V], [31, 4, [V], F], [32, 4, [V, F], V], [33, 2, [V], D], [34, 2, [V, D], V]]
  for (const [n, count, ins, out] of lanes) for (const lane of [0, count - 1]) ops.push({ code: [253, n, lane], ins, out })
  // The vector float operations clear their NaN lanes.
  for (const [equal, list] of [[65, range(228, 233)], [71, range(240, 245)]]) for (const n of list) ops.push({ code: [253, ...u(n)], ins: [V, V], out: V, equal })
  const same = Object.fromEntries(types.map(t => [t, ops.filter(o => o.out === t && o.ins.every(x => x === t))]))
  const fields = [120, 119, I, L, F, D, V], unpacked = t => t === 120 || t === 119 ? I : t
  const constants = {
    [I]: [0, 1, 2, 3, 7, 8, 31, 32, -1, -2, -5, -128, 255, 4095, 4096, 65535, 65537, 2147483647, -2147483648].map(n => [65, ...s(BigInt(n))]),
    [L]: [0n, 1n, 2n, 7n, 32n, 63n, -1n, -2n, -5n, 4095n, 4096n, 4294967295n, 2147483648n, -2147483649n, 2n ** 63n - 1n, -(2n ** 63n)].map(n => [66, ...s(n)]),
    [F]: [0, -0, 1, -1, 0.5, 1e10, 3.7, 1e-40, Infinity, 2147483648].map(n => [67, ...raw(Float32Array, n)]),
    [D]: [0, -0, 1, -1, 0.5, 1e10, 3.7, 1e300, 5e-324, -Infinity, 4294967296].map(n => [68, ...raw(Float64Array, n)])
  }
  // A small function has two types and keeps its locals in registers.
  function body({ small, pool, params, results }, calls) {
    const locals = Array.from({ length: small ? rnd(2) : pick([0, 3, 9, 30]) }, () => pick(pool)), all = [...params, ...locals]
    // Then one scratch local for each type. Others also have a loop counter, a struct and the arrays.
    const scratch = Object.fromEntries(pool.map((t, i) => [t, all.length + i])), counter = all.length + 5, struct = counter + 1
    const code = [], stack = [], frames = [{ height: 0, results }], usable = ops.filter(o => [...o.ins, o.out].every(t => pool.includes(t)))
    if (!small) code.push(251, 1, 0, 33, ...u(struct), ...fields.flatMap((t, i) => [65, 8, 251, 7, i + 1, 33, ...u(struct + 1 + i)]))
    const emit = (...bytes) => code.push(...bytes)
    const local = t => { const list = all.flatMap((x, i) => x === t ? [i] : []); return list.length ? pick(list) : scratch[t] }
    const constant = t => t === V ? [253, 12, ...Array.from({ length: 16 }, () => pick([0, 1, 127, 128, 255, rnd(256)]))] : pick(constants[t])
    const get = t => emit(...t in scratch && rnd(3) ? [32, ...u(local(t))] : constant(t))
    const need = ins => {
      const height = frames.at(-1).height
      let k = ins.length
      while (k && !(stack.length - k >= height && ins.slice(0, k).every((t, i) => stack[stack.length - k + i] === t))) k--
      for (const t of ins.slice(k)) get(t)
      stack.length -= k
    }
    // The bits of a NaN can differ. Keep the clean value in the scratch local too.
    const clean = (t, equal) => {
      const at = u(scratch[t])
      if (NaNs[t]) emit(34, ...at, ...NaNs[t].slice(0, -1), 32, ...at, 32, ...at, NaNs[t].at(-1), 27, 34, ...at)
      else if (equal) emit(34, ...at, 32, ...at, 32, ...at, 253, equal, 253, 78, 34, ...at)
    }
    const push = (t, equal) => { clean(t, equal); stack.push(t) }
    const apply = o => { need(o.ins); emit(...o.code); push(o.out, o.equal) }
    const settle = results => {
      const height = frames.at(-1).height
      while (stack.length > height) { emit(26); stack.pop() }
      results.forEach(get)
    }
    const nested = (results, steps) => {
      frames.push({ height: stack.length, results })
      steps()
      settle(results)
      stack.length = frames.pop().height
    }
    function run(depth, steps) {
      while (steps--) {
        const k = small ? pick([...range(0, 9), 13, 15]) : rnd(16), t = pick(pool), height = frames.at(-1).height
        if (calls.length && !rnd(12)) {
          const j = rnd(calls.length)
          need(calls[j].params)
          emit(16, j)
          stack.push(...calls[j].results)
        } else if (k < 4) {
          need([t])
          stack.push(t)
          for (let n = 2 + rnd(7); n--;) {
            const o = pick(same[t])
            if (o.ins.length > 1) for (const x of o.ins.slice(1)) emit(...rnd(2) ? constant(x) : [32, ...u(local(x))])
            stack.pop()
            emit(...o.code)
            push(t, o.equal)
            if (!rnd(5)) emit(34, ...u(local(t)))
          }
        } else if (k < 7) apply(pick(usable))
        else if (k === 7 && stack.length > height) { const x = stack.pop(); emit(...x in scratch ? [33, ...u(local(x))] : [26]) }
        else if (k === 8) { need([t, t, I]); emit(...rnd(2) || t === V ? [28, 1, t] : [27]); stack.push(t) }
        else if (k === 9) {
          // A load or a store. The address stays inside the first page.
          const i = types.indexOf(t), offset = u(pick([0, 1, 100, 5000]))
          need([t])
          emit(33, ...u(scratch[t]))
          need([I])
          emit(65, 255, 31, 113)
          if (rnd(2)) emit(32, ...u(scratch[t]), ...[[pick([54, 58, 59])], [pick([55, 60, 61, 62])], [56], [57], [253, 11]][i], 0, ...offset)
          else { emit(...[[pick([40, 44, 45, 46, 47])], [pick(range(48, 53).concat(41))], [42], [43], [253, pick([0, 0, 1, 4, 7, 8, 9, 10])]][i], 0, ...offset); push(t) }
        } else if (k === 10 || k === 11) {
          // A struct field or an array element. Some indices trap.
          const i = rnd(fields.length), type = unpacked(fields[i]), array = k === 11, at = u(array ? struct + 1 + i : struct)
          const index = () => { if (array) emit(...rnd(3) ? [65, rnd(8)] : [32, ...u(local(I)), 65, rnd(20) ? 7 : 9, 113]) }
          const suffix = array ? [i + 1] : [0, i], base = array ? 11 : 2
          need([type])
          emit(33, ...u(scratch[type]), 32, ...at)
          index()
          const bulk = array && rnd(4)
          if (bulk === 1) emit(32, ...u(scratch[type]), 65, rnd(6), 251, 16, i + 1)
          else if (bulk === 2) emit(32, ...at, 65, rnd(4), 65, rnd(6), 251, 17, i + 1, i + 1)
          else if (rnd(2)) emit(32, ...u(scratch[type]), 251, base + 3, ...suffix)
          else { emit(251, base + (i < 2 ? 1 + rnd(2) : 0), ...suffix); push(type) }
        } else if (k === 12) { emit(63, 0); stack.push(I) }
        else if (k === 13 && depth < 3) {
          need([I])
          emit(4, t)
          nested([t], () => run(depth + 1, 1 + rnd(8)))
          emit(5)
          nested([t], () => run(depth + 1, 1 + rnd(8)))
          emit(11)
          stack.push(t)
        } else if (k === 14 && !depth) {
          emit(65, 5, 33, ...u(counter), 3, 64)
          nested([], () => run(depth + 1, 2 + rnd(10)))
          emit(32, ...u(counter), 65, 1, 107, 34, ...u(counter), 13, 0, 11)
        } else if (frames.length > 1 && frames.at(-1).results.length) { const { results } = frames.at(-1); need([...results, I]); emit(13, 0); stack.push(...results) }
      }
    }
    run(0, 8 + rnd(30))
    settle(results)
    const declared = [...locals, ...pool].map(t => [1, t]).concat(small ? [] : [[1, I], ...range(0, 7).map(i => [1, 99, i])])
    const data = [...u(declared.length), ...declared.flat(), ...code, 11]
    return [...u(data.length), ...data]
  }
  const section = (id, data) => [id, ...u(data.length), ...data]
  const show = v => Array.isArray(v) ? v.map(show).join() : typeof v === 'bigint' ? v + 'n' : Object.is(v, -0) ? '-0' : String(v)
  const lines = []
  while (count--) {
    const calls = [], bodies = []
    for (let i = 0; i < 3; i++) {
      const small = rnd(2), pool = small ? [I, pick([L, L, F, D, V])] : types
      const some = n => Array.from({ length: rnd(n) }, () => pick(pool)).filter(t => i < 2 || t !== V)
      const f = { small, pool, params: some(small ? 3 : 12), results: some(4) }
      bodies.push(body(f, calls))
      calls.push(f)
    }
    const bytes = new Uint8Array([0, 97, 115, 109, 1, 0, 0, 0,
      ...section(1, [11, 95, 7, ...fields.flatMap(t => [t, 1]), ...fields.flatMap(t => [94, t, 1]),
        ...calls.flatMap(f => [96, f.params.length, ...f.params, f.results.length, ...f.results])]),
      ...section(3, [3, 8, 9, 10]), ...section(5, [1, 0, 1]), ...section(7, [2, 1, 102, 0, 2, 1, 109, 2, 0]), ...section(10, [3, ...bodies.flat()])])
    const line = []
    try {
      const { f, m } = new WebAssembly.Instance(new WebAssembly.Module(bytes)).exports, { params } = calls[2]
      for (let i = 0; i < 4; i++) {
        const args = params.map(t => t === L ? pick([0n, 1n, -1n, 100n, 2n ** 63n - 1n, 0x80000000n]) : pick([0, 1, -1, 7, 2.5, 100, 65535, -2147483648]))
        try { line.push(show(f(...args))) } catch (e) { line.push(e.name) }
      }
      line.push(new Uint32Array(m.buffer).reduce((h, x) => Math.imul(h ^ x, 16777619), 1))
    } catch (e) { line.push(e.name) }
    lines.push(line.join(' '))
  }
  return lines
}
{
  const seed = Number(process.env.SEED ?? 0x9e3779b9) | 0, count = 1000
  const expected = modules(seed, count)
  const actual = run(`print((${modules})(${seed}, ${count}).join('\\n'))`).split('\n')
  assert.ok(!expected.some(line => line.includes('CompileError')))
  for (let i = 0; i < count; i++) assert.equal(actual[i], expected[i], `module ${i} of modules(${seed})`)
}
