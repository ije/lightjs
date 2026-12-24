import assert from 'node:assert/strict'
import { run } from './run.mjs'

const forin = String.raw`
// Inherited and indexed names in for-in.
const keys = o => { const s = []; for (const k in o) s.push(k); return s.join() }
const base = [1, 2], named = [1]
base.x = 1, named.y = 2, named[5] = 3
const subjects = () => [[], [7], [, 1], named, {}, { 9: 1, a: 1 }, 'ab', Object.create({ 3: 1, x: 1 }), Object.create(base), function () {}, new String('s'),
  Object.setPrototypeOf([5], { 0: 1, 4: 1, y: 1 }), Object.setPrototypeOf({ a: 1 }, [1]), Object.create(Object.create(named)), (function () { return arguments })(1, 2)]
add(subjects().map(keys).join('|'))
Array.prototype[2] = 'P', Object.prototype[5] = 'Q', Object.prototype.named = 1
Object.defineProperty(Array.prototype, 'hidden', { value: 1, enumerable: false, configurable: true })
add(subjects().map(keys).join('|'))
delete Array.prototype[2], delete Object.prototype[5]
add(subjects().map(keys).join('|'))
done()
`

const async = String.raw`
// Job order for random mixes of promises, async functions, generators and timers.
const log = []
async function* stream(id) { try { yield id; yield Promise.resolve(id + 1); log.push(await id) } finally { log.push(-id) } }
async function task(id, d) {
  log.push(id)
  for (let n = 1 + rnd(3); n--;) {
    switch (rnd(d > 0 ? 22 : 14)) {
      case 0: await null; break
      case 1: await Promise.resolve(id); break
      case 2: await { then(r) { log.push('t' + id); r(1) } }; break
      case 3: await new Promise(r => queueMicrotask(r)); break
      case 4: try { await Promise.reject(id) } catch (e) { log.push('c' + e) } break
      case 5: await new Promise(r => setTimeout(r, 0)); break
      case 6: for await (const v of stream(id)) { log.push('s' + v); if (rnd(3) == 0) break } break
      case 7: await Promise.resolve().then(() => log.push('a' + id)).finally(() => log.push('f' + id)); break
      case 8: await Promise.resolve(Promise.resolve(id)).then(() => Promise.resolve(id)); break
      case 9: for await (const v of [1, Promise.resolve(2), { then(r) { r(3) } }]) log.push('v' + v); break
      case 10: { const { promise, resolve } = Promise.withResolvers(); Promise.resolve().then(resolve); await promise; break }
      case 11: await Promise.try(() => { if (rnd(2)) throw id; return id }).catch(e => log.push('y' + e)); break
      case 12: { const g = stream(id); log.push(JSON.stringify(await Promise.all([g.next(), g.next(), g.return(7), g.next()]))); break }
      case 13: log.push((await Array.fromAsync(stream(id))).join()); break
      case 14: case 15: await Promise.all([task(id * 10 + 1, d - 1), task(id * 10 + 2, d - 1)]); break
      case 16: log.push(await Promise.race([task(id * 10 + 3, d - 1), new Promise(r => setTimeout(r, 0, 'late')), task(id * 10 + 4, d - 1)])); break
      case 17: log.push(JSON.stringify(await Promise.allSettled([task(id * 10 + 5, d - 1), Promise.reject(1), 2]))); break
      case 18: log.push(await Promise.any([Promise.reject(1), task(id * 10 + 6, d - 1)])); break
      case 19: await task(id * 10 + 7, d - 1).then(v => { throw v }).catch(v => log.push('r' + v)); break
      case 20: await new Promise(r => { setTimeout(() => task(id * 10 + 8, d - 1).then(r), 0) }); break
      default: await (async () => { await task(id * 10 + 9, d - 1); return task(id * 10, d - 1) })()
    }
    log.push(id + 0.5)
  }
  return id
}
Promise.all(Array.from({ length: 150 }, (v, i) => task(i + 1, 3))).then(async () => {
  add(log.join())
  // Long chains and wide fans.
  let p = Promise.resolve(0), n = 0
  for (let i = 0; i < 100000; i++) p = p.then(v => v + 1)
  add(await p)
  for (let i = 0; i < 100000; i++) n += await i
  add(n)
  add((await Promise.all(Array.from({ length: 100000 }, (v, i) => i % 2 ? i : Promise.resolve(i)))).length)
  const order = []
  await Promise.all(Array.from({ length: 2000 }, (v, i) => new Promise(r => i % 3 ? queueMicrotask(() => r(order.push(i))) : setTimeout(() => r(order.push(-i)), 0))))
  add(order.join())
  async function down(n) { return n ? 1 + await down(n - 1) : 0 }
  add(await down(3000))
  async function* count(n) { for (let i = 0; i < n; i++) yield i }
  let total = 0
  for await (const v of count(50000)) total += v
  add(total)
  done()
})
`

const marking = String.raw`
// Keep the only references to each leaf in the newly grown slots.
const grown = []
for (const n of [8, 24, 56, 120, 248, 504]) {
  const leaf = { n }, a = []
  for (let i = 1; i < n; i++) a.push(i)
  a.push(leaf)
  grown.push(a)
}
// Every leaf points back to the same root. The weak map alone holds
// its value, whose key is reachable through several branches.
const shared = { root: null, slots: new Array(256).fill(null) }
function tree(n) {
  return n ? { l: tree(n - 1), r: tree(n - 1) } : { l: shared, r: shared }
}
function count(t) {
  if (t.l === shared) return +(t.r === shared)
  return count(t.l) + count(t.r)
}
shared.root = tree(17)
shared.slots[255] = { key: shared.root.r.l }
const map = new WeakMap([[shared.root.r.l, { bytes: new Uint8Array(4096) }]])
map.get(shared.root.r.l).bytes[4095] = 73
for (let i = 0; i < 3; i++) {
  for (let j = 0; j < 64; j++) new Uint8Array(1 << 21)[j] = j
  // Grow across reclaimed runs and keep references on both sides of each split.
  const large = []
  for (let j = 0; j < 65536; j++) large.push(j)
  for (const j of [8191, 32768, 65535]) large[j] = { n: i + j }
  grown.push(large)
  for (const a of grown) if (a.length === 65536) add(a[8191].n + a[32768].n)
  for (const a of grown) add(a[a.length - 1].n)
  add(count(shared.root))
  add(shared.slots[255].key === shared.root.r.l)
  add(map.get(shared.slots[255].key).bytes[4095])
}
done()
`

