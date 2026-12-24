const closures = String.raw`
// Closures that escape from random nestings of blocks, loops, functions and arrows.
let names = 0
function sum(vars) { let s = '0'; for (let n = rnd(4); n--;) if (vars.length) s += ' + ' + pick(vars); return s }
function body(d, vars) { let s = ''; for (let n = 1 + rnd(3); n--;) s += scope(d, vars); return s }
function scope(d, vars) {
  const v = 'v' + names++, n = rnd(50), inner = vars.concat(v)
  switch (d > 0 ? rnd(26) : rnd(4)) {
    case 0: case 1: return 'out.push(() => ' + sum(vars) + ');'
    case 2: return vars.length ? 'out.push(() => ++' + pick(vars) + ');' : ''
    case 3: return vars.length ? pick(vars) + ' += ' + n + ';' : ''
    case 4: return '{ let ' + v + ' = ' + n + ';' + body(d - 1, inner) + '}'
    case 5: return 'for (let ' + v + ' = 0; ' + v + ' < 2; ' + v + '++) {' + body(d - 1, inner) + '}'
    case 6: return 'for (const ' + v + ' of [' + n + ', ' + sum(vars) + ']) {' + body(d - 1, inner) + '}'
    case 7: return 'for (var ' + v + ' in { a' + n + ': 1, b: 2 }) {' + body(d - 1, inner) + '}'
    case 8: return '(function (' + v + ') {' + body(d - 1, inner) + '})(' + n + ');'
    case 9: return '(' + v + ' => {' + body(d - 1, inner) + '})(' + n + ');'
    case 10: return 'out.push((' + v + ' => () => ' + sum(inner) + ')(' + n + '));'
    case 11: return 'out.push((' + v + ' => w => () => w + ' + sum(inner) + ')(' + n + ')(' + sum(vars) + '));'
    case 12: return 'try { throw ' + n + ' } catch (' + v + ') {' + body(d - 1, inner) + '} finally {' + body(d - 1, vars) + '}'
    case 13: return 'switch (' + n + ') { case ' + n + ': let ' + v + ' = ' + n + ';' + body(d - 1, inner) + '}'
    case 14: return 'out.push(...[1, 2].map(' + v + ' => () => ' + sum(inner) + '));'
    case 15: return '{ const ' + v + ' = () => ' + sum(vars) + '; out.push(() => ' + v + '() + 1);' + body(d - 1, inner) + '}'
    case 16: return 'if (' + n + ' & 1) { var ' + v + ' = ' + n + ' } else { var ' + v + ' = -' + n + ' }' + body(d - 1, inner)
    case 17: return '{ function ' + v + '() { return ' + sum(vars) + ' } out.push(' + v + ');' + body(d - 1, inner) + '}'
    case 18: return 'out.push(...(function* (' + v + ') { yield () => ' + sum(inner) + '; ' + v + '++; yield () => ' + sum(inner) + ' })(' + n + '));'
    case 19: return '((' + v + ', g = () => ' + v + ') => { ' + v + '++; out.push(g, () => ' + v + ');' + body(d - 1, inner) + '})(' + n + ');'
    case 20: return 'out.push(eval("() => ' + sum(vars) + '"));'
    case 21: return 'for (let ' + v + ' = 0; ' + v + ' < 4; ' + v + '++) { out.push(() => ' + v + '); if (' + v + ' == 1) continue; ' + v + '++;' + body(d - 1, inner) + '}'
    case 22: return '{ class ' + v + ' { static p = ' + sum(vars) + '; f = () => ' + sum(vars) + ' + ' + v + '.p } out.push(new ' + v + '().f);' + body(d - 1, vars) + '}'
    case 23: return 'out.push(() => arguments.length + ' + sum(vars) + ', () => typeof arguments);'
    case 24: return 'for (var ' + v + ' = 0; ' + v + ' < 2; ' + v + '++) out.push(class D { static p = ' + v + '; static f() { return D.p } }.f);'
    default: return 'out.push(async () => { await 1; return ' + sum(vars) + ' }, { get g() { return ' + sum(vars) + ' } }.g);'
  }
}
const pending = []
for (let n = 0; n < 1500; n++) {
  const source = body(4, ['a']), out = []
  add(attempt(() => Function('a', 'out', n % 4 ? source : '"use strict";' + source)(n, out)))
  for (let k = 0; k < 2; k++) for (const f of out) {
    const v = attempt(() => typeof f == 'function' ? f() : f)
    v instanceof Promise ? pending.push(v) : add(v)
  }
}
for (const s of [
  'for (var i = 0; i < 2; i++) { let c = i; out.push(() => c) }',
  'var i = 0; while (i < 2) { const c = i++; out.push(() => c) }',
  'var i = 0; do { function h() { return c } let c = i; out.push(h) } while (++i < 2)',
  'for (var k in { a: 1, b: 2 }) { let c = k; out.push(() => c) }',
  'for (var i = 0; i < 2; i++) { class C { static p = i } out.push(() => C.p) }',
  'for (var i = 0; i < 2; i++) switch (1) { case 1: let c = i; out.push(() => c) }',
  'for (var i = 0; i < 2; i++) try { throw i } catch (e) { out.push(() => e) }',
  'for (var i = 0; i < 2; i++) try { throw i } catch (e) { var e = 7; out.push(() => e) }',
  'for (var i = 0; i < 2; i++) { let c = i; out.push({ f() { return c } }.f) }',
  'l: for (var j = 0; j < 2; j++) for (var i = 0; i < 3; i++) { let c = i + j * 10; out.push(() => c); if (i == 1) continue l }',
  'var r = (function () { for (var i = 0; i < 3; i++) { let c = i; try { out.push(() => c); if (i == 1) return 7 } finally { out.push(() => 9) } } })(); out.push(() => r)',
  'function* g() { for (var i = 0; i < 2; i++) { let c = i; yield () => c } } for (var f of g()) out.push(f)',
  'var i = 0; while (out.push((class D { static f() { return D.n } static n = i }).f), ++i < 3);',
  'var f; { f = (a => () => a)(10) } out.push(f)',
  '(function () { { let c = 1; out.push(() => arguments[0] + c, () => typeof arguments) } })(100)'
]) add(Function('var out = []; ' + s + '; return out.map(f => f()).join()')())
Promise.all(pending).then(all => { add(all.join()); done() })
`

