import assert from 'node:assert/strict'
import { mkdtempDisposableSync, writeFileSync } from 'node:fs'
import { tmpdir } from 'node:os'
import { join } from 'node:path'
import { exec } from './run.mjs'

{
  using dir = mkdtempDisposableSync(join(tmpdir(), 'lightjs-runner-'))
  const path = join(dir.path, 'hello world.js')
  const source = 'print("hello", 42)'
  assert.throws(() => exec([path]), { status: 1 })
  assert.throws(() => exec(['-e']), { status: 1 })
  writeFileSync(path, source)
  assert.equal(exec([path]), 'hello 42\n')
  assert.equal(exec(['-e', source]), 'hello 42\n')
}

// Numbers keep their decimal point under a host locale with a decimal comma.
const env = { LC_ALL: 'de_DE.UTF-8' }

function check(source, steps, expected, kind = 'script', input = 'from stdin') {
  const args = ['poll', kind, source, ...steps.split(' ')]
  const output = exec(args, input, { env, timeout: 3000 })
  assert.deepEqual(output.trimEnd().split('\n'), expected, source)
}

check(`
  function sum(x) {
    var a = x + 1, b = x + 2, c = x + 3, d = x + 4
    var e = x + 5, f = x + 6, g = x + 7, h = x + 8
    return a + b + c + d + e + f + g + h
  }
  var total = 0
  for (var i = 0; i < 1000; i++) total += sum(i)
  total
`, 'run poll', ['ok 4032000', 'ok 4032000'])

check(`
  [.25, 1_0.5, 1e3, +'3.5', +'1,5', parseFloat('7.25x'), JSON.parse('[-2.5]'), Number(12n ** 20n), eval('1.75'),
    (1.005).toFixed(3), (1234.5).toExponential(2), (1234.5678).toPrecision(6)].join(' ')
`, 'run', ['ok 0.25 10.5 1000 3.5 NaN 7.25 -2.5 3.833759992447475e+21 1.75 1.005 1.23e+3 1234.57'])

// Keep neighboring allocations alive across a collection, a poll and a rerun.
check(`
  function Box(value) { this.value = value }
  function Pair(key, data) { this.key = key; this.data = data }
  function make(i) { return new Box(new Pair(i, [i, i + 1])) }
  var saved = []
  function fill(start) {
    for (var i = start; i < start + 160000; i++) {
      var box = make(i)
      if ((i & 127) < 2) saved.push(box)
    }
  }
  fill(0)
  setTimeout(() => fill(160000), 0)
  setTimeout(() => print(saved.length, saved.every((box, i) => {
    var key = (i >> 1) * 128 + (i & 1), pair = box.value
    return pair.key === key && pair.data[0] === key && pair.data[1] === key + 1
  })), 0)
  42
`, 'poll poll run', ['pending', '5000 true', 'ok 42', '5000 true', 'ok 42'])

// An empty array's first backing buffer can start at the end of its header.
check(`
  var saved = []
  function pair(i) {
    var v = { value: i }, a = []
    a.push(v)
    return a
  }
  function fill(n, keep) {
    for (var i = 0; i < n; i++) {
      var a = pair(i)
      if (keep && i % 113 === 0) saved.push(a)
    }
  }
  fill(75000, true)
  gc()
  fill(90000, false)
  gc()
  saved.every((a, i) => a.length === 1 && a[0].value === i * 113)
`, 'run run', ['ok true', 'ok true'], 'realm')

// Keep shared literals after their dynamic function dies. A smaller run
// between two large runs must not expose stale code in reopened pool pages.
check(`
  var padding = []
  if (typeof op === 'function') {
    for (var i = 0; i < 6000; i++) padding.push({ a: i, b: i })
    var values = Function('return [1,2,3,4,5,6,"literal kept across GC",,9,10]')
    var keep = []
    for (var i = 0; i < 2000; i++) keep.push(values())
    values = null
    gc()
    setTimeout(() => {
      gc()
      keep[1999][6] = { value: 41 }
      keep[1998].length = 2
      gc()
      print(keep[1999][6].value, keep[1998].join(), keep[1997][6], 7 in keep[1997])
    }, 0)
  }
  padding.length
`, 'op poll off run op run', [
  '41 1,2 literal kept across GC false', 'ok 6000', 'ok 0',
  '41 1,2 literal kept across GC false', 'ok 6000'
], 'realm')