const memory = String.raw`
// The old array keeps aliases to freshly allocated objects across collections.
function updateRing(ring, n) {
  for (var i = 0; i < n; i++) {
    var child = { value: i }
    ring[(i >>> 11) & 255] = { child, alias: child }
  }
}
const ring = Array(256).fill(null)
updateRing(ring, 800000)
add(ring.reduce((n, o) => n + (o.alias === o.child ? o.child.value : -1), 0))
// Interleaved views keep two backing stores alive across collections.
const pairs = []
{
  const left = new ArrayBuffer(1 << 20), right = new ArrayBuffer(1 << 20)
  for (let i = 0; i < 256; i++) {
    const a = new Uint8Array(left, i * 4096 + 7, 1)
    const b = new Uint8Array(right, i * 4096 + 7, 1)
    a[0] = i
    b[0] = 255 - i
    pairs.push({ a, b })
  }
}
// Live data must survive collections triggered by different kinds of garbage.
function tree(d) { return d ? { l: tree(d - 1), r: tree(d - 1), v: d, s: 'n' + d, a: [d, d + 0.5] } : null }
function sum(t) { return t ? t.v + t.a[1] + t.s.length + sum(t.l) + sum(t.r) : 0 }
const keep = []
for (let i = 0; i < 400; i++) { keep[i % 37] = tree(1 + i % 14); if (i % 50 == 0) add(keep.reduce((a, t) => a + sum(t), 0)) }
add(pairs.every(({ a, b }, i) => a[0] === i && b[0] === 255 - i && a.buffer !== b.buffer))
// Old objects that point to new ones.
const old = Array.from({ length: 5000 }, (v, i) => ({ i, next: null, m: new Map, s: new Set, f: null, t: null }))
const bind = (a, i) => () => a.r + i
function* numbers(n) { let i = 0; try { for (;;) yield n + i++ } finally { old[n].done = i } }
for (let r = 0; r < 300; r++) {
  for (let i = r % 7; i < old.length; i += 7) {
    const o = old[i]
    o.next = { r, i, text: 'x'.repeat(i % 50) + r, prev: o.next && o.next.r }
    o.m.set(r % 5, [r, { r }]), o.s.add('k' + r % 9), o.m.delete((r + 2) % 5)
    o.f = bind(o.next, i)
    o.t = r % 3 ? new Float64Array([r, i]) : new Uint8Array(new ArrayBuffer(1 + i % 300)).fill(r)
    o.g ??= numbers(i), o.g.next()
    o.big = BigInt(i) << BigInt(r), o.sym = Symbol(r), o.re = new RegExp('a{' + r + '}', 'g'), o.d = new Date(r * 1e9), o.b = o.f.bind(o, r)
    o.rope = (o.rope || '') + r, o.cut = o.rope.slice(-5), o.p = Promise.resolve(o.next), o.w = new WeakRef(o.next), o.e = new Error('e' + r)
  }
  if (r % 60 == 59) {
    let s = 0
    for (const o of old) if (o.next) s += o.next.r + o.next.text.length + o.m.size + o.s.size + o.f() + o.t[0] + o.t.length + o.g.next().value +
      Number(o.big % 1000n) + o.sym.description.length + o.re.source.length + o.d.getTime() + o.b() + o.rope.length + +o.cut.at(-1) + (o.w.deref() == o.next) + o.e.message.length
    add(s)
  }
}
for (const o of old) o.g && o.g.return()
add(old.reduce((a, o) => a + (o.done || 0), 0))
// Large blocks that come and go.
let bytes = 0
for (let i = 0; i < 3000; i++) {
  const b = new ArrayBuffer(1 << 10 + i % 14), v = new Uint32Array(b)
  v[v.length - 1] = i
  bytes += b.slice(-4).byteLength + v.at(-1) + new Array(1 + i % 5000).fill(i).length + 'ab'.repeat(1 + i * 7 % 30000).length
}
add(bytes)
const strings = new Set
for (let i = 0; i < 400000; i++) { strings.add('s' + i % 1000 + 'x'); if (i % 1000 == 0) strings.delete('s' + i / 1000 + 'x') }
add(strings.size)
Promise.all(old.map(o => o.p)).then(a => { add(a.filter(Boolean).length); done() })
`

