import assert from 'node:assert/strict'
import { run } from './run.mjs'

const jit = String.raw`
// Random loop bodies over numbers, arrays, typed arrays and objects. The argument types change after the code is hot.
const V = ['a', 'b', 'c', 'd']
const idx = () => pick(['i', 'j', 'i & 15', '(i + j) % 20', 'i - 1', pick(V) + ' & 7', String(rnd(20)), 'i * 2 % 32', '(' + pick(V) + ' | 0) & 31', 'j - 1'])
const atom = main => pick([...(main ? [...V, ...V, 'i', 'j', 'o.x', 'o.y', 'p.z', 'arr[' + idx() + ']', 'ta[' + idx() + ']', 'arr.length'] : ['x', 'y', 'x', 'y']),
  String(rnd(9)), '(' + (rnd(1000) - 500) + ')', '0.5', '2147483647', '(-1)', '65536', '1e10'])
function num(d, main) {
  if (d <= 0 || !rnd(3)) return atom(main)
  const x = num(d - 1, main), y = num(d - 1, main)
  switch (rnd(main ? 13 : 12)) {
    case 0: case 1: case 2: return '(' + x + ' ' + pick(['+', '-', '*', '/', '%', '+', '-', '*']) + ' ' + y + ')'
    case 3: case 4: return '(' + x + ' ' + pick(['|', '&', '^', '<<', '>>', '>>>']) + ' ' + y + ')'
    case 5: return 'Math.' + pick(['imul', 'min', 'max']) + '(' + x + ', ' + y + ')'
    case 6: return 'Math.' + pick(['floor', 'abs', 'sqrt', 'trunc', 'round', 'fround', 'clz32', 'ceil', 'sign']) + '(' + x + ')'
    case 7: return pick(['~', '-', '+', '!']) + '(' + x + ')'
    case 8: return '(' + cond(d - 1, main) + ' ? ' + x + ' : ' + y + ')'
    case 9: return '(' + x + ' | 0)'
    case 10: return '(' + x + ' >>> 0)'
    case 11: return '(' + x + ' ' + pick(['&&', '||', '??']) + ' ' + y + ')'
    default: return 'f' + rnd(3) + '(' + x + ', ' + y + ')'
  }
}
function cond(d, main) {
  const c = num(d, main) + ' ' + pick(['<', '<=', '>', '>=', '==', '===', '!=', '!==']) + ' ' + num(d, main)
  return rnd(4) ? c : '(' + c + pick([' && ', ' || ']) + num(d, main) + ')'
}
function block(d, inner) { let s = ''; for (let n = 1 + rnd(4); n--;) s += stmt(d, inner) + ' '; return s }
function stmt(d, inner) {
  const v = pick(V), n = () => num(2, true)
  switch (d > 0 ? rnd(21) : rnd(9)) {
    case 0: case 1: case 2: return v + ' = ' + n() + ';'
    case 3: return v + ' ' + pick(['+=', '-=', '*=', '|=', '^=', '>>>=', '%=', '&&=', '??=', '<<=']) + ' ' + n() + ';'
    case 4: return 'arr[' + idx() + '] = ' + n() + ';'
    case 5: return 'ta[' + idx() + '] = ' + n() + ';'
    case 6: return pick(['o.x', 'o.y', 'p.z']) + pick([' = ', ' += ', ' -= ']) + n() + ';'
    case 7: return v + pick(['++', '--']) + ';'
    case 8: return 'if (i == ' + rnd(120) + ') { ' + pick(['arr[' + idx() + '] = 1.5', 'arr.length = 3', 'delete o.x', 'o.q = 1', 'arr[40] = 1', v + ' = undefined', 'p = o',
      'arr = [1, 2.5, , 4]', 'ta = new Float32Array(8)', 'o = { y: 1, x: 2 }', 'arr.unshift(7)', 'Object.defineProperty(o, "x", { get() { return 3 }, set(v) { }, configurable: true })',
      v + ' = 0.5', v + ' = 2 ** 31', 'arr[' + idx() + '] = undefined', 'Object.freeze(arr)', 'ta = arr']) + ' }'
    case 9: case 10: case 11: return 'if (' + cond(1, true) + ') { ' + block(d - 1, inner) + '} else { ' + block(d - 1, inner) + '}'
    case 12: case 13: return inner ? v + ' = ' + n() + ';' : 'for (j = 0; j < ' + (1 + rnd(8)) + '; j++) { ' + block(d - 1, true) + '}'
    case 14: return 'if (' + cond(1, true) + ') ' + pick(['continue', 'continue', 'break']) + ';'
    case 15: return 'switch (' + n() + ' & 3) { case 0: ' + block(d - 1, inner) + 'case 1: ' + block(d - 1, inner) + 'break; default: ' + block(d - 1, inner) + '}'
    case 16: return 'if (arr.length < 60) arr.push(' + n() + '); else arr.pop();'
    case 17: return 'try { if (' + cond(1, true) + ') throw ' + n() + '; ' + block(d - 1, inner) + '} catch (e) { ' + v + ' = typeof e == "number" ? e : -1 }'
    case 18: return v + ' = arr.' + pick(['indexOf', 'includes', 'at', 'lastIndexOf']) + '(' + n() + ');'
    case 19: return '{ const t = { u: ' + n() + ', w: ' + n() + ' }; ' + v + ' = t.u + t.w }'
    default: return v + ' = [' + n() + ', ' + n() + '].length + ' + n() + ';'
  }
}
for (let n = 0; n < 400; n++) {
  let src = ''
  for (let k = 0; k < 3; k++) src += 'function f' + k + '(x, y) { return ' + num(3, false) + ' }\n'
  src += 'function run(a, b, c, d, arr, ta, o, p, N) { let j = 0; for (let i = 0; i < N; i++) { ' + block(3, false) + '} '
    + 'return [a, b, c, d, j, arr.length, arr.join(), ta.join(), o.x, o.y, p.z].map(String).join("|") }\n'
    + 'const out = [], args = [\n'
    + '() => [1, 2, 3, 4, [1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16], new Int32Array(16), { x: 1, y: 2 }, { z: 3 }],\n'
    + '() => [1.5, -2, 3e9, 0.1, [1.5, 2, -0, 4.25, 1e300, 6, 7, 8], new Float64Array(16), { x: 0.5, y: -1 }, { z: 2.5 }],\n'
    + '() => [undefined, null, true, NaN, [1, , 3, undefined, null, true, 7.5], new Uint8Array(16), { y: 1, x: Infinity }, { w: 0, z: -0 }],\n'
    + '() => [{ valueOf() { return 3 } }, -0, 2 ** 31, -(2 ** 31), [], new Uint32Array(4), Object.create({ x: 4, y: 5 }), { z: 4294967295 }],\n'
    + '() => [1n, 2n, 3n, 4n, [1n, 2n], new BigInt64Array(8), { x: 1n, y: 2n }, { z: 3n }]]\n'
    + 'for (let k = 0; k < 2; k++) out.push(run(...args[0](), 2000))\n'
    + 'for (const n of [3, 300, 2000]) for (const make of args) for (let k = 0; k < 2; k++) out.push(attempt(() => run(...make(), n)))\n'
    + 'return out.join("\\n")'
  add(src), add(attempt(() => Function('attempt', src)(attempt)))
}
done()
`