// Reading metadata leaves cold deferred. The first call compiles warm once.
check(`
  function cold(a, b) { return a + b }
  function warm(a, b) { return a + b }
  function make(x) { return () => print(x) }
  const first = make(warm(0, 1))
  setTimeout(first, 0)
  setTimeout(make(2), 0)
  cold.name + cold.length + ':' + cold.toString()
`, 'lazy poll lazy poll lazy run lazy', [
  'deferred', '1', 'pending', 'compiled',
  '2', 'ok cold2:function cold(a, b) { return a + b }', 'compiled',
  '1', '2', 'ok cold2:function cold(a, b) { return a + b }', 'compiled'
])

// The first call resolves forward declarations. Reruns reuse the code.
check(`
  function cold() { missing(); missing() }
  function warm(x) {
    x += 1
    write(x)
    write(x + delta)
    return total
  }
  var total = 0
  const delta = 2
  function write(x) { total += x }
  const first = warm(1)
  write = x => total -= x
  first + ':' + warm(1)
`, 'lazy run lazy run lazy', ['deferred', 'ok 6:0', 'compiled', 'ok 6:0', 'compiled'])

check(`
  function get() { return later }
  function self() { return self }
  function make(x) { return function () { x += 1; return x } }
  const old = self, inc = make(40)
  self = 7
  let error
  try { get() } catch (e) { error = e.name }
  let later = 3
  const first = get()
  later = 4;
  [error, first, get(), old(), inc(), inc()].join()
`, 'run run', ['ok ReferenceError,3,4,7,41,42', 'ok ReferenceError,3,4,7,41,42'])

// Keep the inferred name, exact source, strict receiver and tail call.
{
  const fn = 'function (a, b,) { a += b; a && save(a); return pick(this, a, true, false, null) }'
  const result = 'ok 5:5:warm:2:' + fn
  check(`
    'use strict'
    const cold = function (x) { return x }
    const warm = ${fn}, suffix = 1
    function save(x) { total += x }
    function pick(t, x, b, c, n) { return t === undefined && b && !c && n === null ? x : -1 }
    var total = 0;
    [warm(2, 3), total, warm.name, warm.length, warm.toString()].join(':')
  `, 'lazy run lazy run lazy', ['deferred', result, 'compiled', result, 'compiled'])
}

for (const body of ['x() x()', 'x(1;return x', 'x + 1 = x', 'x = -1 ** 2', 'x();break']) {
  check('function unused(x) {' + body + '}', 'run', ['compile -1'])
}

check(`
  function make(x) { return () => print(x) }
  setTimeout(make(1), 0)
  setTimeout(make(2), 0)
  3
`, 'poll poll run', ['1', 'pending', '2', 'ok 3', '1', '2', 'ok 3'])

check(`
  function make(x) { return eval('n => x + n') }
  const add = make(40)
  const twice = Function('x', 'return x * 2')
  setTimeout(() => print(add(twice(1))), 0)
  7
`, 'poll run', ['42', 'ok 7', '42', 'ok 7'])

check(`
  var x = 5, indirect = eval
  function read(x) { return indirect('x + 2') }
  var sum = read(9) + read(10)
  var f = Function('x', 'return x + 1')
  var g = Function('x', 'return x + 1')
  var realm = new ShadowRealm()
  var a = realm.evaluate('var x = 3; x')
  var b = realm.evaluate('x += 1')
  print(sum, f(7) + g(9), f !== g, x, a, b)
  indirect('x + 2')
`, 'run run', ['14 18 true 5 3 4', 'ok 7', '14 18 true 5 3 4', 'ok 7'])

check(`
  var foreign = globalThis.createRealm()
  var other = foreign.Array(1, 2, 3), local = [1, 2, 3]
  function copy(a) { return Array.prototype.slice.call(a, 1) }
  for (var i = 0; i < 1000; i++) copy(local)
  gc()
  var a = copy(other)
  print(a instanceof Array, a instanceof foreign.Array, a.join())
  Object.defineProperty(foreign.Array, Symbol.species, { get() { throw 1 } })
  print(copy(other).join())
  foreign.Object.defineProperty(Array, Symbol.species, {
    get() { return function Out(n) { this.size = n } }
  })
  print(copy(local).size)
  1
`, 'run run', [
  'true false 2,3', '2,3', '2', 'ok 1',
  'true false 2,3', '2,3', '2', 'ok 1'
], 'realm')