// A pending throw or return survives each suspension in a loop of a finally block.
const suspend = String.raw`
const loops = ['for (let i = 0; i < 3; i++) SUSPEND', 'let i = 0; do { t = t * 31 + (SUSPEND, i) | 0 } while (++i < 3)', 'for (const i of [0, 1, 2]) SUSPEND', 'for (let i = 0; i < 2; i++) for (let q = 0; q < 2; q++) SUSPEND',
  'try { for (let i = 0; i < 3; i++) SUSPEND } finally { for (let i = 5; i < 7; i++) SUSPEND }', 'try { let i = 1; throw 60 } catch (e) { for (let i = 0; i < 3; i++) { t += e; SUSPEND } }',
  'for (let i = 0; i < 4; i++) { if (i === x % 7 + 1) continue; SUSPEND; if (x % 5 === 4 && i === 2) break }', 'for (let i = 0; i < 3; i++) { SUSPEND; if (x % 50 === 49) throw 61 }']
const bodies = ['try { throw 59 } finally { LOOP }', 'try { if (x >= 0) throw 59 } finally { LOOP }', 'try { if (x % 3) throw 59; if (x % 2) return 7; t = 1 } finally { LOOP } return t', 'try { return 7 } finally { LOOP }',
  'try { try { throw 58 } finally { LOOP } } finally { LOOP }', 'try { try { throw 58 } finally { LOOP } } catch (e) { t = e; LOOP } return t',
  'out: for (const v of { [Symbol.iterator]() { let n = 0; return { next: () => ({ value: n, done: n++ > 2 }), return() { t += 100; return {} } } } }) { try { if (x % 2) throw 59; if (x % 3) break out; continue } finally { LOOP } } return t',
  'const it = { *[Symbol.iterator]() { try { yield 1; yield 2 } finally { t += 1000 } } }; for (const v of it) { LOOP; if (x % 2) throw 59 } return t', 'let k = 0; try { if (x % 4) throw 5 } catch (e) { k = e } LOOP; return k * 100 + t']
const collect = (f, x) => { const out = []; try { const it = f(x); let r; while (!(r = it.next()).done) out.push(r.value); out.push('R' + r.value) } catch (e) { out.push('E' + e) } return out.join() }
const collectAsync = async (f, x) => { const out = []; try { const it = f(x); let r; while (!(r = await it.next()).done) out.push(r.value); out.push('R' + r.value) } catch (e) { out.push('E' + e) } return out.join() }
const main = async () => {
  for (const body of bodies) for (const loop of loops) {
    const src = s => 'let t = 0; ' + body.replaceAll('LOOP', '{ ' + loop.replaceAll('SUSPEND', s) + ' }')
    const make = (head, s) => Function('return ' + head + '(x) { ' + src(s) + ' }')()
    const g = make('function*', '(yield i)'), a = make('async function', '(t += await i)'), ag = make('async function*', '(t += await i, yield i)'), runs = [[], [], []]
    for (let x = 0; x < 60; x++) {
      runs[0].push(collect(g, x))
      runs[1].push(await a(x).then(v => 'R' + v, e => 'E' + e))
      runs[2].push(await collectAsync(ag, x))
    }
    for (const run of runs) add(run.join(';'))
  }
}
main().then(done)
`

export default { forin, async, suspend, marking, memory }