const builtins = String.raw`
// Every built-in function with arguments that log their conversions.
const log = []
const values = [0, 1, 2, -1, 1.5, '3', 'x', NaN, true, null, undefined, 8]
function arg(tag) {
  const v = pick(values)
  return [() => v, () => v, () => ({ valueOf() { log.push(tag + 'v'); return v }, toString() { log.push(tag + 's'); return String(v) } }),
    () => ({ [Symbol.toPrimitive](hint) { log.push(tag + hint[0]); return v } }), () => [v], () => ({ length: v, 0: v }), () => () => v, () => 'ab,c'][rnd(8)]()
}
const owners = {
  Array: () => pick([[3, 1, 2], { length: 3, 0: 'a', 2: 'c' }, [1.5, , 'x']]), String: () => pick(['abcabc', ' Ab\u00df ', '']), Number: () => pick([255.5, -0, 1e21]),
  Boolean: () => true, Object: () => ({ a: 1 }), Function: () => function f(a, b) { return a }, Map: () => new Map([[1, 2]]), Set: () => new Set([1, 2]),
  Date: () => new Date(2020, 5, 15, 12), RegExp: () => /b(c)?/g, ArrayBuffer: () => new ArrayBuffer(16), DataView: () => new DataView(new ArrayBuffer(16)),
  Int8Array: () => new Int8Array([3, 1, 2]), Uint8ClampedArray: () => new Uint8ClampedArray(4), Float64Array: () => new Float64Array([1.5, 2, 3]),
  BigInt64Array: () => new BigInt64Array(4), BigInt: () => 10n, Symbol: () => Symbol.iterator, Error: () => new RangeError('m'), WeakMap: () => new WeakMap,
  WeakSet: () => new WeakSet, Iterator: () => [1, 2, 3].values(), SharedArrayBuffer: () => new SharedArrayBuffer(8), JSON: 0, Math: 0, Reflect: 0, Atomics: 0, globalThis: 0
}
// Skip results that may differ, calls that block and functions outside ES2025 that only one engine has.
const skip = /\b(constructor|sort|toSorted|toLocale.*|localeCompare|now|random|wait|waitAsync|fromAsync|isLockFree|captureStackTrace|prepareStackTrace|sliceToImmutable|transferToImmutable|zip|zipKeyed|chunks|windows|sumPrecise|Iterator\.includes|Iterator\.join)$/
const globals = ['parseInt', 'parseFloat', 'isNaN', 'isFinite', 'encodeURI', 'encodeURIComponent', 'decodeURI', 'decodeURIComponent', 'escape', 'unescape']
for (const name in owners) {
  const G = globalThis[name], groups = [[G, name == 'globalThis' ? globals : Reflect.ownKeys(G), () => G]]
  if (owners[name]) groups.push([Object.getPrototypeOf(owners[name]().constructor === G || name == 'Iterator' ? Object(owners[name]()) : G.prototype), 0, owners[name]])
  if (owners[name]) groups[1][0] = name == 'Iterator' ? Iterator.prototype : G.prototype, groups[1][1] = Reflect.ownKeys(groups[1][0])
  for (const [holder, keys, receiver] of groups) {
    const list = keys.map(k => [String(k), k]).sort((a, b) => a[0] < b[0] ? -1 : a[0] > b[0]).map(e => e[1]).filter(k => typeof Object.getOwnPropertyDescriptor(holder, k)?.value == 'function' && !skip.test(name + '.' + String(k)))
    add(name + ' ' + list.map(String).sort().join())
    for (const key of list) for (let t = 0; t < 30; t++) {
      log.length = 0
      const r = receiver(), args = [arg('a'), arg('b'), arg('c')].slice(0, rnd(4))
      const v = view(attempt(() => { const v = holder[key].apply(r, args); return v && typeof v.next == 'function' && v != r ? [...v] : v }))
      add(name + '.' + String(key) + ' ' + v.replace(/ \([A-Z].*\)/, '') + ' ' + log.join() + ' ' + (receiver === owners[name] ? view(r) : ''))
    }
  }
  if (typeof G != 'function' || name == 'Symbol' || name == 'Function') continue
  for (let t = 0; t < 40; t++) {
    log.length = 0
    const args = [arg('a'), arg('b'), arg('c')].slice(0, name == 'Date' ? 1 + rnd(3) : rnd(4))
    add(name + ' new ' + view(attempt(() => new G(...args))) + ' ' + log.join())
    if (name != 'Date') add(name + ' call ' + view(attempt(() => G(...args))) + ' ' + log.join())
  }
}
done()
`