const limits = String.raw`
// Sizes above some engine limits. The answer is the right value, a RangeError or a SyntaxError.
const probe = (f, want) => { try { return f() === want } catch (e) { return e instanceof RangeError || e instanceof SyntaxError } }
const list = (n, f) => Array.from({ length: n }, (v, i) => f(i))
function count() { return arguments.length }
function Count() { this.n = arguments.length }
const ring = {}, text = Array.from({ length: 200000 }, (v, i) => 'abcdefghij \n'[i * 7 % 12]).join('')
ring.x = ring
for (const n of [300, 5000, 70000]) {
  const a = list(n, i => i)
  add([() => probe(() => count(...a), n), () => probe(() => Math.max(...a), n - 1), () => probe(() => [].push(...a), n),
    () => probe(() => String.fromCharCode(...a).length, n), () => probe(() => count.bind(null, ...a)(), n), () => probe(() => count.bind(null, 1).apply(null, a), n + 1),
    () => probe(() => Reflect.construct(Array, a).length, n), () => probe(() => new Count(...a).n, n), () => probe(() => Function('f', 'return f(' + a + ')')(count), n),
    () => probe(() => Function('f', 'return f(...[' + a + '])')(count), n), () => probe(() => Function(...list(n, i => 'p' + i), 'return p' + (n - 1)).apply(null, a), n - 1),
    () => probe(() => Function(list(n, i => 'var v' + i + ' = 1').join(';') + '; return v' + (n - 1))(), 1),
    () => probe(() => Function(list(n, i => 'let v' + i + ' = 1').join(';') + '; return () => v' + (n - 1))()(), 1),
    () => probe(() => Function(list(n, i => 'function f' + i + '() { return ' + i + ' }').join(';') + '; return f' + (n - 1) + '()')(), n - 1),
    () => probe(() => Function('class C {' + list(n, i => 'm' + i + '() {}').join('') + '} return Object.getOwnPropertyNames(C.prototype).length')(), n + 1),
    () => probe(() => Function('x', 'return x' + '.x'.repeat(n))(ring), ring), () => probe(() => /^(?:[a-j]+\s*)+$/.test(text.slice(0, n * 2)), true),
    () => probe(() => /a(?!.*a)/s.exec(text.slice(0, n * 2)).index, text.slice(0, n * 2).lastIndexOf('a')),
    () => probe(() => (0, eval)(list(n, i => 'var g' + i + ' = ' + i).join(';') + '; g' + (n - 1)), n - 1)].map(f => f()).join())
}
done()
`

const calls = String.raw`
// A cached setter can keep its receiver and arguments after returning.
function Receiver() { this.n = 7 }
let saved
Object.defineProperty(Receiver.prototype, 'value', {
  set(v, missing) {
    if (v < 0) throw this.n
    saved = () => [this.n, v, missing, arguments.length, arguments[0]].join()
  }
})
const receiver = new Receiver()
for (let i = 0; i < 500; i++) {
  receiver.value = i
  const read = saved
  try { receiver.value = -1 } catch (e) { add(e) }
  add(read())
}
function count() { return arguments.length }
function last(...rest) { return rest.length + ':' + rest[rest.length - 1] }
for (const n of [0, 1, 7, 8, 9, 31, 32, 33, 127, 128, 129, 250, 1000, 2000]) {
  const a = Array.from({ length: n }, (v, i) => i)
  add([count(...a), count.apply(null, a), Reflect.apply(last, null, a), last(-1, ...a, ...a), Math.max(...a), Math.min.apply(null, a),
    String.fromCharCode.apply(null, a).length, Reflect.construct(Array, a).length, new Array(...a).length, count.bind(null, ...a)(...a),
    [].concat(...a.map(x => [x])).length, new (class { constructor() { this.n = arguments.length } })(...a).n,
    count.call(...a), [0].push(...a), new Set(a).size, Array.of(...a).length, a.concat.apply([], a).length].join())
  if (!n) continue
  const names = a.map(i => 'p' + i)
  add(Function(...names, 'return p' + (n - 1) + ' + arguments.length + ' + names.slice(0, 50).join('+'))(...a))
  add(Function('return function (' + names.join() + ') { return () => p0 + p' + (n - 1) + ' }')()(...a)())
  add(Function('return (' + names.map(p => p + ' = ' + n).join() + ') => [' + names.slice(-3).join() + '].join()')()(1, undefined))
  add(Function('count', 'return count(' + a.slice(0, 250) + ') + count(...[' + a + '], ' + a.slice(-250) + ')')(count))
  add(Function('{' + names.join() + '}', '[' + names.join().replace(/p/g, 'q') + ']', 'return p0 + q' + (n - 1))(Object.fromEntries(names.map(p => [p, 1])), a))
}
// Arguments objects in hot functions.
function alias(a, b) { arguments[0] = b; b = 7; return a + arguments[1] + arguments.length }
function strict(a, b) { 'use strict'; arguments[0] = b; b = 7; return a + arguments[1] + arguments.length }
function leak(a) { const args = arguments; a = 9; return () => args[0] + args.length }
function defaults(a, b = a + 1, c = () => a + b, ...d) { a = 5; return c() + d.length + arguments.length }
function rec(n) { return n ? 1 + rec.apply(null, [n - 1]) : 0 }
function mutual(n) { return n ? other(n - 1) + 1 : 0 }
function other(n) { return n ? mutual(n - 1) + 1 : 0 }
for (const n of [4000, 5000, 60000]) {
  const a = Array.from({ length: n }, (v, i) => i)
  add([count(...a), last(...a), Math.max(...a), [0].push(...a), String.fromCharCode(...a).length, new Array(...a).length, count.bind(null, ...a)(1),
    new (class { constructor() { this.n = arguments.length } })(...a).n, Function('f', 'return f(' + a + ')')(count), count.apply(null, a), Reflect.apply(last, null, a), Math.min.apply(null, a), String.fromCharCode.apply(null, a).length,
    Reflect.construct(Array, a).length, count.bind(null, 1).apply(null, a), a.concat.apply([], a).length].join())
}
for (let i = 0; i < 3000; i++) add([alias(i, 2), alias(i), strict(i, 2), leak(i)(), defaults(i), defaults(i, undefined, undefined, 1, 2),
  rec(i % 200), mutual(i % 3000), count.call.call.call(count, 1, 2, 3), count.bind(1, 2).bind(3, 4)(5)].join())
function Point(x, y) { if (!new.target) return new Point(x, y); this.x = x; this.y = y }
Point.prototype.norm = function () { return this.x * this.x + this.y * this.y }
let total = 0
for (let i = 0; i < 100000; i++) total += (i & 1 ? Point(i, 1) : new Point(1, i)).norm() + Reflect.construct(Point, [i, i], Object).x
add(total)
done()
`