check(`
  var foreign = createRealm()
  function Link(next) { this.next = next }
  Link.prototype.step = function () { return this.next }
  function walk(p) {
    var n = 0
    while (p != null) {
      p = p.step()
      n++
    }
    return n
  }
  var tail = new Link(null), head = new Link(tail)
  for (var i = 0; i < 6000; i++) walk(head)
  tail.next = IsHTMLDDA
  print(walk(head), walk(IsHTMLDDA))
  tail.next = foreign.IsHTMLDDA
  print(walk(head), walk(foreign.IsHTMLDDA))
  Link.prototype.step = function () { return undefined }
  walk(head)
`, 'run poll', ['2 0', '2 0', 'ok 1', '2 0', '2 0', 'ok 1'], 'realm')

// Later scripts find the names of earlier ones, and every run starts without them.
check(`
  var n = 20000, list = f => Array.from({ length: n }, (x, i) => f(i)).join('')
  var script = s => { try { globalThis.evalScript(s) } catch (e) { print(e.name) } }
  print(typeof a19999, typeof b19999)
  script(list(i => 'var a' + i + '=' + i + ';'))
  script(list(i => 'let b' + i + '=' + i + ';'))
  script(list(i => 'var a' + i + ';'))
  script('b19999 += a19998; print(b19999, (() => b0 + a1)(), typeof c1, globalThis.a19999)')
  script('let fresh = 1; let b19999')
  script('let a5')
  script('var b5')
  print(typeof fresh, eval('a7 + b7'), new Function('return b19999')())
`, 'run run', Array(2).fill([
  'undefined undefined', '39997 1 undefined 19999', 'SyntaxError', 'SyntaxError', 'SyntaxError',
  'undefined 14 39997', 'ok undefined'
]).flat(), 'realm')

// Foreign descriptor changes must invalidate the original realm's constructors.
check(`
  var foreign = globalThis.createRealm(), hits = 0
  function C(x) { this.v = x }
  C.prototype.v = 0
  function sum(n) {
    var s = 0
    for (var i = 0; i < n; i++) s += new C(i).v
    return s
  }
  print(sum(8000))
  foreign.Object.defineProperty(C.prototype, 'v', {
    get() { return 7 }, set(x) { hits++ }, configurable: true
  })
  print(sum(100), hits)
  delete C.prototype.v
  print(sum(8000))
  foreign.Object.setPrototypeOf(C.prototype, { get v() { return 2 }, set v(x) { hits++ } })
  print(sum(100), hits)
  C.prototype = { v: 8 }
  print(sum(8000))
  foreign.Object.freeze(C.prototype)
  sum(10)
`, 'run poll', [
  '31996000', '700 100', '31996000', '200 200', '31996000', 'ok 80',
  '31996000', '700 100', '31996000', '200 200', '31996000', 'ok 80'
], 'realm')