const wide = [...'ABCDEFGHIJKLMNOP'], all = f => wide.map(f).join(', ')
// Values that only exits need give up their register and stay on the stack.
// Each copy takes another exit first.
const homes = `const make = i => ({ ${all((n, j) => `${n}: { v: i + ${j}, n: '${n}' }`)} })
const link = z => ({ z, r: { z, t: { z, u: { z, w: { z } } } }, l: { z, l: { z, l: null } }, k: z, c: { z, d: { z } } })
const objects = [0, 1, 2].map(make), links = [1, 2, 3].map(link)
const deep = names => {
  const q = link(4), last = names.pop()
  let p = q
  for (const n of names) p = p[n]
  p[last] = { first: 1, ...p[last] }
  return q
}
` + ['link(1e7)', '{ ...link(4), k: 1e7 }', "deep(['r', 't', 'u', 'w'])", "deep(['r', 't', 'u'])", "deep(['r'])", "deep(['l', 'l'])", "deep(['c', 'd'])", "{ ...link(4), k: 'z' }", '{ ...link(4), c: { z: 0.5, d: { z: undefined } } }'].map(odd => `{
  function straight(o, q, x) {
    const ${all(n => `${n} = o.${n}`)}
    let s = ${wide.map(n => n + '.v').join(' + ')}, y = s & 7
    const r = q.r, t = r.t, u = t.u, w = u.w
    if (x > 0) { s += w.z + u.z + t.z; y = q.k + x | 0 } else s -= w.z + r.z
    s += u.w.z + t.u.z + r.t.z + y
    const e = q.l, f = e.l
    s += e.z + f.z + q.c.z + q.c.d.z
    if (s > 1e6 || s != s) return [s, y, ${all(n => n + '.n')}].join()
    return s + y
  }
  function looped(o, q, n) {
    let s = 0
    for (let i = 0; i < n; i++) {
      const ${all(n => `${n} = o.${n}`)}
      s += ${wide.map(n => n + '.v').join(' + ')}
      for (let e = q.l; e != null; e = e.l) s += e.z
      const r = q.r, t = r.t, u = t.u
      s += t.z + u.z + u.w.z + q.c.z + q.c.d.z
      if (s > 1e9 || s != s) return [i, ${all(n => n + '.n')}].join()
    }
    return s
  }
  function nested(o, list, n) {
    let s = 0
    for (let i = 0; i < n; i++) {
      const ${all(n => `${n} = o.${n}`)}
      s += ${wide.map(n => n + '.v').join(' + ')}
      for (let e = list; e != null; e = e.next) {
        if (e.v > 1e6) return [i, s, ${all(n => n + '.n')}].join()
        const ${all(n => `in${n} = e.o.${n}`)}
        s += ${wide.map((n, i) => `in${n}.v * in${wide[15 - i]}.v`).join(' + ')}
      }
    }
    return s
  }
  let sum = 0
  const list = (v, o) => ({ v: 1, o: objects[0], next: { v: 2, o: objects[1], next: { v, o, next: null } } })
  for (let i = 0; i < 2000; i++) sum += nested(objects[i % 3], list(3, objects[2]), 3)
  for (let i = 0; i < 9000; i++) sum += straight(objects[i % 3], links[i % 3], i % 5 - 2)
  for (let i = 0; i < 4; i++) sum += looped(objects[i & 1], links[i & 1], 3000)
  const q = ${odd}
  add([sum, nested(objects[1], list(1e7, objects[0]), 3), nested(objects[2], list(4, { ...objects[0], P: { n: 1, v: 'z' } }), 2)])
  for (const x of [1, -1, 0.5]) add([straight(objects[1], q, x), looped(objects[2], q, 200)])
}`).join('\n')