const overflow = String.raw`
// Stack overflow inside built-ins must be a RangeError that leaves the engine usable.
const out = []
const test = (name, f) => { try { f(); out.push(name + ' no error') } catch (e) { out.push(name + ' ' + (e instanceof RangeError)) } }
// Engines may run these without recursion.
const loose = (name, f) => { try { f() } catch (e) { e instanceof RangeError || out.push(name + ' ' + e) } }
function deep(n) { return n ? 1 + deep(n - 1) : 0 }
const tag = Function('f', 'f\x60\x60')
for (let round = 0; round < 3; round++) {
  out.push(deep(5000))
  test('call', function f() { f() })
  test('method', () => { const o = { m() { return o.m() + 1 } }; o.m() })
  test('getter', () => { const o = { get x() { return this.x } }; o.x })
  test('setter', () => { const o = { set x(v) { this.x = v } }; o.x = 1 })
  test('toString', () => { const o = { toString() { return '' + o } }; '' + o })
  test('valueOf', () => { const o = { valueOf() { return +o } }; o * 2 })
  test('toPrimitive', () => { const o = { [Symbol.toPrimitive]() { return o + '' } }; o + '' })
  test('sort', function f() { [2, 1].sort(f) })
  test('map', function f() { [1].map(f) })
  test('forEach', function f() { new Set([1]).forEach(f) })
  test('reduce', function f() { [1, 2].reduce(f) })
  test('from', function f() { Array.from([1], f) })
  test('replace', function f() { 'a'.replace(/a/, f) })
  test('replace string', function f() { 'a'.replace('a', f) })
  test('toJSON', () => { const o = { toJSON() { return JSON.stringify(o) } }; JSON.stringify(o) })
  test('reviver', function f() { JSON.parse('[1]', f) })
  test('proxy', () => { const p = new Proxy({}, { get(t, k, r) { return r[k] } }); p.x })
  test('proxy has', () => { const p = new Proxy({}, { has(t, k) { return k in p } }); 'x' in p })
  test('apply', function f() { f.apply(null, []) })
  test('call call', function f() { f.call() })
  test('reflect', function f() { Reflect.apply(f, null, []) })
  test('construct', function f() { Reflect.construct(f, []) })
  test('new', () => { class A { constructor() { new A } } new A })
  test('super', () => { class A { constructor() { new B } } class B extends A { constructor() { super() } } new B })
  test('field', () => { class A { x = new A } new A })
  test('eval', function f() { eval('f()') })
  test('Function', function f() { Function('f', 'f()')(f) })
  test('template', function f() { tag(f) })
  test('iterator', () => { const o = { [Symbol.iterator]() { return [...o] } }; [...o] })
  test('hasInstance', () => { const o = { [Symbol.hasInstance]() { return 1 instanceof o } }; 1 instanceof o })
  test('generator', () => { function* g() { yield* g() } [...g()] })
  test('destructure', function f() { const [a] = { [Symbol.iterator]: f } })
  test('bound', function f() { f.bind()() })
  test('exec', () => { const r = /a/; r.exec = () => r.test('a'); r.test('a') })
  test('species', () => { class A extends Array { static get [Symbol.species]() { return function () { return new A(1).map(x => x) } } } new A(1).map(x => x) })
  test('closure', () => { let n = 0; const f = () => { n++; f() }; f() })
  loose('proxy chain', () => { let p = {}; for (let i = 0; i < 100000; i++) p = new Proxy(p, {}); p.x })
  loose('bind chain', () => { let f = () => 1; for (let i = 0; i < 100000; i++) f = f.bind(null); f() })
  loose('nested join', () => { let a = []; for (let i = 0; i < 100000; i++) a = [a]; a.join() })
  loose('nested stringify', () => { let a = []; for (let i = 0; i < 30000; i++) a = [a]; JSON.stringify(a) })
  loose('nested parse', () => JSON.parse('['.repeat(100000) + ']'.repeat(100000)))
  loose('nested flat', () => { let a = []; for (let i = 0; i < 100000; i++) a = [a]; a.flat(Infinity) })
  loose('nested source', () => Function('return ' + '('.repeat(20000) + '1' + ')'.repeat(20000)))
  loose('nested calls', () => Function('f', 'return ' + 'f('.repeat(20000) + '1' + ')'.repeat(20000))(x => x))
  loose('long sum', () => Function('return 1' + '+1'.repeat(100000))())
  loose('nested regexp', () => new RegExp('(?:'.repeat(50000) + 'a' + ')'.repeat(50000)).test('a'))
  loose('long regexp', () => /^(?:a|b)*$/.test('ab'.repeat(500000)))
  loose('prototypes', () => { let o = {}; for (let i = 0; i < 100000; i++) o = Object.create(o); o.x; for (const k in o); })
  loose('rope', () => { let s = ''; for (let i = 0; i < 20000; i++) s = 'a' + s + 'b'; s.charCodeAt(5) })
  loose('error cause', () => { let e = new Error; for (let i = 0; i < 100000; i++) e = new Error('x', { cause: e }); String(e) })
  loose('promise chain', () => { let p = Promise.resolve(); for (let i = 0; i < 100000; i++) p = p.then(() => {}) })
}
async function a() { await a() }
a().catch(e => { out.push('async ' + (e instanceof RangeError)); console.log(out.join('\n'), deep(100)) })
`