check('Promise.resolve().then(() => print(1)); 42', 'poll run', ['1', 'ok 42', '1', 'ok 42'])
check(`
  for (const fn of [setTimeout, setInterval, clearTimeout, clearInterval, queueMicrotask]) {
    const d = Object.getOwnPropertyDescriptor(globalThis, fn.name)
    if (d.value !== fn || d.enumerable || !d.writable || !d.configurable) throw fn.name
    print(fn.name, fn.length)
  }
  for (const fn of [setTimeout, setInterval, queueMicrotask]) {
    try { fn(null) } catch (e) { print(e.name) }
  }
  print(clearTimeout(), clearInterval(-1))
`, 'run', [
  'setTimeout 2', 'setInterval 2', 'clearTimeout 1', 'clearInterval 1', 'queueMicrotask 1',
  'TypeError', 'TypeError', 'TypeError', 'undefined undefined', 'ok undefined'
])
check(`
  const stale = setTimeout(print, 60000, 'canceled')
  const id = setInterval(print, 60000, 'canceled')
  print(Number.isInteger(stale), stale > 0, id !== stale)
  setTimeout(function (a, b) {
    'use strict'
    print(this === globalThis, arguments.length, a + b)
    clearInterval(stale)
    clearTimeout(id)
    clearInterval(id)
    queueMicrotask(() => print('between'))
  }, -1, 20, 22)
  setTimeout(print, 0, 'last')
  print(queueMicrotask(function () {
    'use strict'
    print(this === undefined, arguments.length)
    queueMicrotask(() => print('nested'))
  }))
  Promise.resolve().then(() => print('promise'))
  7
`, 'poll run', [
  'true true true', 'undefined', 'true 0', 'promise', 'nested', 'true 2 42',
  'between', 'pending', 'last', 'ok 7'
])
check(`
  const id = setInterval((state, step) => {
    print(state.n += step)
    if (state.n === 6) queueMicrotask(() => clearInterval(id))
  }, '1', { n: 0 }, 2)
  42
`, 'run', ['2', '4', '6', 'ok 42'])
check(`
  const canceled = setTimeout(print, 0, 'canceled')
  queueMicrotask(() => clearTimeout(canceled))
  const id = setInterval(() => {
    clearInterval(id)
    setTimeout(print, 0, 'done')
  })
  42
`, 'run', ['done', 'ok 42'])
check('queueMicrotask(() => { throw 1 })', 'run', ['error -2'])
check('function fail() { return null.x } fail()', 'run poll', ['error -5', 'error -5'])
check('function fail() { return missing } fail()', 'run poll', ['error -4', 'error -4'])
check('try { null.x } catch (e) { throw e }', 'run', ['error -2'])
check('setTimeout(() => print(1), 60000); 42', 'poll poll', ['pending', 'pending'])
// Cancel the last timer while another is still in the heap.
check(`
  let ref
  function cancel() {
    const arg = {}
    ref = new WeakRef(arg)
    clearTimeout(setTimeout(print, 60000, arg))
  }
  setTimeout(() => { gc(); print(ref.deref()) }, 0)
  cancel()
  42
`, 'run run', ['undefined', 'ok 42', 'undefined', 'ok 42'], 'realm')
check(`
  print("start")
  Promise.resolve().then(() => print("job"))
  setTimeout(() => {
    print("first")
    Promise.resolve().then(() => print("between"))
  }, 0)
  setTimeout(eval("() => print('last')"), 0)
  42
`, 'poll poll discard run', [
  'start', 'job', 'first', 'between', 'pending', 'last', 'ok 42',
  'start', 'job', 'first', 'between', 'pending', 'last', 'ok 42'
])
check('setTimeout(() => setTimeout(() => missing(), 0), 0)', 'poll poll poll run',
  ['pending', 'error -4', 'pending', 'error -4'])
check(`
  const a = new Int32Array(new SharedArrayBuffer(4))
  Atomics.waitAsync(a, 0, 0, 60000).value.then(print)
  setTimeout(() => Atomics.notify(a, 0), 0)
  12
`, 'poll poll', ['pending', 'ok', 'ok 12'])
check('Atomics.wait(new Int32Array(new SharedArrayBuffer(4)), 0, 0)', 'poll', ['error -5'])
check('Atomics.waitAsync(new Int32Array(new SharedArrayBuffer(4)), 0, 0, 60000)',
  'poll poll', ['pending', 'pending'])
check(`
  // memory.atomic.wait32 on shared memory with no timeout.
  const bytes = new Uint8Array([
    0,97,115,109,1,0,0,0, 1,5,1,96,0,1,127, 3,2,1,0, 5,4,1,3,1,2,
    7,5,1,1,102,0,0, 10,14,1,12,0,65,0,65,0,66,127,254,1,2,0,11
  ])
  const {f} = new WebAssembly.Instance(new WebAssembly.Module(bytes)).exports
  setTimeout(() => {}, 0)
  setTimeout(() => {
    try { f() } catch (e) { print(e instanceof WebAssembly.RuntimeError) }
  }, 0)
  17
`, 'poll poll', ['pending', 'true', 'ok 17'])
check(`
  print("before")
  await new Promise(resolve => setTimeout(() => setTimeout(resolve, 1), 0))
  print("after")
`, 'poll sleep discard poll run', [
  'before', 'pending', 'after', 'ok -', 'before', 'pending', 'after', 'ok undefined'
], 'module')
check(`
  await new Promise(resolve => setTimeout(() => setTimeout(resolve, 0), 0))
  throw new TypeError()
`, 'poll poll run', ['pending', 'error -2', 'error -2'], 'module')
check('await new Promise(() => {})', 'poll run', ['error -3', 'error -3'], 'module')