export function checks() {
  assert.equal(run(`
  var performance = performance || {}
  var Array = Array || {}
  print(typeof performance.now, typeof Array, performance === globalThis.performance)
`), 'function function true')

  assert.equal(run(`
  var start = performance.now(), last = start
  for (var i = 0; i < 5000; i++) {
    var t = performance.now()
    if (!(t >= last)) throw 1
    last = t
  }
  print(performance.now.name, performance.now.length, start >= 0, last > start)
`), 'now 0 true true')

  assert.equal(run(`
  async function* outer(source) {
    try {
      yield* source
      print('continued')
    } finally {
      print(await 'cleanup')
      yield 2
    }
  }
  async function* inner() {
    try { yield 1 } finally { print(await 'closed') }
  }
  (async () => {
    for (const source of [[Promise.resolve(1)], inner()]) {
      const it = outer(source)
      const steps = await Promise.all([it.next(), it.return(9), it.next()])
      print(JSON.stringify(steps))
    }
    for await (const x of outer(inner())) break
    print('done')
  })()
`), `cleanup
[{"value":1,"done":false},{"value":2,"done":false},{"value":9,"done":true}]
closed
cleanup
[{"value":1,"done":false},{"value":2,"done":false},{"value":9,"done":true}]
closed
cleanup
done`)

  // Timers keep FIFO order for equal delays and allow clearing from any callback.
  // A stall makes every timer late, but the order still holds.
  for (const stall of [0, 12]) assert.equal(run(`
  const out = [], ids = [], log = []
  const busy = () => { const end = performance.now() + ${stall}; while (performance.now() < end); }
  let a = 0, b = 0, open = 2
  const end = () => { if (!--open) print(out.length, out.slice(0, 3).join(), out.every((v, k) => !k || v > out[k - 1]), log.join('')) }
  setTimeout(() => { for (let i = 1; i < 3000; i += 4) clearTimeout(ids[i]) }, 1)
  for (let i = 0; i < 3000; i++) ids.push(setTimeout(() => out.push(i), 5))
  for (let i = 0; i < 3000; i += 2) clearTimeout(ids[i])
  busy()
  const x = setInterval(() => { log.push('a'); busy(); if (++a == 3) clearInterval(x) }, 2)
  const y = setInterval(() => { log.push('b'); if (++b == 3) { clearInterval(y); end() } }, 2)
  setTimeout(() => clearTimeout(t), 3)
  busy()
  const t = setTimeout(() => log.push('t'), 3)
  clearTimeout(0); clearTimeout(-5); clearTimeout(1e9); clearTimeout(ids[0])
  setTimeout(end, 5)
`), '750 3,7,11 true ababab')

  // Async waiters settle in notification order, then by timeout.
  assert.equal(run(`
  const ia = new Int32Array(new SharedArrayBuffer(64)), log = []
  for (let i = 0; i < 6; i++) Atomics.waitAsync(ia, i % 2, 0).value.then(v => log.push(i + v[0]))
  Atomics.waitAsync(ia, 2, 0, 10).value.then(v => log.push(v))
  Atomics.waitAsync(ia, 2, 0, 1).value.then(v => log.push(v))
  const n = [Atomics.notify(ia, 1, 2), Atomics.notify(ia, 0), Atomics.notify(ia, 1), Atomics.notify(ia, 1)]
  setTimeout(() => print(n.join(), log.join()), 30)
`), '2,3,1,0 1o,3o,0o,2o,4o,5o,timed-out,timed-out')

  assert.equal(run(String.raw`
  function* g(n) { for (let i = 0; i < n; i++) yield i; return 'r' }
  const r = g(2).next()
  print(JSON.stringify(r), Object.getPrototypeOf(r) === Object.prototype, JSON.stringify(Object.getOwnPropertyDescriptors(r)))
  r.extra = 1; delete r.value; print(JSON.stringify(r), Object.keys(r))
  let s = 0
  for (const x of g(5)) s += x
  const it = g(3); it.next = function () { return { value: 9, done: (this.c = (this.c | 0) + 1) > 2 } }
  const seen = []; for (const x of it) seen.push(x)
  const P = Object.getPrototypeOf(g.prototype), next = P.next
  P.next = function (v) { const r = next.call(this, v); seen.push('p' + r.value); return r }
  for (const x of g(2)) seen.push(x)
  P.next = next
  const custom = { [Symbol.iterator]() { return this }, i: 0, next() { return this.i++ < 2 ? { value: this.i, done: false, tag: 't' } : { value: 'end', done: true } } }
  function* d() { const v = yield* custom; yield v; yield* g(2) }
  const di = d(), res = [di.next(), di.next(), di.next(), di.next(), di.next(), di.next()]
  print(s, seen.join(), res.map(x => JSON.stringify(x)).join(' '))
  function* t() { try { yield 1; yield 2 } finally { seen.push('fin') } }
  for (const x of t()) break
  const ti = (function* () { yield* t() })(); ti.next(); print(JSON.stringify(ti.return(5)), seen.at(-1))
`), `{"value":0,"done":false} true {"value":{"value":0,"writable":true,"enumerable":true,"configurable":true},"done":{"value":false,"writable":true,"enumerable":true,"configurable":true}}\n{"done":false,"extra":1} done,extra\n10 9,9,p0,0,p1,1,pr {"value":1,"done":false,"tag":"t"} {"value":2,"done":false,"tag":"t"} {"value":"end","done":false} {"value":0,"done":false} {"value":1,"done":false} {"done":true}\n{"value":5,"done":true} fin`)

  assert.equal(run(String.raw`
  const log = []
  const p = x => log.push(x)
  async function a() { p('a0'); await 1; p('a1'); await null; p('a2'); await 'x'; p('a3'); await Symbol.iterator; p('a4'); await Math.max; p('a5') }
  async function b() { p('b0'); await Promise.resolve(); p('b1'); await { then(r) { p('bt'); r() } }; p('b2'); try { await Promise.reject(1) } catch { p('b3') } }
  async function* c() { p('c0'); yield 1; await 2; p('c1'); yield Promise.resolve(3); p('c2') }
  Promise.resolve().then(() => p('t1')).then(() => p('t2')).then(() => p('t3')).then(() => p('t4'))
  queueMicrotask(() => p('q1'))
  a(); b()
  ;(async () => { for await (const v of c()) p('f' + v) })()
  queueMicrotask(() => p('q2'))
  Promise.resolve().then(() => p('u1')).then(() => p('u2')).then(() => p('u3')).then(() => p('u4')).then(() => p('u5')).then(() => p('u6')).then(() => print(log.join()))
`), `a0,b0,c0,t1,q1,a1,b1,q2,u1,t2,a2,bt,f1,u2,t3,a3,b2,c1,u3,t4,a4,b3,u4,a5,f3,c2,u5,u6`)

  // Async generator yield* over a sync iterable settles like CreateAsyncFromSyncIterator.
  assert.equal(run(`
  const out = []
  function run(name, g, ops) {
    const log = [], it = g()
    for (const [op, v] of ops) it[op](v).then(r => log.push(op[0] + ':' + r.value + (r.done ? 'd' : '')), e => log.push(op[0] + ':E' + (e && e.name || e)))
    let p = Promise.resolve()
    for (let k = 1; k <= 7; k++) p = p.then(() => log.push(k))
    return p.then(() => out.push(name + ' ' + log.join(' ')))
  }
  const ai = { [Symbol.asyncIterator]() { let i = 0; return { next: () => Promise.resolve({ value: ++i, done: i > 2 }) } } }
  const sync = { [Symbol.iterator]() { let i = 0; return { next: () => ({ value: ++i, done: i > 2 }), return: v => ({ value: 'R' + v, done: true }) } } }
  const N = [['next'], ['next'], ['next']]
  const cases = [
    ['arr', async function* () { yield* [1, 2] }, N],
    ['set', async function* () { yield* new Set([1, 2]) }, N],
    ['gen', async function* () { const r = yield* (function* () { yield 1; return 5 })(); yield r }, N],
    ['sync-r', async function* () { yield* sync }, [['next'], ['return', 3]]],
    ['arr-r', async function* () { yield* [1, 2] }, [['next'], ['return', 3]]],
    ['arr-t', async function* () { yield* [1, 2] }, [['next'], ['throw', 3]]],
    ['nthrow', async function* () { yield* { [Symbol.iterator]() { return { next() { throw 7 } } } } }, [['next'], ['next']]],
    ['promise', async function* () { yield* [Promise.resolve(4)] }, N],
    ['async', async function* () { yield* ai }, N],
    ['plain', async function* () { yield 1; yield 2 }, N],
  ]
  cases.reduce((p, c) => p.then(() => run(...c)), Promise.resolve()).then(() => print(out.join('\\n')))
`), `arr 1 2 n:1 3 4 n:2 5 6 n:undefinedd 7
set 1 2 n:1 3 4 n:2 5 6 n:undefinedd 7
gen 1 2 n:1 3 4 5 n:5 n:undefinedd 6 7
sync-r 1 2 n:1 3 4 5 r:R3d 6 7
arr-r 1 2 n:1 3 4 r:3d 5 6 7
arr-t 1 2 n:1 3 t:ETypeError 4 5 6 7
nthrow 1 n:E7 n:undefinedd 2 3 4 5 6 7
promise 1 2 n:4 3 4 n:undefinedd n:undefinedd 5 6 7
async 1 n:1 2 n:2 3 n:undefinedd 4 5 6 7
plain 1 n:1 2 n:2 n:undefinedd 3 4 5 6 7`)

  // Await, promise jobs and generator resumes keep the spec order, also with
  // patched constructor and then properties.
  assert.equal(run(`
  const out = [], log = v => out.push(v)
  const p = Promise.resolve(1), q = Promise.resolve(2), r = Promise.resolve(3)
  q.constructor = Object
  Object.defineProperty(r, 'then', { get() { log('get'); return Promise.prototype.then } })
  class P2 extends Promise {}
  async function a() { log('a'); log(await p); log(await 5); log(await new Promise(f => f(4))) }
  async function b() { log('b'); log(await q); log(await { then(f) { log('thenable'); f(6) } }) }
  async function c() { log(await r); log(await P2.resolve(7)); try { await Promise.reject(8) } catch (e) { log('c' + e) } }
  async function d(x) { return x }
  async function e() { for (let i = 0; i < 3; i++) log('e' + await d(i)) }
  function* g() { let i = 0; while (true) { const v = yield i++; if (v) return v } }
  function* h() { const v = yield* g(); yield 'h' + v }
  a(); b(); c(); e()
  Promise.resolve().then(() => log('t1')).then(() => log('t2')).then(() => log('t3'))
  queueMicrotask(() => log('q'))
  const it = h(); log([it.next().value, it.next().value, it.next(9).value, it.next().done].join())
  let n = 0; for (const v of g()) { if (v > 100) break; n += v }
  log(n)
  Promise.resolve().then(() => 0).then(() => 0).then(() => 0).then(() => 0).then(() => 0).then(() => 0).then(() => 0).then(() => print(out.join(' ')))
`), 'a b 0,1,h9,true 5050 1 3 e0 t1 q 5 e1 t2 4 2 e2 t3 thenable 7 6 c8')

  // Disposal awaits once for each resource, and once for a run of null values.
  assert.equal(run(`
  const resource = { async [Symbol.asyncDispose]() {} }
  const cases = [
    async () => { await using a = null },
    async () => { await using a = null; await using b = null },
    async () => { await using a = resource },
    async () => { { await using a = resource } { await using a = resource } }
  ]
  ;(async () => {
    const out = []
    for (const f of cases) {
      let ticks = 0, done = false
      const tick = () => { if (!done) { ticks++; Promise.resolve().then(tick) } }
      const p = f()
      tick()
      await p
      done = true
      out.push(ticks)
    }
    print(out.join())
  })()
`), '2,2,2,3')

  assert.equal(run(`
  let big = []
  for (let i = 0; i < 2000000; i++) big.push({ a: i, b: i })
  big = null
  const r = new ShadowRealm()
  const sink = new Array(1024).fill(null)
  let s = 0
  for (let i = 0; i < 30000000; i++) { const o = { x: i, y: i }; sink[i & 1023] = o; s += o.y }
  print(s, r.evaluate('1 + 1'))
`), '449999985000000 2')

  assert.equal(run(`
  const held = [], keep = [], wm = new WeakMap(), ws = new WeakSet(), chain = new WeakMap()
  const fr = new FinalizationRegistry(h => held.push(h))
  let wr, head = {}
  ;(function () {
    for (let i = 0; i < 1000; i++) {
      const k = { i }
      wm.set(k, { i })
      ws.add(k)
      fr.register(k, i)
      if (i % 100 == 0) keep.push(k)
    }
    let c = head
    for (let i = 0; i < 100; i++) { const n = {}; chain.set(c, n); c = n }
    wr = new WeakRef({})
  })()
  const roots = []
  for (let i = 0; i < 128; i++) {
    const link = Object.create({ index: i })
    const pair = { first: link, last: link }
    link.owner = pair
    roots.push([{ head: pair, tail: { value: i } }, i, 2, 3, 4, 5, 6, 7, 8, { value: i + 1 }])
  }
  const grown = []
  for (let i = 0; i < 12000; i++) grown.push({ index: i })
  function churn() { const sink = new Array(64); for (let i = 0; i < 3000000; i++) sink[i & 63] = { i, a: [i] } }
  churn()
  Promise.resolve().then(churn).then(() => {}).then(() => {
    let n = 0, c = head, d = 0
    for (const k of keep) n += wm.get(k).i === k.i && ws.has(k)
    while (chain.has(c)) { c = chain.get(c); d++ }
    for (let i = 0; i < grown.length; i++) if (grown[i].index !== i) throw new Error('lost array element')
    for (let i = 0; i < roots.length; i++) {
      const pair = roots[i][0].head
      if (pair.first !== pair.last || pair.first.owner !== pair || pair.first.index !== i ||
          roots[i][0].tail.value !== i || roots[i][9].value !== i + 1) throw new Error('lost reference')
    }
    print(n, d, held.length > 900, held.every(h => h % 100), wr.deref())
  })
`), '10 100 true true undefined')

  // A deep left spine can fill a worker queue with pending right children.
  assert.equal(run(`
  function pair(left, right) { return { left, right } }
  const root = pair(0, 0), ring = new Array(64)
  let p = root
  for (let i = 1; i <= 200000; i++) p = pair(p, pair(i, root))
  root.left = root.right = p
  for (let i = 0; i < 2500000; i++) ring[i & 63] = pair(pair(i, root), pair(i, p))
  let total = 0
  for (let q = root.left; q !== root; q = q.left) {
    if (q.right.right !== root) throw new Error('lost link')
    total += q.right.left
  }
  print(total, root.left === root.right, ring[0].right.right === p)
`), '20000100000 true true')

  // A collection during compilation keeps the literals parsed so far.
  assert.equal(run(`
  let body = '', made = [], bad = 0
  for (let i = 0; i < 400; i++) body += 'x = { a: x, b: "s' + i + '", c: [x, ' + i + '.5] };'
  for (let i = 0; i < 2000; i++) made.push(Function('x', 'const s = [1' + i + '12345678901234567890n, /a' + i +
    '/, (t => t)\`b' + i + '\`]; if (x) { ' + body + ' } return s')())
  made.forEach(([n, r, t], i) => {
    if (String(n) !== '1' + i + '12345678901234567890' || !r.test('a' + i) || t[0] + t.raw[0] !== 'b' + i + 'b' + i) bad++
  })
  print(bad)
`), '0')

  // Deleted entries and dead views of a live buffer are collected.
  assert.equal(run(`
  const map = new Map([[-2, 0], [-1, 0]]), entries = map.keys()
  entries.next()
  for (let i = 0; i < 3e7; i++) {
    map.set(i, i)
    map.delete(i - 100)
  }
  print(map.size, entries.next().value)
  const buffer = new ArrayBuffer(64, { maxByteLength: 128 }), live = []
  for (let i = 0; i < 15e6; i++) {
    const view = new Uint8Array(buffer, i & 7)
    if (i % 3e6 === 0) live.push(view)
  }
  buffer.resize(100)
  print(live.map(v => v.length).join())
  buffer.transfer()
  print(live.map(v => v.length).join())
`), '100 29999900\n100,100,100,100,100\n0,0,0,0,0')

  // One mark follows a chain of weak map entries in any order.
  assert.equal(run(`
  const maps = [new WeakMap, new WeakMap], n = 40000, dead = []
  let keys = Array.from({ length: n }, (_, i) => i % 3 ? { i } : i % 2 ? [i] : Symbol(i))
  for (let i = n - 1; i--;) {
    maps[i & 1].set(keys[i], { next: keys[i + 1] })
    if (i % 5 === 0) maps[~i & 1].set(keys[i], { next: keys[i + 1] })
  }
  const root = keys[0]
  keys = null
  for (let i = 0; i < 1000; i++) { const key = {}; maps[0].set(key, [key]); dead.push(new WeakRef(key)) }
  let junk = [], turns = 0
  setTimeout(function turn() {
    for (let i = 0; i < 1e6; i++) junk[i & 63] = [i, i]
    if (turns++ < 10) return setTimeout(turn, 0)
    let length = 0, both = 0
    for (let key = root, v; v = maps[0].get(key) ?? maps[1].get(key); key = v.next) {
      if (maps[0].has(key) && maps[1].has(key)) both++
      length++
    }
    print(length, both, dead.filter(r => r.deref()).length < 50)
  }, 0)
`), '39999 8000 true')

  // A sweep in a second realm must keep the code of its active frames.
  assert.equal(run(`
  const realm = new ShadowRealm()
  const step = realm.evaluate(\`
    globalThis.depth = 0
    globalThis.work = (n, f) => {
      let s = 0
      for (let i = 0; i < 2000; i++) s += i % n
      if (depth < 5) {
        depth++
        s += f(n + 1)
        depth--
      }
      for (let i = 0; i < 2000; i++) s += i % n
      return s
    };
    (n, f) => work(n, f)
  \`)
  const churn = realm.evaluate(\`
    k => {
      let s = 0
      for (let i = 0; i < 2500; i++) {
        const f = new Function('n', 'let s = ' + (i + k) + '; for (let k = 0; k < 300; k++) s = (s + n * k) | 0; return s')
        s = (s + f(1) + f(2) + f(3)) | 0
      }
      work = new Function('n', 'f', 'return (' + (globalThis.text ??= String(work)) + ')(n, f)')
      return s
    }
  \`)
  const out = []
  const call = n => { out.push(churn(n)); return step(n, call) }
  print(step(3, call), step(4, call), out.length, out.reduce((a, b) => (a + b) | 0))
`), '53980 65968 10 -1768234592')

  // Large buffers have their own mapping, which a transfer or a collection frees.
  assert.equal(run(`
  const size = 2 ** 30, bytes = new Uint8Array(size), wide = new Float64Array(bytes.buffer)
  const store = (a, i, v) => { a[i] = v; return a[i] }
  let sum = 0
  for (let i = 0; i < 3000; i++) sum += store(wide, wide.length - 1 - i, i) + store(bytes, i, 1)
  const view = new DataView(bytes.buffer, 8)
  view.setInt16(size - 10, -2)
  const tail = bytes.buffer.slice(-2), moved = bytes.buffer.transfer()
  const growing = new ArrayBuffer(8, { maxByteLength: size }), grown = new Uint8Array(growing)
  growing.resize(size)
  grown[size - 1] = 7
  growing.resize(8)
  growing.resize(size)
  for (let i = 0; i < 100; i++) sum += new Uint8Array(size)[i]
  print(sum, bytes.length, new Uint8Array(tail).join(), moved.byteLength, new Uint8Array(moved)[size - 1], grown.length, grown[size - 1])
  for (const n of [2 ** 32 + 1, 2 ** 53 - 1]) try { new ArrayBuffer(n) } catch (e) { print(e.name) }
`), '4501500 0 255,254 1073741824 254 1073741824 0\nRangeError\nRangeError')

  // Dropped large buffers are freed, also shared ones and with several realms.
  // A pending waiter keeps the address of its buffer.
  assert.equal(run(`
  const size = 2 ** 30
  const churn = '(n => { let s = 0; for (let i = 0; i < n; i++) for (const B of [ArrayBuffer, SharedArrayBuffer]) s += new Uint8Array(new B(' + size + '))[i]; return s })'
  const view = () => new Int32Array(new SharedArrayBuffer(size))
  const wait = Atomics.waitAsync(view(), 0, 0, 300).value
  const realm = new ShadowRealm(), kept = new Uint8Array(size)
  kept[size - 1] = 9
  let woken = 0
  for (let i = 0; i < 3000; i++) woken += Atomics.notify(view(), 0)
  print(eval(churn)(30000), realm.evaluate(churn)(30000), kept[size - 1], woken)
  wait.then(print)
`), '0 0 9 0\ntimed-out')

  // Dead shadow realms are freed while the script runs. The registry sees it: a
  // realm holds each target. Only callables keep their realm.
  assert.equal(run(`
  const make = (n, source, f) => { for (let i = 0; i < n; i++) new ShadowRealm().evaluate(source)(f?.(i)) }
  const hold = 'f => { globalThis.f = f }'
  let freed = 0, ran = 0
  const registry = new FinalizationRegistry(() => freed++)
  const kept = [], weak = new WeakMap()
  for (let i = 0; i < 20; i++) {
    const realm = new ShadowRealm(), key = realm.evaluate('Symbol("k' + i + '")')
    weak.set(key, i)
    realm.evaluate('f => { Promise.resolve().then(() => f(1)) }')(n => { ran += n })
    kept.push([key, realm.evaluate('"ab".repeat(200)'), realm.evaluate('let n = ' + i + '; f => f(n++)'),
      new ShadowRealm().evaluate('{ const f = new ShadowRealm().evaluate("let n = 7; () => n++"); () => f() }')])
  }
  make(400, hold, i => { const target = { i }; registry.register(target); return () => target })
  make(400, 'f => { new ShadowRealm().evaluate("' + hold + '")(f) }')
  const inner = new ShadowRealm().evaluate('f => { const l = [1, 2]; for (let i = 0; i < 400; i++) { new ShadowRealm(); if (i % 100 == 0) f() } return l.join() }')
  print(inner(() => make(100, hold)), ran)
  print(kept.every(([key, text, count, nested], i) => key.description == 'k' + i && weak.get(key) == i &&
    text == 'ab'.repeat(200) && count(x => x * 2) == i * 2 && count(x => x) == i + 1 && nested() == 7 && nested() == 8))
  setTimeout(() => print(ran, freed > 100), 1)
`), '1,2 0\ntrue\n20 true')

  // Strings, symbols and BigInts leave their shadow realm. A wrapped function keeps it.
  assert.equal(run(String.raw`
  const hold = 'f => { globalThis.f = f }', kept = [], freed = [0, 0, 0, 0]
  const registry = new FinalizationRegistry(i => freed[i]++)
  const target = i => { const o = {}; registry.register(o, i); return () => o }
  const text = i => 'é' + 'ab'.repeat(i % 60) + '\ud83d' + '\ude00' + i
  for (let i = 0; i < 400; i++) {
    const realm = new ShadowRealm()
    realm.evaluate(hold)(target(0))
    const rope = text(i) + '-' + i
    kept.push([realm.evaluate('(' + text + ')(' + i + ')'), realm.evaluate('Symbol("' + 'k'.repeat(40) + i + '")'),
      realm.evaluate('-(7n ** 90n) * ' + i + 'n'), realm.evaluate('Symbol.for("r' + i + '")'), rope,
      realm.evaluate('s => s.length + s.charCodeAt(1) + s.indexOf("-")')(rope), realm.evaluate('(class { static ["n".repeat(50)]() {} })["n".repeat(50)]').name])
  }
  const outer = new ShadowRealm()
  const inner = outer.evaluate('globalThis.kept = []; (f, i) => { const r = new ShadowRealm(); r.evaluate("' + hold + '")(f)' +
    '; kept.push([r.evaluate("s => s + s")("xyz".repeat(20) + i), r.evaluate("Symbol()"), r.evaluate(i + "n << 99n")]) }')
  for (let i = 0; i < 600; i++) inner(target(1), i)
  const calls = []
  for (let i = 0; i < 100; i++) {
    const realm = new ShadowRealm()
    realm.evaluate(hold)(target(2))
    calls.push(realm.evaluate('() => ' + i))
  }
  for (let i = 0; i < 200; i++) new ShadowRealm()
  const symbols = Object.fromEntries(kept.map(([, key], i) => [key, i]))
  print(kept.every(([s, key, big, shared, rope, sum, name], i) => s === text(i) && s.length == text(i).length &&
    key.description == 'k'.repeat(40) + i && symbols[key] === i && big === -(7n ** 90n) * BigInt(i) && shared === Symbol.for('r' + i) &&
    Symbol.keyFor(shared) == 'r' + i && sum == rope.length + rope.charCodeAt(1) + rope.indexOf('-') && name == 'n'.repeat(50)))
  print(outer.evaluate('kept.every(([s, key, big], i) => s === ("xyz".repeat(20) + i).repeat(2) && typeof key == "symbol" && big === BigInt(i) << 99n)'))
  const symbol = Symbol(), f = outer.evaluate('const seen = new Map; x => { const old = seen.has(x); seen.set(x, 1); return old ? "old" : x }')
  print(f(symbol) === symbol, f(symbol), f(Symbol.iterator) === Symbol.iterator, f(9n ** 40n) === 9n ** 40n, f(9n ** 40n), f('q'.repeat(90)).length, f('q'.repeat(90)))
  setTimeout(() => print(freed[0] > 200, freed[1] > 200, freed[2], calls.every((f, i) => f() == i)), 1)
`), 'true\ntrue\ntrue old true true old 90 old\ntrue true 0 true')

  // The cell pool is nearly full, so new text goes behind the scratch buffers.
  assert.equal(run(`
  const keep = []
  for (let i = 0; i < 60; i++) keep.push('k'.repeat(16e6) + i)
  for (const s of keep) s.charCodeAt(5)
  const half = 'b'.repeat(8e6), bad = []
  const work = () => { let s = ''; for (let i = 0; i < 40; i++) s += (i + 0.123456789) + ','; return s }
  const check = (name, f) => {
    const r = half + half + name
    f(r)
    work()
    if (r[0] !== 'b' || r.at(-1) !== name.at(-1) || r.slice(0, 40) !== 'b'.repeat(40)) bad.push(name)
  }
  check('sort', r => [r, 'c', 'a'].sort())
  check('text', r => [r, 1] + '')
  check('join', r => [1, r].join('-').length)
  check('slice', r => r.slice(1, 90) + r.substring(4, 80))
  check('match', r => /sl|ma/.exec(r))
  check('replace', r => r.replace('b', 'c').length)
  const big = 3n ** 90000n, copy = big * 1n
  work()
  print('bad:' + bad, big === copy, Number(keep[3].slice(-1)), String.fromCharCode({ valueOf() { return work().length % 7 + 60 } }, 65), keep.every(s => s.charCodeAt(3) == 107 && s.charCodeAt(7) == 107))
`), 'bad: true 3 BA true')

  assert.equal(run(`
  const sources = {
    returned: function* () { yield 1; return 5 },
    rejected: function* () { yield 1; return Promise.reject(9) },
    thenable: function* () { return { then(done) { log.push('then'); done() } } },
    getter: () => ({ [Symbol.iterator]: () => ({ next: () => ({ done: true, get value() { log.push('value'); return 7 } }), return() { log.push('return') } }) }),
    throws: () => ({ [Symbol.iterator]: () => ({ next: () => ({ done: true, get value() { throw 'value' } }) }) })
  }
  const log = []
  async function* all(source) { log.push('r' + (yield* source)) }
  const ticks = async () => { for (let i = 0; i < 12; i++) { await 0; log.push(i) } }
  const consume = async (name, source) => {
    log.length = 0
    const done = ticks()
    try { for await (const x of source) log.push('x' + x); log.push('end') } catch (e) { log.push('e' + e) }
    await done
    print(name, log.join())
  }
  const inner = result => ({ [Symbol.asyncIterator]: () => ({ next: () => ({ done: false, value: 1 }), return() { log.push('return'); return result() } }) })
  const close = async (name, result) => {
    const g = all(inner(result))
    await g.next()
    log.length = 0
    const done = ticks()
    await g.throw(0).catch(e => log.push(e.name || e))
    await done
    print(name, log.join())
  }
  (async () => {
    for (const name in sources) {
      await consume(name, sources[name]())
      await consume(name, all(sources[name]()))
    }
    await close('plain', () => ({}))
    await close('rejects', () => Promise.reject('r'))
    await close('primitive', () => 5)
    await close('raises', () => { throw 's' })
  })()
`), `returned 0,1,x1,2,3,end,4,5,6,7,8,9,10,11
returned 0,1,2,x1,3,4,r5,5,end,6,7,8,9,10,11
rejected 0,1,x1,2,3,e9,4,5,6,7,8,9,10,11
rejected 0,1,2,x1,3,4,5,e9,6,7,8,9,10,11
thenable 0,then,1,2,end,3,4,5,6,7,8,9,10,11
thenable 0,then,1,2,rundefined,3,end,4,5,6,7,8,9,10,11
getter value,0,1,end,2,3,4,5,6,7,8,9,10,11
getter value,0,1,r7,2,end,3,4,5,6,7,8,9,10,11
throws 0,evalue,1,2,3,4,5,6,7,8,9,10,11
throws 0,1,evalue,2,3,4,5,6,7,8,9,10,11
plain return,0,1,TypeError,2,3,4,5,6,7,8,9,10,11
rejects return,0,1,r,2,3,4,5,6,7,8,9,10,11
primitive return,0,1,TypeError,2,3,4,5,6,7,8,9,10,11
raises return,0,s,1,2,3,4,5,6,7,8,9,10,11`)

  // Unregister by token inside and outside a cleanup callback, across collections.
  assert.equal(run(`
  const called = [], results = [], count = Array(200).fill(0), tokens = Array.from({ length: 200 }, (_, i) => i % 5 ? { i } : Symbol())
  const live = Array.from({ length: 3000 }, (_, i) => ({ i }))
  const registry = new FinalizationRegistry(held => {
    called.push(held)
    if (held % 50 == 0) for (let i = 0; i < 20; i++) results.push(registry.unregister(tokens[(held * 7 + i) % 200]))
  })
  let wrong = 0
  for (let i = 0; i < 20000; i++) {
    registry.register(i % 3 ? live[i % 3000] : {}, i, tokens[i % 200]), count[i % 200]++
    if (i % 997) continue
    const n = i * 13 % 200
    if (registry.unregister(tokens[n]) != count[n] > 0 || registry.unregister(tokens[n])) wrong++
    count[n] = 0
  }
  print(wrong, registry.unregister({}), registry.unregister(Symbol()))
  const fill = () => { for (let i = 0; i < 40; i++) { const a = []; for (let j = 0; j < 60000; j++) a.push({ j }) } }
  fill()
  setTimeout(() => {
    fill()
    setTimeout(() => {
      print(called.length > 2000, new Set(called).size == called.length, called.every(x => x % 3 == 0), results.includes(true))
      for (const t of tokens) registry.unregister(t)
      const n = called.length
      print(tokens.some(t => registry.unregister(t)))
      live.length = 0
      fill()
      setTimeout(() => print(called.length == n), 1)
    }, 1)
  }, 1)
`), '0 false false\ntrue true true true\nfalse\ntrue')
}