const properties = String.raw`
// Own properties of a fresh function appear on their first use.
// V8 leaves the prototype writable when it freezes a sealed function.
const make = [() => function a(x, y = 1) {}, () => (a, b) => a, () => ({ m(q) {} }).m, () => function* g() {}, () => async function h(z) {},
  () => async function* () {}, () => class K { constructor(a) {} static s = 1 }, () => ({ ['k' + 1]: () => 1 }).k1, () => function (a, b, c) {}.bind(1, 2),
  () => (() => 1).bind().bind(), () => Object.getOwnPropertyDescriptor({ get z() { return 1 } }, 'z').get, () => async () => {}]
const show = f => Reflect.ownKeys(f).filter(k => k != 'arguments' && k != 'caller').map(k => {
  const d = Object.getOwnPropertyDescriptor(f, k)
  return k + ':' + (typeof d.value == 'object' ? 'o' : k == 'name' || k == 'length' ? d.value : '') + (d.writable && k != 'prototype' ? 'w' : '') + (d.enumerable ? 'e' : '') + (d.configurable ? 'c' : '')
}).sort().join()
let late
const step = [
  f => { f.x = 1 }, f => { delete f.name }, f => { delete f.length }, f => { try { f.name = 'no' } catch {} }, f => { if (!late) f.prototype = 5 }, f => f.name, f => f.length,
  f => { try { Object.defineProperty(f, 'name', { value: 'new', enumerable: true }) } catch (e) { return e.name } }, f => { Object.seal(f) }, f => { late ||= Object.isSealed(f); Object.freeze(f) },
  f => { Object.preventExtensions(f) }, f => { for (let i = 0; i < 40; i++) try { f['p' + i] = i } catch {} }, f => typeof f.prototype,
  f => { try { Object.setPrototypeOf(f, { name: 'up', length: 9, prototype: 3 }) } catch {} }, f => Object.keys(f).join(), f => 'name' in f, f => f['len' + 'gth'],
  f => Object.hasOwn(f, 'prototype'), f => { const o = Object.create(f); return [o.name, o.length, typeof o.prototype].join() }, f => { let s = ''; for (const k in f) s += k; return s },
  f => typeof f.call, f => { const p = f.prototype; return p && typeof p == 'object' ? p.constructor === f : '' }, f => { try { return typeof Reflect.construct(Object, [], f) } catch (e) { return e.name } }]
for (let n = 0; n < 6000; n++) {
  const f = make[n % make.length]()
  let s = ''
  late = false
  for (let i = 1 + rnd(4); i--;) s += pick(step)(f) + ';'
  add(s + show(f))
}
// Hot sites see many functions, some of them with created properties.
const call = f => f.call(null, 2), named = f => f.name, inst = F => new F
let sum = 0, bad = 0
for (let i = 0; i < 20000; i++) {
  const f = x => x + i, g = function own(x) { this.v = i }
  if (i % 3 == 0) named(f)
  sum += call(f)
  if (named(g) != 'own' || named(f) != 'f') bad++
  const o = inst(g)
  if (o.v != i || o.constructor !== g || !(o instanceof g) || (function () { return i }).call() != i) bad++
}
add(sum + ' ' + bad)
// Functions share a warm inherited read until one of them, or its prototype, changes.
const fresh = [() => function (a) { return this }, () => (a, b) => a, () => class { static m() {} }, () => ({ m() {} }).m, () => function* () {}, () => async () => {}]
const reads = [f => f.call, f => f.apply, f => f.bind, f => f.name, f => f.length, f => f.prototype, f => f.toString, f => f.extra]
const kind = v => typeof v == 'function' ? v === Function.prototype.call ? 'call' : v === Function.prototype.apply ? 'apply' : v === Function.prototype.bind ? 'bind' : v === Function.prototype.toString ? 'text' : 'own ' + v() : typeof v == 'object' ? 'object' : String(v)
const change = [
  f => { f.call = () => 'c' }, f => { f.apply = () => 'a' }, f => { f.extra = 1 }, f => { delete f.name }, f => { delete f.length }, f => { delete f.name; delete f.length },
  f => { Object.defineProperty(f, 'name', { value: 'named', configurable: true }) }, f => { Object.defineProperty(f, 'name', { get() { return 'got' }, configurable: true }) },
  f => { Object.defineProperty(f, 'length', { value: 77 }) }, f => { Object.setPrototypeOf(f, { call: () => 'up', name: 'up', length: 'l', extra: 'x' }) }, f => { Object.setPrototypeOf(f, null) },
  f => { f.prototype = 5 }, f => { f.call = 1; delete f.call }, f => { f.name; f.prototype }, f => { delete f.name; Object.defineProperty(f, 'name', { value: 're' }) }]
const root = [
  () => { Function.prototype.extra = 'root' }, () => { delete Function.prototype.extra }, () => { Function.prototype.prototype = 'proto' }, () => { delete Function.prototype.prototype },
  () => { Object.prototype.extra = 'top' }, () => { delete Object.prototype.extra }]
for (let n = 0; n < 40; n++) for (const read of reads) {
  const site = Function('read', 'return f => ' + String(read).slice(5))()
  const warm = pick(fresh), others = rnd(2)
  let last, s = ''
  for (let i = 0; i < 1500; i++) {
    const f = others ? fresh[i % fresh.length]() : warm()
    if (i % 97 == 96) pick(change)(f)
    if (i % 400 == 399) pick(root)()
    const v = kind(site(f))
    if (v != last) s += i + v + ';', last = v
  }
  add(s)
  delete Function.prototype.extra; delete Function.prototype.prototype; delete Object.prototype.extra
}
// Constructors start with room for the fields that they assign. Instances
// can stop early, repeat a field or grow later.
for (const count of [1, 2, 3, 4, 5, 8, 9, 10, 16, 17, 25, 32, 33, 40, 63, 64, 65, 80, 200]) for (const form of [0, 1, 2, 3]) {
  let body = ''
  for (let i = 0; i < count; i++) body += form == 1 && i == count >> 1 ? 'if (v % 3 == 0) return; ' : form == 2 && i % 4 == 3 ? 'this.f' + (i >> 1) + ' = -v; ' : form == 3 && i % 5 == 1 ? 'let l' + i + ' = v; this.f' + i + ' = l' + i + '; ' : 'this.f' + i + ' = v + ' + i + '; '
  const F = Function('v', body), G = Function('v', body), read = Function('o', 'return o.f0 + "," + o.f' + (count - 1) + ' + o.late + o.shared')
  F.prototype.shared = 's'
  let hash = 0, s = ''
  for (let i = 0; i < 300; i++) {
    const o = i % 7 ? new F(i) : new G(i)
    if (i % 5 == 0) o.late = i
    if (i % 11 == 0) for (let k = 0; k < 12; k++) o['g' + k] = k
    if (i % 13 == 0) delete o.f0
    for (const k in o) hash = (hash * 31 + k.length + (+o[k] || 0)) | 0
    s = read(o)
    for (let k = 0; k < s.length; k++) hash = (hash * 31 + s.charCodeAt(k)) | 0
  }
  add(count + ' ' + form + ' ' + hash + ' ' + Object.keys(new F(4)).length)
}
done()
`