check('typeof op', 'poll op poll off run', ['ok undefined', 'ok function', 'ok undefined'])
check(`
  for (const args of [[], [1], ["echo", {}], ["echo", "a\\0b"]]) {
    try { op(...args) } catch (e) { print(e.name) }
  }
  1
`, 'op poll', ['TypeError', 'TypeError', 'TypeError', 'TypeError', 'ok 1'])
check(`
  print(op.name, op.length, typeof host)
  const p = op("echo", "hello 🌏")
  print(p instanceof Promise)
  p.then(print)
  Promise.resolve().then(() => print("job"))
  op("fail", "missing").catch(e => print(e instanceof Error, e.message))
  42
`, 'op poll poll', ['op 2 undefined', 'true', 'job', 'hello 🌏', 'pending', 'true missing', 'ok 42'])
check(`
  op("later").then(s => print(s.length, s.charCodeAt(1), s[2]))
  op("echo", "first").then(print)
  7
`, 'op poll poll resolve poll stale', ['first', 'pending', 'pending', '3 0 b', 'ok 7'])
check('print(await op("read"))', 'op run', ['from stdin', 'ok undefined'], 'module')
// A host reply can be cut or broken. Decode it like TextDecoder.
for (const bytes of [
  [97, 98, 99, 0xf0, 0x9f], [0xf0, 0x9f, 0x8c, 97, 0xf0, 0x9f, 0x8c, 0x8d], [0xc0, 0x80, 0xc1, 0xbf, 0xe0, 0x9f, 0xbf], [0xed, 0xa0, 0x80, 0xed, 0x9f, 0xbf],
  [0xf4, 0x8f, 0xbf, 0xbf, 0xf4, 0x90, 0x80, 0x80, 0xf8, 0xff], [0, 0xe4, 0xbd, 0xa0, 0, 0xe4, 0xbd], Array(20).fill(97).concat(0x80, Array(9).fill(98), 0xc3), []
]) {
  const text = new TextDecoder('utf-8', { ignoreBOM: true }).decode(new Uint8Array(bytes))
  check('const s = await op("read"); print(escape(s), s.length, [...s].length)', 'op run',
    [[escape(text), text.length, [...text].length].join(' '), 'ok undefined'], 'module', Buffer.from(bytes))
}
check(`
  setTimeout(() => print("timer"), 0)
  const value = await op("later")
  print(await op("echo", String(value.length)))
`, 'op poll resolve poll run', ['timer', 'pending', 'pending', '3', 'ok undefined'], 'module')
check('await op("fail", "missing")', 'op poll run', ['error -2', 'error -2'], 'module')
check('op("later"); missing()', 'op poll stale run stale', ['error -4', 'error -4'])
check('op("later")', 'op poll', ['pending'])
check('import { x } from "nameless"', 'run', ['compile -6'], 'module')
// Importers of an asynchronous module resume in the order of the graph.
check('import "order-a"; import "order-c"; print("main")', 'run', ['b', 'a', 'c', 'main', 'ok undefined'], 'module')
check('import "order-wait" with { kind: "x" }', 'run', ['compile -6'], 'module')
check('import("nameless").catch(e => print("rejected")); 1', 'run', ['rejected', 'ok 1'], 'loader')

// A cached failure must unwind every deferred visit before the next import.
check(`
  let failure
  try { await import("failed") } catch (e) { failure = e }
  print(failure.message)
  for (let i = 0; i < 2; i++) {
    try { await import.defer("parent") } catch (e) { print(e === failure) }
  }
  try { await import("parent") } catch (e) { print(e === failure) }
`, 'poll run', [
  'dependency', 'true', 'true', 'true', 'ok undefined',
  'dependency', 'true', 'true', 'true', 'ok undefined'
], 'module')

// Keep both imports pending across a poll, then wrap the function in the caller.
check(`
  const realm = new ShadowRealm()
  setTimeout(() => print("before"), 0)
  const answer = realm.importValue("delayed", "answer")
  const read = realm.importValue("delayed", "read")
  print(await answer, (await read)())
  try { await realm.importValue("delayed", "missing") } catch (e) { print(e instanceof TypeError) }
  try { await realm.importValue("rejected", "answer") } catch (e) { print(e instanceof TypeError) }
`, 'poll poll poll run', [
  'before', 'pending', '42 42', 'true', 'pending', 'true', 'ok undefined',
  'before', '42 42', 'true', 'true', 'ok undefined'
], 'module')

// Arguments objects and their keys must not collect in memory. Compare the peak in MB of short and long runs.
{
  const peak = n => +exec(['poll', 'script', `
    function length(a) { return a.length }
    function keys(a) { return 'x' in a }
    function pass() { return length(arguments) + keys(arguments) }
    function apply() { return pass.apply(this, arguments) }
    for (var i = 0; i < ${n}; i++) apply(i, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13)
  `, 'run', 'peak'], '', { timeout: 30000 }).trim().split('\n').at(-1)
  const [short, long] = [100000, 1000000].map(peak)
  assert(short > 0 && long < short + 12, `${short} MB grows to ${long} MB`)
}