// Constructors add fields in a loop that also reads a missing key.
const adds = `
function Info(d, hit, shape) { this.hit = hit; this.count = shape ? 1 : 0; this.shape = shape; this.distance = d ? d : 0 }
function Ball(r) { this.r = r; this.name = 'ball' }
function closest(list, x, skip) {
  let best = { distance: 2000 }, hits = 0
  for (let i = 0; i < list.length; i++) {
    const ball = list[i]
    if (ball == skip.ball || ball.hidden) continue
    const d = ball.r - x - i, info = new Info(d, d > 0, ball)
    if (info.hit && info.distance >= 0 && info.distance < best.distance) { best = info; hits++ }
  }
  return [best, hits]
}
const list = [5, 9, 7, 30, 12].map(r => new Ball(r)), skip = {}
const show = ([b, n]) => [n, b.hit, b.count, b.distance, b.shape && b.shape.r, Object.keys(b)].join()
for (let i = 0; i < 9000; i++) { const b = closest(list, i % 37, skip); if (i % 500 == 0) add(show(b)) }
add([show(closest(list, -3, skip)), show(closest(list, NaN, skip)), show(closest(list, '4', skip))])
skip.ball = list[1]
add(show(closest(list, 2, skip)))
Ball.prototype.hidden = false
list[0].hidden = true
add([show(closest(list, 2, skip)), show(closest(list, 0.5, skip))])
Object.defineProperty(Info.prototype, 'count', { set(v) { this.seen = v }, get() { return 'get' }, configurable: true })
for (let i = 0; i < 50; i++) add(show(closest(list, i, skip)))
`