const args = String.raw`
// Read, change, forward and leak arguments objects of every length.
const show = a => JSON.stringify([a.length, Object.keys(a), [...a], Object.getOwnPropertyNames(a), String(a)])
function sloppy(a, b) {
  a = 9
  const r = arguments
  r[1] = 'w', add([a, b, r[0], r[1], r.length, r[7], r['0'], r[-1], r[1.5], r[-0], r[NaN]].join())
  return r
}
function strict(a, b) { 'use strict'; a = 9, arguments[1] = 'w', add([a, b, arguments[0], arguments[1]].join()); return arguments }
function rest(a, b = 2) { a = 9; return arguments }
const many = Array.from({ length: 30 }, (_, i) => i * 3)
for (let k = 0; k < 300; k++) for (const f of [sloppy, strict, rest]) {
  const r = f(...many.slice(0, [0, 1, 2, 3, 9, 10, 11, 30][k % 8]))
  if (k % 3 == 0) add(show(r))
  if (k % 5 == 0) delete r[1], add(show(r))
  if (k % 7 == 0) r.length = 1, add(show(r) + [].slice.call(r))
  if (k % 11 == 0) Object.freeze(r), add(Object.isFrozen(r) + show(r))
  if (k % 4 == 0) r.x = 1, r[40] = 2, add(Object.keys(r).join() + Math.max.apply(null, r))
  add(typeof Object.getOwnPropertyDescriptor(r, 'callee').get)
  const c = Object.create(r)
  add([c.length, c[0], c[12], '10' in r, '11' in c, r.hasOwnProperty(2)].join())
}
function sum() {
  let s = ''
  for (let i = -1; i < arguments.length + 2; i++) s += arguments[i]
  return s + arguments['length'] + arguments['1'] + arguments.length
}
const forward = [
  function () { return sum.apply(this, arguments) }, function (a, b) { a = 'A'; return sum.apply(null, arguments) },
  function (a) { arguments.length = 1; return sum.apply(null, arguments) }, function () { delete arguments[0]; return sum.apply(null, arguments) },
  function (a, b) { b = 'B'; return Reflect.apply(sum, null, arguments) + sum(...arguments) }
]
for (let k = 0; k < 200; k++) for (const f of forward) add(f(...many.slice(0, k % 13)))
// A getter leaks the object that a computed read creates.
let leaked
Object.defineProperty(Object.prototype, 'grab', { get() { return leaked = this }, configurable: true })
function named(a, b) { a = 5; return arguments['grab'] }
function computed(a) { return arguments[a] }
const old = []
for (let i = 0; i < 50; i++) named(i, 2), old.push(leaked), computed('grab', i), old.push(leaked), sum(1, 2, 3)
add(old.map(show).join()), delete Object.prototype.grab
function* gen(a) { a = 3; yield arguments; yield arguments[0] }
add([...gen(1, 2)].map(x => typeof x == 'object' ? show(x) : x).join())
for (let i = 0; i < 100; i++) {
  const [get, set, store, r] = (function (a) { return [() => arguments[0] + a, v => { a = v }, v => { arguments[0] = v }, arguments] })(i)
  set(i * 2), add(get() + r[0]), store(7), add(get())
  Object.defineProperty(r, 0, { writable: false }), set(1), add([get(), r[0]].join())
}
// The own length wins over a cached one of the prototype.
const read = (o, k) => o[k]
Object.defineProperty(Object.prototype, 'length', { value: 77, configurable: true })
for (let i = 0; i < 50; i++) add([read({}, 'length'), read(rest(1, 2), 'length'), read(rest(1), 1)].join())
delete Object.prototype.length
done()
`