// A closure keeps the variables that it can reach. The first list is still in use, the second is not.
for (const [source, expected] of [
  ['let a = 1, b = big(), g = () => b; return () => a', 'true'],
  ['let b = big(), g = () => b; return b, g', 'true'],
  ['let b = big(), g = () => b; return () => eval("1")', 'true'],
  ['let g = () => this; return () => () => this', 'true', 'big()'],
  ['let b = big(), g = () => b; return () => 1', 'false'],
  ['let b = big(), g = () => b; return function () { return top }', 'false'],
  ['let b = big(), g = () => b; return (() => { let a = 1; return () => a })()', 'false'],
  ['let b = big(), g = () => b; return { m() { return 1 } }', 'false'],
  ['let b = big(), g = () => b; return class { m() { return 1 } }', 'false'],
  ['let r; for (let i = 0; i < 2; i++) { let b = i ? {} : big(); r ??= () => b; r = () => top } return r', 'false'],
  ['return () => 1', 'false', 'big()'],
  ['let g = () => this; return () => 1', 'false', 'big()']
]) check(`
  var top = 1, ref, keep
  function big() { const o = {}; ref = new WeakRef(o); return o }
  function make() { ${source} }
  function clear(n) { const a = [n, n + 1]; return n ? clear(n - 1) + a[0] : 0 }
  setTimeout(() => { (() => { keep = make.call(${expected && source.includes('this') || source === 'return () => 1' ? 'big()' : '{}'}) })(); clear(100) }, 0)
  setTimeout(() => { gc(); print(ref.deref() !== undefined) }, 1)
  0
`, 'run', [expected, 'ok 0'], 'realm')

// Memory goes back to the system after a collection, or while the event loop has been idle for a second.
{
  const spikes = {
    objects: 'for (let i = 0; i < 1e6; i++) a.push({ x: i, y: i, z: "s" + i })',
    array: 'for (let i = 0; i < 12e6; i++) a.push(i)',
    strings: 'for (let i = 0; i < 150; i++) { a.push("abcdefgh".repeat(1e5) + i); a[i].charCodeAt(5) }',
    ropes: 'for (let i = 0; i < 12; i++) { let s = ""; for (let j = 0; j < 2e5; j++) s += "line " + j; a.push(s); s.charCodeAt(3) }',
    buffers: 'for (let i = 0; i < 150; i++) a.push(new Uint8Array(1e6).fill(1))',
    maps: 'for (let j = 0; j < 8; j++) { const m = new Map; for (let i = 0; i < 1e5; i++) m.set("k" + i, { i }); a.push(m) }',
    closures: 'for (let i = 0; i < 1e6; i++) { const q = i; a.push(() => q) }'
  }
  const memory = (source, kind) => {
    const lines = exec(['poll', kind, source, 'run', 'memory'], '', { timeout: 30000 }).trim().split('\n')
    return [lines.slice(0, -1).join(), +lines.at(-1)]
  }
  const make = body => `
    var a = [], keep = []
    ;(() => { ${body} })()
    for (let i = 0; i < a.length; i += 2000) keep.push(a[i])
    const sum = () => keep.reduce((s, v) => s + String(typeof v === 'function' ? v() : v.x ?? v.size ?? v.length ?? v).length, 0)
    const before = sum()
    setTimeout(() => { a = null; if (typeof gc === 'function') { clear(100); setTimeout(() => { gc(); reuse() }, 1) } else setTimeout(reuse, 1300) }, 1)
    function clear(n) { const a = [n, n + 1]; return n ? clear(n - 1) + a[0] : 0 }
    // Released space must be ready for small and large objects.
    function reuse() {
      const b = []
      for (let i = 0; i < 20000; i++) b.push({ i, a: [i] })
      const c = new Uint8Array(3e6)
      print(before === sum(), b.every((o, i) => o.i === i && o.a[0] === i), c.every(x => x === 0))
    }
    0`
  const verify = (name, kind) => {
    const [text, size] = memory(make(spikes[name]), kind)
    assert.equal(text, 'true true true,ok 0', name)
    assert(size > 0 && size < 45, `${name}, ${kind}: ${size} MB after the spike`)
  }
  for (const name in spikes) verify(name, 'realm')
  for (const name of ['objects', 'strings', 'closures']) verify(name, 'script')
}