export default { jit, builtins, homes, adds }

export function checks() {
  // A copy of an inner loop variable keeps its value on the back edge.
  assert.equal(run(`
  function last(q, n) { let a = 0; for (let i = 0; i < n; i++) for (let j = 3; j > 0; j--) { q.x -= j; a = j | 0 } return a }
  let out = ''
  for (let i = 0; i < 6; i++) out += last({ x: 0 }, 400)
  print(out)
`), '111111')

  // A check inside a loop with break does not cover the code after it.
  assert.equal(run(`
class P { constructor() { this.z = 1 } m() { return this.z } }
function k(A, q, n) { let b = 1; for (let i = 0; i < n; i++) { for (let j = i & 3; j; j--) { if (q.a) break } for (let j = A.length; 0;); b *= q.m() } return b }
let out = ''; for (let v = 0; v < 9; v++) out += k([], new P, 400); print(out)
`), '111111111')

  // Hot iteration, generators and disposal run in machine code.
  assert.equal(run(`
  function hot(f) {
    let r
    for (let i = 0; i < 1000; i++) r = f(i)
    print(r)
  }
  function step(n, bad) {
    return { [Symbol.iterator]: () => ({ i: 0, next() {
      if (this.i === bad) throw 'next'
      return { done: this.i >= n, value: this.i++ }
    }, return() { closed++; return {} } }) }
  }
  let closed = 0
  hot(() => { const s = []; for (const v of [1, , 3.5, 'x', null]) s.push(v); return s.map(String).join() })
  hot(() => { const a = [1, 2], s = []; for (const v of a) { s.push(v); if (s.length < 5) a.push(v * 2) } return s.join() })
  hot(i => { let n = ''; for (const v of [[1, 2], 'ab', new Set([3]), new Uint8Array([4])][i % 4]) n += v; return n })
  hot(() => {
    closed = 0
    for (const v of step(5)) if (v === 2) break
    try { for (const v of step(5)) throw 1 } catch {}
    try { for (const v of step(5, 3)); } catch (e) { return closed + e }
  })
  hot(() => { closed = 0; const [a, , b = 7] = step(2), [c, ...d] = step(3); return [a, b, c, d, closed].join() })
  hot(i => { let a = i, b = 1; [a, b] = [b, a]; return a + '-' + b })
  function* g(n) { let s = 0.5; try { for (let i = 0; i < n; i++) s += (yield i) ?? i; return s } finally { yield 'f' } }
  function* h() { yield* g(3); const f = []; for (let i of [1, 2]) { yield i; f.push(() => i) } yield f.map(x => x()).join('') }
  hot(() => [...h()].join())
  hot(() => { const x = g(9); x.next(); return [x.next(4).value, x.return(5).value, x.next().value].join() })
  const live = Array.from({ length: 200 }, (_, i) => { const x = g(60); for (let j = 0; j < i % 50; j++) x.next(); return x })
  for (let i = 0; i < 3e5; i++) live.junk = [i, [i]]
  print(live.every(x => { let r; do r = x.next(); while (r.value !== 'f'); return x.next().value === 1770.5 }))
  hot(() => { const l = []; { using a = { [Symbol.dispose]() { l.push(1) } }; for (const v of [2, 3]) l.push(v) } return l.join('') })
  // Only the interpreter reaches this finally with a return value.
  async function late(i) { try { await Promise.reject(i) } catch (e) { return e + 1 } finally { await 0 } }
  async function* items(n) { try { for (let i = 0; i < n; i++) yield i } finally { closed++ } }
  ;(async () => {
    let s = 0
    closed = 0
    for (let i = 0; i < 300; i++) {
      s += await late(i)
      for await (const v of items(4)) if (v > 2) break; else s += v
      for await (const v of [1, Promise.resolve(2)]) s += v
    }
    print(s, closed)
  })()
`), `1,undefined,3.5,x,null
1,2,2,4,4,8
4
2next
0,7,0,1,2,0
1-999
0,1,2,f,1,2,12
1,f,5
true
231
46950 300`)

  // Squares convert their operand once and reject a BigInt.
  assert.equal(run(`
  let n = 0
  const f = x => x ** 2
  print([3, '4', -1.5, null, undefined, { valueOf() { n++; return 5 } }].map(f).join(), n, Object.is(f(-0), 0))
  for (const x of [2n, { valueOf: () => 2n }, Symbol()]) try { f(x) } catch (e) { print(e.name) }
`), '9,16,2.25,0,NaN,25 1 true\nTypeError\nTypeError\nTypeError')

  // Compiled loops can use any of the global slots.
  {
    let source = ''
    for (let i = 0; i < 70000; i++) source += `var g${i}=${i % 7};`
    assert.equal(run(source + `
    function add(n) { for (var i = 0; i < n; i++) g69999 = (g69999 + g65535 * i) | 0; return g69999 }
    function read(n) { let s = 0; for (let i = 0; i < n; i++) s += g69998 + g4462; return s }
    function field(n) { let s = 0; for (let i = 0; i < n; i++) { s += g69997.x; g69997.x = i & 3 } return s }
    g69999 = 1; g69997 = { x: 1 }
    for (let i = 0; i < 3; i++) console.log(add(20000), read(20000), field(20000))
    g69998 = 'a'
    console.log(read(2))
  `), `199990001 160000 29998
399980001 160000 30000
599970001 160000 30000
0a3a3`)
  }

  // A constructor can end with a call to a function that returns no object.
  assert.equal(run(`
  function g(x) { 'use strict'; return x }
  function F(x) { 'use strict'; this.x = 1; return g(x) }
  const G = (() => { 'use strict'; return function (...x) { return g(...x) } })()
  function H(x) { 'use strict'; return g.call(null, x) }
  const L = (0, eval)('(function () { "use strict"; this.x = 2; return g(1) })')
  const all = make => { let n = 0; for (let i = 0; i < 5000; i++) if (typeof make(i) == 'object') n++; return n }
  print(all(i => new F(i)), all(i => new G(i, 1)), all(i => new H(i)), all(() => new L), new F(3).x, new L().x, new F({ x: 5 }).x)
`), '5000 5000 5000 5000 1 2 5')

  // Functions of eval code wait for their first call once the heap is large.
  assert.equal(run(String.raw`
  var out, big = [], x = 1
  let y = 2
  const sources = [
    'var f = function (a) { try { return a.b.c } catch (e) { return e.name + a } }; f(1) + f.length + f',
    'function f(n) { return n ? f(n - 1) + 1 : 0 } var h = f; f = () => 100; h(5)',
    'var f = function (n) { function g(k) { return k < 2 ? 1 : k * g(k - 1) } return g(n) }; f(5) + f(6)',
    'var f = function () { arguments[0] = 7; return arguments.length + arguments[0] }; f(1, 2)',
    'var f = function (a, ...b) { "use strict"; return [this === undefined, b.map(c => c + a)].join() }; f(1, 2, 3)',
    'with ({ x: 3 }) var f = function () { return (function () { return x })() }; f()',
    'var f = function () { return class A { #p = 4; get() { return this.#p } static s = 5 } }; new (f())().get() + f().s',
    'var f = function () { return (s => s)\x60a\x60 }; f() === f()',
    'var f = function (a) { this.a = a; this.g = () => this.a }; new f(8).g()',
    'var f = function () { for (var i = 0; i < 9; i++) { if (i == 4) break; x++ } y++; return i }; f() + typeof x',
    'var f = function () { l: for (;;) break m }',
    'var f = function () { "use strict"; delete x }',
    '(function (z) { return function () { try { return z } catch (e) {} } })(9)()',
    '(function () { eval("var z = 6"); return function () { try { return z } catch (e) { return 0 } } })()()'
  ]
  function all() {
    out = []
    for (const s of sources) for (let i = 0; i < 2; i++) try { out.push(String((0, eval)(s))) } catch (e) { out.push(e.name) }
    return out.join('|')
  }
  const before = all()
  for (let i = 0; i < 20; i++) big.push(new Array(1e6).fill(i))
  print(all() === before, all() === before, big[19][5], out.length, out.slice(20, 24).join())
`), 'true true 19 28 SyntaxError,SyntaxError,SyntaxError,SyntaxError')

  // New globals keep compiled code. Changed, deleted and shadowing ones do not.
  assert.equal(run(`
  var E=eval,o=Object.create(globalThis),p=Object.create(o),out=[];
  Object.prototype.late=1; Array.prototype.q0=0;
  function m(x){return Math.abs(x)+parseInt('3')}
  function l(){return late}
  function c(q){return q.deep}
  function n(q){return q.late}
  Object.prototype.deep=5;
  function all(){var a=0;for(var i=0;i<4000;i++)a+=m(-i)+l()+c(p)+n(p);return a}
  out.push(all(),all());
  for(var i=0;i<50;i++)E('var fresh'+i+'='+i);
  out.push(all()); E('var deep=7'); out.push(all()); globalThis.late=9; out.push(all());
  delete globalThis.late; out.push(all());
  globalThis.parseInt=function(){return 10}; out.push(all());
  Object.defineProperty(globalThis,'Math',{get(){return{abs(){return 2}}},configurable:true}); out.push(all());
  delete globalThis.Math; try{all()}catch(e){out.push(e.name)}
  E('var Math={abs(){return 1}}'); out.push(all());
  o.deep=8; out.push(all());
  print(out.join())
`), '8038000,8038000,8038000,8046000,8110000,8046000,8074000,84000,ReferenceError,80000,84000')

  // A fresh object stays reachable through one that already holds it.
  assert.equal(run(`
  const f = [
    () => { const a = { next: null }, b = { link: a }; a.next = 7; return b.link.next },
    () => { const a = { next: null }, b = { link: a }; a.next = 7; return b },
    () => { const a = { next: null }, b = { link: a }; a.next = b; return b },
    () => { const a = { next: 1, k: 2 }, b = { link: a }, c = { up: b }; b.link = null; a.next = c; b.link = a; a.k = 3; return c },
    n => { let s; for (let i = 0; i < n; i++) { const a = { id: i, next: null }, b = { link: a }; a.next = b; if ((i & 15) === 5) s = b } return s }
  ];
  let bad = 0;
  for (let i = 0; i < 3000; i++) {
    const [v, b, c, d] = f.slice(0, 4).map(g => g()), e = i % 30 ? c : f[4](60);
    if (v !== 7 || b.link.next !== 7 || c.link.next !== c || d.up.link.next !== d || d.up.link.k !== 3 || e.link.next !== e) bad++;
  }
  print(bad)
`), '0')

  // A computed key keeps a boolean.
  assert.equal(run(`
  function key(a) { return Object.keys({ [a > 5]: 1, [delete a]: 2 }).join() }
  function field(a) { class C { static [a > 5] = 1 } return Object.keys(C)[0] }
  function pattern(o, a) { const { [a > 5]: x, ...rest } = o; return x + Object.keys(rest).join() }
  function update(o, a) { o[a > 5] += 1; return o.false }
  const seen = new Set;
  for (let i = 0; i < 3000; i++) seen.add([key(1), field(1), pattern({ false: 1, true: 2 }, 1), update({ false: 1 }, 1)].join(' '));
  print([...seen].join('|'))
`), 'false false 1true 2')

  // Context slots beyond the reach of one load or store.
  assert.equal(run(`
  const names = Array.from({ length: 4200 }, (x, i) => 'a' + i).join();
  const f = new Function('v', 'let ' + names + '; a4100 = v; a5 = 1; const g = () => a4100 + a5, all = () => [' + names + ']; return g() + a4100');
  let bad = 0;
  for (let i = 0; i < 1500; i++) if (f(i) !== 2 * i + 1) bad++;
  print(bad)
`), '0')
}