// Bound functions enter their target from every kind of call.
const bound = String.raw`
const sloppy = function (...a) { return [typeof this, this === globalThis, this?.k, a.length, ...a].join() }
function strict(a, b, c) { 'use strict'; return [typeof this, this?.k, arguments.length, a, b, c].join() }
class Base { constructor(...a) { this.a = a; this.t = new.target?.name } }
const targets = [sloppy, strict, (a, b) => [a, b, 'arrow'].join(), Math.max, String.prototype.slice, Array.prototype.push, function* (a) { yield a }, async a => a, Base, new Proxy(strict, {}),
  function (a, b) { return a === 0 ? 'end' : a > 5 ? undefined : b }, eval, Function.prototype.call.bind(strict), strict.bind({ k: 'inner' }, 'i')]
const receivers = [undefined, null, 5, 'text', { k: 'object' }, [1, 2], Symbol.iterator]
const shapes = ['f()', 'f(1)', 'f(1, 2)', 'f(1, 2, 3, 4, 5, 6, 7, 8, 9)', 'o.f(1, 2)', 'f(...[1, 2, 3])', 'f.call(1, 2, 3)', 'f.apply(1, [2, 3])', 'new f(1, 2)', '[4, 5].map(f)', 'Reflect.apply(f, 0, [1])']
const callers = shapes.map(s => new Function('f', 'o', 'let r; for (let i = 0; i < 40; i++) r = ' + s + '; return r'))
const strictCallers = ['return f(1, 2)', 'return o.f(3)', 'return f()'].map(s => new Function('f', 'o', '"use strict"; ' + s))
const text = x => typeof x == 'object' && x ? Object.prototype.toString.call(x) + JSON.stringify(x) : String(x)
for (let round = 0; round < 4; round++) for (const target of targets) for (const receiver of receivers) for (const count of [0, 1, 3, 12]) {
  const f = target.bind(target === targets[5] ? [] : receiver, ...Array.from({ length: count }, (_, i) => 'b' + i)), o = { f, k: 'caller' }
  for (const call of [...callers, ...strictCallers]) add(attempt(() => text(call(f, o))))
}
// Tail calls through a bound function keep the arguments of deep chains.
let chain = strict
for (let i = 0; i < 300; i++) chain = chain.bind({ k: i }, i)
add(attempt(() => chain('last').length))
let many = strict.bind({ k: 1 }, ...Array(250).fill(1))
add([many(1, 2, 3), many(...Array(20).fill(2)), many.bind(0, ...Array(400).fill(3))(4)])
const counter = { n: 0, step(by) { this.n += by; if (this.n === 3000 && by === 1) throw new Error('at ' + this.n); return this.n } }
const step = counter.step.bind(counter), two = counter.step.bind(counter, 2)
add(attempt(() => { for (let i = 0; i < 5000; i++) step(1) })), add(counter.n)
for (let i = 0; i < 2900; i++) counter.n = i & 7, add(two() + two(5) + step(i))
const collect = ((x, y) => { const a = []; for (let i = 0; i < 40; i++) a.push({ i }); return x.v + y.v + a.length }).bind(null, { v: 1 })
let sum = 0
for (let i = 0; i < 20000; i++) sum += collect({ v: i })
add(sum)
const recurse = function (n) { return n ? recurse.bind(this)(n - 1) + this.k : 0 }
add(recurse.call({ k: 2 }, 500))
add(attempt(() => { const loop = () => again() + 1, again = loop.bind(null); return again() }))
done()
`

const contexts = String.raw`
// Closures link to the nearest context that they use. Leave out one, two or
// all contexts around them, in cold and compiled code.
var top = 1
class Base { constructor(n) { this.n = n } get() { return this.n } }
function chain(a) {
  let b = a + 1
  const usesB = () => ++b
  function skipOne(c) {
    const keep = () => c
    return [() => a + top, function () { return () => a++ }, () => 7, keep]
  }
  function skipAll() {
    const c = 5
    return [() => { let d = c; return () => ++d }, function* () { yield top; yield (() => top + 1)() }, x => y => z => x + z]
  }
  return { usesB, one: skipOne(b), all: skipAll() }
}
function receiver(a) {
  const keep = () => a
  return [() => () => this.n + 1, function () { return (() => this.n)() }, () => new.target === undefined, () => arguments[0], keep]
}
class Derived extends Base {
  #p = 3
  field = (() => { const big = 1; const f = () => big; return () => this.n })()
  static make = (k => () => k)(8)
  constructor(n) { const start = () => super(n); { let x = n; const y = () => x } start() }
  get() { const local = 2, f = () => local; return [() => super.get(), () => this.#p, () => (() => super.get() + this.#p)()] }
}
function dynamic(a) {
  const b = 2, f = () => b
  return [() => eval('a + b'), () => () => eval('() => a')(), function () { eval('var a = 9'); return (() => (() => a)())() }]
}
function object(o, a) { const b = 1, f = () => b; with (o) { return [() => a, () => () => o.a, () => () => a + b] } }
function defaults(a, f = () => a, g = () => () => 4) { var a = 6; const h = () => a; return [f, g(), h, function me(n) { return n ? me(n - 1) : f() }] }
function loops() {
  const out = []
  for (let i = 0; i < 3; i++) {
    const big = i * 2, f = () => big
    out.push(() => i, () => 3, () => () => i++ + big, (() => { let k = i; return () => k })())
    for (const j of [1, 2]) out.push(() => j, () => i * j, () => top)
  }
  return out
}
const indirect = (0, eval)('(function (a) { const b = a, f = () => b; return [() => 1, () => () => a, f] })')
const made = Function('a', 'let b = 2; const f = () => b; return function () { return () => a }')
for (let i = 0; i < 300; i++) {
  const c = chain(i), all = c.all
  const seen = [c.usesB(), c.usesB(), c.one[0](), c.one[1]()(), c.one[1]()(), c.one[2](), c.one[3](), all[0]()(), [...all[1]()], all[2](1)(2)(3)]
  for (const f of receiver.call({ n: i }, i)) { let r = f.call({ n: -i }); seen.push(typeof r === 'function' ? r() : r) }
  const d = new Derived(i)
  seen.push(d.field(), Derived.make(), ...d.get().map(f => f()))
  for (const fs of [i % 50 ? [] : dynamic(i), object({ a: i }, 2), defaults(i), loops(), indirect(i), [made(i)]])
    for (const f of fs) { let r = f(2); while (typeof r === 'function') r = r(); seen.push(r) }
  add(seen.join())
}
const wait = async a => { const b = a, f = () => b; await 0; return [() => a, () => 5, async () => { await 0; return () => a + top }] }
wait(4).then(async fs => { add(fs[0]() + fs[1]() + (await fs[2]())()); done() })
`

const inlined = String.raw`
// Hot code with its own context, closures in arms, inner loops in arms and
// calls to functions that read their arguments by position.
let bump = 0
function Pair(a, b) { this.a = a; this.b = b }
function list() { var r = null; var a = arguments; for (var i = a.length - 1; i >= 0; i--) r = new Pair(a[i], r); return r }
function both(a, b) { return a === null ? b : new Pair(a.a, both(a.b, b)) }
function append() {
  if (arguments.length === 0) return null
  var r = arguments[arguments.length - 1]
  for (var i = arguments.length - 2; i >= 0; i--) r = both(arguments[i], r)
  return r
}
function last() { return arguments[arguments.length - 1] }
function count() { return arguments.length }
function outside() { return arguments[arguments.length] }
function third() { return arguments[2] === undefined ? -1 : arguments[2] }
function effect() { bump++; var r = arguments[0]; return r.a + bump }
function twice() { var r = 0; for (var i = 0; i < arguments.length; i++) r = r + step(arguments[i]); return r }
function step(x) { if (x === 777) throw Error('step'); return x + 1 }
function tail() { return step(arguments[0]) }
function after() { var r = step(arguments[0]); return r + arguments[1] }
const show = p => { let s = ''; for (; p; p = p.b) s += p.a + ','; return s }
function calls(x, y, k) {
  if (k) {
    var p = append(list(x, y), list(y))
    return show(p) + last(x, y) + count() + count(x, y, x) + outside(x) + third(x, y) + third(x, y, x)
  }
  return show(append(list(x), list(), list(y, x, y))) + tail(x) + after(x, y) + twice(x, y, x)
}
for (let i = 0; i < 3000; i++) { const s = calls(i, i + 0.5, i & 1); if (i % 97 == 0) add(s) }
for (const v of [NaN, -0, 2147483647, 'str', null, undefined, 1n, {}, 777]) for (const k of [0, 1])
  try { add(calls(v, v, k)) } catch (e) { add(e.name) }
function effects(p) { return effect(p) + effect(p) }
for (let i = 0; i < 3000; i++) add(effects({ a: i }) & 1023)
try { effects(null) } catch (e) { add(e.name + bump) }

// The context outlives the exit and the closures see every later write.
function scope(a, b, o) {
  var c = a + 1
  var get = function () { return a + c * 2 }
  if (o.kind) {
    var set = function (v) { a = v; return c++ }
    var s = set(b)
    s += a + c
    a = s
    var d = a
    poke(set)
    return d + a + c + get() + o.x
  }
  c = c + 1
  return get() + c + o.x
}
let poked = 0
function poke(f) { poked = f(poked & 7) }
for (let i = 0; i < 4000; i++) { const r = scope(i, i * 2, { kind: i % 3, x: i }); if (i % 89 == 0) add(r) }
for (const v of [1.5, -0, NaN, 2147483647, 'q', undefined, null]) for (const o of [{ kind: 1, x: v }, { x: v, kind: 0 }, { kind: v, get x() { return a1++ } }])
  add(String(scope(v, v, o)))
var a1 = 1

// Two closures share a binding with the function that made them.
function share(n) {
  var x = n, y = 0
  var up = () => { x++ }, down = () => { x -= 2; y = x }
  var t = x
  up(); t += x; down(); t += x * y
  x = 5; t += x; up(); t += x
  if (n & 1) { x = t; down() } else y = x
  return t + x + y
}
let total = 0
for (let i = 0; i < 4000; i++) total += share(i)
add(total + share(1.5) + share('7') + share(-0))

// An inner loop with an exit inside an arm, between closures and calls.
function arms(p, q, out) {
  if (p instanceof Pair) {
    var l = q, r = out, head = list(p.a)
    while (l instanceof Pair) { r = new Pair(append(l.a, head), r); l = l.b }
    return arms(p.b, q, r)
  } else if (out === null) return 'none'
  else return out
}
const names = list(list(1), list(2, 3), null, list(4))
for (let i = 0; i < 1500; i++) {
  let s = '', p = arms(list(i, 'b'), names, null)
  if (i % 71 == 0) { for (; p; p = p.b) s += show(p.a) + ';'; add(s) }
}
add(arms(null, null, null) + typeof arms(list(1), null, 3))
try { arms(list(1), list(5), null) } catch (e) { add(e.name) }

// Conditional returns share one final return.
const choose = (f, a, b, c) => { const g = () => f; return a ? b ? g()(a, b) : g()(a) : c ? g() === f && c : null }
for (let i = 0; i < 4000; i++) { const r = choose(count, i & 1, i & 2, i & 4); if (i % 61 == 0) add(String(r)) }

// Replaced callees, constructors and collections during a build of many contexts.
function churn(n) { var k = n, f = function () { return k++ }; if (n % 2) { var g = function () { return f() + k }; return g() + list(n, f()).a } return f() + k }
let sum = 0
for (let i = 0; i < 60000; i++) sum = (sum + churn(i)) | 0
add(sum)
list = function () { return new Pair(arguments.length, null) }
both = (a, b) => 'both'
add(calls(1, 2, 1) + calls(1, 2, 0) + churn(3))
Pair = function (a, b) { this.b = b; this.a = -a }
add(calls(1, 2, 1) + churn(5))
done()
`

// Calls through a known closure keep its context and notice a new callee.
const callees = String.raw`
var make = k => { let n = k; return function step(d) { n += k; return d > 0 ? step(d - 1) + n : n + (this === globalThis) } }
var step = make(1), other = make(100)
function sloppy(d) { return step(d) + 1 }
function run(d) { 'use strict'; return sloppy(d) - step(d) }
for (let i = 0; i < 6000; i++) {
  if (i == 4000) step = other
  if (i == 4500) step = d => d * 2
  if (i == 5000) step = make(7)
  if (i == 5500) step = Math.abs
  const v = run(i & 3)
  if (i % 250 == 0) add([i, v, sloppy(1, 2, 3, 4, 5, 6, 7, 8), step()].join())
}
step = null
try { run(1) } catch (e) { add(e.name) }
done()
`
// Calls and keyed stores in the arms of a returned condition, recursion and
// receivers of inlined sloppy functions.
const recursion = String.raw`
function Pair(a, b) { this.a = a; this.b = b }
let even = p => p === null ? 0 : odd(p.b) + p.a, odd = function (p) { return p === null ? 1 : even(p.b) - p.a }
function fib(n) { if (n < 2) return n; return fib(n - 1) + fib(n - 2) }
function self(n) { return n > 0 ? self(n - 1) : this === globalThis ? 'global' : typeof this }
function strict(n) { 'use strict'; return n > 0 ? strict(n - 1) : String(this) }
function put(a, i, v) { return i in a ? a[i] = v : count(v) }
let calls = 0
function count(v) { calls++; return v }
function either(c, v) { return c ? count(v) : v }
function deep(n, v) { return n === 0 ? v.x : deep(n - 1, v) }
let list = null
for (let i = 0; i < 12; i++) list = new Pair(i, list)
let sum = 0
for (let i = 0; i < 4000; i++) {
  sum += even(list) + odd(list) + either(i & 1, i) + put([1, 2], i & 3, i) + deep(i & 7, { x: 1 })
  if (i % 400 == 0) add([fib(12), self(i & 7), strict(i & 3), calls, sum].join())
}
// Surplus and missing arguments, other callees, exceptions and exits after a call.
for (const v of [1.5, -0, NaN, 'q', 2147483647, null, undefined, {}]) add([either(true, v), either(false, v), put([v], 0, v), even(new Pair(v, list)), odd(new Pair(v, null), 1, 2, 3, 4, 5, 6)].join())
for (const bad of [undefined, 1, {}]) try { add(String(even(new Pair(1, bad)))) } catch (e) { add(e.name) }
add(String(even.call(3, null)) + fib('7') + fib(7, 8, 9, 10, 11, 12) + self.call('s', 0) + self.call(null, 3) + strict.call(5, 0))
let limit = 0
function down(n) { limit++; return n === 0 ? 0 : down(n - 1) + 1 }
for (let i = 0; i < 3000; i++) down(i & 15)
try { down(1e9) } catch (e) { add(e.name) }
add(String(down(20)))
const step = { v: 1, get x() { return step.v++ } }
add(deep(3, step) + ',' + deep(0, step))
const kept = odd
for (let i = 0; i < 300; i++) { if (i == 150) odd = p => p === null ? 100 : even(p.b); if (i % 50 == 0) add(String(even(list))) }
odd = kept
fib = n => n * 10
for (let i = 0; i < 50; i++) sum += fib(i)
even = null
try { odd(list) } catch (e) { add(e.name + odd(null)) }
add(sum + calls)
done()
`

export default { closures, limits, calls, overflow, properties, args, bound, contexts, inlined, recursion, callees }
