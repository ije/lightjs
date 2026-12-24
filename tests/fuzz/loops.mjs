const loopsObjects = String.raw`
// Hot functions read, write and call through objects of several layouts. Then
// accessors, prototypes, methods and operand types change between the calls.
const field = () => pick(['x', 'x', 'y', 'z']), object = () => pick(['o', 'o', 'p', 'o.next'])
const atom = () => pick([object() + '.' + field(), object() + '.' + field(), 'v', 'v', 's', 't', String(rnd(9)), '0.5'])
const test = () => pick([expr(0) + pick([' < ', ' >= ', ' == ', ' != ', ' === ']) + expr(0), 'o instanceof A', '"y" in p', atom(), object() + '.z == null'])
function expr(d) {
  if (!d || !rnd(3)) return atom()
  switch (rnd(9)) {
    case 0: case 1: case 2: return '(' + expr(d - 1) + pick([' + ', ' - ', ' * ', ' | ', ' & ']) + expr(d - 1) + ')'
    case 3: case 4: return object() + '.m(' + expr(d - 1) + ')'
    case 5: return pick([object() + '.n()', 'o.items[v & 3]', 'o.items.length', 'p[k]'])
    case 6: return '(' + test() + ' ? ' + expr(d - 1) + ' : ' + expr(d - 1) + ')'
    case 7: return 'new ' + pick(['A', 'B', 'C', 'D', 'lib.A']) + '(' + expr(d - 1) + ', v).' + field()
    default: return pick(['p.m.call(o, v)', 'o.m.apply(p, arguments)', '(' + test() + pick([' && ', ' || ']) + atom() + ')'])
  }
}
function step(d) {
  const place = object() + '.' + field()
  switch (rnd(d ? 10 : 7)) {
    case 0: case 1: return place + pick([' = ', ' += ', ' -= ']) + expr(1) + ';'
    case 2: return pick([place + '++;', '--' + place + ';', 's = ' + place + '++;', 't = ++' + place + ';'])
    case 3: return 't = ' + place + ';'
    case 4: return pick(['o.next = p;', 'o.items[v & 3] = ' + atom() + ';', 'p[k] = ' + atom() + ';'])
    case 5: case 6: return 's += ' + expr(2) + ';'
    case 7: return 'if (' + test() + ') return ' + expr(1) + ';'
    case 8: return 'if (' + test() + ') { ' + step(0) + ' } else { ' + step(0) + ' }'
    default: return 'for (let i = 0; i < 6; i++) { ' + step(0) + step(0) + pick(['', 'if (' + test() + ') break;', 'if (i & 1) continue;']) + step(0) + ' }'
  }
}
let hits = 0
const values = [() => 1, () => 2.5, () => -0, () => NaN, () => 2 ** 31 - 1, () => '7', () => null, () => undefined, () => true, () => 3n, () => ({ valueOf() { return ++hits } }), () => ({ valueOf() { throw hits } })]
const methods = [function (v) { return this.x + v }, function (v) { this.x += v; return this.y }, function (v) { this.y++; if (v > 3) return this.x; return v },
  function (v) { for (let i = 0; i < 3; i++) this.x--; return this.x }, function (v) { 'use strict'; if (v == 5) throw this.y; return this.z }, function () { return arguments.length },
  function (v) { return this.n() + v }, function (a, b) { a = b; return arguments[0] }]
const rare = [Math.abs, v => v, function (v) { return v }.bind(1), class {}, null, 7, new Proxy(function (v) { return v }, {}), function* () {}]
const getters = [function () { return this.y }, function () { return this.items.length }, function () { return ++this.z }, () => 4]
for (let n = 0; n < 260; n++) {
  let body = 'let s = 0, t = 1; '
  for (let i = 1 + rnd(4); i--;) body += step(1) + ' '
  function A(x, y) { this.x = x; this.y = y; this.next = this }
  function B(x, y) { this.y = y; if (!x) x = 0; this.x = x || 3; this.next = this; this.z = 1 }
  function C() { this.next = this; this.init.apply(this, arguments) }
  class D extends A { z = 2; constructor(x, y) { super(y, x); this.w = 1 } }
  const root = { init(x, y) { this.x = x; this.y = y }, m: pick(methods), n: pick(getters), items: [1, 2.5, 3, 4] }, types = [A, B, C, D], lib = { A }
  for (const T of [A, B, C]) { Object.setPrototypeOf(T.prototype, root); if (rnd(2)) T.prototype.m = pick(methods); if (rnd(2)) T.prototype.n = pick(getters) }
  const f = Function('A', 'B', 'C', 'D', 'lib', 'return function (o, p, v, k) { ' + (rnd(3) ? '' : '"use strict"; ') + body + 'return ' + expr(1) + ' + s }')(A, B, C, D, lib)
  const list = [new A(1, 2), new A(3, 4), new B(5, 6), new D(7, 8), new C(9, 1), Object.assign(new A(1, 1), Object.fromEntries(Array.from({ length: 70 }, (_, i) => ['f' + i, i])))]
  add(body)
  const reset = list => {
    for (const q of list) {
      for (const key of ['x', 'y', 'z']) attempt(() => { if (!(Math.abs(Number(q[key])) < 1e6)) q[key] = 2 })
      attempt(() => { if (q.q?.length > 1e5) q.q = 2 })
      attempt(() => { for (let i = 0; i < 4; i++) if (q.items[i]?.length > 1e5) q.items[i] = 2 })
    }
  }
  const run = (count, wide) => {
    for (let i = 0; i < count; i++) {
      const o = list[wide ? rnd(6) : i & 1], p = list[wide ? rnd(6) : i % 3 & 1]
      const result = attempt(() => f(o, p, wide && !rnd(6) ? pick(values)() : i & 7, pick(['x', 'z', 'q'])))
      if (!wide && i & 15) { reset(list); continue }
      add([view(result), hits, Object.keys(o).slice(0, 9), attempt(() => [o.x, o.y, o.z, p.x, p.y].map(String).join())].join())
      // Keep strings, BigInts and doubles from growing without a limit.
      reset([o, p])
    }
  }
  run(400), run(60, true)
  for (let i = 0; i < 10; i++) {
    const o = pick(list), proto = Object.getPrototypeOf(o), T = pick([o, o, proto, proto, root, Object.prototype]), key = pick(['x', 'y', 'z', 'm', 'n', 'next', 'q'])
    const v = key == 'm' ? pick([...methods, pick(rare)]) : key == 'n' ? pick([...getters, pick(rare)]) : key == 'next' ? pick([...list, null]) : pick(values)(), kind = rnd(14)
    add([kind, list.indexOf(o), T == o, T == proto, T == root, key].join())
    attempt(() => {
      switch (kind) {
        case 0: case 1: return Object.defineProperty(T, key, { get() { hits++; return v }, set(v) { hits += 2; if (key != 'w') this.w = v }, configurable: true })
        case 2: return Object.defineProperty(T, key, { get() { hits++; throw key }, configurable: true })
        case 3: return Object.defineProperty(T, key, { value: v, writable: false, configurable: true })
        case 4: case 5: return delete T[key]
        case 6: case 7: return Object.defineProperty(T, key, { value: v, writable: true, configurable: true, enumerable: T != Object.prototype })
        case 8: return T == Object.prototype || pick([Object.freeze, Object.seal, Object.preventExtensions])(T)
        case 9: return T == Object.prototype || T == root || Object.setPrototypeOf(T, pick([root, { m: v => v, n: () => 1, __proto__: root }, null]))
        case 10: { for (let j = 0; j < 70; j++) if (T != Object.prototype) T['g' + j] = j; return }
        case 11: return pick(types).prototype = { m: pick(methods), n: pick(getters), __proto__: root }
        case 12: return pick([() => lib.A = pick([B, C, function () { return { x: 5 } }, null]), () => Object.defineProperty(lib, 'A', { get() { hits++; return B }, configurable: true }),
          () => Object.defineProperty(A, Symbol.hasInstance, { value: () => ++hits & 1, configurable: true }), () => root.init.apply = (o, a) => { o.x = a[1] }])()
        default: return o.items = pick([[5, , 7], new Uint8Array([1, 2]), 'abc', { length: 2, get 1() { return ++hits } }, []])
      }
    })
    run(20, rnd(2))
    if (!rnd(4)) run(300)
  }
  for (const key of ['x', 'y', 'z', 'm', 'n', 'next', 'q']) delete Object.prototype[key]
}
done()
`

const loopsArrays = String.raw`
// Counted loops over every kind of array: moving indexes, aliased and resized
// views, holes, accessors, and one unusual element or operand at any position.
let s = 1
const index = () => pick(['i', 'i', 'i', 'j', 'i + 1', 'i - 1', 'j++', '++j', 'i & 7', 'i >> 1', 'i << 1', 'i | 1', 'k'])
const load = () => pick(['a', 'a', 'b', 'c']) + '[' + index() + ']'
const atom = () => pick([load, load, load, () => 'x', () => 'y', () => 's', () => 'k', () => 'i', () => pick(['1', '7', '255', '0.5', '-3', '65536', '2147483647'])])()
function expr(d) {
  if (!d || !rnd(4)) return pick([atom, atom, () => '(' + load() + pick([' & 255', ' >> 8', ' | 0', ' >>> 0', ' >>> 3', ' << 13', ' & 65535']) + ')'])()
  return '(' + expr(d - 1) + pick([' + ', ' + ', ' - ', ' * ', ' / ', ' % ', ' ^ ', ' & ', ' | ', ' << ', ' >> ', ' >>> ']) + expr(d - 1) + ')'
}
const test = () => expr(1) + pick([' < ', ' > ', ' <= ', ' >= ', ' == ', ' != ', ' === ']) + expr(1)
function step(d) {
  switch (rnd(d ? 11 : 7)) {
    case 0: case 1: return pick(['b', 'c', 'c']) + '[' + index() + '] = ' + expr(2) + ';'
    case 2: return pick(['x', 'y']) + ' = ' + expr(2) + ';'
    case 3: return 's = ' + pick(['(s + ' + expr(1) + ') | 0', 's + ' + load(), '(s ^ ' + expr(1) + ') >>> 0']) + ';'
    case 4: return pick(['a', 'b', 'c']) + '[' + index() + ']' + pick([' += ', ' -= ', ' ^= ', ' |= ']) + expr(1) + ';'
    case 5: return 'x = c[' + index() + '] = ' + expr(1) + ';'
    case 6: return pick(['c[' + index() + ']++;', 's += a.length;', 't = x; x = y; y = t;', 's -= --b[i];'])
    case 7: case 8: return 'if (' + test() + ') { ' + step(0) + ' } else { ' + step(0) + ' }'
    case 9: return 'if (' + test() + ') ' + pick(['continue;', 'break;', 'continue;'])
    default: return 'for (let q = 0; q < 3; q++) { ' + step(0) + ' }'
  }
}
const heads = ['for (i = 0; i < n; i++) {', 'for (i = 1; i <= n; ++i) {', 'for (i = n - 1; i >= 0; i--) {', 'for (i = 0; i < n; i += 3) {', 'while (--n >= 0) { i++;', 'while (i < n) { i = i + 1 | 0;',
  'do { i++;', 'while (true) { if (!(++i < n)) break;', 'for (i = 0; i < a.length && i < 99; i++) {']
const ints = [Int8Array, Uint8Array, Uint8ClampedArray, Int16Array, Uint16Array, Int32Array, Uint32Array], floats = [Float32Array, Float64Array]
const odd = [1.5, -0, NaN, undefined, null, 2 ** 31, -(2 ** 31), 2 ** 32 + 5, Infinity, true]
let hits = 0, buffer
const plain = () => Array.from({ length: 16 }, (_, i) => i * 37 - 90)
// Two views of one buffer never mix floats and integers: NaN bits differ between engines.
const arrays = [plain, plain, plain, () => plain().map(v => v / 4), () => { const a = plain(); a[rnd(16)] = pick(odd); return a }, () => { const a = plain(); delete a[rnd(16)]; return a },
  () => { const a = plain(); a[rnd(16)] = { valueOf() { hits++; return 6 } }; return a }, () => { const a = plain(), at = rnd(16); a[at] = { valueOf() { a.length = at; return 1 } }; return a },
  () => { const a = plain(), v = rnd(99); Object.defineProperty(a, rnd(16), { get() { hits++; return v }, set(v) { hits += Number(v) & 7 } }); return a },
  () => Object.setPrototypeOf(plain().map((v, i) => i), { length: 0, 17: 5, get 18() { return ++hits } }), () => Object.freeze(plain()), () => [], () => new Array(16),
  () => ({ length: 16, 0: 1, 3: 2.5, 5: true }), () => (function () { return arguments })(1, 2, 3, 4, 5),
  () => new (pick(ints))(plain()), () => new (pick(ints))(plain()), () => new (pick(floats))(plain()), () => new (pick(floats))(plain().map(v => v / 3)),
  () => new (pick(ints))(buffer), () => new (pick(ints))(buffer, 8), () => new (pick(ints))(buffer, 16, 3), () => new BigInt64Array(16)]
// Text and objects would double under '+', so they only meet other operators.
const text = [() => 'text 12 of a string', () => { const a = plain(); a[rnd(16)] = pick(['3', 'x', '', {}, [7]]); return a }]
const hostile = [() => { buffer.resize(8); return 2 }, () => { buffer.resize(64); return 1 }, () => { hits++; return 3 }, () => { throw 'stop' }]
for (let n = 0; n < 420; n++) {
  const head = pick(heads)
  let steps = ''
  for (let i = 1 + rnd(4); i--;) steps += ' ' + step(1)
  if (!rnd(4)) steps = steps.replace(/ [+](?= |=)/g, ' -')
  const minus = !steps.includes(' +'), body = 'let i = 0, j = 0, x = 1, y = 2, t = 0; ' + head + steps + (head[0] == 'd' ? ' } while (i < n)' : ' }') + ' return [i, j, x, y, s, n].map(String).join()'
  add(body)
  const f = Function('a', 'b', 'c', 'n', 'k', 's', body)
  const call = (a, b, c, n, k) => {
    const r = attempt(() => f(a, b, c, n, k, 0))
    // An error, a long string or a changed operand all show in the digest.
    add([String(r).slice(0, 300), hits, ...[a, b, c].map(v => attempt(() => v.length > 5000 ? Object.keys(v).length + ':' + v.length : Array.prototype.join.call(v).slice(0, 400)))].join('|'))
  }
  const make = () => pick(minus && rnd(2) ? text : arrays)()
  buffer = new ArrayBuffer(32, { maxByteLength: 64 })
  const kinds = [pick(arrays), pick(arrays), pick(arrays.slice(0, 4))]
  for (let i = 0; i < 40; i++) call(kinds[0](), kinds[1](), kinds[2](), 16, 3)
  call(plain(), plain(), plain(), 3000, 1)
  for (const size of [-1, 0, 1, 2, 15, 17, 33, 4.5, '6', NaN]) call(kinds[0](), kinds[1](), kinds[2](), size, size)
  for (let i = 0; i < 40; i++) {
    buffer = new ArrayBuffer(32, { maxByteLength: 64 })
    const a = make(), b = rnd(3) ? make() : a, c = rnd(3) ? make() : pick([a, b])
    call(a, b, c, pick([4, 8, 16, 16, 20, 33]), rnd(3) ? pick([0, 1, 5, -1, 32768, ...odd]) : { valueOf: pick(hostile) })
  }
}
done()
`

const loopsBuiltins = String.raw`
// Hot calls of built-ins whose method is then replaced, shadowed or removed.
// Results wait until the original is back, because the digest uses built-ins too.
const define = Object.defineProperty, describe = Object.getOwnPropertyDescriptor, keep = Function.prototype.call.bind(Array.prototype.slice)
const numbers = [4, 2.5, -0, 0, -7.5, NaN, Infinity, 2 ** 31, 2 ** 53, '9', 'x', null, undefined, true, 1n, [3], { valueOf() { return 16 } }]
const strings = ['abc', '', 'é€x', '\ud83d\ude00b', 'x'.repeat(40) + 'é', '12px', 5, { toString() { return 'obj' } }]
const arrays = [[1, 2, 3], [], [, 1], [1.5, 'a', null], Object.freeze([1]), Object.seal([1, 2]), new Uint8Array(3), { length: 1, 0: 7 }]
const AP = Array.prototype, SP = String.prototype, RP = RegExp.prototype, FP = Function.prototype, TP = Object.getPrototypeOf(Uint8Array.prototype), iterator = Object.getPrototypeOf([].values())
const make = { n: () => pick(numbers), s: () => pick(strings), a: () => { const a = pick(arrays); return Array.isArray(a) && !Object.isFrozen(a) && !Object.isSealed(a) ? a.slice() : a },
  p: () => [1, 2, 3, 4], i: () => rnd(6) - 1, m: () => new Map([[1, 'one'], [NaN, 2], [0, 3], ['9', 4]]), t: () => new Set(numbers), r: () => pick([/b/g, /(.)b?/, /c$/y]),
  f: () => function (a, b) { return [this == null, a, b, arguments.length].join() }, o: () => pick([{ a: 1, b: [2] }, [1, { c: 'x' }], Object(5), 'str']), c: () => function C() {} }
const sites = [
  ...['abs', 'floor', 'ceil', 'round', 'trunc', 'sqrt', 'sign', 'fround', 'clz32'].map(k => ['Math.' + k + '(a)', Math, k, 'n']),
  ...['max', 'min', 'imul', 'pow'].map(k => ['Math.' + k + '(a, b)', Math, k, 'nn']),
  ['parseInt(a)', globalThis, 'parseInt', 'n'], ['parseInt(a, 16)', globalThis, 'parseInt', 's'], ['Array.isArray(a)', Array, 'isArray', 'a'],
  ['String.fromCharCode(a)', String, 'fromCharCode', 'n'], ['Object.keys(a).length', Object, 'keys', 'o'], ['JSON.stringify(a)', Object.prototype, 'toJSON', 'o'],
  ...['charCodeAt', 'codePointAt', 'charAt', 'slice', 'substring', 'at'].map(k => ['a.' + k + '(b)', SP, k, 'si']), ['a.indexOf(b)', SP, 'indexOf', 'ss'], ['a.startsWith(b)', SP, 'startsWith', 'ss'],
  ['a.push(b)', AP, 'push', 'an'], ['(a.push(b), a.length)', AP, 'push', 'pn'], ['a.pop()', AP, 'pop', 'a'], ['a.pop() + a.length', AP, 'pop', 'p'], ['a.push(b) + a.pop()', AP, 'pop', 'pn'],
  ['a.shift()', AP, 'shift', 'a'], ['a.unshift(b)', AP, 'unshift', 'an'], ['a.slice(b).length', AP, 'slice', 'pi'], ['a.slice(b).join()', AP, 'constructor', 'pi'], ['a.concat(b).length', AP, 'constructor', 'pp'],
  ['a.concat(b).length', AP, Symbol.isConcatSpreadable, 'po'], ['a.splice(b, 1).join()', AP, 'constructor', 'pi'], ['a.map(x => x).join()', Array, Symbol.species, 'p'], ['a.indexOf(b)', AP, 'indexOf', 'an'],
  ['a.join() + b', AP, 'join', 'pi'], ['[...a].length', AP, Symbol.iterator, 'a'], ['[...a].length', iterator, 'next', 'p'], ['Math.max(...a)', iterator, 'next', 'p'], ['a.length', TP, 'length', 'a'],
  ['a.length', Uint8Array.prototype, 'length', 'a'], ['a[4]', AP, 4, 'p'], ['a[1]', Object.prototype, 1, 'a'], ['a[4] = b', AP, 4, 'pi'], ['a.fresh', Object.prototype, 'fresh', 'o'], ['a.fresh = b', Object.prototype, 'fresh', 'oi'],
  ['a.get(b)', Map.prototype, 'get', 'mn'], ['a.set(b, 1).size', Map.prototype, 'set', 'mn'], ['a.has(b)', Map.prototype, 'has', 'mn'], ['a.has(b)', Set.prototype, 'has', 'tn'], ['a.add(b).size', Set.prototype, 'add', 'tn'], ['a.delete(b)', Set.prototype, 'delete', 'tn'],
  ['a.apply(null, b)', FP, 'apply', 'fp'], ['a.apply(1, arguments)', FP, 'apply', 'fn'], ['a.call(b, 1, 2)', FP, 'call', 'fn'], ['a.bind(b)(1)', FP, 'bind', 'fn'], ['b instanceof a', FP, Symbol.hasInstance, 'co'],
  ['new a(b) instanceof a', Object.prototype, 'constructor', 'cn'], ['a.test(b)', RP, 'exec', 'rs'], ['String(a.exec(b))', RP, 'exec', 'rs'], ['b.replace(a, "-")', RP, Symbol.replace, 'rs'], ['b.replace(a, "$&!")', RP, 'flags', 'rs'],
  ['b.split(a).length', RP, Symbol.split, 'rs'], ['b.search(a)', RP, Symbol.search, 'rs'], ['String(b.match(a))', RP, Symbol.match, 'rs'], ['b.split(a).length', RegExp, Symbol.species, 'rs'],
  ['a + ""', Object.prototype, 'toString', 'o'], ['a + b', Array.prototype, Symbol.toPrimitive, 'pn'], ['a < b', Object.prototype, 'valueOf', 'on']
]
for (let round = 0; round < 3; round++) for (const [code, owner, key, kinds] of sites) {
  const f = Function('a', 'b', 'return ' + code), g = Function('list', 'let r = 0; for (let i = 0; i < list.length; i++) { const [a, b] = list[i]; try { r = ' + code + ' } catch (e) { r = e.name } } return r')
  const args = () => Array.from(kinds, k => make[k]()), old = describe(owner, key)
  add(code + ' ' + String(key))
  // Warm with one kind of argument, then meet the others.
  for (const a = args(), first = kinds.includes('p') || kinds[0] == 'a'; ;) { for (let i = 0; i < 400; i++) attempt(() => f(...first ? args() : a)); break }
  for (let i = 0; i < 40; i++) { const a = args(); add(view(attempt(() => f(...a))) + view(a[0])) }
  add(view(g(Array.from({ length: 300 }, args))))
  let hits = 0
  const other = function (v) { hits++; return typeof v == 'number' ? v + 1 : 'other' }
  const changes = [() => ({ value: other, writable: true, configurable: true }), () => ({ get() { hits++; return old && 'value' in old ? old.value : other }, configurable: true }),
    () => ({ get() { throw new RangeError }, configurable: true }), () => ({ value: null, writable: false, configurable: true }), 0, () => ({ value: Math.abs, configurable: true })]
  for (const change of changes) {
    const inputs = Array.from({ length: 6 }, args), out = Array(6)
    if (old && !old.configurable) break
    if (change) define(owner, key, change()); else delete owner[key]
    try {
      for (let i = 0; i < 6; i++) { let r; try { r = f(inputs[i][0], inputs[i][1]) } catch (e) { r = e.name || e } out[i] = r }
    } finally {
      if (old) define(owner, key, old); else delete owner[key]
    }
    add(out.map(view).join() + hits)
    // The restored method must be found again. An own property may still hide it.
    const a = args()
    add(view(attempt(() => f(...a))))
    const b = args()
    if (Object(b[0]) === b[0] && b[0] !== owner) add(view(attempt(() => { define(b[0], key, { value: other, configurable: true }); return f(...b) })) + hits)
  }
}
done()
`

const loopsArms = String.raw`
// Integer loops with nested arms and inner loops that may not run. The same
// load or product appears again after an arm that may have skipped it, and
// rare arms hold instructions that the optimizer does not know.
const index = () => pick(['i', 'i', 'k', 'i + 1', 'i - 1', 'i & 7', 'k', 'q'])
let seen, depth
const load = () => pick(['a', 'a', 'b', 't']) + '[' + index() + ']'
const fact = () => {
  if (seen.length > 1 && rnd(5)) return pick(seen)
  const e = pick([load, load, () => 'o.' + pick(['x', 'y']), () => 'p.x', () => pick(['h', 'h', 'h', 'x', 'y']) + ' * v', () => '(' + load() + ' * v)', () => 'f(' + pick(['x', 'i', 'v']) + ')', () => 'g0', () => 'Math.imul(x, y)'])()
  seen.push(e)
  return e
}
const small = () => pick(['x', 'i', '1', '3', '255'])
const value = () => pick([() => '(' + fact() + ' + ' + small() + ' | 0)', () => '(' + fact() + ' | 0)', () => '(' + fact() + ' - ' + fact() + ' & 65535)', () => '(' + fact() + ' & ' + small() + ')', fact])()
const test = () => pick([() => 'i ' + pick(['> ', '< ', '=== ']) + pick(['3', '5', 'k', 'n']), () => fact() + pick([' < ', ' > ', ' === ', ' !== ']) + small(), () => small() + ' & 1', () => 'i === m', () => value()])
const odd = ['[x, y] = [y, x];', 'if ("x" in o) x++;', 'x = o?.x | 0;', 'x = w?.x ?? 4;', 'x = ("n" + (x & 7)).length;', 'x = [x, i].length;', 'x = ({ y, i }).i;', 'y = /a+/.exec("caab").index;', 'y = typeof a[i] === "number" ? 1 : 2;', 'for (const e of b) y = y + e | 0;', 'if (m === i) throw x;',
  'x = Math.max(...[i, k]);', 'y = (e => e + i)(y) | 0;', 'delete p.z;', 'try { y = w.x } catch { y = 5 }', 'switch (x & 3) { case 0: y++; break; case 2: x--; default: y = 1 }', 'y = String(i).length;', 'o = { x: x | 0, y };', 'x = f(o.x) | 0;', 'x = -x | 0;', 'y = +!x;', 'x = 2 ** (y & 7);']
const step = d => {
  switch (rnd(d ? 13 + !rnd(4) : 7 + !rnd(4))) {
    case 0: return pick(['x', 'y', 's']) + ' = ' + value() + ';'
    case 1: return pick(['o.x = ', 'o.y = ', 'r += ', 'r += ']) + fact() + ';'
    case 2: { const known = seen.filter(e => /^[abt].*]$/.test(e)); return (known.length ? pick(known) : pick(['a', 'b', 't']) + '[' + index() + ']') + ' = ' + pick([value(), 's & 1023']) + ';' }
    case 3: return pick(['o.x', 'o.y', 'p.x']) + pick([' = ', ' += 1 & ']) + value() + ';'
    case 4: return pick(['g0', 'c0']) + pick([' = ', ' += 1 & ']) + value() + ';'
    case 5: return 's = s + ' + value() + ' | 0;'
    case 6: return pick(['x++;', 'c0++;', 'v = x & 255;', 'g(x);'])
    case 7: return 'if (' + pick(['i === m', 'i > 60', 'x === 77', 'i & 1']) + ') { ' + pick(odd) + ' }'
    case 8: case 9: case 10: return 'if (' + test()() + ') { ' + block(d - 1) + '}' + (rnd(2) ? ' else { ' + block(d - 1) + '}' : '')
    case 11: case 12: if (!depth) { depth++; const r = 'for (let q = 0; q < ' + pick(['k', 'z', 'z', '2', 'x & 3', 'i']) + ' && q < 9; q++) { ' + block(d - 1) + '}'; depth--; return r }
    default: return 'if (' + test()() + ') ' + pick(['continue;', 'break;', 'x = 0;', 'x = 0;'])
  }
}
const block = d => { let r = ''; for (let n = 1 + rnd(2); n--;) r += step(d) + ' '; return r }
const rare = [100000001, 1999999999, 0.5, -0, NaN, undefined, null, '7', 2 ** 31, -(2 ** 31), 2 ** 31 - 1, 1e300, true]
for (let n = 0; n < 1000; n++) {
  seen = [], depth = 0
  const body = 'let x = 1, y = 2, s = 0, r = 0, q = 0; for (let i = 0; i < n; i++) { const h = ' + pick(['a', 'b', 't']) + '[i] >> 1; ' + (rnd(2) ? 'o.z = f(i); ' : '') + block(2) + '} return [x, y, s, r, v, c0].map(String).join()'
  const leaf = pick(['e + 1', 'e + c0', 'e & 7', 'e * 3 | 0', 'e > 4 ? 0 : e', 'g1(e) | 0'])
  add(body)
  const [f, reset] = Function('var g0 = 1, c0 = 0; const g1 = e => e - c0; const f = e => ' + leaf + '; function g(e) { ' + pick(['c0 = e & 63', 'g0 = c0', 'if (e > 9) c0++']) + ' } return [function (a, b, t, o, p, w, n, k, z, v, m) { ' + body + ' }, () => { g0 = 1; c0 = 0 }]')()
  const kind = pick([Int32Array, Uint8Array, Int16Array, Float64Array, Uint32Array]), size = 64, big = rnd(2)
  const call = (change, n, k, z, v, m) => {
    const a = Array.from({ length: size }, (_, i) => i * 5 - 90), b = rnd(3) ? a.map(v => v & 7) : a, t = new kind(size).fill(3), o = { x: 3, y: 4 }, p = rnd(2) ? o : { x: 5, y: 6 }
    if (change) pick([() => a[rnd(size)] = pick(rare), () => b[rnd(size)] = pick(rare), () => o.x = pick(rare), () => p.x = pick(rare), () => delete a[rnd(size)], () => t[rnd(size)] = pick(rare), () => {}])()
    add([attempt(() => f(a, b, t, o, p, rnd(2) ? o : null, n, k, z, v, m)), ...[a, b, t].map(v => v.join()), attempt(() => [o.x, o.y, p.x].map(String).join())].map(v => String(v).slice(0, 600)).join('|'))
    reset()
  }
  for (let i = 0; i < 80; i++) call(false, 62, 3, i & 2, big ? 1000 : i & 15, -1)
  for (let i = 0; i < 40; i++) call(true, pick([62, 64, 66, 1]), pick([0, 1, 3, 0.5, -0, NaN, undefined, '7', true]), pick([0, 0, 1, 2]), pick([1000, 7, 65536, ...rare]), rnd(70))
}
done()
`

// The checks before a loop fail for other receivers. The loop gets new code.
const loopsRetry = String.raw`
function fill(o, n) {
  let x = 0x7fff, s = 0
  for (let i = 0; i < n; ++i) {
    o.t[i & 1023] = x & 1; o.t[1024 | i & 511] = (x & 1) * 3
    s = s + o.t[i * 7 & 2047] | 0
    x = x >> 1 | ((x >> 1 ^ x) & 1) << 14
  }
  return s
}
let log = 0
const make = [
  t => ({ t }), t => ({ a: 1, t }), t => { const o = { b: 1 }; o.t = t; return o },
  t => ({ get t() { log++; return t } }), t => Object.create({ t }), t => ({ c: 1, get t() { return log++ & 1 ? t : [1, 2, 3] } }),
]
for (let r = 0; r < 60; r++) {
  const o = make[r % 10 ? Math.min(r / 10 | 0, 3) : r / 10](r < 40 || r & 1 ? new Int8Array(2048) : new Float64Array(2048))
  console.log(r, fill(o, r % 7 == 6 ? 0 : 20000), log)
}
for (const o of [{}, null, { t: 'abc' }, { t: Object.freeze([1]) }]) try { console.log(fill(o, 3000)) } catch (e) { console.log(e.name) }
`

export default { loopsObjects, loopsArrays, loopsArms, loopsBuiltins, loopsRetry }

// Fixed programs print their results. They keep exact scenarios of past bugs.
export const programs = [
  // Text lengths of indexes with eight digits.
  `
    function run(n) { const a = []; let s = 0; for (let i = 0; i < n; i++) a.push('x' + i); for (let i = 0; i < n; i++) s += a[i].length; return s }
    console.log(run(10000003))
  `,
  // Typed view loads and stores in optimized functions.
  `
    var h32 = new Int32Array(4096), hf = new Float32Array(1024), hd = new Float64Array(1024), h8 = new Uint8Array(1024), hs = new Int16Array(1024), hu = new Uint32Array(64)
    function f(sp, v) { var fp = sp >> 2; h32[fp] = v; h32[fp + 1] = h32[fp] + 1 | 0; hf[fp] = v / 3; hd[fp >> 1] = hf[fp] * 2; h8[fp + 2] = v; hs[fp >> 2] = -v; hu[fp & 63] = v * v
      return h32[fp + 1] + hf[fp] + hd[fp >> 1] + h8[fp + 2] + hs[fp >> 2] + hu[fp & 63] + h32[sp >> 2] }
    var s = 0; for (var k = 0; k < 20000; k++) s += f((k & 255) * 4, k % 1000 - 300)
    s += f(4, NaN) + f(8, 'x') + f(5000 * 4, 3) + f(-4, 7)
    hd[0] = NaN; var bad = new Float64Array(new Uint32Array([1, 0xfff80001]).buffer)
    function g(a, i) { return a[i] } var z = 0; for (var k = 0; k < 5000; k++) z += g(hd, k & 7)
    console.log([s, hd[3], hf[7], h8[11], hs[9], hu[5], z, typeof g(bad, 0), [g(bad, 0)] + ''].join(' '))
  `,
  // The same layout can have different prototypes. A call must keep
  // the old aliased read and commit only the selected method's write.
  `
    function A(x) { this.x = x }
    function B(x) { this.x = x }
    function C(x) { this.y = 9; this.x = x }
    function D(x) { this.x = x; this.y = 3 }
    function E(x) { this.x = x }
    A.prototype.step = function(k) { this.x += k; return this.x }
    B.prototype.step = function(k) { this.x -= k; return this.x }
    C.prototype.step = function(k) { this.x++; return k + this.y }
    D.prototype.step = function(k) { this.x--; return k * this.y }
    E.prototype.step = function(k) { return this.x * k }
    function run(a, q) {
      let s = 0
      for (let i = 0; i < 24; i++) {
        const p = a[i & 3]
        s += q.x + p.step(i) - q.x
      }
      return s
    }
    let a = [new A(1), new B(2), new C(3), new D(4)], s = 0, hits = 0
    for (let i = 0; i < 1600; i++) {
      if (i === 400) A.prototype.step = B.prototype.step
      if (i === 800) a[1] = new E(5)
      if (i === 1200) Object.defineProperty(a[2], 'step', { get() { hits++; return B.prototype.step } })
      s += run(a, a[i & 3])
    }
    console.log([s, hits, ...a.map(p => p.x)].join())
  `,
  // Mix a loop, a throwing method and an inlineable return at one site.
  `
    function A(x) { this.x = x }
    function B(x) { this.x = x }
    function C(x) { this.x = x }
    A.prototype.get = function(k) { return this.x + k }
    B.prototype.get = function(k) { for (let i = 0; i < k; i++) this.x++; return this.x }
    C.prototype.get = function(k) { this.x++; if (k < 0) throw this.x; return this.x }
    function read(p, k) { return p.get(k) }
    function add(p, k) { return p.x + p.get(k) + p.x }
    let a = [new A(1), new B(2), new C(3)], sum = 0
    for (let i = 0; i < 2000; i++) {
      let o = a[i % 3]
      try { sum += read(o, i & 3) + add(o, i % 11 === 0 ? -1 : 2) }
      catch (e) { sum -= e }
    }
    console.log([sum, ...a.map(p => p.x)].join())
  `,
  // A dispatch inside another inlined method needs its own snapshot.
  // Check a mixed return, a new getter and a write before the nested call.
  `
    function A(x) { this.x = x }
    function B(x) { this.x = x }
    function Sum(x) { this.x = x }
    A.prototype.val = function() { return this.x * 2 }
    B.prototype.val = function() { return this.x }
    Sum.prototype.read = function(p) { return p.val() + this.x }
    Sum.prototype.inc = function(p) { this.x++; return p.val() + this.x }
    function run(r, a) {
      let s = 0
      for (let i = 0; i < 20; i++) { const p = a[i & 1]; s += r.read(p) }
      return s
    }
    function update(r, p) { return r.inc(p) + r.x }
    let r = new Sum(1), a = [new A(3), new B(4)], s = 0, hits = 0
    for (let i = 0; i < 800; i++) s += run(r, a) + update(r, a[i & 1])
    a[1].x = 's'
    console.log([s, run(r, a), update(r, a[1]), r.x].join())
    Object.defineProperty(a[0], 'x', { get() { hits++; return 7 } })
    console.log([run(r, a), update(r, a[0]), hits, r.x].join())
  `,
  // Inlined returns merge after the comparison. Only the chosen arm
  // can invoke a getter. A failed guard must not repeat a write.
  `
    function Point(x, y) { this.x = x; this.y = y; this.count = 0 }
    Point.prototype.dist = function(k) {
      this.count++
      if (k > this.x) return k + this.x
      return this.y - k
    }
    Point.prototype.pick = function(k) { return k <= this.x ? this.y : this.x }
    function calc(p, k) { return p.dist(k) + p.pick(k) }
    let p = new Point(4, 8), s = 0, hits = 0
    for (let i = 0; i < 1000; i++) s += calc(p, i & 7)
    Object.defineProperty(p, 'y', { get() { hits++; return -3 } })
    console.log([s, calc(p, 6), hits, calc(p, 4), hits, p.count].join())
    let q = new Point(-0, 'left')
    console.log([calc(q, 0), calc(q, NaN), 1 / q.pick(1), q.count].join())
  `,
  // The two layouts disagree on the offset of x. Check aliasing stores,
  // replacement by a getter and an unseen third layout.
  `
    function sum(a, n) {
      let s = 0
      for (let i = 0; i < n; i++) { let p = a[i]; s += p.x * p.y }
      return s
    }
    function put(a, b, v) { let t = a.x; b.x = v; return t + a.x }
    let p = {x: 2, y: 4}, q = {z: 7, y: 1, x: 3}, a = [p, q, q, p], s = 0, hits = 0, sets = 0
    for (let i = 0; i < 1000; i++) s += sum(a, 4) + put(a[i & 3], a[i & 1], i & 7)
    a[2] = {y: 9, x: 5}
    Object.defineProperty(q, 'x', { get() { hits++; return 11 }, set(v) { sets++; this.y = v } })
    console.log([s, sum(a, 4), hits, put(q, q, 7), hits, sets, q.y, q.z, put(p, a[2], 8), a[2].x].join())
  `,
  // A method check can be shared only until the receiver or target changes.
  `
    function P(x) { this.x = x }
    function inc() { this.x++; return this.x }
    function dec() { this.x--; return this.x }
    P.prototype.step = inc
    function twice(p) { return p.step() + p.step() }
    function run(p, n) { let s = 0; for (let i = 0; i < n; i++) s += p.step(); return s }
    let p = new P(1), q = new P(7), hits = 0, s = 0
    q.z = 4
    for (let j = 0; j < 6; j++) {
      P.prototype.step = j & 1 ? dec : inc
      let o = j & 2 ? p : q
      for (let i = 0; i < 700; i++) s += twice(o) + run(o, 5)
      console.log([s, p.x, q.x].join())
    }
    Object.defineProperty(p, 'step', { get() { hits++; return hits & 1 ? inc : dec }, configurable: true })
    console.log([twice(p), run(p, 9), p.x, hits, run(null, 0)].join())
    delete p.step
    Object.setPrototypeOf(p, { step: inc })
    console.log([twice(p), run(p, 3), p.x].join())
  `,
  // Re-enter through the loop guards after a call changes a prototype.
  `
    function A(x) { this.x = x }
    A.prototype.get = function() { return this.x }
    function scan(p, q, stop, change) {
      let s = 0
      for (let i = 0; i < 10; i++) {
        if (i === stop) change(p)
        s += p.get()
        if (i === 6) p = q
      }
      return s
    }
    function fixed(p, stop, change) {
      let s = 0
      for (let i = 0; i < 10; i++) {
        if (i === stop) change(p)
        s += p.get()
      }
      return s
    }
    let a = new A(2), b = new A(7), s = 0
    for (let i = 0; i < 500; i++) s += scan(a,b,-1) + fixed(a,-1)
    console.log([s, fixed(a, 3, () => { A.prototype.get = function() { return this.x + 1 } }),
      scan(a, b, 4, p => { p.get = () => 42 }), fixed(a, 1, p => { delete p.get })].join())
  `,
  // A loop can keep this across the backedge. A call that replaces a
  // field with a getter must invalidate both the layout and the method.
  `
    function Sum(x) { this.x = x }
    Sum.prototype.value = function() { return this.x }
    Sum.prototype.total = function(n, change) {
      let s = 0
      for (let i = 0; i < n; i++) {
        if (i === 4 && change) change(this)
        s += this.value() + this.x
      }
      return s
    }
    function fields(n) {
      let s = 0
      for (let i = 0; i < n; i++) s += this.x + this.y
      return s
    }
    let p = new Sum(3), q = { x: 4, y: 8, z: 9 }, hits = 0, s = 0
    p.y = 5
    for (let i = 0; i < 1000; i++) s += p.total(12) + fields.call(i & 1 ? p : q, 10)
    let result = p.total(9, o => {
      o.value = () => 21
      Object.defineProperty(o, 'x', { get() { hits++; return 11 } })
    })
    console.log([s, result, hits, fields.call(p, 8), hits, fields.call({ y: 5, x: 1 }, 3)].join())
  `,
  // Merge a conditional value with a pending operand on the stack.
  `
    function sum(a, n, k, x, y) {
      let t = 0
      for (let i = 0; i < n; i++) t += a[i] > k ? x : y
      return t
    }
    function pick(a, b, x, y) { return a === b ? x : y }
    function same(a, x, y) { let u = x * 2, v = y / 2; return a ? u : v }
    function truth(x) { return x / 2 ? 7 : 9 }
    let a = [1, 4, 0, 3, 5, 2], s = 0
    for (let i = 0; i < 500; i++) s += sum(a, 6, i % 5, i, 7) + pick(i, i & 7, 3, 4) + same(i & 1, i, 2) + truth(i)
    let calls = 0, obj = { valueOf() { calls++; return 2 } }
    console.log([s, sum(a, 6, 1, 'a', 2), sum(a, 6, obj, 0, obj), calls].join())
    console.log([truth(-0), truth(0), truth(NaN), truth(Infinity), truth(-1), truth(5e-324)].join())
    for (let x of [0, -0, NaN, 1, false, true, '', 'x', null, undefined, 0n, 1n, obj])
      console.log([pick(x, x, obj, null) === obj, pick(x, 0, 'a', 'b'), 1 / same(x, -0, 0)].join())
  `,
  // Exits and guard misses must see the latest loop values exactly once.
  `
    function scan(a, n, stop, obj) {
      let x = 1, y = 2, s = 0
      for (let i = 0; i < n; i++) {
        if (i === stop) break
        let t = x
        x = y + 1
        y = t * 2
        if (i & 1) continue
        obj.count++
        s += a[i] < stop ? x : y
      }
      return x + 2 * y + s
    }
    let a = [3, 2, 1, 0, 8, 7, 6, 5], o = { count: 0 }, s = 0
    for (let i = 0; i < 500; i++) s += scan(a, 8, i % 10, o)
    let hits = 0
    Object.defineProperty(a, 4, { get() { hits++; return '1' } })
    console.log([s, scan(a, 8, 7, o), scan(a, 8, '6', o), hits, o.count].join())
  `,
  // Read adjacent doubles in reverse order, then force an exit on the lower field.
  `
    function measure(a) {
      let s = 0
      for (let i = 0; i < a.length; i++) {
        const v = a[i]
        s += v.y - v.x
      }
      return s
    }
    const p = { x: 1.25, y: 4.5 }, a = Array(20).fill(p)
    let sum = 0
    for (let i = 0; i < 3000; i++) sum += measure(a)
    p.x = { valueOf() { p.y = 7; return 2 } }
    console.log([sum, measure(a), measure(a)].join())
  `,
  // Check both invariant and varying shifts at the unsigned 15-bit limit.
  `
    function products(a, scale) {
      const k = scale >> 3
      let sum = 0
      for (let i = 0; i < a.length; i++) sum += k * (a[i] >> 2)
      return sum
    }
    const a = Array(16).fill(128)
    let sum = 0
    for (let i = 0; i < 2000; i++) sum += products(a, i)
    console.log(sum)
    for (const k of [32767, 32768, -1]) {
      a[9] = 128
      console.log(products(a, k << 3))
      a[9] = k << 2
      console.log(products(a, 32767 << 3))
    }
  `,
  // A discarded splice shifts overlapping tails in blocks of eight.
  `
    function insert(a, i, n) { a.splice(i, n, 'a', 'b', 'c') }
    for (let i = 0; i < 600; i++) {
      const a = Array.from({ length: i % 35 + 4 }, (_, k) => k)
      insert(a, 2, i % 3)
      if (i >= 495) console.log(a.join())
    }
    for (const i of [-2, -0, 0.5, 2 ** 32, NaN]) {
      const a = [1, 2, 3, 4]
      insert(a, i, 1)
      console.log(a.join())
    }
  `,
  // Keep the old field value live through register reuse and an aliasing store.
  `
    function mix(a, b, p, x) {
      let saved = b.x
      ${Array.from({ length: 24 }, (_, i) => `x = (x + p.x) * p.y - ${i + 1}`).join('\n      ')}
      a.x = x
      return saved + b.x
    }
    let a = { x: 2 }, b = { x: 3 }, p = { x: 0.25, y: 0.5 }, s = 0
    for (let i = 0; i < 500; i++) s += mix(a, i & 1 ? a : b, p, i)
    p.x = '2'
    console.log([s, mix(a, a, p, 2), mix(a, b, p, 5), a.x, b.x].join())
  `,
  // Loop registers for doubles and integers in optimized functions.
  `
    var ga = []; for (var i = 0; i < 64; i++) ga.push(i * 7 & 255)
    function x(n) { let t = 0; for (let i = 0; i < n; i++) t ^= ga[i & 63] + i; return t }
    function w(n, k) { let t = k, u = 0; for (let i = 0; i < n; i++) { t = t + ga[i & 63] + i; u += t & 1023; if (i == 40) t = k * i } return t + u }
    function m(n) { let t = 0, u = 0; for (let i = 0; i < n; i++) { t += ga[i & 63] * 2; u += t; if (i % 50 == 49) u = Math.floor(u / 3) } return t + u }
    function o(n, s) { let t = 1; for (let i = 0; i < n; i++) { t = (t << 1 | 1) + i; t = t >>> s } return t }
    for (var k = 0; k < 200; k++) console.log([x(k), w(k, 2147483000), w(k, 0.5), w(k, k < 150 ? 3 : 'a'), m(k), o(k, k & 3), o(k, -1)].join())
    ga[5] = 0.5; ga[9] = 'z'; ga[11] = { valueOf() { ga[12] = 4294967296; return -1 } }; ga.length = 60
    for (var k = 60; k < 70; k++) console.log([x(k), w(k, 7), m(k)].join())
  `,
  // An arrow function keeps the receiver of its scope in optimized code.
  `
    class C { constructor(k) { this.k = k }
      m(n) { const g = x => x + this.k; let t = 0; for (let i = 0; i < n; i++) t += g(i); return t }
      h(n) { const g = () => { let t = 0; for (let i = 0; i < n; i++) t += this.k * i; return t }; let s = 0; for (let j = 0; j < 100; j++) s += g(); return s } }
    console.log([new C(3).m(1000), new C('a').m(3), new C(0.5).h(50), new C(2).h.call({ k: 5 }, 9)].join())
  `,
  // A loop body without braces can still capture each binding.
  `
    var fs = []
    for (let i = 0; i < 3; i++) if (i != 1) fs.push(() => i)
    for (let i = 0; i < 3; i++) for (let j = 0; j < 2; j++) fs.push(() => i * 10 + j)
    for (let i = 0; i < 3; i++) while (true) { fs.push(function() { return i }); break }
    for (let i = 0; i < 3; i++) if (i) fs.push(() => -i); else fs.push(() => i + 100)
    for (let i = 0; i < 3; i++) if (i) fs.push(eval('() => i * 2'))
    function f(a, n) { let t = 0; for (let i = 0; i < n; i++) if (a[i] > 100) t++; return t }
    const g = (a, n) => { let t = 0; for (let r = 0; r < 2; r++) for (let i = 0; i < n; i++) t += a[i]; return t }
    var a = []; for (var i = 0; i < 300; i++) a.push(i)
    var s = 0; for (var k = 0; k < 100; k++) s += f(a, 300) + g(a, 300)
    console.log(fs.map(f => f()).join() + ' ' + s)
  `,
  // A bitwise operation takes the low 32 bits of an int32 sum that overflows.
  `
    function a(n) { let s = 0; for (let i = 0; i < n; i++) s = (s + i) | 0; return s }
    function b(n) { let s = 1; for (let i = 0; i < n; i++) s = (s + i + 2147483647) >>> 1; return s }
    function c(n) { let x = 1, y = 3; for (let i = 0; i < n; i++) { x = (x - y) ^ i; y = (y + x) & -2 } return x + y }
    function d(n) { let s = 1; for (let i = 0; i < n; i++) s = ((s + 2147483647) ^ i) + 1; return s }
    console.log([a(100000), b(70000), c(70000), d(1000)].join())
  `,
  // Each typed array kind caches its inherited length getter.
  `
    var a = new Uint8Array(8), b = new Int32Array(9), out = []
    function g(x) { return x.length }
    for (let i = 0; i < 50; i++) { g(a); g(b) }
    out.push(g(a), g(b))
    Object.defineProperty(Int32Array.prototype, 'length', { get() { return 77 }, configurable: true })
    out.push(g(a), g(b))
    delete Int32Array.prototype.length
    class U extends Uint8Array { get length() { return 5 } }
    var u = new U(3)
    out.push(g(a), g(b), g(u), g(a), g(u))
    var T = Object.getPrototypeOf(Uint8Array.prototype), d = Object.getOwnPropertyDescriptor(T, 'length')
    Object.defineProperty(T, 'length', { get() { return 42 }, configurable: true })
    out.push(g(b), g(new Float64Array(2)))
    Object.defineProperty(T, 'length', d)
    out.push(g(b), g(new Float64Array(2)), g(new Uint8ClampedArray(7)))
    console.log(out.join())
  `,
  // Linked loads and stores follow fields that moved to a value vector.
  `
    function mk(n, extra) { const o = {}; for (let i = 0; i < n; i++) o['f' + i] = i; o.x = n; o.y = 1; if (extra) o.z = 5; return o }
    function get(o) { return o.x + o.y }
    function put(o, v) { o.x = v; o.y = v + 1 }
    var A = [mk(2), mk(12), mk(70), mk(3, 1), mk(30, 1), mk(200), { y: 2, x: 7 }], s = 0
    for (let r = 0; r < 300; r++) {
      for (let k = 0; k < A.length; k++) { const o = A[(k * (r % 5 + 1)) % A.length]; s += get(o); if (r % 7 == 3) put(o, r + k); s += get(o) }
      const o = A[r % A.length]; for (let j = 0; j < 70; j++) { s += get(o); put(o, j) }
      if (r == 150) { A[1].extra = 1; delete A[2].f3; Object.defineProperty(A[5], 'x', { get() { return 1000 }, set(v) { this.q = v }, configurable: true }) }
    }
    console.log(s + ' ' + A.map(o => o.x + ':' + o.y).join())
  `,
  // A switch keeps TDZ checks only for bindings of its own earlier clauses.
  `
    function run(n) { let s = 0; for (let i = 0; i < n; i++) { switch (i & 3) { case 0: s += 1; break; case 1: s ^= i; break; default: s -= 2 } } return s }
    function tdz(x) { let q = 5; switch (x) { case 0: let a = 1; case 1: function g() { return a } try { switch (2) { case 2: return g() + a } } catch (e) { return e.name + q } } }
    let t = 0; switch (0) { case 0: for (let i = 0; i < 3; i++) { switch (i) { case 1: t += i } } }
    console.log(run(100) + ' ' + run(5000) + ' ' + tdz(1) + ' ' + tdz(0) + ' ' + t)
  `,
  // Hot appends through properties, elements and closures read back each step.
  `
    const o = { s: '' }, a = [''], parts = ['ab', '\\ud83d', '\\ude00', 'é', '\\u0000', 'x'.repeat(40)]
    let c = '', k = 0, h = 0
    const add = p => { c = c + p }
    for (let i = 0; i < 30000; i++) {
      const p = parts[i % 6]
      o.s += p; a[0] = a[0] + p; add(p)
      k += o.s.length + a[0].length
      if (i % 97 == 0) h = (h * 31 + o.s.charCodeAt(i) + c.codePointAt(i >> 1) + (a[0][i] === c[i])) | 0
    }
    console.log([k, h, o.s === a[0], c === o.s, o.s.slice(-50).length, c.indexOf('\\ud83d\\ude00')].join(' '))
  `,
  // Cached inherited and absent reads follow every change of the prototypes.
  `
    const out = []
    function rd(o) { return o.zz }
    function rk(o) { return o.kk }
    function spin(o, f = rd) { let r; for (let i = 0; i < 300; i++) r = f(o); return r }
    function A() { this.a = 1; this.b = 2 }
    A.prototype.m = 1
    const a = new A, b = new A
    out.push(spin(a))
    a.zz = 5; out.push(spin(a), spin(b))
    A.prototype.zz = 6; out.push(spin(a), spin(b))
    A.prototype.zz = 7; out.push(spin(b))
    delete A.prototype.zz; out.push(spin(a), spin(b))
    Object.prototype.zz = 8; out.push(spin(b)); delete Object.prototype.zz; out.push(spin(b))
    Object.defineProperty(A.prototype, 'zz', { get() { return this.b * 10 }, configurable: true }); out.push(spin(b))
    delete A.prototype.zz; out.push(spin(b))
    Object.defineProperty(A.prototype, 'zz', { value: 9, writable: false, configurable: true }); out.push(spin(b))
    delete A.prototype.zz
    Object.setPrototypeOf(b, { zz: 11 }); out.push(spin(b)); Object.setPrototypeOf(b, A.prototype); out.push(spin(b))
    Object.defineProperty(b, 'zz', { get() { return 12 }, configurable: true }); out.push(spin(b))
    function B() { this.x = 1 }
    function C() { B.call(this); this.y = 2 }
    function T() { this.constructor = C; this.kk = 20 }
    T.prototype = B.prototype; C.prototype = new T
    const c = new C, c2 = new C
    out.push(spin(c), spin(c, rk))
    C.prototype.kk = 21; out.push(spin(c, rk))
    C.prototype.zz = 22; out.push(spin(c), spin(c2))
    delete C.prototype.zz; out.push(spin(c))
    B.prototype.zz = 23; out.push(spin(c)); B.prototype.zz = 24; out.push(spin(c2))
    Object.defineProperty(C.prototype, 'kk', { get() { return 25 }, configurable: true }); out.push(spin(c, rk))
    delete C.prototype.kk; out.push(spin(c, rk))
    C.prototype.kk = 26; out.push(spin(c, rk))
    for (let i = 0; i < 40; i++) C.prototype['p' + i] = i
    out.push(spin(c, rk), spin(c))
    Object.setPrototypeOf(C.prototype, { zz: 27 }); out.push(spin(c), spin(c2))
    Object.freeze(c2); out.push(spin(c2))
    class P0 { constructor() { this.v = 1 } } class P1 extends P0 {} class P2 extends P1 {} class P3 extends P2 {} class P4 extends P3 {} class P5 extends P4 {}
    const d = new P5; out.push(spin(d)); P2.prototype.zz = 30; out.push(spin(d)); P4.prototype.zz = 31; out.push(spin(d)); delete P4.prototype.zz; out.push(spin(d)); delete P2.prototype.zz; out.push(spin(d))
    let deep = new P5; for (let i = 0; i < 12; i++) { const o = Object.create(Object.getPrototypeOf(deep)); deep = Object.create(o); deep.w = i }
    function mk() { const o = Object.create(deep); o.q = 1; return o }
    const e = mk(); out.push(spin(e)); P0.prototype.zz = 32; out.push(spin(e)); delete P0.prototype.zz
    function N() { this.n = 1 } N.prototype = Object.create(null); N.prototype.t = 1
    const n = new N; out.push(spin(n)); N.prototype.zz = 40; out.push(spin(n))
    function Q() { this.n = 1 } let hits = 0; Q.prototype = new Proxy({}, { get(t, k) { hits++; return k === 'zz' ? 41 : undefined } })
    const q = new Q; out.push(spin(q), hits)
    function R() { this.n = 1 } R.prototype = [1, 2]; R.prototype.zz = 42; const r = new R; out.push(spin(r)); R.prototype.zz = 43; out.push(spin(r))
    function F() { this.n = 1 } F.prototype = function () {}; const f = new F; out.push(spin(f)); Function.prototype.zz = 44; out.push(spin(f)); delete Function.prototype.zz; out.push(spin(f))
    const os = []; for (let k = 0; k < 20; k++) { const o = new A; for (let j = 0; j < k; j++) o['f' + j] = j; os.push(o) }
    let t = 0; for (let i = 0; i < 4000; i++) { const o = os[i % 20]; if (o.zz === undefined) t++; if (i % 700 == 0) A.prototype['g' + i] = i; if (i == 2500) A.prototype.zz = 1; const junk = [i, {}, 'x' + i] }
    out.push(t)
    console.log(out.join())
  `,

  // Hot loops read and slice views of long strings, flat or not, ASCII or not.
  `
    const texts = ['abcdefghij'.repeat(3000), 'aé€x\\ud83d\\ude00b\\u0000c'.repeat(3000), 'xy'.repeat(200)]
    let h = 0, n = 0
    for (let r = 0; r < 6; r++) {
      let s = texts[r % 3].slice(r)
      while (s.length > 9) {
        for (let i = 0; i < 4; i++) h = (h * 31 + s.charCodeAt(i) + s.codePointAt(i + 1) + s.charAt(i * 2).length) | 0
        const head = s.substring(0, 3 + (n & 7))
        h = (h + head.length + head.charCodeAt(1) + (s.startsWith(head) ? 1 : 0)) | 0
        s = (n & 3) ? s.slice(7) : s.substr(5, s.length - 6)
        n++
      }
      console.log(h + ' ' + n + ' ' + JSON.stringify(s))
    }
  `,
  // Constructor plans follow prototype, setter and parent changes.
  `
    const out = []
    class A { constructor(x, y) { this.x = x; this.y = y } } class B extends A {}
    class C extends B { f = 1; g = 'g' } class D extends C {}
    function F(x) { this.x = x } class G extends F {}
    const step = i => {
      if (i === 100) Object.defineProperty(A.prototype, 'x', { set(v) { out.push('setA' + v) }, configurable: true })
      if (i === 101) delete A.prototype.x
      if (i === 200) Object.defineProperty(Object.prototype, 'y', { set(v) { out.push('setO' + v) }, configurable: true })
      if (i === 201) delete Object.prototype.y
      if (i === 300) Object.defineProperty(C.prototype, 'g', { set(v) { out.push('setC' + v) }, configurable: true })
      if (i === 301) delete C.prototype.g
      if (i === 400) F.prototype = { z: 1 }
      if (i === 500) Object.setPrototypeOf(B, function (x) { this.q = x })
      if (i === 600) Object.setPrototypeOf(D.prototype, { set f(v) { out.push('setD' + v) } })
    }
    let h = 0
    for (let i = 0; i < 700; i++) {
      step(i)
      for (const o of [new B(i, i + 1), new D(i), new G(i), new B(i)]) h = (h * 31 + JSON.stringify(o).length + Object.keys(o).join().length + ('z' in o)) | 0
    }
    console.log(out.join(' ') + ' ' + h)
  `,
  // Hot functions keep the blocks of the loop compilers and take typed arrays, strings and other values through the same loops.
  `
    const out = []
    function a(o, d, x, y) { var s = 0, t = 0; for (var i = 0; i < o.d.length; i++) { s += i * o.d[i]; s = s % 1000; t += d[i] & 3 } return s + ':' + t }
    function b(d, x, y) { var s = 0; for (var i = 0; i < x; i++) { s += d[i] } return s }
    function c(d, x, y) { var s = 0, u = ''; for (var i = 0; i < d.length; i++) { if (i % 3 == y) u += d[i]; else s = (s + d[i] * y) % 97 } return s + u }
    function e(x, y) { var s = 0; for (var i = 0; i < x; i++) { s += (i % 7) + (i % y) - ((i + 0.5) % 3) + ((-i) % 5) } return s }
    function g(n) { const r = []; for (var i = 0; i < n; i++) { r.push(i) } var s = 0; for (var j = 0; j < r.length; j++) { s += r[j] } return s }
    const mk = [() => [1, 2, 3, 4, 5, 6, 7, 8, 9, 10], () => new Uint8Array([9, 8, 7, 6, 5, 4, 3, 250, 255]), () => new Float64Array([1.5, -2, 3e9, 0, NaN, 7]), () => [1, , 3, '4', 5.5, -0, 7], () => new Int32Array([5, -6, 7, -8, 2147483647])]
    for (let k = 0; k < 400; k++) {
      const d = mk[(k / 70 | 0) % 5](), o = { d }
      const r = [a(o, d, 5, k & 3), b(d, k % 8, 0), c(d, 0, k % 4), e(k % 9, (k & 7) - 2), g(k % 6)].join()
      if (k % 35 < 3) out.push(r)
    }
    console.log(out.join('\\n'))
  `,
  // Calls of functions kept in own properties skip the method cache but stay exact.
  `
    var out = [];
    function G(k) { this.k = k; this.h = this.f; this.z = function () { return this.k * 2 }; this.arrow = (a) => a + this.k; this.two = function (a, b) { return a + b + this.k } }
    G.prototype.f = function (a) { return a + this.k };
    G.prototype.run = function (n) { var r = 0; for (var i = 0; i < n; i++) { r += this.h(i) + this.z() + this.arrow(i) + this.two(i, 1) } return r };
    G.prototype.tail = function (a) { return this.h(a) };
    G.prototype.tail0 = function () { return this.z() };
    var g = new G(3);
    for (var i = 0; i < 50; i++) out.push(g.run(40), g.tail(i), g.tail0());
    // replace the value, same layout
    g.h = function (a) { return -a };
    out.push(g.run(10), g.tail(5));
    g.h = function () { return arguments.length };
    out.push(g.run(10), g.tail(5));
    g.h = function (a, b, c) { return b === undefined ? 7 : 8 };
    out.push(g.run(10), g.tail(5));
    g.z = function (a) { return a === undefined ? 1 : 2 };
    out.push(g.run(10), g.tail0());
    // non-callable values
    for (var v of [1, null, undefined, "s", {}, Symbol.iterator]) { g.h = v; try { g.run(3); out.push("no throw") } catch (e) { out.push(e instanceof TypeError) } try { g.tail(3); out.push("no throw") } catch (e) { out.push(e instanceof TypeError) } }
    // natives, bound, proxies, classes, generators, async
    g.h = Math.abs; out.push(g.run(5));
    g.h = function (a) { return this === g }.bind(null); out.push(g.run(5));
    g.h = new Proxy(function (a) { return a + 1 }, {}); out.push(g.run(5));
    g.h = class { }; try { g.run(2); out.push("no throw") } catch (e) { out.push(e instanceof TypeError) }
    g.h = function* (a) { yield a }; try { out.push(typeof g.h(1).next, String(g.run(2))) } catch (e) { out.push(String(e)) }
    g.h = async function (a) { return a }; out.push(g.tail(1) instanceof Promise);
    // strict and sloppy this
    g.h = function (a) { "use strict"; return this === g ? 1 : 0 }; out.push(g.run(5));
    // getter replaces the slot
    var g2 = new G(4); var n = 0;
    Object.defineProperty(g2, "h", { get() { n++; return function (a) { return a * 100 } }, configurable: true });
    out.push(g2.run(5), n);
    delete g2.h; try { g2.run(2); out.push("no throw") } catch (e) { out.push(e instanceof TypeError) } g2.h = g2.f; out.push(g2.run(5));
    delete g2.z; try { g2.run(2); out.push("no throw") } catch (e) { out.push(e instanceof TypeError) }
    // many layouts at one site
    function call(o, a) { return o.m(a) }
    function call0(o) { return o.m() }
    var objs = [{ m(a) { return a } }, { x: 1, m(a) { return a + this.x } }, { x: 1, y: 2, m: function (a) { return a + this.y } }, { m: (a) => a * 2 }, Object.create({ m(a) { return -a } }), { m: Math.sqrt }, new (class { m(a) { return a + 5 } })];
    for (var i = 0; i < 300; i++) { var o = objs[i % objs.length]; out.push(call(o, i), String(call0(o))) }
    // primitives and arrays as receivers with own-looking names
    var arr = [1, 2, 3]; arr.m = function (a) { return this.length + a }; var s = Object("str"); s.m = function (a) { return this.length + a };
    for (var i = 0; i < 40; i++) out.push(call(arr, i), call(s, i), call0(arr));
    // large object with over 64 fields
    var big = {}; for (var i = 0; i < 80; i++) big["f" + i] = i; big.m = function (a) { return this.f79 + a };
    for (var i = 0; i < 40; i++) out.push(call(big, i), call0(big));
    // frozen, sealed, null prototype
    var fr = Object.freeze({ k: 2, m(a) { return this.k + a } }), np = Object.create(null); np.m = function (a) { return a };
    for (var i = 0; i < 40; i++) out.push(call(fr, i), call(np, i));
    // recursion and deep stack through own calls
    var rec = { d(n) { return n ? this.d(n - 1) + 1 : 0 } };
    out.push(rec.d(2000));
    try { var inf = { d(n) { return this.d(n + 1) + 1 } }; inf.d(0); out.push("no throw") } catch (e) { out.push(e instanceof RangeError) }
    // arguments evaluated before the callee is read, callee read before arguments? (property read happens first)
    var log = []; var ob = { get m() { log.push("get"); return function (a) { log.push("call"); return a } } };
    function ord(o) { return o.m((log.push("arg"), 1)) }
    for (var i = 0; i < 3; i++) ord(ob); out.push(log.join());
    var ob2 = { m: function (a) { return a } };
    function ord2(o) { return o.m((o.m = function () { return "new" }, 1)) }
    out.push(ord2(ob2), ord2(ob2));
    console.log(out.join("|"))
  `,
  // Loose equality of booleans is inline. Other pairs still coerce.
  `
    var vals=[true,false,0,1,-0,NaN,"","0","1","true","false",null,undefined,[],[0],[1],{},{valueOf(){return 1}},{valueOf(){return false}},Symbol(),0n,1n,2,"2",new Boolean(false),new Boolean(true)];
    var out=[];
    function eq(a,b){return a==b} function ne(a,b){return a!=b} function se(a,b){return a===b} function sn(a,b){return a!==b} function is(a,b){return Object.is(a,b)}
    function br(a,b){if(a==b)return 1;if(a!=b)return 2;return 3}
    for(var k=0;k<3;k++)for(var a of vals)for(var b of vals){var r;try{r=""+(+eq(a,b))+(+ne(a,b))+(+se(a,b))+(+sn(a,b))+(+is(a,b))+br(a,b)}catch(e){r="T"}out.push(r)}
    function t1(o){var n=0;for(var i=0;i<50;i++){if(o.f()==false)n++;if(o.g()!=true)n+=2;if(o.f()==true)n+=4;if(o.h==false)n+=8;if(false==o.h)n+=16;if(o.z==false)n+=32}return n}
    var o={f(){return true},g(){return false},h:false,z:0};for(var k=0;k<50;k++)out.push(t1(o));
    console.log(out.join(""))
  `,
  // A method call on an array element reads a dense element inline.
  `
    var out=[];
    function f(a,i,x){return a[i](x)} function g(a,i){return a[i]()} function h(a,i,x,y){return a[i](x,y)}
    var fs=[function(x){return this.length+":"+x},function(){return arguments.length},(x)=>x*2,Math.abs,function(x,y){return this===A?x+y:-1}];
    var A=fs;var holes=[,function(){return 1},,];holes.__proto__=[function(){return "proto0"},,function(){return "proto2"}];
    var obj={0:function(){return this===obj},1:function(x){return x},length:2,k:function(){return "k"}};
    var ta=new Uint8Array(4);
    var str="abc";
    for(var k=0;k<3;k++){
      for(var i of [0,1,2,3,4,-1,5,1.5,"1","k",NaN,2**32,-0,null,undefined,"length"]){
        for(var a of [A,holes,obj,ta,str,[],null]){var r;try{r=String(f(a,i,7))+";"+String(g(a,i))+";"+String(h(a,i,3,4))}catch(e){r=e.constructor.name}out.push(r)}
      }
      var grow=[];for(var j=0;j<40;j++){grow.push(function(){return this.length});out.push(g(grow,j))}
      var del=[function(){return 1},function(){return 2}];out.push(g(del,1));delete del[1];try{g(del,1);out.push("no")}catch(e){out.push(e instanceof TypeError)}del.length=0;try{g(del,0);out.push("no")}catch(e){out.push(e instanceof TypeError)}
      var fz=Object.freeze([function(){return Object.isFrozen(this)}]);out.push(g(fz,0));
      var sub=new (class extends Array{})(function(){return this.constructor!==Array});out.push(g(sub,0));
      var getter=[1];Object.defineProperty(getter,0,{get(){return function(){return "got"}}});out.push(g(getter,0));
      var args=(function(){return arguments})(function(){return this.length},2);out.push(g(args,0));
    }
    console.log(out.join("|"))
  `,
  // Prefix updates of a named property use a field cache like the postfix form.
  `
    var out=[];
    function P(){this.a=1;this.b=2.5;this.s="7";this.n=null;this.u=undefined;this.big=10n;this.o={valueOf(){return 3}};this.t=true}
    P.prototype.z=40;
    function t1(p){return [++p.a,--p.b,++p.s,--p.n,++p.u,++p.big,--p.o,++p.t,++p.z,--p.missing,p.a,p.b,p.s,p.n,String(p.u),p.big,p.o,p.t,p.z,String(p.missing)].map(String).join()}
    for(var k=0;k<4;k++){out.push(t1(new P));var q=new P;out.push(t1(q),t1(q))}
    // this, chains, parens, computed keys, strict mode, frozen, getters and setters, proxies
    function Q(){this.c=5;this.in={x:1,y:{z:2}}}
    Q.prototype.m=function(){var r=0;if(--this.c==0){this.c=5;r++} r+=++this.in.x + --this.in.y.z + ++(this.c) + --(this.in).x; return r};
    var q=new Q;for(var k=0;k<60;k++)out.push(q.m());
    var log=[];var acc={get v(){log.push("g");return this._v},set v(x){log.push("s"+x);this._v=x},_v:1};
    function t2(o){return ++o.v + --o.v + ++o.v}
    for(var k=0;k<5;k++)out.push(t2(acc));out.push(log.join(""));
    var fr=Object.freeze({x:1});function t3(o){return ++o.x} for(var k=0;k<5;k++)out.push(t3(fr),fr.x);
    function t4(o){"use strict";try{return ++o.x}catch(e){return e instanceof TypeError}} for(var k=0;k<5;k++)out.push(t4(fr),t4({x:k}),t4({get x(){return 1}}));
    var px=new Proxy({x:1},{get(t,k){log.push("G"+String(k));return t[k]},set(t,k,v){log.push("S"+String(k)+v);t[k]=v;return true}});
    function t5(o){return ++o.x} for(var k=0;k<4;k++)out.push(t5(px));out.push(log.join(""));
    function t6(){var o={x:1};with(o){return [++x,++o.x,--o.x].join()}} for(var k=0;k<3;k++)out.push(t6());
    var arr=[1,2,3];function t7(a,i){return ++a[i] + --a.length + ++a["0"]} for(var k=0;k<3;k++)out.push(t7(arr.slice(),1));
    var str="abc";function t8(s){try{return ++s.length}catch(e){return "T"}} for(var k=0;k<3;k++)out.push(t8(str),t8(5),String(t8(true)));
    for(var v of [null,undefined]){try{++v.x;out.push("no")}catch(e){out.push(e instanceof TypeError)}}
    class K{static count=0;#p=1;inc(){return ++K.count + ++this.#p + --this.constructor.count}} var kk=new K;for(var k=0;k<5;k++)out.push(kk.inc());
    function order(){var l=[];var o={get a(){l.push("ga");return {get b(){l.push("gb");return 1},set b(v){l.push("sb"+v)}}}};++o.a.b;--o.a.b;return l.join()} out.push(order(),order());
    var g2={x:1};function loop(o,n){var s=0;for(var i=0;i<n;i++){s+=++o.x;if(--o.x<0)s--; ++o.x} return s} for(var k=0;k<5;k++)out.push(loop(g2,300));
    var late={};function t9(o){return ++o.fresh} out.push(String(t9(late)),String(t9(late)),String(late.fresh));
    console.log(out.join("|"))
  `,
  // charCodeAt reads decoded or ASCII text directly.
  `
    var out=[];
    function mk(n,m){var s="";for(var i=0;i<n;i++)s+=String.fromCharCode(m(i));return s}
    var S=["","a","hello world, this is plain ascii text that is longer than thirty-two bytes",mk(300,i=>i*7&255),mk(100,i=>0x400+i),mk(90,i=>i%5==0?0xd83d:i%5==1?0xde00:65+i%26),mk(40,i=>i<35?65+i%26:233),"x".repeat(70)+"é"+"y".repeat(70),"abc"+"def".repeat(30)];
    var I=[0,1,2,31,32,33,34,35,36,69,70,71,72,99,100,299,300,-1,-0,0.5,1.5,NaN,Infinity,-Infinity,1e10,2**31,2**32,"3",null,undefined,true,{valueOf(){return 2}},[4]];
    function cc(s,i){return s.charCodeAt(i)} function c0(s){return s.charCodeAt()} function cp(s,i){return s.codePointAt(i)} function ca(s,i){return s.charAt(i)}
    function h(s){var t=0;for(var i=0;i<s.length+2;i++)t=(t*31+s.charCodeAt(i))|0;return t}
    for(var k=0;k<3;k++){for(var s of S){for(var i of I){out.push(cc(s,i),cp(s,i),h(ca(s,i)))} out.push(c0(s),h(s))}
      // rope and appended receivers, wrappers, non-strings
      var r=S[2]+S[3];out.push(cc(r,80),cc(r+"!",r.length),cc(Object("abc"),1),String.prototype.charCodeAt.call(12345,2),String.prototype.charCodeAt.call(true,1));
      var g="";for(var i=0;i<60;i++){g+=String.fromCharCode(60+i*3);out.push(cc(g,i),cc(g,i+1),cc(g,0))}
      var arr=[1,2,3];arr.charCodeAt=String.prototype.charCodeAt;out.push(arr.charCodeAt(1));
      for(var v of [null,undefined]){try{String.prototype.charCodeAt.call(v,0);out.push("no")}catch(e){out.push(e instanceof TypeError)}}
    }
    var saved=String.prototype.charCodeAt;String.prototype.charCodeAt=function(i){return "patched"+i};out.push(cc("abc",1));String.prototype.charCodeAt=saved;out.push(cc("abc",1));
    console.log(out.join("|"))
  `,
  // A decoded view of one string survives length reads and appends of others.
  `
    var out=[];
    function mk(n,m){var s="";for(var i=0;i<n;i++)s+=String.fromCharCode(m(i));return s}
    var S=[mk(300,i=>i*7&255),mk(300,i=>32+(i&63)),mk(200,i=>0x400+i),mk(150,i=>i%5==0?0xd83d:i%5==1?0xde00:65+i%26),mk(40,i=>200+i),mk(31,i=>250),mk(33,i=>251),"",mk(5000,i=>i&1?233:97)];
    function sum(s){var t=0;for(var i=0;i<s.length;i++)t=(t*31+s.charCodeAt(i))|0;return t}
    function idx(s){var t="";for(var i=0;i<s.length;i+=7)t+=s[i];return t.length+":"+sum(t)}
    for(var k=0;k<4;k++){
      for(var a of S)for(var b of S){
        // alternate indexing, length, append, slice between two strings
        var t=0,u="";
        for(var i=0;i<Math.min(a.length,60);i++){t+=a.charCodeAt(i);t+=b.length;u+=a[i];if(i<b.length)t+=b.charCodeAt(b.length-1-i);t+=u.length;if(i%9==0)u=""; t+=a.codePointAt(i)|0}
        out.push(t,sum(a.slice(3,20)),a.indexOf(b.slice(0,3)),idx(b),a.at(-1)===a[a.length-1],sum(a.substring(1,4)+b.charAt(2)))
      }
      // append in place to a viewed string
      var g=mk(100,i=>180+i%60);var h=0;
      for(var i=0;i<50;i++){h+=g.charCodeAt(i)+g.charCodeAt(g.length-1);g+=String.fromCharCode(300+i);h+=g.length;h+=g.charCodeAt(g.length-1)}
      out.push(h,sum(g));
      var g2=mk(100,i=>180+i%60),g3=g2;for(var i=0;i<20;i++){h+=g2.charCodeAt(99);g2+="é";h+=g3.length+g3.charCodeAt(99)+g2.charCodeAt(g2.length-1)}
      out.push(h,sum(g2),sum(g3),g3.length);
    }
    console.log(out.join("|"))
  `,
  // parseInt of a number of ordinary size truncates it.
  `
    var out=[];
    var vals=[0,-0,1,-1,8,8.5,-8.5,0.5,-0.5,0.999999,1e-6,-1e-6,9.99e-7,1e-7,-1e-7,5e-324,1e20,1e21,-1e21,1.5e21,123456789012345680000,999999999999999900000,2**31,2**32+0.5,-(2**53),2**53+2,1.7976931348623157e308,NaN,Infinity,-Infinity,4294967295.9,-0.0000019,0.000001,"8","0x10","  12px",null,undefined,true,[7],{valueOf(){return 3}},{toString(){return "42.9"}},10n];
    function f(v){return parseInt(v)} function g(v,r){return parseInt(v,r)} function h(o){return parseInt(o.n)+1}
    for(var k=0;k<3;k++)for(var v of vals){var a;try{a=f(v)}catch(e){a="T"} out.push(Object.is(a,-0)?"-0":String(a));
      for(var r of [undefined,10,0,16,2,32,37,1,"10",null,10.5,-0]){try{a=g(v,r)}catch(e){a="T"} out.push(Object.is(a,-0)?"-0":String(a))}
      try{a=h({n:v})}catch(e){a="T"} out.push(String(a))}
    console.log(out.join("|"))
  `,
  // Indexing a string that alternates with another, or a rope, keeps its decoded text.
  `
    var out=[];
    for(var r=0;r<3;r++){
      var s="";for(var i=0;i<300;i++)s+=String.fromCharCode(200+i%50);
      var x=0;for(var i=0;i<300;i++)x+=s.charCodeAt(i);
      for(var j=0;j<40;j++){s+=String.fromCharCode(300+j);x+=s.charCodeAt(s.length-1)+s.charCodeAt(j)+s.length;if(s.charAt(300+j)!==String.fromCharCode(300+j))x=-1e9}
      out.push(x,s.length,s.slice(-3).length,s.indexOf(String.fromCharCode(339)));
      var big="";for(var i=0;i<5000;i++)big+=String.fromCharCode(i*7&255);
      var u=0;for(var k=0;k<30;k++){var a=big.substring(k,2000+k),b=big.substring(100+k,160+k)+big.substring(200+k,260+k);
        for(var i=0;i<a.length;i+=7)u+=a.charCodeAt(i)^b.charCodeAt(i%120)^big.charCodeAt(i+k);
        u+=String(a.charCodeAt(2000))+String(b.charCodeAt(-1))+a.charCodeAt(1999)+b.charCodeAt(119);u=u.length+ +u.slice(0,6)}
      out.push(u);
    }
    console.log(out.join())
  `,
  // Typed array loops in optimized code: integer indexes and values, all kinds.
  `
    var out=[];
    function st(a,n,v){for(var i=0;i<n;i++){a[i]=i&v}return a[n-1]}
    function st2(a,n){var r=0;for(var i=-2;i<n;i++){r=i*3+1;a[i]=r;a[i+1]=r>>1;a[i|1]=r+i}return r}
    function st3(a,n,d){var s=0;for(var i=0;i<n;i+=d){a[i]=i+2147483640;s+=a[i]}return s}
    function ld(a,n){var s=0;for(var i=n;i>=-1;i--){var v=a[i];s+=v===undefined?1000:v}return s}
    function mix(a,b,n){var s=0;for(var i=0;i<n;i++){b[i]=a[i]+i;a[(i*7)&63]=b[i]>>>1;s^=b[i&15]}return s}
    function G(){this.t=new Int16Array(64);this.u=new Uint32Array(64)}
    G.prototype.m=function(){var r=1,L=0x7fff,S=0;for(var x=0;x<64;++x){r=1-(L&1);this.t[32|(x&31)]=r*x*1000;this.u[x]=r-x;S=L>>1;L=S|(((S^L)&1)<<14)}return this.t[40]+this.u[3]};
    var kinds=[Int8Array,Uint8Array,Uint8ClampedArray,Int16Array,Uint16Array,Int32Array,Uint32Array,Float32Array,Float64Array,Array];
    for(var r=0;r<40;r++)for(var K of kinds){var a=new K(64),b=new K(64);
      var x=[st(a,64,r),st2(a,60),st3(a,64,1+r%3),ld(a,64),mix(a,b,64),ld(b,70),new G().m()];
      if(r%13==0)out.push(K.name+":"+x.join())}
    var a=new Int8Array(8);out.push(st(a,20,255),a.join(),st2(a,30),a.join());
    console.log(out.join("|"))
  `,

  // Loops with more than one recognizer block still reach the optimizer.
  `
    var out=[];
    function w1(a,n){var s=0;for(var i=0;i<n;i++){a[i]=i&1}return s}
    function w2(a,n){var i=0;while(i<n){if(a[i]>5){i+=2;continue}a[i]=i*2;i++}return i}
    function w3(a,n){for(var i=0;i<n;i++){if(i&1)continue;a[i]=i}return a[n-2]}
    function w4(a,n){var s=0;for(var i=0;i<n;i++){for(var j=0;j<3;j++)s+=a[i]|j;a[i]=s&7}return s}
    function w5(a,n){var i=0;do{a[i]=a[i]+1;if(a[i]>3)break}while(++i<n);return i}
    var mk=[n=>new Int8Array(n),n=>new Float64Array(n),n=>{var a=[];for(var i=0;i<n;i++)a[i]=i%9;return a},n=>{var a=[];for(var i=0;i<n;i++)a[i]=i%2?i:"s"+i;return a},n=>new Array(n)];
    for(var r=0;r<70;r++)for(var k=0;k<mk.length;k++){var a=mk[k](40);
      var x=[w1(a,40),w2(a,38),w3(a,40),w4(a,40),w5(a,40),w1(a,45)];
      if(r%23==0)out.push(k+":"+x.join()+":"+Array.prototype.slice.call(a,0,6).join())}
    console.log(out.join("|"))
  `,
  // A loop variable that is written before it is read needs no value on entry.
  `
    var out=[];
    function a1(n){var r=1,L=0x7fff,S=0x3fff,t=0;for(var x=0;x<n;++x){r=1-(L&1);t+=r;S=L>>1;L=S|(((S^L)&1)<<14)}return [t,r,L,S,x].join()}
    function a2(n){var r="s",q,t=0;for(var x=0;x<n;x++){r=x*2;q=r+1;t+=q}return [t,r,q].join()}
    function a3(n,c){var r={},q=null,t=0;for(var x=0;x<n;x++){if(x==c)t+=String(r)+q;r=x*0.5;q=x|0}return [t,r,q].join()}
    function a4(n){var r,t=0;for(var x=0;x<n;x++){for(var y=0;y<3;y++){r=x+y;t+=r}}return [t,r].join()}
    function a5(n){var r=undefined,t=0;for(var x=0;x<n;x++){t+=x;if(x>n)r=1}return [t,String(r)].join()}
    for(var k=0;k<80;k++){var x=[a1(50),a2(20),a3(30,k==70?5:-1),a3(30,0),a4(9),a5(12),a1(0),a2(0)];if(k%26==0)out.push(x.join("/"))}
    console.log(out.join("|"))
  `,
  `
    function G(){this.t=null}
    G.prototype.init=function(){
      var randomFactor=1;this.t=new Int8Array(0x80000);var LSFR=0x7FFF,LSFRShifted=0x3FFF;
      for(var index=0;index<0x8000;++index){randomFactor=1-(LSFR&1);
        this.t[0x08000|index]=randomFactor;this.t[0x10000|index]=randomFactor*2;
        LSFRShifted=LSFR>>1;LSFR=LSFRShifted|(((LSFRShifted^LSFR)&1)<<14)}
      return this.t[0x9000]+this.t[0x17fff]*3+LSFR};
    var g=new G,o=[];
    for(var k=0;k<70;k++){try{o.push(g.init())}catch(e){o.push(e.message)}}
    console.log(o.join())
  `,
  // Cached lookups on native objects and prototypes, and method reads
  // with constant and computed keys.
  `
    var out=[],fs=[function(a){return a+1},function(a){return a*2},,function(){return this.length}];
    function P(){this.v=1}
    P.prototype.a=function(x){return x+this.v};P.prototype.b=function(x){return x-this.v};
    var q=new P(),o={m:function(x){return x+1},k:5},keys=["a","b","m",0,1,"1",3,-1,1.5,4];
    function call(r,k,x){try{return r[k](x)}catch(e){return e.name}}
    for(var i=0;i<400;i++){
      if(i==100)P.prototype.a=function(x){return -x};
      if(i==150)delete P.prototype.b;
      if(i==200)Object.prototype.b=function(){return "ob"};
      if(i==250){Math.PI2=i;String.prototype.charCodeAt=function(){return "cc"};Array.prototype[2]=function(){return "hole"}}
      if(i==300){delete Math.PI2;delete Object.prototype.b;delete Array.prototype[2];Object.setPrototypeOf(q,{a(){return "new"}})}
      var x=[q.a(i),call(q,"b",i),call(q,keys[i%10],i),call(o,keys[i%10],i),call(fs,keys[i%10],i),fs[i&1](i),o.m(i),o["m"](i),
        Math.PI2,Math.PI>3,Math.abs(-i),"abc".charCodeAt(i%4),parseInt(i/7),parseInt(-i/7),parseInt(i*1e19),parseInt(i/1e9),parseInt(i+0.5,i%3?10:16)];
      if(i%50<2)out.push(x.join())
    }
    var s="",t=0;for(var i=0;i<300;i++)s+=String.fromCharCode(97+i%26,0x4e00+i);
    for(var k=0;k<4;k++){for(var i=-1;i<=s.length;i++)t+=s.charCodeAt(i)||0;s+=k;out.push(t,s.length,s.charCodeAt(s.length-1),s.charAt(1),s.at(-2))}
    console.log(out.join("|"))
  `,
  // An inlined constructor must still follow changes to the target and its prototypes.
  `
    function Point(x, y, z) {
      this.x = x; this.y = y; this.z = z
      this.n = null; this.b = true; this.f = false; this.q = 17; this.t = 'text'; this.d = 1.5
    }
    function Other(x) { this.w = 30; return { x: x, n: 33 } }
    function make(x) { return new Point(x, x + 1) }
    function construct(F, x) { return new F(x, x + 1, x + 2) }
    var log = [], hits = 0, sum = 0
    for (var i = 0; i < 8000; i++) {
      if (i === 1000) Object.defineProperty(Point.prototype, 'x', { set: function (v) { hits++; this.alt = v }, configurable: true })
      if (i === 1100) delete Point.prototype.x
      if (i === 2000) Object.defineProperty(Object.prototype, 'y', { set: function (v) { hits++; this.alt = v }, configurable: true })
      if (i === 2100) delete Object.prototype.y
      if (i === 3000) Point.prototype = { t: 'other' }
      if (i === 3200) Object.defineProperty(Point.prototype, 'z', { value: 42, writable: false })
      if (i === 4000) Point.prototype = Object.create(null)
      if (i === 4800) Object.setPrototypeOf(Point.prototype, { set x(v) { hits++; this.alt = -v } })
      if (i === 5500) Point.prototype = Object.create(Object.prototype)
      if (i === 6200) Point.prototype = 5
      if (i === 7100) Point.prototype = Object.create(Object.prototype)
      var p = make(i), q = construct(i > 5000 && i < 5300 ? Other : Point, i)
      p.extra = 8
      sum += (p.x || 0) + (p.y || 0) + (q.z || 0) + (p.alt || 0) + p.extra
      if (i % 300 === 0) log.push([Object.keys(p), p.z === undefined, p.b, p.f, p.t, p.d, p.q, p.n === null, q.z, q.n].join())
    }
    console.log([sum, hits, log.join('/')].join())
  `,
  // A forwarding constructor can lose its initializer or the native apply.
  `
    function Point() { return this.init.apply(this, arguments) }
    function init(x, y) { this.x = x; this.y = y }
    Point.prototype.init = init
    function make(x) { return new Point(x, x + 1) }
    var sum = 0, hits = 0, original = Function.prototype.apply
    function replacement(o, a) { hits++; o.x = a[0] * 2; o.y = a[1] + 10 }
    for (var i = 0; i < 8000; i++) {
      if (i === 500) Point.prototype.init = function (x, y) { return { x: -x, y: y } }
      if (i === 1000) Point.prototype.init = init
      if (i === 1500) init.apply = replacement
      if (i === 2000) delete init.apply
      if (i === 2500) Function.prototype.apply = replacement
      if (i === 3000) Function.prototype.apply = original
      if (i === 3500) Object.defineProperty(Point.prototype, 'init', { get: function () { hits++; return init }, configurable: true })
      if (i === 4000) Object.defineProperty(Point.prototype, 'init', { value: init })
      if (i === 4500) Object.defineProperty(init, 'apply', { get: function () { hits++; return original }, configurable: true })
      if (i === 5000) delete init.apply
      if (i === 5500) Object.setPrototypeOf(init, { apply: replacement })
      if (i === 6000) Object.setPrototypeOf(init, Function.prototype)
      if (i === 6500) Object.defineProperty(Point.prototype, 'x', { set: function (v) { hits++; this.alt = -v }, configurable: true })
      if (i === 7000) delete Point.prototype.x
      if (i === 7500) Point.prototype = { init: replacementInit }
      var p = make(i)
      sum += (p.x || p.alt || 0) + p.y
    }
    function replacementInit(x, y) { this.x = y + 20; this.y = x }
    console.log([sum, hits].join())
  `,
  // A dictionary in the middle of a prototype chain can grow and shadow a cached property.
  `
    function A() { this.n = 1 }
    function B() {}
    function C() {}
    function D() {}
    D.prototype.x = 42
    Object.setPrototypeOf(C.prototype, D.prototype)
    Object.setPrototypeOf(B.prototype, C.prototype)
    Object.setPrototypeOf(A.prototype, B.prototype)
    var a = new A(), b = new A(), hits = 0, out = []
    b.extra = 1
    function read(o) { return o.x }
    function check(o) {
      var sum = 0
      for (var i = 0; i < 2000; i++) sum += o.x + read(i & 1 ? a : b)
      out.push(sum)
    }
    check(a)
    D.prototype.x = 33
    check(a)
    B.prototype.x = 91
    check(a)
    delete B.prototype.x
    check(a)
    Object.defineProperty(C.prototype, 'x', { get: function () { hits++; return this.n }, configurable: true })
    check(a)
    delete C.prototype.x
    check(a)
    for (var i = 0; i < 80; i++) C.prototype['k' + i] = i
    check(a)
    C.prototype.x = 71
    check(a)
    delete C.prototype.x
    check(a)
    D.prototype.m = function () { return this.n + 1 }
    function change(i) {
      if (i === 3000) B.prototype.m = function () { return this.n + 2 }
      if (i === 6000) delete B.prototype.m
    }
    function loop(o) {
      var sum = 0
      for (var i = 0; i < 12000; i++) {
        sum += o.m()
        change(i)
        if (i === 9000) C.prototype.m = function () { return this.n + 3 }
        sum += o.m()
      }
      return sum
    }
    out.push(loop(a))
    Object.setPrototypeOf(B.prototype, { x: 72 })
    check(a)
    Object.freeze(B.prototype)
    check(a)
    console.log([hits, out].join())
  `,
  // Learn more store shapes after compilation. A strict miss must run a proxy trap once.
  `
    function put(o, v) { 'use strict'; return o.x = v }
    function soft(o, v) { return o.x = v }
    function make(n) {
      var o = {}
      ${Array.from({ length: 75 }, (_, i) => `if (n > ${i}) o.f${i} = ${i}`).join('\n      ')}
      o.x = n
      return o
    }
    var a = [{ x: 0 }, { y: 1, x: 0 }, make(75), make(24), { y: 2, z: 3, x: 0 }]
    var sum = 0, calls = 0, hits = 0
    for (var i = 0; i < 20000; i++) {
      var o = a[i < 1000 ? i & 1 : i < 2000 ? i & 3 : i % 5]
      sum += put(o, i) + o.x
    }
    console.log([sum, a[0].x, a[1].x, a[1].y, a[2].x, a[2].f74, a[3].x, a[3].f23, a[4].x].join())
    var p = new Proxy({}, { set: function () { hits++; return false } })
    Object.freeze(a[0])
    Object.defineProperty(a[1], 'x', { set: function (v) { this.y = v; calls++ } })
    for (var j = 0; j < 100; j++) {
      try { put(a[0], j) } catch (e) { if (e instanceof TypeError) sum++ }
      try { put(p, j) } catch (e) { if (e instanceof TypeError) sum += 10 }
      put(a[1], j)
      soft(a[0], j)
      soft(p, j)
    }
    console.log([hits, calls, a[0].x, a[1].y, sum].join())
  `,
  // Shared lookups must distinguish the key and the layout, then read the current value.
  `
    function sum(a) {
      var s = 0
      for (var i = 0; i < 8000; i++) {
        var o = a[i & 7]
        s += o.x * 17 + o.y
      }
      return s
    }
    var hits = 0, proto = { x: 7, y: 70 }, big = {}
    ${Array.from({ length: 75 }, (_, i) => `big.f${i} = ${i}`).join('\n    ')}
    big.x = 8; big.y = 80
    var a = [{ x: 1, y: 10 }, { y: 20, x: 2 }, { v: 0, x: 3, y: 30 }, { x: 4, v: 0, y: 40 },
      { x: 5, y: 50, z: 0 }, { a: 1, b: 2, c: 3, y: 60, x: 6 }, Object.create(proto), big]
    console.log(sum(a))
    a[0].x = 55; big.x = 88; proto.y = 99
    Object.defineProperty(a[3], 'x', { get: function () { hits++; return this.v + 7 } })
    console.log([sum(a), hits].join())
    delete a[1].y
    Object.setPrototypeOf(a[1], proto)
    a[6].y = 42; a[3].v = 11
    console.log([sum(a), hits].join())
    a[3] = new Proxy({ x: 1, y: 2 }, { get: function (o, key) { hits++; return o[key] } })
    console.log([sum(a), hits].join())
  `,
  // Global reads must follow descriptor changes and local bindings.
  `
    function read() { return lateValue + (undefined === void 0 && Infinity > 0 && NaN !== NaN ? 1 : 0) }
    function write() { 'use strict'; lateValue = 12 }
    function shadow(undefined) { return undefined }
    function local() {
      var before = undefined
      eval('var undefined = 19')
      return [before === void 0, undefined].join()
    }
    Object.defineProperty(globalThis, 'lateValue', { value: 2, configurable: true })
    var sum = 0, hits = 0
    for (var i = 0; i < 4000; i++) {
      if (i === 500) {
        try { write() } catch (e) { if (e instanceof TypeError) sum++ }
        lateValue = 20
      }
      if (i === 1000) Object.defineProperty(globalThis, 'lateValue', { value: 3 })
      if (i === 2000) Object.defineProperty(globalThis, 'lateValue', { get: function () { hits++; return 4 } })
      if (i === 3000) {
        delete globalThis.lateValue
        globalThis.lateValue = 5
      }
      sum += read()
    }
    console.log([sum, hits, shadow(7), local(), read()].join())
  `,
  // A compiled inner loop can leave through different edges. Only the return reads last.
  `
    function run(n) {
      var sum = 0, last = 0
      outer: for (var j = 0; j < 5; j++) {
        for (var i = 0; i < n; i++) {
          last = j * n + i
          sum += i
          if (i === 1400) {
            if (j === 1) continue outer
            if (j === 2) break
            if (j === 3) break outer
          }
        }
        sum += 10
      }
      return [sum, last, j, i].join()
    }
    console.log(run(1800))
    console.log(run(1300))
  `,
  // Constant payloads still need fresh arrays. Mixed literals must evaluate every element.
  `
    function small() { return [1, "two", 3, 4, 5, 6, 7, 8, 9, 10, 11.5] }
    function large() { return [${Array.from({ length: 131 }, (_, i) => i)}] }
    function mixed(n) { return [1, 2, 3, { x: n }, function () { return ++n }, [4, 5], , n++] }
    var a = small(), b = large(), c = mixed(10), sum = 0
    for (var i = 0; i < 2000; i++) {
      var x = small(), y = large(), z = mixed(i)
      if (x === a || y === b || z[3] === c[3] || z[4] === c[4] || z[5] === c[5] || 6 in z) throw i
      sum += x[10] + y[130] + z[4]() + z[7]
      x[1] = i; y[130] = i; z[3].x = i; z[5][1] = i
    }
    console.log([sum, a.join(), b[130], c[3].x, c[4](), c[5].join()].join())
  `,
  // Native entries check the actual callee, receiver and argument types after warmup.
  `
    function run(a, s, n) {
      var k = a.push(Math.abs(n))
      return a.pop() + k + s.charCodeAt(0) + Math.max(n, 4) + parseInt(n)
    }
    var a = [], sum = 0, abs = Math.abs, code = String.prototype.charCodeAt
    for (var i = 0; i < 5000; i++) sum += run(a, 'xy', i - 100)
    Math.abs = function (x) { return x + 1 }
    String.prototype.charCodeAt = function () { return 3 }
    console.log([sum, run(a, 'xy', 7), abs(-9)].join())
    a.push = function (x) { this.value = x; return 9 }
    a.pop = function () { return this.value * 2 }
    console.log(run(a, 'xy', -9))
    Math.abs = abs; String.prototype.charCodeAt = code
    var reads = 0, v = { valueOf: function () { reads++; return 65 } }
    var s = 'xy' + String.fromCharCode(0, 233, 55555)
    for (var j = 0; j < 2000; j++) {
      var c = s.charCodeAt(j % 5)
      if (String.fromCharCode(c) !== s.charAt(j % 5)) throw j
    }
    console.log([Math.sqrt(v), Math.min(v, 0), Math.pow(v, 0), String.fromCharCode(v), s.charCodeAt(v), reads].join())
    console.log([1 / Math.max(-0, 0), 1 / Math.min(0, -0), Math.pow(-1, Infinity), Math.pow(NaN, 0),
      Math.max(NaN, 2), 1 / parseInt(-0), parseInt(1e-7), parseInt(1e21), Math.max(1, 2, 3), Math.ceil()].join())
    var b = [1, 2], hits = 0
    Object.defineProperty(b, '1', { configurable: true, get: function () { hits++; return 42 } })
    console.log([b.pop(), b.length, hits].join())
    Object.freeze(b)
    try { b.push(3) } catch (e) { console.log(e.name) }
    try { b.pop() } catch (e) { console.log(e.name) }
  `,
  // An own method cached at a string call must not revive the inherited one.
  `
    const define = Object.defineProperty, proto = String.prototype, old = Object.getOwnPropertyDescriptor(proto, 'charCodeAt')
    const read = (a, b) => a.charCodeAt(b)
    const test = (a, b) => { try { return read(a, b) } catch (e) { return e.name } }
    const own = { toString() { return 'own' } }
    for (let i = 0; i < 400; i++) test('abc', 1)
    delete proto.charCodeAt
    for (const s of [5, '', '12px']) console.log(test(s, 0))
    define(proto, 'charCodeAt', old)
    console.log(test(own, 1))
    define(own, 'charCodeAt', { value: v => v + 1, configurable: true })
    console.log(test(own, 1))
    define(proto, 'charCodeAt', { value: Math.abs, configurable: true })
    console.log([1, 2].map(i => test('é€x', i)).join())
  `,
  // A short-circuit return inside one arm must keep the other arm.
  `
    const o = { x: 1 }
    for (const body of ['if (v) return v === 5 || 7; return 1', 'if (v) return v < 5 && 7; return o', 'if (v != v) return v == 5 || o.x; return v + 1',
      'if (v) { if (o.x) return v === 5 || o; return 2 } return o.x === 1 || 3']) {
      const read = Function('o', 'v', body)
      for (let i = 0; i < 1200; i++) read(o, 0)
      console.log([0, 3, 5, 0, 'a', NaN].map(v => JSON.stringify(read(o, v))).join())
    }
  `,

  // Shorter checks of code that no other case reaches: constructors, prototype
  // chains, arguments objects, wide layouts, class fields and collections.
  `
    function Bag(a) { this.a = a }
    Bag.prototype.size = function() { return this.a.length }
    Bag.prototype.at = function(i) { return this.a[i] }
    function sum(b, skip) {
      var n = 0
      for (var i = 0; i < b.size(); i++) {
        var v = b.at(i)
        if (v != skip) n++
        for (var j = 0; j < b.size(); j++) n += b.at(j)
      }
      for (var k = 0; k < b.size(); k++) n += b.at(k)
      return n
    }
    var b = new Bag([4, 1, 7, 2, 3])
    var calls = 0
    for (var i = 0; i < 800; i++) {
      if (i === 220) b.a.push(5)
      if (i === 320) Object.defineProperty(b.a, 2, {
        get() { calls++; return calls % 7 }
      })
      if (i === 450) Bag.prototype.at = function(j) { calls++; return this.a[j] + 1 }
      if (i === 550) b.size = function() { calls++; return 3 }
      console.log([sum(b, i % 5), calls].join())
    }
  `,
  `
    function Item(x) { this.x = x; this.y = x + 10; this.flag = 1 }
    Item.prototype.pick = function() { return this.flag == 1 ? this.x : this.y }
    function run(o, k) { return o.pick() + k }
    function Other(x) { this.x = x; this.y = x + 8; this.flag = 1 }
    Other.prototype.pick = Item.prototype.pick
    const a = new Item(10), b = new Other(5)
    let hits = 0
    for (let i = 0; i < 2100; i++) {
      const o = i % 2 ? a : b
      if (i > 500) o.flag = (i >> 1) % 2
      if (i === 1350) Object.defineProperty(o, 'y', {
        get() { hits++; return ++o.x }
      })
      if (i === 1600) o.flag = { valueOf() { hits++; return 1 } }
      console.log([run(o, i), hits, o.x].join())
    }
  `,
  `
    function A() { this.x = 1; this.y = 2 }
    function B() { this.y = 3; this.x = 4 }
    function C() { this.x = 5; this.y = 6 }
    function step() { this.x++; return this.x + this.y }
    A.prototype.step = B.prototype.step = step
    C.prototype.step = function() { return this.y++ }
    function run(o, k) { return k + o.step() + o.x }
    const a = new A(), b = new B(), c = new C()
    let hits = 0
    for (let i = 0; i < 2400; i++) {
      if (i === 900) B.prototype.step = function() { hits++; return this.x-- }
      if (i === 1100) B.prototype.step = step
      if (i === 1300) Object.defineProperty(a, 'y', {
        get() { hits++; return this.x++ }
      })
      if (i === 1700) Object.setPrototypeOf(c, A.prototype)
      const o = i % 3 ? (i % 2 ? a : b) : c
      console.log([run(o, i), o.x, hits].join())
    }
  `,
  `
    function Item(x) { this.x = x; this.next = this }
    function Other(x) { this.x = x; this.pad = 1; this.next = this }
    function read() { this.x++; return this.next.x + this.x }
    Item.prototype.read = Other.prototype.read = read
    function call(o, k) { return o.read() + k }
    const a = new Item(1), b = new Other(2)
    let hits = 0
    for (let i = 0; i < 1800; i++) {
      if (i === 600) a.next = b
      if (i === 800) b.next = a
      if (i === 1050) a.next = { get x() { hits++; return a.x++ } }
      if (i === 1400) Object.defineProperty(Other.prototype, 'read', {
        get() { hits++; return read }
      })
      console.log([call(i % 2 ? a : b, i), a.x, b.x, hits].join())
    }
  `,
  `
    function Item(x) { this.x = x }
    Item.prototype.mix = function(a, b, c, d) {
      const old = c
      c = d
      this.x += a
      return this.x + b + old.x * 3 + c.x * 7
    }
    Item.prototype.pick = function(a, b, c) { return this.x + a + b + c.x }
    function run(o, v) { return o.mix(1, 2, v, o) + o.pick(3, 4, v) }
    const o = new Item(1), mix = o.mix
    let hits = 0
    for (let i = 0; i < 1000; i++) {
      const v = i % 4 ? new Item(i) : o
      if (i === 150) o.extra = 1
      if (i === 310) Item.prototype.mix = function(a) { hits++; return a - this.x }
      if (i === 470) Item.prototype.mix = mix
      if (i % 13 === 1 && v !== o) Object.defineProperty(v, 'x', {
        get() { hits++; o.x += 3; return 8 }
      })
      console.log([run(o, v), o.x, hits].join())
    }
  `,
  `
    function Box(x) { this.x = x }
    Box.prototype.read = function(arg) {
      let old = arg
      arg = this
      if (old == null) return arg.x
      this.x++
      return old.x + arg.x
    }
    function call(o, v) { return o.read(v) }
    const o = new Box(1), v = new Box(4)
    for (let i = 0; i < 900; i++) {
      if (i === 210) v.y = 7
      if (i === 470) Object.defineProperty(v, 'x', { get() { return o.x++ } })
      console.log([call(o, i % 3 ? v : o), o.read(), o.x].join())
    }
  `,
  `
    function Item(n) { this.x = n; this.next = null }
    function swap(a, b, c) {
      let first = a.next, second = b.next
      if (second == null) return 0
      let value = first.x, old = a
      a = c
      b.next = c
      a.next = first
      first.x = second.x + 1
      return value + first.x * 3 + second.x * 5 + old.next.x * 7 + a.next.x * 11
    }
    for (let i = 0; i < 1000; i++) {
      let a = new Item(i), b = new Item(-i), c = new Item(7)
      a.next = b
      b.next = i % 7 ? (i % 2 ? a : b) : null
      if (i > 520) c.extra = i
      console.log(swap(a, i % 3 ? b : a, i % 5 ? c : b))
    }
  `,
  `
    function Point() { this.init.apply(this, arguments) }
    function init(x, y) { if (!x) x = 0; this.x = x; this.y = y ? y : 0 }
    Point.prototype = { init }
    function make() { return new Point(0, 3) }
    function edge() { return new Point(-0, NaN) }
    let calls = 0
    for (let i = 0; i < 1000; i++) {
      if (i === 210) init.apply = function(p) { calls++; p.x = 6 }
      if (i === 350) delete init.apply
      if (i === 500) Point.prototype.init = function() { calls++; this.y = 2 }
      if (i === 630) Point.prototype.init = init
      if (i === 800) Object.defineProperty(Point.prototype, 'init', {
        get() { calls++; return init }
      })
      const a = make(), b = edge()
      console.log([1 / a.x, a.y, 1 / b.x, 1 / b.y, calls].join())
    }
  `,
  `
    function Pair(a, b) { this.a = a; this.b = b }
    function Flip(a, b) { this.a = b; this.b = a }
    let C = Pair, calls = 0, writes = 0
    function step(i) { calls++; return i * 2 }
    function make(i) { return new C(new Pair(i, step(i)), i + 1) }
    for (let i = 0; i < 900; i++) {
      if (i === 200) Pair.prototype = { tag: 'p' }
      if (i === 320) Object.defineProperty(Pair.prototype, 'b', {
        set(v) { writes++; this.c = v }, configurable: true
      })
      if (i === 470) delete Pair.prototype.b
      if (i === 610) C = Flip
      if (i === 720) C = Pair
      const p = make(i)
      console.log([JSON.stringify(p), p.tag, calls, writes].join())
    }
  `,
  `
    function Box(v) { this.v = v }
    let C = Box, calls = 0
    function test(x) { if (!(x instanceof C)) return -1; return x.v }
    const a = new Box(3), b = new Box(5)
    for (let i = 0; i < 900; i++) {
      if (i === 200) Box.prototype = {}
      if (i === 300) Object.setPrototypeOf(a, Box.prototype)
      if (i === 420) Object.defineProperty(Box, Symbol.hasInstance, {
        value(x) { calls++; if (!x) throw 'empty'; return x === b }
      })
      if (i === 630) C = function Other() {}
      try { console.log([test(a), test(b), test(null), calls].join()) }
      catch (e) { console.log([e, calls].join()) }
    }
  `,
  `
    let hits = 0
    function Inner(x) { this.v = x }
    function fill(x) {
      hits++
      this.child = new Inner(x)
      if (x % 9 === 0) throw x
      return x % 3 ? x : { result: x }
    }
    function Ignore() { this.fill.apply(this, arguments) }
    function Return() { return this.fill.apply(this, arguments) }
    Ignore.prototype.fill = Return.prototype.fill = fill
    for (let i = 1; i < 200; i++) {
      if (i === 40) fill.apply = function (o, args) { o.v = args[0] + 1; return [hits++] }
      if (i === 60) delete fill.apply
      if (i === 80) Ignore.prototype.fill = function (x) { this.y = x + 2 }
      if (i === 100) Return.prototype = { fill }
      if (i === 120) Object.defineProperty(Return.prototype, 'fill', {
        get() { hits++; return fill }, configurable: true
      })
      if (i === 140) Return.prototype = { fill: class {} }
      if (i === 160) Return.prototype = { fill }
      for (const C of [fill, Ignore, Return]) {
        try {
          const o = i % 7 ? new C(i) : Reflect.construct(C, [i])
          console.log(JSON.stringify([o, o instanceof C, hits]))
        } catch (e) { console.log([e.name || e, hits].join()) }
      }
    }
  `,
  `
    ${[16, 17, 59, 60, 61].map(slots => {
      const vars = Array.from({ length: slots - 2 }, (_, i) => 'v' + i)
      return 'function f' + slots + '(x, y) { var ' +
        vars.map((v, i) => v + '=x+' + i).join(',') + ';' +
        'if (x * x - y > 0) return ' + vars.join('+') + '; return ' + vars.at(-1) + ' }' +
        'for (let i = 0; i < 90; i++) console.log(f' + slots + '(i, i % 2 ? 5 : 9999))'
    }).join('\n')}
  `,
  `
    function call(f, x) { return f(x) }
    function method(o, x) { return o.read(x) }
    function add(x) { return this.base + x }
    function escape(x) { return () => x }
    function fail(x) { throw x }
    function target(x) { return x * 2 }
    function Pair(x) { this.x = x }
    const obj = { base: 5, read: add }
    for (let i = 0; i < 50; i++) {
      console.log([method(obj, i), obj.read(i) + i, call(target, i), call(escape, i)()].join())
      console.log([new Pair(i).x, add.apply(obj, [i]), add.call(obj, i)].join())
      obj.read = escape
      console.log(method(obj, i)())
      obj.read = fail
      try { method(obj, i) } catch (e) { console.log(e) }
      obj.read = Math.floor
      console.log(method(obj, i + 1.5))
      obj.read = add
    }
  `,
  `
    function Pair() {}
    function check(x, ctor) {
      if (!(x instanceof ctor)) return !!(x instanceof ctor)
      if (x instanceof ctor) return !(x instanceof ctor)
      return 7
    }
    const p = new Pair()
    for (let i = 0; i < 20; i++) {
      if (i === 10) Pair.prototype = {}
      if (i === 15) Object.defineProperty(Pair, Symbol.hasInstance, {
        value(x) { console.log('test'); return x && 'yes' }
      })
      for (const x of [p, 0, false, 'str', new Pair()]) console.log(check(x, Pair))
    }
  `,
  `
    function run(bytes, words, out) {
      function scan(n) {
        var i = 0, x = 3, y = 7, sum = 0, prev = 0, saved = 0
        while (true) {
          x = x + bytes[i] | 0
          if (x < 0) break
          prev = y
          saved = prev
          y = words[i] + x | 0
          sum = sum + (prev ^ y) | 0
          out[i] = sum
          i = i + 1 | 0
          if ((i | 0) >= n) break
        }
        console.log([i, x, y, sum, prev, saved, out.join()].join('/'))
      }
      scan(64)
      words[35] = -2147483648
      scan(51)
      bytes = new Int8Array(40).fill(-1, 23)
      scan(60)
      bytes = [1, 2, 3]
      scan(42)
    }
    const a = new Int32Array(64).fill(10)
    run(new Uint8Array(64).fill(5), a, new Int32Array(64))
    run(new Uint8Array(64), a, a)
  `,
  `
    const a = 'abc'.repeat(120), b = '🌺abc'.repeat(70)
    for (const re of [/(.)/dgu, /([ab])/g, /./y]) {
      for (const s of [a, b, b, a]) {
        re.lastIndex = 1
        for (let i = 0; i < 20; i++) {
          const m = re.exec(s)
          console.log(JSON.stringify([m, m?.index, m?.indices, re.lastIndex, re.test(s)]))
          if (!m) break
        }
      }
    }
    const re = /x/g
    const text = 'x'.repeat(524289)
    re.lastIndex = text.length - 2
    console.log([re.test(text), re.test(text), re.test(text), re.lastIndex].join())
  `,
  `
    function A() {}
    A.prototype.read = function () { return this.value }
    A.prototype.add = function (n) { return this.value + n }
    function B() {}
    B.prototype = new A()
    function C() {}
    C.prototype = new B()
    function D(v) { this.value = v }
    D.prototype = new C()
    function read(o) { return o.read() }
    function add(o, n) { return o.add(n) }
    const c = new C()
    c.value = 6
    for (let i = 0; i < 100; i++) {
      if (i === 15) B.prototype.read = function () { return -this.value }
      if (i === 30) delete B.prototype.read
      if (i === 35) B.prototype.add = function (n) { return this.value - n }
      if (i === 50) delete B.prototype.add
      if (i === 45) Object.defineProperty(C.prototype, 'value', {
        set(v) { this.x = v }, get() { return this.x + 2 }, configurable: true
      })
      if (i === 60) delete C.prototype.value
      if (i === 75) Object.setPrototypeOf(C.prototype, { read() { return 7 }, add(n) { return n } })
      if (i === 90) Object.setPrototypeOf(C.prototype, B.prototype)
      const d = new D(i)
      console.log([d.value, read(d), Object.hasOwn(d, 'value'), read(c), add(c, i)].join())
    }
  `,
  `
    let x0x = 7
    function lookup() {
      var ${Array.from({ length: 64 }, (_, i) => `x${i + 10}x = ${i}`).join(', ')}
      { let x0x = x10x + x73x; console.log(x0x) }
      { var alias = x51x }
      function read(code) { return eval(code) }
      console.log([x0x, alias, x25x, read('x10x + x72x + x0x')].join())
    }
    lookup()
  `,
  `
    function Row(n) {
      ${Array.from({ length: 129 }, (_, i) => `this.p${i} = n + ${i}`).join('\n')}
      if (n % 3 === 0) this.left = n
      if (n % 3 === 1) this.right = n
    }
    const rows = Array.from({ length: 24 }, (_, i) => new Row(i))
    for (const row of rows) {
      row.p64 += row.p128
      console.log([row.p0, row.p64, row.left, row.right].join('/'))
      delete row.p63
      console.log(Object.keys(row).slice(-3).join('/'))
    }
  `,
  `
    var a, b, bytes = 19
    function copy() {
      for (var i = 0; i < bytes / 4; ++i) a[i] = b[i]
      return i
    }
    function lengthRead(dst, src, n) {
      for (var i = 0; i < n; i++) dst[i] = src.length[i]
    }
    const buf = new ArrayBuffer(32, { maxByteLength: 64 })
    const data = new Int32Array(buf)
    for (let i = 0; i < 5; i++) {
      data.set([1, 2, 3, 4, 5, 6, 7, 8])
      a = i === 0 ? new Int32Array(8) : data.subarray(i % 2)
      b = data.subarray((i + 1) % 2)
      if (i === 3) buf.resize(16)
      console.log([copy(), a.join(), data.join()].join('/'))
      buf.resize(32)
    }
    lengthRead(data, data.subarray(1), 4)
    console.log(data.join())
  `,
  `
    function run(re, str, index) {
      re.lastIndex = index
      console.log(JSON.stringify([re.exec(str), re.lastIndex]))
    }
    const re = /^a/
    run(re, 'abc', 1)
    run(re, 'b', { valueOf() { re.compile(/b/g); return 0 } })
    Object.defineProperty(re, 'exec', {
      get() { console.log('read'); return RegExp.prototype.exec }
    })
    run(re, 'ab', 0)
    const pair = /ab/g
    for (const str of ['aababa', 'ab😀ab', 'ab'.repeat(32)]) {
      for (const sub of ['', 'abc', '[$&]']) {
        pair.lastIndex = 2
        console.log(JSON.stringify([str.replace(pair, sub), pair.lastIndex,
          RegExp.leftContext, RegExp.lastMatch, RegExp.rightContext]))
      }
    }
  `,
  `
    function C(n) { this.n = n }
    const x = new C(2)
    function test() {
      for (const v of [x, x, null, 1, 'x', Object.create(x)]) {
        try { console.log(v instanceof C) } catch (e) { console.log(e.name) }
      }
    }
    test()
    C.prototype = {}
    test()
    Object.setPrototypeOf(x, C.prototype)
    test()
    Object.defineProperty(C, Symbol.hasInstance, {
      configurable: true, get() { return v => v === null }
    })
    test()
    delete C[Symbol.hasInstance]
    test()
    C.prototype = 0
    test()
  `,
  `
    const fs = []
    for (let i = 0; i < 180; i++) {
      try { eval('(') } catch (e) { if (!(e instanceof SyntaxError)) throw e }
      fs.push(eval('(function(x) { return x + ' + i + ' })'))
    }
    let total = 0
    for (let i = 0; i < fs.length; i++) total += fs[i](i)
    console.log(total)
  `, `
    function write(a, i, x) { a[i] = x; return a[i] }
    const a = [3, 4, 5]
    for (const i of [-0, 1, 1.5, 3, -1, NaN, '2']) console.log(write(a, i, 12))
    Object.defineProperty(a, '1', { get() { return 31 }, set(x) { console.log(x) } })
    console.log(write(a, 1, 44))
    console.log(write(Object.freeze([1, 2]), 1, 84))
    const hole = [0, , 1]
    Object.defineProperty(Array.prototype, '1', { get() { return 99 }, set(x) { console.log(x) } })
    console.log(write(hole, 1, 43))
  `, `
    const list = JSON.parse('[{"n":1,"s":"xyz","b":true},{"n":23,"s":"abc","b":false},{"n":0,"s":"","b":null},{"n":4.5,"s":"𠮷","b":[1,2]}]')
    list[1].n++
    console.log(JSON.stringify(list))
    console.log(list[1] === list[0])
    for (const row of ['{"n":1,"n":2}', '{"x":1}', '{"n":-0}', '{"n":1e12}', '{"n":22222222222222222}', '{"n":true}', '{"n": {"n":22}}']) {
      console.log(JSON.stringify(JSON.parse('[{"n":42},' + row + ']')))
    }
    for (const value of ['00', '3e', 'falsex', 'tru', 'n', '01', '"abc']) {
      try { JSON.parse('[{"n":1},{"n":' + value + '}]') } catch (e) { console.log(e.name) }
    }
    console.log(JSON.stringify(JSON.parse('[{"n":1},{"n":3}]', function(k,v) { return k === 'n' ? v + 7 : v })))
  `,
  `
    function buffer(a, n, start) {
      let i = start
      for (; i < n; i++) {
        const v = (i ^ 31) * 2
        a[i & 7] = { id: i, v, offset: i + 3 }
      }
      return i
    }
    for (const n of [0, 1, 7, 8, 9, 13, 63, 1025, 22.5, '24']) {
      const a = []
      console.log(buffer(a, n, 0))
      console.log(JSON.stringify(a))
    }
    const b = new Array(12)
    console.log(buffer(b, 143, 3))
    console.log(JSON.stringify(b))
    let effects = 0
    Object.defineProperty(b, '2', { set(x) { effects += x.id } })
    console.log(buffer(b, 143, 0))
    console.log(effects)
    Object.defineProperty(Array.prototype, '4', { set(x) { effects += x.v } })
    console.log(buffer([], 132, 0))
    console.log(effects)
  `, `
    function sample(n, out) {
      let i = 0
      for (; i < n; ++i) {
        const a = { id: i, next: null }
        const b = { link: a, valid: true, other: a }
        a.next = b
        if ((i & 15) === 5) out.push(b)
      }
      return i
    }
    for (const n of [0, 1, 5, 6, 16, 21, 22, 513, 33.5, '43']) {
      const saved = []
      console.log(sample(n, saved))
      for (const r of saved) console.log(r.link === r.other && r.link.next === r && r.link.id)
    }
    const out = { push(x) { console.log(x.link.id) } }
    console.log(sample(74, out))
    let hits = 0
    Object.defineProperty(Object.prototype, 'next', { set(x) { hits += x.id } })
    function all(n) {
      for (let i = 0; i < n; ++i) {
        const a = { id: i }
        const b = { id: i, link: a }
        a.next = b
        if ((i & 7) === 0) out.push(b)
      }
    }
    all(61)
    console.log(hits)
  `, `
    function observe(n) {
      const out = []
      let last
      for (let i = 0; i < n; i++) {
        last = { id: i, state: false }
        if ((i & 7) === 0) out.push(last)
      }
      return last.id
    }
    console.log(observe(18))
    function limit(n) {
      const out = { push(o) { console.log(o.n); n = 5 } }
      let i = 0
      for (; i < n; ++i) {
        const o = { n: i }
        if ((i & 15) === 0) out.push(o)
      }
      return i
    }
    console.log(limit(100))
  `,
  `
    function fill(a, start, n) {
      "use strict"
      let i = start
      for (; i < n; i++) a[i] = i
      return i
    }
    function sum(a, n, t) {
      for (let i = n - 1; i >= 0; i--) t += a[i]
      return t
    }
    function forward(a, n, t) {
      for (let i = 0; i < n; ++i) t += a[i]
      return t
    }
    for (let n = 0; n < 24; n++) {
      const a = new Uint32Array(n)
      const b = new Array(n)
      console.log(fill(a, 0, n))
      console.log(fill(b, 0, n))
      console.log(sum(a, n, 0) + sum(b, n, 0))
      a.fill(4294967295)
      console.log(forward(a, n, -1) + sum(a, n, 0.5))
    }
    const a = new Uint32Array(9)
    fill(a.subarray(1), 2, 11)
    console.log(a.join())
    console.log(sum([1, '2', 3], 3, 0))
    console.log(sum([1,, 3], 3, 0))
    console.log(forward(a, 9, 9007199254740992))
    const b = []
    let seen = ''
    Object.defineProperty(b, '2', { set(v) { seen += v } })
    fill(b, 0, 5)
    console.log(seen + '/' + b.join())
    try { fill(Object.freeze([1,2]), 0, 2) } catch (e) { console.log(e.name) }
    console.log(fill([], 0.5, 3))
    const obj = { length: 1000 }
    fill(obj, 0, obj.length)
    console.log(new Uint16Array(obj)[999] + '/' + Object.keys(obj).length)
  `, `
    function append(a, n) {
      for (let i = 0; i < n; i++) a.push(i)
      return a.length
    }
    const a = []
    console.log(append(a, 7) + '/' + append(a, 3) + '/' + a.join())
    let seen = 0
    Array.prototype.push = function(i) { seen += i }
    console.log(append([], 11) + '/' + seen)
  `, `
    function update(o, n) {
      for (let i = 0; i < n; i++) {
        o.x += o.y
        o.y = (o.y + i) & 15
      }
      return o.x
    }
    console.log(update({ x: 1, y: 2 }, 100))
    console.log(update({ y: 3, x: 2147483647 }, 10))
    console.log(update({ x: 's', y: 1 }, 3))
    let reads = 0, writes = 0
    console.log(update({ x: 1, get y() { reads++; return 2 }, set y(v) { writes++ } }, 11))
    console.log(reads + '/' + writes)
    console.log(update(Object.freeze({ x: 1, y: 2 }), 5))
  `, `
    function mix(x, i) { return (x << 5) ^ (x >> 3) ^ (i | 1) }
    function run(n, x) {
      for (let i = 0; i < n; i++) x = mix(x, i)
      return x
    }
    console.log(run(1000, 1))
    console.log(run(4, '2'))
    mix = (x, i) => x + i
    console.log(run(10, 7))
  `, `
    function run(n, x, d) {
      for (let i = 0; i < n; i++) {
        if (i % d === 0) x = (x + i) | 0
        else x = (x ^ i) >>> 0
      }
      return x
    }
    for (const d of [0, 1, -1, 3, 2.5, NaN, '2']) {
      for (const x of [-2147483648, 2147483647, 3.5, 4294967295]) console.log(run(51, x, d))
    }
  `, `
    const s = new Set()
    function insert(value) { return s.add(value, 42) === s }
    function check(value) { return s.has(value) }
    for (const value of [NaN, -0, 0, 2.25, 'item', null, undefined, s]) {
      console.log(insert(value))
      console.log(check(value))
      console.log(s.size)
    }
    console.log(s.delete(NaN) && !check(NaN))
    console.log(s.delete(0) && !check(-0))
    let reads = 0
    Object.defineProperty(Set.prototype, 'has', {
      get() { reads++; return v => v + 7 }
    })
    console.log(check(2))
    console.log(check(3))
    console.log(reads)
  `, `
    const m = new Map()
    for (let i = 0; i < 10000; i++) m.set(i, i)
    m.set(NaN, 2).set(-0, 4).set(1.5, 3)
    console.log(m.get(0) + m.get(1.5) + m.get(NaN) + m.size)
    function read() { return m.get(9999) }
    console.log(read())
    m.get = () => 17
    console.log(read())
    delete m.get
    console.log(read())
    Map.prototype.get = () => 23
    console.log(read())
    Object.setPrototypeOf(m, { get() { return 27 } })
    console.log(read())
  `, `
    const retained = []
    let last = null
    for (let i = 0; i < 350000; i++) {
      const pair = { x: i, y: last }
      if ((i & 4095) === 1) last = pair
      if ((i & 8191) === 3) retained.push(pair)
    }
    let sum = 0
    for (const p of retained) sum += p.x + p.y.x
    while (last !== null) { sum += last.x; last = last.y }
    console.log(sum)
    const wide = {a:1,b:2,c:3,d:4,e:5,f:6,g:7,h:8,i:9,j:10,k:11,l:12,m:13,n:14,o:15,p:16,q:17}
    console.log(JSON.stringify(wide))
    const mixed = { a: 1, b: 2, a: 3, ['c']: 4, get d() { return this.b } }
    delete mixed.b
    console.log(JSON.stringify(mixed))
    const other = { x: 1, y: 2 }
    Object.defineProperty(other, 'x', { get() { return this.y } })
    console.log(other.x + '/' + Object.keys(other).join())
  `, `
    function list() { return Array.prototype.join.call(arguments, '/') }
    function forward(x, y) {
      x += 10
      arguments[1] = 9
      console.log(list.apply(null, arguments))
      console.log(y)
      Object.defineProperty(arguments, 0, { get() { delete arguments[1]; return 3 } })
      console.log(list.apply(null, arguments))
      delete arguments.length
      Object.defineProperty(arguments, 'length', { get() { console.log('length'); return 1 } })
      return list.apply(null, arguments)
    }
    console.log(forward(1, 2, 3))
    function collect() { 'use strict'; return arguments }
    for (let n = 0; n < 15; n++) {
      const args = collect(...Array.from({length: n}, (_, i) => i))
      console.log(list.apply(null, args))
      args.length++
      console.log(Reflect.apply(list, null, args))
    }
    function keep(x) {
      return [arguments, value => { x = value }]
    }
    const [args, set] = keep(1, 2, 3)
    set(4)
    console.log(list.apply(null, args))
    Object.freeze(args)
    set(5)
    console.log(args[0] + '/' + list.apply(null, args))
  `, `
    const a = [1, , 3]
    Object.defineProperty(Array.prototype, '1', {
      get() { return 9 }, configurable: true
    })
    const tail = a.pop()
    const inherited = a.pop()
    delete Array.prototype[1]
    console.log([tail, inherited, a.pop(), a.pop(), a.length].join('/'))
    for (const x of [Object.seal([1]), Object.freeze([])]) {
      try { x.pop() } catch (e) { console.log(e.name) }
    }
  `, `
    const base = { read() { return this.x } }
    const mid = Object.create(base)
    const leaf = Object.create(mid)
    leaf.x = 1
    function run() { return leaf.read() }
    for (let i = 0; i < 12; i++) {
      if (i === 4) mid.read = () => 2
      if (i === 6) delete mid.read
      if (i === 8) Object.setPrototypeOf(mid, { read() { return 3 } })
      console.log(run())
    }
  `, `
    // Switch from mostly dead to mostly live pairs after a collection.
    let head = null
    for (let i = 0; i < 225000; i++) {
      const node = { n: i, prev: head }
      if (i > 100000 || i % 100 === 0) head = node
    }
    let total = 0
    while (head !== null) { total += head.n; head = head.prev }
    console.log(total)
  `, `
    // Retain views across sweeps, alternating large and small allocations.
    const saved = []
    let sum = 0
    for (let i = 0; i < 4096; i++) {
      const a = new Uint8Array(i % 2 ? 257 : 262144)
      sum += a[0] + a[a.length - 1]
      a[0] = i
      a[a.length - 1] = i + 1
      if (i % 251 === 0) saved.push({ a, i })
    }
    for (const { a, i } of saved) sum += a[0] + a[a.length - 1] + i
    console.log(sum)
  `, `
    for (let n = 0; n < 40; n++) {
      const prefix = 'x'.repeat(n)
      const s = prefix + '𠮷' + prefix + 'é'
      console.log(s.length + '/' + s)
      console.log((prefix + '\\ud83d' + '\\ude00').length)
    }
    const long = 'ab'.repeat(8192)
    console.log(long.length + '/' + (long + '𠮷' + long).length)
  `, `
    var outer = (function () {
      function read() { return outer() }
      const n = read()
      function outer() { return 42 }
      return n
    })()
    const define = Object.defineProperty
    Object.defineProperty = function () { return outer + 1 }
    try { throw outer++, Object.defineProperty() }
    catch (e) { console.log(e) }
    Object.defineProperty = define
    console.log(define({}, 'x', {value: outer}).x)
  `, `
    function build() {
      var s = ''
      var saved
      for (let i = 0; i < 5000; i++) {
        s += '𠮷a'
        if (i === 10) saved = s
      }
      console.log(saved.length)
      console.log(s.charCodeAt(12001))
      console.log(s.substring(12000, 12006))
      console.log(s.length)
      console.log(s.replace(/a/g, '$&!').length)
      console.log(s.charCodeAt(12002))
    }
    build()
  `, `
    const live = []
    const match = /(?<part>a)(b)/d.exec('cab')
    for (let i = 0; i < 120000; i++) {
      const a = new Array(512)
      a[511] = { i, text: 'item' + i }
      if (i % 10000 === 0) live.push(() => a[511].text)
    }
    for (const read of live) console.log(read())
    console.log([match.index, match.input, match.groups.part, match.indices.groups.part].join('/'))
    match.push(1)
    delete match.input
    match.groups.part = 'other'
    console.log([Object.keys(match), match.groups.part, match[3]].join('/'))
    const code = "(s => s)\`test\`"
    const template = eval(code)
    const next = [1, 2, 3]
    console.log(template[0] + next.length)
  `, `
    const a = []
    function put(i) { a[i] = i + 10 }
    for (let i = 0; i < 12; i++) put(i)
    delete a[2]
    put(2)
    console.log(a.join())
    a.length = 2
    let value
    Object.defineProperty(Array.prototype, '2', {
      set(x) { value = x }, configurable: true
    })
    put(2)
    delete Array.prototype[2]
    console.log([value, a.length, 2 in a].join())
    Object.defineProperty(a, 'length', { writable: false })
    try { (function () { 'use strict'; a[2] = 1 })() } catch (e) { console.log(e.name) }
  `, `
    const a = []
    for (let i = 0; i < 20; i++) a[i] = i
    a.length = 8
    delete a[3]
    delete a[7]
    a.unshift(42, 43)
    console.log([a, Object.keys(a), Object.keys(a.slice(2))].join('/'))
    a.copyWithin(2, 0, 8)
    console.log([a.splice(1, 2, 3, 4, 5), a, Object.keys(a)].join('/'))
    Object.defineProperty(Array, Symbol.species, {
      get() { a.length = 3; return Array }
    })
    const removed = a.splice(1, 5, 99)
    console.log([a, Object.keys(a), removed, Object.keys(removed)].join('/'))
  `, `
    function mix(a, i, u, s) {
      var x, y, z, n
      x = a[i] ^ u
      y = x >> s
      z = y >>> 0
      n = z - x
      a[0] = n
      return [x, y, z, n, a[0]].join()
    }
    for (const a of [new Int32Array([-1, 0]), new Uint32Array([1, -1])]) {
      for (let i = 0; i < 50; i++) {
        console.log(mix(a, i === 20 ? 3 : i & 1, 0x40000000 - i, i % 9))
      }
    }
  `, `
    function sum(a, i) {
      var x, y, z, n
      x = a[i] | 0
      y = x + (a[i + 1] | 0) | 0
      z = y + (a[i + 2] | 0) | 0
      n = ${Array(10).fill('x + y + z').join(' + ')} | 0
      return [x, y, z, n].join()
    }
    const a = new Int32Array([-1, 2, 0x7fffffff, 9])
    for (let i = 0; i < 32; i++) console.log(sum(a, i === 15 ? 3 : i & 1))
  `, `
    function sample(o, a, i) {
      var x, y, valid
      if (a) {
        x = a[i]
        o.count += 1
        y = a[i + 1]
        valid = x < y
        o.same = x === y
        o.ok = valid
      }
      return [x, y, o.count, o.same, typeof o.same, o.ok, typeof valid].join()
    }
    const a = [2, 4, 4, -1]
    const o = { count: 0, same: false, ok: false }
    for (let i = 0; i < 40; i++) {
      if (i === 19) {
        delete a[1]
        Object.setPrototypeOf(a, { get 1() { return o.count } })
      }
      console.log(sample(o, a, i % 3))
    }
  `, `
    function row(i) { return { i, a: 1, b: 2, c: 3, d: 4, e: 5, f: 6, g: i + 7 } }
    const rows = [row(1), row(2), row(3)]
    for (let i = 0; i < 20; i++) {
      const o = rows[i] || row(i)
      ${Array.from({ length: 30 }, (_, j) => 'o.p' + j + ' = o.i + ' + j).join('; ')}
      o.a = o.g + o.p8
      if (i & 1) delete o.p9
      console.log([o.i, o.a, o.g, o.p0, o.p29, Object.keys(o)].join('/'))
    }
  `, `
    function sum(o) {
      var s = 0
      for (var i = 0; i < o.bytes.length; i++) {
        s += o.bytes[i] * (i + 1)
        s = s % 17
      }
      return s
    }
    let hits = 0
    const a = new Uint8Array([7, 8, 9, 10])
    const o = {}
    o.bytes = a
    for (let i = 0; i < 12; i++) console.log(sum(o))
    Object.defineProperty(a, 'length', { get() { hits++; return 2 } })
    console.log([sum(o), hits].join())
    Object.defineProperty(o, 'bytes', { get() { hits++; return [3, 2, 1] } })
    console.log([sum(o), hits].join())
  `, `
    let factor = 1
    function update(a, b, c, d) {
      var n, t
      n = a[0] + b[0]
      t = c[0] * factor
      d[0] = t + n
      a[0] = d[0] - b[0]
      c[0] = a[0] + factor
    }
    const a = new Uint8Array(1), b = new Int32Array([3])
    const c = new Float64Array([1]), d = new Float32Array(1)
    for (let i = 0; i < 32; i++) {
      factor = i === 18 ? { valueOf() { a[0]++; return 2 } } : i / 7
      update(a, b, c, i === 20 ? b : d)
      console.log([a, b, c, d].join())
    }
  `, `
    function row() { return {} }
    const rows = []
    for (let i = 0; i < 20; i++) {
      const o = row()
      rows.push(o)
      o.a = i
      if (i > 2) {
        ${Array.from({ length: 34 }, (_, i) => 'o.p' + i + ' = i + ' + i).join('; ')}
      }
    }
    for (const o of rows) {
      o.b = o.a + 2
      console.log([o.a, o.b, o.p33, Object.keys(o).length].join())
    }
    const table = row()
    for (let i = 0; i < 4096; i++) table[i] = i * 2
    table.count = 4096
    console.log([table[0], table[4095], Object.keys(table).length].join())
    let hits = 0
    Object.defineProperty(Object.prototype, 'a', { set() { hits++ }, configurable: true })
    const o = row()
    o.a = 1
    delete Object.prototype.a
    console.log([hits, Object.hasOwn(o, 'a')].join())
  `, `
    function Row(i) { this.a = i; this.b = i }
    const rows = []
    for (let i = 0; i < 30; i++) {
      const o = i % 5 ? new Row(i) : new Object()
      if (i % 5 === 0) Row.call(o, i)
      rows.push(o, { next: i })
      if (i % 3 === 0) {
        ${Array.from({ length: 35 }, (_, i) => 'o.p' + i + ' = i + ' + i).join('; ')}
      }
      if (i === 12) Object.defineProperty(Row.prototype, 'a', {
        set(v) { this.key = v }, configurable: true
      })
      if (i === 18) delete Row.prototype.a
    }
    for (const o of rows) console.log(JSON.stringify(o))
  `, `
    let s = ''
    for (let i = 0; i < 256; i++) {
      const c = String.fromCharCode(i)
      console.log([c === String.fromCodePoint(i), c.length, c.charCodeAt(0)].join())
      s += c
    }
    for (let i = 0; i < 256; i++) console.log(s[i].charCodeAt(0))
    for (const n of [-1, 3.5, -0, NaN, Infinity, 65536, 65537, 2147483903, 0xd800, 0x1f640, 1n, Symbol()]) {
      for (const f of [String.fromCharCode, String.fromCodePoint]) {
        try { console.log(f(n).codePointAt(0)) } catch (e) { console.log(e.name) }
      }
    }
  `, `
    for (const n of [1, 15, 512, 4096]) {
      const text = 'å\\0漢🐚\\ud800X\\udc00'.repeat(n)
      for (let i = 0; i < 16; i++) {
        const a = 'a'.repeat(i) + text
        const b = text + 'z'.repeat(15 - i)
        console.log([a.length, b.length, a.charCodeAt(i + 4), a.length].join())
      }
    }
  `, `
    function append(word) {
      let s = '', first
      for (let i = 0; i < 100; i++) {
        s += word
        if (i === 2) first = s
        s += '\\ud83d', s += '\\udc1a'
      }
      for (let i = 0; i < 5000; i++) s += word
      return [first, s.length, s.charCodeAt(s.length - 1)].join()
    }
    for (const n of [1, 7, 15, 16, 17, 256]) console.log(append('z'.repeat(n)))
  `, `
    const log = f => { try { console.log(JSON.stringify(f())) } catch (e) { console.log(e.name) } }
    class P { constructor(x, y) { this.x = x; this.y = y } sum() { return this.x + this.y } }
    class Q extends P { constructor(x) { super(x, 1); this.z = 2 } }
    class D extends P {}
    class F { a = 1; #b = 2; constructor(x) { this.x = x } get b() { return this.#b } }
    class M { #m() { return 7 } constructor(x) { this.x = x } m() { return this.#m() } }
    class E {}
    class R { constructor(x) { this.x = x; return x > 5 ? { r: x } : undefined } }
    class N { constructor(x) { this.x = x; this.t = new.target === N } }
    class O { constructor(x) { this.x = x || 5; this.k = 'k' } }
    class S { constructor(x) { this.x = x } static make() { return new this(9) } static s = new S(8) }
    function Via() { P.apply(this, arguments) }
    function Wrap() { this.init.apply(this, arguments) }
    Wrap.prototype.init = P
    for (let i = 0; i < 40; i++) {
      log(() => {
        const p = new P(i, 'a'), q = new Q(i)
        return [p, p.sum(), q, q.sum(), new D(i, 3), q instanceof P, p.constructor === P]
      })
      log(() => { const f = new F(i), m = new M(i); return [f, f.b, m, m.m()] })
      log(() => [new E, new R(i), new N(i), new O(i % 3), S.make(), S.s, new P, new P(1, 2, 3)])
      log(() => P(i, 1))
      log(() => P.call({}, i, 1))
      log(() => P.apply({}, [i, 1]))
      log(() => ({ P }).P(i, 1))
      log(() => new Via(i, 1))
      log(() => new Wrap(i, 1))
      log(() => [1].map(P))
      log(() => Reflect.construct(P, [i, 1], D) instanceof D)
      log(() => Object.getOwnPropertyDescriptor(P, 'prototype').writable)
      if (i === 15) Object.defineProperty(P.prototype, 'y', { set(v) { this.w = v }, configurable: true })
      if (i === 22) delete P.prototype.y
      if (i === 25) Object.defineProperty(P.prototype, 'y', { value: 4, writable: false, configurable: true })
      if (i === 32) delete P.prototype.y
      if (i === 35) P.prototype.sum = () => 'new'
    }
  `, `
    const log = f => { try { console.log(JSON.stringify(f())) } catch (e) { console.log(e.name) } }
    let n = 0
    const key = 'dyn' + n
    class A { x = 1; y = 'two'; z; w = null }
    class B { x = 1; y = 2; constructor(v) { this.y = v; this.z = v } }
    class C extends B { q = 5; x = 9; constructor(v) { super(v); this.r = this.x } get sum() { return this.x + this.y } }
    class D extends C { }
    class E extends D { #p = 3; s = this.q + this.#p; f = () => this.s; get p() { return this.#p + this.f() } }
    class F { a = n++; b = [n]; c = -1; 0 = 'i'; '1' = 'j'; [key] = 2; a2 = 1; fn = function () {} }
    class G { a = 1; a = 2; b = 3 }
    class H { ${Array.from({ length: 20 }, (_, i) => 'f' + i + ' = ' + i).join('; ')}; constructor() { this.last = 1 } }
    class T { constructor() { this.t = new.target.name } }
    class U extends T { u = 1 }
    class V extends U { constructor() { super(); this.v = new.target === V } }
    class Arr extends Array { tag = 't'; constructor(...a) { super(...a); this.n = a.length } }
    class Err extends Error { code = 7; constructor(m) { super(m); this.name2 = new.target.name } }
    class M2 extends Map { k = 1 }
    function Old(v) { this.old = v; this.nt = new.target === Old }
    class FromOld extends Old { x = 1 }
    const bound = T.bind(null)
    bound.prototype = T.prototype
    class Bd extends bound { x = 3 }
    class Px extends new Proxy(T, {}) { x = 4 }
    class Ret extends (class { constructor(o) { return o } }) { x = 5 }
    class Twice extends B { constructor() { super(1); const o = this; o.keep = 1; try { super(2) } catch (e) { this.err = e.name } } }
    class TwiceT extends T { constructor() { super(); this.keep = 1; try { super() } catch (e) { this.err = e.name } } }
    class NoSuper extends B { constructor(v) { if (v) super(v) } }
    class Arrow extends B { constructor(v) { (() => super(v))(); this.ar = 1 } }
    class St { x = 1; static first = new St; static m() { return new this } y = 2 }
    class Swap extends B { constructor(v) { if (v === 12) Object.setPrototypeOf(Swap, T); super(v); this.sw = 1 } }
    for (let i = 0; i < 30; i++) {
      log(() => { const a = new A, b = new A; a.x = i; a.extra = 1; delete b.y; return [a, b, new A, Object.keys(a)] })
      log(() => { const c = new C(i), d = new D(i), e = new E(i); return [new B(i), c, c.sum, d, d.sum, e, e.p] })
      log(() => { const f = new F; return [f, Object.keys(f), f.fn.name, new G, new H] })
      log(() => [new T, new U, new V, new FromOld(i), new Bd, new Px])
      log(() => { const a = new Arr(1, 2, 3); a.push(4); return [a, a.length, a.n, a.tag, a instanceof Arr] })
      log(() => { const e = new Err('m' + i); return [e.message, e.code, e.name2, e instanceof Err] })
      log(() => { const m = new M2([[1, i]]); return [m.get(1), m.k, m.size] })
      log(() => { const o = { o: 1 }; return [new Ret(o) === o, o, new Ret] })
      log(() => [new Twice, new TwiceT, new Arrow(i), St.first, St.m(), new Swap(i)])
      log(() => new NoSuper(i % 2))
      log(() => C(1))
      log(() => [Reflect.construct(C, [i], U), Reflect.construct(U, [], C)].map(o => [o, o.sum, o.constructor.name]))
      log(() => Object.getOwnPropertyDescriptor(new A, 'x'))
      if (i === 8) Object.defineProperty(A.prototype, 'y', { set() { throw 1 }, get() { return 0 }, configurable: true })
      if (i === 14) Object.defineProperty(B.prototype, 'x', { value: 0, writable: false, configurable: true })
      if (i === 20) Object.defineProperty(C.prototype, 'r', { set(v) { this.viaSetter = v }, configurable: true })
      if (i === 24) B.prototype.z = 1
    }
    const keep = []
    for (let i = 0; i < 300000; i++) { const c = new C(i); c.m = { i }; if (i % 1000 === 0) keep.push(c, new A) }
    console.log(JSON.stringify(keep))
  `, `
    const a = [3, -1, 4, 1, 5, 9, 2, 6]
    ${[8, 14, 22, 30, 45].map(count => {
      const body = op => Array.from({ length: count }, (_, i) => 's = ' + op(i)).join('; ')
      return [
        body(i => 's + (i ^ ' + i * 7 + ') & 65535'),
        body(i => '(s ^ i) + ' + (i % 2 ? -i : i * 65537) + ' | 0'),
        body(i => '(s + ' + (4294967295 - i) + ') >>> 0'),
        body(i => 's * ' + (i + 1) / 8 + ' - ' + i),
        body(i => 's + ' + i + '; if (i === ' + i + ') s = s ^ ' + (i + 100)),
        body(i => '(s ^ a[i & 7]) + ' + (i + 11) + ' & 1048575')
      ].map(text => '{ const f = n => { let s = 1; for (let i = 0; i < n; i++) { ' + text +
        ' } return s }; for (const n of [0, 1, 9, 500]) console.log(f(n)) }').join('\n')
    }).join('\n')}
  `,
  // Branches in loops: each arm hot, cold or mixed, other types after warm-up.
  String.raw`
    const show=v=>Object.is(v,-0)?'-0':String(v);
    const F={
     never(a,n){let s=0;for(let i=0;i<n;i++){const x=a[i];if(x<0)s+=100;s+=x}return s},
     always(a,n){let s=0;for(let i=0;i<n;i++){const x=a[i];if(x>=0)s+=x*2;s+=1}return s},
     half(a,n){let s=0;for(let i=0;i<n;i++){const x=a[i];if(x<50)s+=x*2;else s-=x}return s},
     rare(a,n){let s=0;for(let i=0;i<n;i++){const x=a[i];if(x===77)s+=1000;else s+=x}return s},
     els(a,n){let s=0,t=0;for(let i=0;i<n;i++){const x=a[i];if(x>98){s+=x}else{t+=x;s+=2}}return s*1000+t},
     tern(a,n){let s=0;for(let i=0;i<n;i++){s+=a[i]>3?a[i]*2:1}return s},
     mod(a,n){let s=0;for(let i=0;i<n;i++)s+=(i*3)%7;return s},
     modx(a,n){let s=0;for(let i=0;i<n;i++)s+=a[i]%(i+1);return s},
     odd(a,n){let s=0;for(let i=0;i<n;i++){if(a[i]&1)s+=a[i];}return s},
     truthy(a,n){let s=0;for(let i=0;i<n;i++){if(a[i])s+=1;else s+=100}return s},
     brk(a,n){let s=0;for(let i=0;i<n;i++){if(a[i]===1e9)break;s+=a[i]}return s},
     cont(a,n){let s=0;for(let i=0;i<n;i++){if(a[i]<5)continue;s+=a[i];if(a[i]!=9)s+=2}return s},
     store(a,n){let s=0;const b=new Array(n).fill(0);for(let i=0;i<n;i++){b[i]=a[i]+1;if(a[i]>1)b[i]=a[i]*2;else s++;s+=b[i]}return s},
     max(a,n){let m=-1;for(let i=0;i<n;i++)if(a[i]>m)m=a[i];return m},
     nest(a,n){let s=0;for(let i=0;i<n;i++){const x=a[i];if(x>1){if(x>2){s+=x;if(x==40)s+=7}else s-=1}else s-=2}return s},
     and(a,n){let s=0;for(let i=0;i<n;i++){const x=a[i];if(x>1&&x<99)s+=x;if(x<1||x>50)s+=3}return s},
     whil(a,n){let i=0,s=0;while(i<n){if(a[i]==0){i+=2;continue}s+=a[i];i++}return s},
     collatz(a,n){let c=0;for(let i=1;i<n/10;i++){let x=i;while(x!=1&&c<1e7){if(x%2==0)x=x/2;else x=3*x+1;c++}}return c},
     primes(a,n){let c=0;for(let i=2;i<n;i++){let p=1;for(let j=2;j*j<=i;j++)if(i%j===0){p=0;break}c+=p}return c},
    };
    const N=1000;const mk=f=>Array.from({length:N},(_,i)=>f(i));
    const A={ints:mk(i=>i*37%100),dbl:mk(i=>i*37%100+0.5),neg:mk(i=>i*37%100-50),nan:mk(i=>i%10?i:NaN),zero:mk(i=>i%3?0:-0),mix:mk(i=>i==700?'5':i%7),nul:mk(i=>i==900?null:i%2),same:mk(i=>7),big:mk(i=>2**40+i),flip:mk(i=>i<500?1:99)};
    for(const f in F){let h=[];for(let r=0;r<60;r++)for(const k in A){const g=F[f](A[k],N);if(r%20==19)h.push(show(g))}console.log(f+' '+h.join())}
  `,
  // Caches for built-in, primitive, absent and global properties, then mutation.
  String.raw`
    const N=3000;
    function t(name,f){let r;for(let i=0;i<3;i++)r=f(N);console.log(name+' '+String(r))}
    t('pi',n=>{let s=0;for(let i=0;i<n;i++)s+=Math.PI;return s});
    t('abs',n=>{let s=0;for(let i=0;i<n;i++)s+=Math.abs(-i);return s});
    t('len',n=>{let s=0;const t='hello';for(let i=0;i<n;i++)s+=t.length;return s});
    t('len2',n=>{let s=0;const t=['hello',[1,2],'ü€😀',{length:7},'a'.repeat(50)];for(let i=0;i<n;i++)s+=t[i%5].length;return s});
    t('cca',n=>{let s=0;const t='hello world';for(let i=0;i<n;i++)s+=t.charCodeAt(i%11);return s});
    t('cca2',n=>{let s='';const t=['hello','h€llo',new String('abc'),'x'.repeat(30)];for(let i=0;i<n;i++)s=String(s+t[i%4].charCodeAt(i%35)).slice(-40);return s});
    t('absent',n=>{let s=0;class A{constructor(){this.v=1}};const o=new A;for(let i=0;i<n;i++){if(o.x)s++;if(i==n-5)A.prototype.x=1}return s});
    t('absent2',n=>{let s=0;const o={a:1};for(let i=0;i<n;i++){if(o.zz)s++;if(i==n-5)Object.prototype.zz=1;if(i==n-2)delete Object.prototype.zz}return s});
    t('absent3',n=>{let s=0;const p={q:1,w:2};delete p.q;const o=Object.create(p);for(let i=0;i<n;i++){if(o.zy)s++;if(i==n-5)Object.setPrototypeOf(p,{zy:1})}return s});
    t('absent4',n=>{let s=0;const o={};for(let i=0;i<n;i++){if(o.x===undefined)s++;if(i==n-9)o.x=1}return s});
    const V=()=>[undefined,null,true,false,0,-0,NaN,1,'','a','ab',String.fromCharCode(97),'é','a'+'b',{},[],Math.abs,Math,1n,10n,2n**70n,2n**70n,Symbol.iterator,()=>1,'0',document=0];
    var document;
    for(const [nm,f] of [['eq',(a,b)=>a==b],['ne',(a,b)=>a!=b],['seq',(a,b)=>a===b],['sne',(a,b)=>a!==b],['not',(a,b)=>!a],['nul',(a,b)=>a??b],['cond',(a,b)=>a===b?1:0],['mod',(a,b)=>typeof a=='symbol'||typeof b=='symbol'||(typeof a=='bigint')!=(typeof b=='bigint')?0:b==0&&typeof b=='bigint'?0:a%b]]){
      const v=V();let s='';for(let k=0;k<20;k++){s='';for(const a of v)for(const b of v){const r=f(a,b);s+=typeof r=='boolean'?+r:typeof r=='number'?(Object.is(r,-0)?'-0':r)+',':typeof r}}
      let h=0;for(let i=0;i<s.length;i++)h=Math.imul(h^s.charCodeAt(i),16777619);console.log(nm+' '+h+' '+s.length)}
    t('forof',n=>{let s=0;const a=[1,2.5,,'x',{}];a[7]=1;for(let i=0;i<n/10;i++)for(const x of a)s=(s+String(x)).slice(-30);return s});
    t('forof2',n=>{let s=0;const a=[1,2,3];for(let i=0;i<n;i++)for(const x of a){s+=x;if(a.length<9)a.push(1)}return s});
    t('forof3',n=>{let s=0;for(let i=0;i<n/100;i++){for(const x of new Set([1,2,3]))s+=x;for(const x of 'aé😀')s+=x.length;for(const x of new Float32Array(4))s+=x+1;for(const[a,b]of new Map([[1,2]]))s+=a+b}return s});
    t('forin',n=>{let s='';const o={a:1,b:2,3:1};for(let i=0;i<n/3;i++)for(const k in o)s=(s+k).slice(-9);return s});
    t('mod',n=>{let s=0;for(let i=-50;i<n;i++)s+=i%7+(i*1.5)%-3+(2**40+i)%1000+1/(i%5);return s});
    t('strlen',n=>{let s=0;for(let i=0;i<n;i++)s+=(''+i).length+new String('abc').length;return s});
    t('map',n=>{let s=0;const m=new Map([[1,2],[3,4]]),d=new Date(5);for(let i=0;i<n;i++){s+=m.get(1+(i&2))+d.getTime()+m.size;if(i==n-10)m.get=()=>7}return s});
    t('fcc',n=>{let s='';for(let i=0;i<n;i++)s=(s+String.fromCharCode(65+i%26)).slice(-9);const f=Math.abs;f.zip=5;for(let i=0;i<n;i++)s=s.slice(-9)+f.zip;delete f.zip;return s+f.zip});
    t('switch',n=>{let s=0;for(let i=0;i<n;i++)switch(['a','b','cc'][i%3]){case'a':s+=1;break;case'b':s+=2;break;default:s+=5}return s});
    t('gg',n=>{globalThis.gg=1;let s=0;for(let i=0;i<n;i++){s+=gg;if(i==50)globalThis.gg=2;if(i==n-3)Object.defineProperty(globalThis,'gg',{get(){return 7},configurable:true})}delete globalThis.gg;globalThis.gg=1;return s});
    t('del',n=>{let s=0;globalThis.hh=1;for(let i=0;i<n;i++){try{s+=hh}catch(e){s+=1000}if(i==n-3)delete globalThis.hh}return s});
    t('evalv',n=>{let s=0;globalThis.kk=1;function f(i){if(i==n-3)(0,eval)('let kk=5');return kk}for(let i=0;i<n;i++){s+=f(i)}return s});
    t('evalw',n=>{let s=0;globalThis.k2=1;function f(i){if(i>n-3)eval('var k2=5');return (()=>k2)()}for(let i=0;i<n;i++){s+=f(i)}return s});
    t('app',n=>{globalThis.str='';let q='';for(let i=0;i<200;i++){str+='ab';q=str;str+='c'}return q.length+q.slice(-5)});
    t('math',n=>{let s=0;for(let i=0;i<n;i++)s+=Math.floor(i/3)+Math.max(i,2)+Math.PI;return s});
  `,
  // Constructors that add fields, with changing prototypes and receivers.
  String.raw`
    const out=[];
    function P(x,y){this.x=x;this.y=y}
    function mk(n){let s=0;for(let i=0;i<n;i++){const p=new P(i,1);s+=p.x+p.y}return s}
    out.push(mk(3000));
    // setter appears on the prototype
    P.prototype.other=1;out.push(mk(1000));
    let hit=0;Object.defineProperty(P.prototype,'y',{set(v){hit++},get(){return 5},configurable:true});out.push(mk(500),hit);
    delete P.prototype.y;out.push(mk(500),hit,Object.keys(new P(1,2)).join());
    // readonly on Object.prototype
    function Q(a){this.qa=a;this.qb=a}
    function mq(n){let s=0;for(let i=0;i<n;i++){const p=new Q(i);s+=p.qa+(p.qb===undefined?1e6:p.qb)}return s}
    Q.prototype.z=1;out.push(mq(2000));
    Object.defineProperty(Object.prototype,'qb',{value:3,writable:false,configurable:true});out.push(mq(500));
    delete Object.prototype.qb;out.push(mq(500));
    // frozen / non-extensible receivers
    function R(a,f){if(f)Object.preventExtensions(this);this.ra=a;this.rb=a}
    let k='';for(let i=0;i<2000;i++)k=Object.keys(new R(i,i>1990)).length;out.push(k);
    // classes
    class A{constructor(x){this.x=x;this.m=1}}
    class B{constructor(){return Math}}
    class C{f=1;constructor(x){this.x=x}}
    class D extends A{constructor(x){super(x);this.d=1}}
    class N{constructor(){this.t=new.target===N}}
    let r;for(let i=0;i<3000;i++)r=[new A(i).x,new B()===Math,new C(i).f,new D(i).d,new N().t];out.push(r.join());
    function cc(c){try{c();return 'no'}catch(e){return e.name}}
    for(let i=0;i<300;i++)r=cc(A);out.push(r);
    let o={A};for(let i=0;i<300;i++)try{o.A()}catch(e){r=e.name}out.push(r);
    // more fields than spare slots
    function W(){this.a=1;this.b=2;this.c=3;this.d=4;this.e=5;this.f=6;this.g=7;this.h=8;this.i=9;this.j=10}
    for(let i=0;i<2000;i++)r=new W();out.push(JSON.stringify(r));
    // null prototype and literals
    for(let i=0;i<1000;i++){r=Object.create(null);r.u=i;r.v=2}out.push(JSON.stringify(r));
    for(let i=0;i<1000;i++){r={};r.a=i;r.b=2;if(i&1)r.c=3}out.push(JSON.stringify(r));
    // getter only on proto, strict
    (function(){'use strict';function G(a){this.ga=a}let e='';for(let i=0;i<1000;i++){if(i==900)Object.defineProperty(G.prototype,'ga',{get(){return 1}});try{new G(i)}catch(x){e=x.name}}out.push(e)})();
    console.log(out.map(String).join('\n'));
  `,
  // Class fields of hot constructors.
  String.raw`
    const out=[];let hits=0;
    class A{a=1;b='x';c=()=>this.a;['d'+1]=4;0=7;'5'=8;f=function(){};}
    class G{set v(x){hits++}get v(){return 9}}
    class H extends G{v=1;w=2}
    class I{v=1;constructor(){this.u=this.v;this.v=3}}
    I.prototype.zz=1;
    class Pv{#p=1;q=this.#p+1;#m(){return this.#p}get r(){return this.#m()}}
    class E1{x=(()=>{throw new Error('e')})();}
    class Fz{x=1;constructor(){Object.freeze(this)}}
    class S{x=1;static s=2;__proto__=5;constructor(k){if(k)return {k}}}
    class Many{a=1;b=2;c=3;d=4;e=5;f=6;g=7;h=8;i=9;j=10;constructor(){this.k=1}}
    let r;for(let i=0;i<2000;i++){const a=new A,h=new H,p=new Pv,s=new S(i&1),m=new Many,k=new I;let e='';try{new E1}catch(x){e=x.message}
    r=[Object.keys(a),a.c(),a.f.name,a[0],Object.keys(h),h.v,h.w,p.q,p.r,JSON.stringify(s),Object.keys(s),JSON.stringify(m),JSON.stringify(k),e,Object.isFrozen(new Fz),hits]}
    out.push(r.join('|'));
    Object.defineProperty(Object.prototype,'v',{set(){hits++},get(){return 1},configurable:true});for(let i=0;i<500;i++)r=[Object.keys(new I)+'',hits];out.push(r.join('|'));delete Object.prototype.v;
    let g=[];for(let i=0;i<30000;i++){const o=new Many;o.t=new A;g[i%100]=o}out.push(JSON.stringify(g[57]));
    console.log(out.join('\n'));
  `,
  // Large arrays that hold another kind of value for a moment. A later scan
  // must still find a value that stays.
  `
    const win = (a, i, e) => { let s = 0; for (; i < e; i++) s += a[i]; return s }, int = (a, i, e) => { let s = 0; for (; i < e; i++) s = s + a[i] | 0; return s }
    for (const step of [0.5, 0]) {
      const a = Array.from({ length: 5000 }, (_, i) => i + step), odd = [null, 'x', undefined, 0.25, -0, 7, true]
      let s = 0
      for (let k = 0; k < 900; k++) s += win(a, 0, 40) + int(a, 0, 40)
      for (let k = 0; k < 600; k++) {
        const j = k * 7 % 4000, v = a[j]
        a[j] = odd[k % 7]
        if (k % 5) a[j] = v
        s = win(a, j, j + 16) + (k & 1 ? int(a, j, j + 30) : 0)
        if (k % 50 < 7) console.log([k, s, win(a, 0, k % 3 ? 5000 : 60), int(a, 4900, 5000)].join(' '))
        a[j] = v
      }
    }
  `,
  // An arm that first runs, or gets its feedback, after the loop is compiled,
  // with instructions that the optimizer does not know.
  `
    const arms = ['[x, y] = [y, x]', 'x = "k" in o ? x + 1 : 0', 'x = o?.k + x | 0', 'x = (x + "n" + i).length', 'x = [x, i, y][1]', 'x = f(o.k) | 0', 'x = h[i & 1](x) | 0', 'c = x; x = y', 'x = g(x)', 'for (const e of a) x = x + e | 0',
      'try { x = o.no.k } catch { x++ }', 'if (y) throw x', 'o = { k: x }', 'x = ((...r) => r.length)(x, y)', 'switch (x & 3) { case 1: x += 2; break; default: y ^= x }', 'break', 'for (const e in o) x += e.length']
    for (const arm of arms) for (const every of [1, 7, 64, 1000]) {
      const [loop, read] = Function('var g = v => v + c | 0, c = 1; const f = v => v * 2 + 1, h = [f, v => v - c]; return [function (n, o, a, late) { let x = 1, y = 2, s = 0; for (let i = 0; i < n; i++) { s = s + a[i & 3] | 0; if (i >= late && i % ' + every + ' === 0) { ' + arm + ' } s = s ^ x + y } return [s, x, y, c, o.k].join() }, () => c]')()
      const run = (n, late) => { try { return loop(n, { k: 3 }, [1, 2, 3, 4], late) } catch (e) { return 'threw ' + e } }
      for (let i = 0; i < 30; i++) run(200, 1e9)
      console.log([arm, every, run(3000, 1500), run(9000, 1000), run(300, 0), read()].join(' '))
    }
  `,
  // Each eval makes new closures of shared code. A call site must follow them.
  `
    let s = 0
    for (let k = 0; k < 12; k++) {
      const make = Function('d', 'const add = (a, b) => a + b, twice = a => a * 2 + d; function sub(a, b) { return a - b } return n => { let r = 0; for (let i = 0; i < n; i++) { r = add(r, i) & 65535; if (i & 1) r = sub(r, 1); else r = twice(r) & 4095 } return r }')
      const one = make(k), two = make(k * 3)
      for (let i = 0; i < 20; i++) s += one(300) + two(200)
      console.log([s, one(5000), two(5000)].join(' '))
    }
  `,
  // Closures that store captured bindings in arms and through inlined calls.
  `
    const counters = () => { let c = 0, d = 1; const inc = v => { c = c + v | 0 }, get = () => c, mix = v => { if (v & 1) d = c; else c = d ^ v; return c }
      return [n => { let r = 0; for (let i = 0; i < n; i++) { if (i & 3) inc(i); else c = c ^ i; if (i % 5 === 0) r += get() + mix(i); else d++ } return [r, c, d].join() }, get, v => { c = v }] }
    const [a, geta, seta] = counters(), [b, getb, setb] = counters()
    for (let i = 0; i < 60; i++) { a(100); b(77) }
    console.log([a(3000), b(3000), geta(), getb()].join(' ')); seta(0.5); setb('7'); console.log([a(500), b(500), geta(), getb()].join(' '))
  `,
  // Array patterns with an array literal on the right build no arrays, until
  // a script changes how arrays iterate.
  `
    const log = [], ref = (o, k) => ({ get o() { log.push('o' + k); return o }, get k() { log.push('k' + k); return k } })
    const loops = [
      n => { let a = 1, b = 2.5; for (let i = 0; i < n; i++) [a, b] = [b, a + i & 255]; return [a, b] },
      n => { let a = 1, b = 2, c = 3, d; for (let i = 0; i < n; i++) { [a, b, c] = [c, a, b + 1]; d = a } return [a, b, c, d] },
      n => { let a, b = 2; for (let i = 0; i < n; i++) { const [x, y] = [b, i]; a = x; b = y + 0.5 } return [a, b] },
      n => { const v = [5, 3, 8, 1, 9, 2]; for (let i = 0; i < n; i++) { const j = i % 5; if (v[j] > v[j + 1]) [v[j], v[j + 1]] = [v[j + 1], v[j]]; else v[j]++ } return v },
      n => { const o = { x: 1, y: 'z' }; for (let i = 0; i < n; i++) [o.x, o.y] = [o.y, o.x]; return [o.x, o.y] },
      n => { let i = 0, v = [0, 0, 0]; for (let k = 0; k < n; k++) { i = 0; [i, v[i]] = [2, k] } return [i, ...v] },
      n => { let a = 1, b = 2, u; for (let i = 0; i < n; i++) { u = [a, b] = [b, a]; [a, , b] = [b, 1, a]; [a, b, u] = [b, a] } return [a, b, u] },
      n => { let e = 0; for (let i = 0; i < n; i++) try { const c = 1; [e, c] = [i, 2] } catch (x) { e += x.name.length } return e },
      n => { let e = 0; for (let i = 0; i < n; i++) try { [e, q] = [i, 2]; let q } catch (x) { e += x.name.length } return e }
    ]
    const run = n => { for (const f of loops) console.log(String(f(n))) }
    for (let i = 0; i < 30; i++) loops.forEach(f => f(100))
    run(2000)
    const next = Object.getPrototypeOf([][Symbol.iterator]()), old = next.next
    let calls = 0
    const patched = (n, at) => { let a = 1, b = 2; for (let i = 0; i < n; i++) { if (i === at) next.next = function() { calls++; return old.call(this) }; [a, b] = [b, a + 1] } return [a, b, calls] }
    for (let i = 0; i < 30; i++) patched(100, -1)
    console.log(String(patched(1000, 700))); next.next = old; run(300)
    Array.prototype[Symbol.iterator] = function* () { calls++; yield 7; yield 8 }
    console.log(String(patched(10, -1))); console.log(calls)
  `,
  // A constructor changes the prototype of a new object between two fields.
  `
    let hits = 0
    const setter = () => ({ set b(v) { hits++ }, set c(v) { hits += 10 } })
    const changes = [o => Object.setPrototypeOf(o, setter()), o => Object.setPrototypeOf(o, Object.create(setter())), o => { o.__proto__ = setter() }, o => Object.setPrototypeOf(o, Object.freeze({ b: 1 })),
      o => Object.setPrototypeOf(o, Object.create({ get c() { return 1 } })), o => Object.setPrototypeOf(o, new Proxy({}, { set() { hits++; return true } })), o => Object.setPrototypeOf(o, null),
      o => Object.preventExtensions(o), o => Object.seal(o), o => Object.freeze(o), o => Object.defineProperty(o, 'b', { value: 1, configurable: true }), o => { delete o.a }]
    for (const strict of ['', '"use strict"; ']) for (const body of ['this.a = a; if (f) f(this); this.b = a; this.c = a', 'this.a = a; this.b = a; if (f) f(this); this.c = a', 'this.a = a; if (f) { f(this); this.b = a } else this.b = 1; this.c = a', 'this.a = a; if (f) { f(this); if (this.a) this.b = 2 } this.c = a'])
      for (const change of changes) for (const count of [20, 400, 2500]) {
        const T = Function('return function (a, f) { ' + strict + body + ' }')()
        for (let i = 0; i < count; i++) new T(i)
        for (let i = 0; i < 3; i++) { let o; try { o = new T(i, change); console.log(Object.keys(o) + ' ' + hits) } catch (e) { console.log(e.name + ' ' + hits) } }
      }
  `,
  // Clamped stores round to even in every tier.
  `
    const odd = [0.5, 1.5, 2.5, 254.5, 255.5, 255, 256, -0.5, -1, -0, NaN, Infinity, -Infinity, 1e300, 2 ** 31, 2 ** 32 + 3, -(2 ** 31), 127.49999999999999, 127.50000000000001]
    const put = (a, v, n) => { for (let i = 0; i < n; i++) a[i & 31] = v; return a[0] }, copy = (a, b, k) => { for (let i = 0; i < a.length; i++) a[i] = b[i] * k; return a.join() }, int = (a, k) => { for (let i = 0; i < a.length; i++) a[i] = i * k - 20 | 0; return a.join() }
    const a = new Uint8ClampedArray(32), one = (a, i, v) => { a[i] = v; return a[i] }
    for (const count of [1, 40, 3000]) for (const v of odd) console.log(v + ' ' + put(a, v, count) + ' ' + one(a, 3, v))
    for (let i = 0; i < 300; i++) { copy(a, odd, 1); int(a, 9) }
    console.log(copy(a, odd, 1) + copy(a, odd, -1.5) + copy(a, odd, 0.5) + int(a, 11) + int(a, -4))
    for (const v of ['7.5', null, undefined, true, { valueOf() { return 300 } }]) console.log(String(v) + ' ' + put(a, v, 50) + ' ' + one(a, 4, v))
  `,
  // Unary plus and steps on numbers, comparisons and other values.
  `
    const values = [1, -0, NaN, '7', '', 'x', null, undefined, true, false, { valueOf() { return 4 } }, [3], 2n, Symbol()]
    const show = v => Object.is(v, -0) ? '-0' : typeof v + String(v)
    const forms = ['r = +x', 'r += +x', 'r += +(i > 5)', 'r += +(x > 1)', 'let q = i < 9; q++; r += q', 'let q = x < 9; r = q++; r = [q, r].join()', 'r = -+x', 'r = +!x', 'r = +(x === 1)', 'const b = i > 3; r = +b; if (b === 1) r = -5', 'r = i & 1 ? +x : x', 'if (i > n - 3) r = +x', 'r = o.v; r = +r', 'r = +a[i & 1]', 'r = 1 / +x', 'r = typeof +(i > n)', 'let y = x; for (let j = 0; j < 2; j++) y = +y; r = y']
    for (const form of forms) for (const wrap of [f => f, f => (a, b, c, d) => f(a, b, c, d)]) for (let first = 0; first < 5; first += 2) {
      const f = wrap(Function('x', 'n', 'o', 'a', 'let r = 0; for (let i = 0; i < n; i++) { ' + form + ' } return r'))
      const go = (v, n) => { try { return show(f(v, n, { v }, [v, 1])) } catch (e) { return e.name } }
      for (let i = 0; i < 60; i++) go(values[first], 60)
      const out = [go(values[first], 4000)]
      for (const v of values) out.push(go(v, 40), go(v, 1000))
      console.log(form + ' ' + out.join(' '))
    }
  `,
  // Inlined remainders of integers and fractions, and stores and appends in arms that run late.
  `
    const wrap = (t, k) => { t = t % k; if (t < -1) t += 2; if (t >= 1) t -= 2; return t }, rem = (t, k) => t % k
    class Shade { constructor(d) { this.d = d } one(x) { return wrap(x * this.d, 2) } two(x) { let s = 0; if (x > 3) s = wrap(x * this.d, 2.5); else s = rem(x, 3); return s + 1 } }
    const a = new Shade(0.37), b = new Shade(3)
    let r = 0, q = 0
    for (let i = 0; i < 9000; i++) { r += a.one(i & 63) + b.one(i & 31) * a.two(i & 7) - b.two(-(i & 15)); q += rem(i * 0.25, 2) - rem(-(i & 7), 3) + (i & 1 ? rem(i, 7) : rem(i, -0.3)) }
    console.log([r, q, a.one(5), b.two(9), Object.is(rem(-6, 3), -0)].join(' '))
    const late = (n, from) => { const o = { n: 0 }, l = [0, 0, 0]; let s = '', t = 0; for (let i = 0; i < n; i++) { if (i >= from) { o.n = i; o['k' + (i & 1)] = t; l[i & 3] = i; s += String.fromCharCode(65 + (i & 15)) } else t += i & 3; if ((i & 1023) === 1023) o.m = t } return [JSON.stringify(o), l.join(), s.length, s.slice(-9), t].join(' ') }
    for (const from of [1e9, 2990, 1500, 0, 1e9, 2000]) console.log(late(3000, from) + ' ' + late(9000, from * 2))
  `,
  // Hot writes to dictionary properties, then other attributes and receivers.
  String.raw`
    const big=()=>{const o={};for(let i=0;i<40;i++)o['k'+i]=i;delete o.k3;o.v=1;return o};
    const N=3000,out=[];
    function w(o,x){o.v=x}
    function run(name,f){let r;for(let i=0;i<3;i++)r=f();out.push(name+' '+r)}
    run('plain',()=>{const o=big();let s=0;for(let i=0;i<N;i++){w(o,i);s+=o.v}return s});
    run('two',()=>{const a=big(),b=big();for(let i=0;i<N;i++)w(i&1?a:b,i);return a.v+','+b.v});
    run('readonly',()=>{const o=big();for(let i=0;i<N;i++){if(i==N-5)Object.defineProperty(o,'v',{writable:false});w(o,i)}return o.v});
    run('strict',()=>{'use strict';const o=big();function ws(x){o.v=x}let e='';for(let i=0;i<N;i++){if(i==N-5)Object.freeze(o);try{ws(i)}catch(x){e=x.name}}return e+o.v});
    run('setter',()=>{const o=big();let h=0;for(let i=0;i<N;i++){if(i==N-5)Object.defineProperty(o,'v',{set(x){h+=x},get(){return h}});w(o,i)}return h});
    run('delete',()=>{const o=big();for(let i=0;i<N;i++){if(i==N-5)delete o.v;w(o,i)}return o.v+Object.keys(o).slice(-1)});
    run('proto',()=>{const p=big(),o=Object.create(p);o.z=1;for(let i=0;i<40;i++)o['q'+i]=1;delete o.q1;for(let i=0;i<N;i++){if(i==N-5)delete o.v;w(o,i);if(i==N-7)Object.defineProperty(p,'v',{writable:false})}return o.v+','+p.v});
    run('values',()=>{const o=big();let s='';for(let i=0;i<N;i++)w(o,[1,'a',{},Math.abs,null,undefined,1n][i%7]),s=typeof o.v;return s+typeof o.v});
    run('gc',()=>{const o=big();let s=0;for(let i=0;i<N;i++){w(o,{i,a:[i,i+1]});s+=o.v.a[1]}return s});
    run('global',()=>{globalThis.gv=0;for(let i=0;i<N;i++)globalThis.gv=i;return gv});
    const F=function(){};run('fn',()=>{F.v=0;for(let i=0;i<N;i++)w(F,i);w(Math,7);w([],1);return F.v+','+Math.v});
    run('proxy',()=>{let c=0;const o=big(),p=new Proxy(o,{set(t,k,v){c++;t[k]=v;return true}});for(let i=0;i<N;i++)w(i%9?o:p,i);return c+','+o.v});
    run('method',()=>{class A{m(){return 1}}for(let i=0;i<40;i++)A.prototype['e'+i]=i;delete A.prototype.e1;const a=new A;let s=0;function setm(f){A.prototype.m=f}for(let i=0;i<N;i++){if(i%100==0)setm(()=>i);s+=a.m()}return s});
    console.log(out.join('\n'));
  `,
  // Mixed arms while a loop is profiled, then one hot arm.
  String.raw`
    const N=1000,m=Array.from({length:N},(_,i)=>i&1),z=Array.from({length:N},(_,i)=>1+(i&1));
    function f(a,n){let s=0,t=0;for(let i=0;i<n;i++){const x=a[i];if(x===0)s+=1;t+=x*2;s=s*0.5+t*(x+1)-i;t=t*0.75+(s-x)*(t+2)*0.125}return s+t}
    let r=0;for(let k=0;k<20;k++)r=f(m,N);for(let k=0;k<20000;k++)r=f(z,N);console.log(r)
  `,
  // Fresh objects read in later arms, after aliases, added fields and calls that let them escape.
  String.raw`
    const V = function (x, y) { this.x = x ? x : 0; this.y = y }, W = function (x, y) { this.x = y; this.y = x }
    V.prototype = { sum() { return this.x + this.y }, scale(k) { return new V(this.x * k, this.y * k) }, d: 7, hit: false }
    W.prototype = { sum() { return this.x - this.y }, scale(k) { return new W(this.x + k, this.y) }, d: 9, hit: true }
    const keep = [], poke = o => { o.x = o.x + 1; return o }, bodies = {
      arm: 'const p = new V(i, 2); if (i & 1) s += p.x; else s += p.y * 2; s += p.x',
      armStore: 'const p = new V(i, 2); if (i % 3) p.y = i; s += p.y; if (i & 1) { p.x = 5; s += p.x } s += p.x',
      alias: 'const p = new V(i, 2), q = new V(3, i), r = i & 1 ? p : q; r.x = 10; s += p.x * 2 + q.x',
      child: 'const p = new V(i, 2), q = { p, n: 1 }; q.p.x = 4; if (i & 1) s += p.x; s += p.x + q.p.y',
      late: 'const p = new V(i, 2); if (i & 1) { p.z = i; s += p.z + p.x } else s += p.x; s += p.z === undefined ? 1 : p.z',
      hit: 'const p = new V(i, 2); if (i % 5) { p.hit = true; p.w = -i; s += p.w } else p.hit = false; s += p.hit ? p.w : 1',
      call: 'const p = new V(i, 2); if (i & 1) poke(p); s += p.x + p.sum()',
      inner: 'const p = new V(i, 2); for (let j = 0; j < 3; j++) { s += p.x; p.x = j } s += p.x',
      kept: 'const p = new V(i, 2); if (i === n - 2) { keep.push(p); keep[0].x = 99 } s += p.x',
      ctor: 'const C = i % 7 ? V : W, p = new C(i, 2), q = p.scale(2); s += q.sum() + (q.x > 9 ? q.d : p.d)',
      chain: 'const p = new V(i, 2); if (i & 1) s += p.scale(3).scale(0.5).sum(); else s += p.sum()',
      text: 'const p = new V(i === n - 1 ? "s" : i, 2); if (i & 1) s += p.x; else s = s + p.x',
      proto: 'const p = new V(i, 2); if (i === n - 5) V.prototype.sum = function () { return 1000 }; if (i & 1) s += p.sum(); s += p.d',
      getter: 'const p = new V(i, 2); if (i === n - 5) Object.defineProperty(p, "x", { get() { s += 3; return 50 } }); if (i & 1) s += p.x; s += p.x',
      raise: 'const p = new V(i, 2); try { if (i > n - 4) { p.x = 70; null.q } s += p.x } catch (e) { s += p.x + p.y }'
    }
    for (const name in bodies) {
      const old = V.prototype.sum, f = Function('V', 'W', 'keep', 'poke', 'n', 'let s = 0; for (let i = 0; i < n; i++) { ' + bodies[name] + ' } return s')(V, W, keep, poke, 0)
      const go = Function('V', 'W', 'keep', 'poke', 'return function (n) { let s = 0; for (let i = 0; i < n; i++) { ' + bodies[name] + ' } return s }')(V, W, keep, poke), out = [f]
      for (const n of [50, 5000, 20000, 60, 5000]) { keep.length = 0; V.prototype.sum = old; out.push(go(n)) }
      V.prototype.sum = old
      console.log(name + ' ' + out.join(' '))
    }
  `,
  // Constructors and prototypes that change in a branchy hot loop.
  String.raw`
    const make = k => { const C = function (a) { this.a = a; this.b = k }; C.prototype.get = function () { return this.a + this.b }; return C }
    const ns = { P: make(1) }, run = n => { let s = 0; for (let i = 0; i < n; i++) { if (i % 3 === 0) { const p = new ns.P(i); s += p.get() } else if (i % 3 === 1) s += new ns.P(2).b; else s -= 1 } return s }
    const out = []
    for (let i = 0; i < 4; i++) out.push(run(9000))
    ns.P.prototype = { get() { return -this.a } }; out.push(run(9000), run(9000))
    ns.P = make(5); out.push(run(9000), run(9000))
    ns.P = class { constructor(a) { this.a = a; if (a === 600) throw new Error('six') } get() { return this.a } }
    try { run(9000) } catch (e) { out.push(e.message) }
    ns.P = function (a) { return a & 1 ? { a, b: 2, get() { return 3 } } : 4 }; ns.P.prototype.get = () => 8; out.push(run(900), run(9000))
    ns.P = 5; try { run(9000) } catch (e) { out.push(e.name) }
    console.log(out.join(' '))
  `,
  // A negated operand in && and || with every kind of value.
  `
    const values = [true, false, 0, -0, NaN, 1, 2.5, '', 'a', null, undefined, {}, [], 0n, 3n, Symbol()]
    const forms = ['a && !b && c', '!a && b', '!a || b', 'a || !b || c', '!(a && !b)', '!!a && !b', '!a && !b && !c', '!a === !b', '(!a || !b) && c', '!a ? b : !c']
    const uses = ['if (F) s += 1; else s += 100', 'if (F) { s += 2; if (i > 90) continue } s++', 'if (F) { s += i; if (i > 95) break }', 's += (F) ? 1 : 10', 'const r = F; if (r) s += 3; else if (!r) s += 5', 'while (F) { s++; break }']
    for (const form of forms) {
      let line = form
      for (const use of uses) {
        const body = use.replace('F', form), f = Function('v', 'n', 'let s = 0; for (let i = 0; i < n; i++) { const a = v[i % v.length], b = v[(i + 1) % v.length], c = v[(i >> 2) % v.length]; ' + body + ' } return s'), g = Function('a', 'b', 'c', 'let s = 0; for (let i = 0; i < 1; i++) { ' + body + ' } return s')
        for (let k = 0; k < 40; k++) f([true, false, true], 300)
        line += ' ' + f([true, false, true], 9000) + ' ' + f([{}, null, {}], 3000) + ' ' + f(values, 3000)
        let t = 0
        for (let k = 0; k < 3000; k++) t += g(k & 1 ? true : false, k & 2 ? true : false, true)
        for (const a of values) for (const b of values) t = (t * 3 + g(a, b, a)) % 1000003
        line += ' ' + t
      }
      console.log(line)
    }
  `,
  // Forwarded calls, repeated field reads and field additions, then other
  // receivers, aliases, accessors, prototypes and errors in the same code.
  String.raw`
    function show(...a) { console.log(a.map(x => { try { return typeof x === "object" && x ? JSON.stringify(x) : Object.is(x, -0) ? "-0" : String(x) } catch (e) { return "E" + e } }).join(" ")) }
    function hot(f, ...a) { for (let i = 0; i < 6000; i++) f(...a); }
    // forwarded calls
    {
      function Base(a, b) { this.a = a; this.b = b; this.sum = a + b; }
      function Mid(a, b, c) { Base.call(this, a, b); this.c = c; }
      function Leaf(a, b, c, d) { Mid.call(this, a, b, c); this.d = d; this.e = this.sum * 2; }
      Leaf.sup = Mid;
      function run(n, a, b) { let s = 0, o; for (let i = 0; i < n; i++) { o = new Leaf(a, b, i, i + 1); s += o.e + o.c; } return [s, o]; }
      for (let i = 0; i < 40; i++) run(300, 1, 2);
      show(...run(300, 1, 2)); show(...run(300, 1.5, -0)); show(...run(5, "x", 2)); show(...run(5, 2147483647, 1)); show(...run(5));
      show(...run(5, { valueOf() { return 3 } }, 1));
      let calls = 0;
      try { show(...run(5, { valueOf() { if (++calls == 7) throw new Error("v" + calls); return 1 } }, 1)) } catch (e) { show(e.message, calls) }
      Object.defineProperty(Base.prototype, "sum", { set(v) { this.z = v }, get() { return 9 }, configurable: true });
      Object.defineProperty(Leaf.prototype, "c", { set(v) { this.y = v }, get() { return 4 }, configurable: true });
      show(...run(300, 1, 2)); delete Leaf.prototype.c; show(...run(300, 1, 2));
      const old = Function.prototype.call; Function.prototype.call = function () { return 1 };
      show(...run(5, 1, 2)); Function.prototype.call = old; show(...run(5, 1, 2));
    }
    {
      function sloppy(x) { this.q = x; return typeof this; }
      function strict(x) { "use strict"; return typeof this + x; }
      function f(r, x) { return sloppy.call(r, x) + strict.call(r, x); }
      const o = {}; for (let i = 0; i < 6000; i++) f(o, i);
      show(f(o, 1)); show(f(5, 1), f("s", 2), f(true, 3)); show(f(undefined, 77), globalThis.q); show(f(null, 78), globalThis.q); show(f(Symbol.iterator, 1).length);
      function g(r) { return few.call(r); } function few(a, b) { return [this === o, a, b, arguments.length].join() }
      hot(g, o); show(g(o)); function none() { return few.call() } hot(none); show(none());
      function args(r, a) { return many.call(r, a, a + 1, a + 2, a + 3) } function many(a, b) { return a + b + (this.k | 0) }
      hot(args, { k: 3 }, 4); show(args({ k: 3 }, 4), args({ k: "z" }, 4), args({ get k() { return 5 } }, 1.5), args({ k: 1 }, "s"));
      function thrower(x) { if (x > 5) throw new RangeError("t" + x); this.n = x; return x } function th(r, x) { try { return thrower.call(r, x) + 1 } catch (e) { return e.message + r.n } }
      const p = { n: 0 }; hot(th, p, 3); show(th(p, 3), th(p, 9), th(p, 4)); show(th(Object.freeze({ n: 1 }), 4));
    }
    // field additions through aliases, frozen and changed prototypes
    {
      function P() { } function add(o, u, a, b, c) { o.a = a; o.b = b; if (u) u.b = 100; o.c = c; return o.a + o.b + o.c }
      for (let i = 0; i < 9000; i++) { const p = new P; add(p, i % 3 ? p : null, i, 2, 3); }
      const p = new P; show(add(p, p, 1, 2, 3), p); show(add(new P, null, 1.5, -0, NaN)); show(add(Object.freeze(new P), null, 1, 2, 3));
      show(add(Object.preventExtensions(new P), null, 1, 2, 3)); show(add({ c: 1 }, null, 1, 2, 3)); show(add({ set b(v) { this.w = v }, get b() { return 8 } }, null, 1, 2, 3));
      Object.defineProperty(P.prototype, "b", { value: 6, writable: false, configurable: true }); show(add(new P, null, 1, 2, 3));
      Object.setPrototypeOf(P.prototype, { set c(v) { this.t = v } }); show(add(new P, null, 1, 2, 3));
      delete P.prototype.b; Object.setPrototypeOf(P.prototype, Object.prototype); show(add(new P, null, 1, 2, 3));
    }
    // repeated loads: aliases, kinds of stores, joins, calls
    {
      function N(x, y) { this.x = x; this.y = y; } function M(y, x) { this.y = y; this.x = x; }
      let hook = null; const side = o => { if (hook) hook(o) };
      function f(p, q, k, c) { let s = p.x + p.y; if (c) { q.x = k; s += p.x } else { q.y = k; s += p.x + p.y } s += p.x * 3 + p.y; side(p); s += p.x; q.y = s; return s + p.y + p.x + q.x }
      const mk = [() => new N(1, 2), () => new M(3, 4)];
      for (let i = 0; i < 20000; i++) { const p = mk[i & 1](), q = i % 3 ? p : mk[i % 5 & 1](); f(p, q, i & 7, i & 2) }
      for (const a of mk) for (const b of [...mk, null]) for (const c of [0, 1]) for (const k of [1, 1.5, -0, NaN, "s", 2147483647]) { const p = a(), q = b ? b() : p; show(f(p, q, k, c), p, q) }
      hook = o => { o.x = 50 }; show(f(new N(1, 2), new M(1, 2), 1, 1)); hook = o => { delete o.x }; show(f(new N(1, 2), new M(1, 2), 1, 1));
      hook = o => { Object.defineProperty(o, "x", { get() { return 7 } }) }; show(f(new N(1, 2), new M(1, 2), 1, 1)); hook = null;
      show(f({ x: 1, get y() { return this.x } }, new N(1, 2), 1, 0)); try { show(f(null, new N(1, 2), 1, 0)) } catch (e) { show(e.name) } try { show(f(new N(1, 2), undefined, 1, 0)) } catch (e) { show(e.name) }
      show(f(new N(null, "a"), new N(1, 2), 1, 0));
    }
    {
      var glob = { m: 1 }, gx = 1; function other() { gx++ }
      function g(o, c) { let s = gx + glob.m; if (c) { gx = s; s += gx } else s -= glob.m; o.m = s; s += glob.m + gx; if (c > 1) other(); return s + gx + glob.m }
      const o = { m: 1 }; for (let i = 0; i < 9000; i++) { gx = 1; glob.m = 1; g(i & 1 ? o : glob, i % 3) }
      for (const c of [0, 1, 2]) { gx = 1; glob = { m: 5 }; show(g(glob, c), g(o, c), gx, glob); gx = "s"; show(g(glob, c)); gx = 1.5; glob = { z: 1, m: 2 }; show(g(glob, c)) }
    }
    {
      function T(l, r, v) { this.l = l; this.r = r; this.v = v } const nil = new T(null, null, 0); nil.l = nil.r = nil;
      function walk(t, n) { let s = 0; for (let i = 0; i < n; i++) { if (t.v > 3 && t.l.v < 9 || t.r.v == 1) { t.l.v = t.v - 1; s += t.l.v + t.v } else { t.v = t.v + 1; s += t.v + t.r.v } if (i % 7 == 0) t.r = new T(t.l, t.r, i % 4); t = t.r } return s }
      for (let i = 0; i < 400; i++) walk(new T(new T(nil, nil, 2), new T(nil, nil, 5), i % 9), 60);
      show(walk(new T(new T(nil, nil, 2), new T(nil, nil, 5), 1), 60), walk(new T(new T(nil, nil, 2.5), new T(nil, nil, 5), 4), 60), nil.v);
      try { show(walk(new T(null, null, 4), 3)) } catch (e) { show(e.name) }
    }
    // allocation pressure between calls
    {
      function C(a) { this.a = a; this.list = [a, a + 1]; } function D(a) { C.call(this, a); this.s = "k" + a; this.o = { a } }
      let keep = []; for (let i = 0; i < 300000; i++) { const d = new D(i); if (i % 1000 == 0) keep.push(d) } let bad = 0;
      keep.forEach((d, i) => { const n = i * 1000; if (d.a !== n || d.list[1] !== n + 1 || d.s !== "k" + n || d.o.a !== n) bad++ }); show("gc", bad, keep.length);
    }
  `,
  // Operators that change a field through user code between two reads.
  String.raw`
    // user code run by operators between two loads of a field
    var o, n = 0;
    const evil = { valueOf() { o.x = 100 + n++; return 1 }, toString() { o.x = 200 + n++; return "1" } };
    const ops = ['a == b', 'a != b', 'a === b', 'a & b', 'a | b', 'a + b', 'a - b', 'a < b', 'a >= b', '-a', '+a', 'String(a)', '!a', 'a << b', 'typeof a', 'a in w', 'w[a]', '(w[a] = 1)', 'a instanceof F', 'a % b', '~a', 'a >>> b'];
    for (const op of ops) {
      const f = Function('F', 'w', 'return function (o, a, b, c) { let s = o.x; if (c) { o.y = 2; s += o.x } const t = ' + op + '; s += o.x + o.y; return s + ":" + String(t) + ":" + o.x }')(function () { }, [1, 2, 3]);
      for (const warm of [[1, 2], ['a', 'b'], [evil, 1], [1, evil], [null, undefined]]) {
        const g = Function('F', 'w', 'return ' + f.toString())(function () { }, [1, 2, 3]);
        let r = [];
        for (let i = 0; i < 5000; i++) { o = { x: 1, y: 1 }; try { g(o, warm[0], warm[1], i & 1) } catch (e) { } }
        n = 0;
        for (const [a, b] of [[1, 2], [evil, 1], [1, evil], ['1', evil], [2.5, -0], [null, 1]]) for (const c of [0, 1]) { o = { x: 1, y: 1 }; try { r.push(g(o, a, b, c)) } catch (e) { r.push(e.name) } }
        console.log(op + ' ' + r.join(' '));
      }
    }
  `,
  // Loops that follow each other in an outer loop or a function, with breaks,
  // skipped loops, calls, user code and errors in any of them.
  String.raw`
    function L(a) { this.elms = a } L.prototype = { size() { return this.elms.length }, at(i) { return this.elms[i] }, add(v) { this.elms.push(v) }, take() { return this.elms.pop() } }
    function V(id, on) { this.id = id; this.on = on; this.links = new L([]); this.w = 0 } V.prototype.ok = function () { return this.on }
    function W(id) { this.id = id; this.w = 1; this.links = new L([]) } W.prototype.ok = function () { return this.w > 2 }
    const forms = {
      plain: 'for (let i = 0; i < v.links.size(); i++) { const c = v.links.at(i); if (!c.ok()) bad.add(c) } for (let i = 0; i < v.links.size(); i++) { const c = v.links.at(i); if (c != skip && c.ok()) { c.w++; s += c.id } }',
      three: 'let k = 0; for (let i = 0; i < 3; i++) k += i; for (let i = 0; i < v.links.size(); i++) k += v.links.at(i).id; for (let i = k & 3; i > 0; i--) { s += i; v.w = v.w + 1 & 7 } s += k',
      breaks: 'for (let i = 0; i < v.links.size(); i++) { if (v.links.at(i) === skip) break; s++ } let j = 0; while (j < v.links.size()) { if (v.links.at(j).w > 5) { s += 100; break } j++ } s += j',
      skipped: 'if (v.w & 1) { for (let i = 0; i < 4; i++) s += i } for (let i = 0; i < 3; i++) { v.w = v.w + i & 15; s += v.w } if (s & 1) for (let i = 0; i < 2; i++) s += v.id',
      carried: 'let a = v.id, b = 1.5; for (let i = 0; i < 4; i++) { const t = a; a = b; b = t + 1 } for (let i = 0; i < 3; i++) { b += a; a = i } s += a + b; if (s > 1e9) s = 0',
      nested: 'for (let i = 0; i < 2; i++) for (let j = 0; j < 2; j++) s += i * j + v.id; for (let i = 0; i < 3; i++) s -= i'
    }
    for (const name in forms) for (const inner of [0, 1]) {
      const body = inner ? 'let s = 0; const v = list[n % list.length]; ' + forms[name] + '; return s' : 'let s = 0, n0 = 0; const todo = new L(list.slice()); while (todo.size() > 0) { const v = todo.take(); ' + forms[name] + '; if (++n0 < n) todo.add(list[n0 % list.length]) } return s'
      const f = Function('L', 'return function (list, skip, bad, n) { ' + body + ' }')(L), out = []
      const make = odd => { const l = []; for (let i = 0; i < 12; i++) l.push(odd && i % 3 == 0 ? new W(i) : new V(i, i % 4 != 0)); l.forEach((v, i) => { for (let k = 0; k < i % 5; k++) v.links.add(l[(i + k * 5) % 12]) }); return l }
      const go = (l, n) => { const bad = new L([]); try { out.push(f(l, l[5], bad, n)) } catch (e) { out.push(e.name + e.message.length * 0) } out.push(bad.size(), l.map(v => v.w).join('')) }
      const l = make(0); for (let i = 0; i < 300; i++) f(l, l[5], new L([]), inner ? i : 60)
      if (inner) for (let i = 0; i < 9000; i++) f(l, l[5], new L([]), i)
      go(l, 50); go(make(0), 0); go(make(1), 70); go(make(0), 7)
      const odd = make(0); odd[3].links.elms[1] = null; go(odd, 40); odd[3].links = { size() { return 2 }, at(i) { odd[1].w = 9; return odd[i] } }; go(odd, 41); odd[2].id = 'x'; go(odd, 42); odd[4].id = 2147483647; odd[4].w = 0.5; go(odd, 43)
      Object.defineProperty(odd[7], 'w', { get() { return 6 }, set(x) { odd[8].on = !odd[8].on } }); go(odd, 44); go(l, 45)
      console.log(name + ' ' + inner + ' ' + out.join(' '))
    }
  `,
  // Strings joined with other primitives, then with operands that run user
  // code, throw or grow too long, while other values stay live.
  String.raw`
    function P(name, n) { this.name = name; this.n = n } function Q(p) { P.call(this, 'q' + p.n, p.n); this.p = p; this.text = this.name + p.name }
    let calls = 0
    const forms = {
      left: 's = "v" + a; k += s.length', right: 's = a + "v"; k += s.length', both: 's = a + b; k += s.length', chain: 's = "x" + a + ":" + b + ";"; k += s.length',
      build: 's += a; if (s.length > 200) s = ""; k += s.length', live: 'const x = i * 0.5, y = i + 3, o = { a, y }; s = "k" + a + b; k += x + y + o.y', arm: 'if (i & 1) s = "a" + a; else s = b + "b"; k += s.length',
      make: 'const p = new P("p" + i, i), q = new Q(p); s = q.text; k += q.n + q.p.name.length', key: 'm["k" + (i & 7)] = a; s = "k" + (i & 3); k += m[s] === a ? 1 : 2'
    }
    const odd = [{ valueOf() { return ++calls } }, { toString() { return 't' + ++calls } }, { valueOf() { throw new Error('boom') } }, Symbol.iterator, 5n, [1, 2], null, undefined, true, -0, NaN, 1e21, 0.1, 2147483648, -7, '', 'é😀', '\ud83d']
    for (const name in forms) {
      const f = Function('P', 'Q', 'return function (a, b, n, m) { let s = "", k = 0; for (let i = 0; i < n; i++) { ' + forms[name] + ' } return s + "/" + k }')(P, Q), out = []
      for (let i = 0; i < 40; i++) f(i, 'w' + i, 200, {})
      out.push(f(7, 'z', 3000, {}), f(1.5, 'z', 300, {}), f('m', 'z', 300, {}))
      for (const a of odd) for (const n of [1, 40]) { try { out.push(f(a, 'z', n, {})) } catch (e) { out.push(e.name) } try { out.push(f('y', a, n, {})) } catch (e) { out.push(e.name) } }
      out.push(calls, f(7, 'z', 3000, {})); let h = 0; const all = out.join(' '); for (let i = 0; i < all.length; i++) h = h * 31 + all.charCodeAt(i) | 0
      console.log(name + ' ' + h + ' ' + all.slice(0, 300))
    }
    // The join of two halves is too long. The error leaves the hot loop.
    const join = (a, b, n) => { let k = 0; for (let i = 0; i < n; i++) k += (a + b).length; return k }, big = 'x'.repeat(2 ** 28)
    for (let i = 0; i < 50; i++) join('a' + i, 'b', 300)
    try { console.log('long ' + join(big, big, 3)) } catch (e) { console.log('long ' + e.name) } console.log('long ' + join('a', 'b', 9))
    // Literals of all lengths at many page offsets.
    let bad = 0; for (let k = 0; k < 6000; k++) { const s = 'ab\u00e9defghijklmnopqrs'.slice(0, k % 17), f = Function('i', 'return "' + s + '" + i + "|" + (i + "' + s + '")'); for (const i of [0, 42, 100, -5, 2147483647, 1.5]) if (f(i) !== [s, i, '|', i, s].join('')) bad++ }
    console.log('literals ' + bad)
  `,
  // Stores that fill holes of new arrays, with receivers that must take
  // the full assignment and prototypes that gain an index later.
  String.raw`
    function fill(a, n, v) { for (let i = 0; i < n; i++) a[i] = v + i; return a }
    function field(o, n, v) { for (let i = 0; i < n; i++) { o.count++; if (o.count > 26) o.count = 1; o.a[i] = v === 1 ? o.count : v } return o.a }
    function one(a, i, v) { a[i] = v; return a.length }
    const show = a => { let s = a.length + ':'; for (let i = 0; i < a.length; i++) s += (i in a ? Object.is(a[i], -0) ? '-0' : String(a[i]) : '_') + ','; return s }
    const values = [1, 0.5, -0, NaN, 'x', null, undefined, true, 2147483648], makers = {
      fresh: () => new Array(6), gaps: () => [1, , 3, , 5.5, ,], packed: () => [1, 2, 3, 4, 5, 6], doubles: () => [0.5, 1.5, , 3.5, 4, 5],
      sealed: () => Object.seal([1, , 3, , 5, 6]), closed: () => Object.preventExtensions(new Array(6)), frozen: () => Object.freeze([1, , 3, , 5, 6]),
      proto: () => Object.setPrototypeOf(new Array(6), { __proto__: Array.prototype, set 2(v) { hits++ } }), nullish: () => Object.setPrototypeOf(new Array(6), null), empty: () => []
    }
    let hits = 0
    const round = name => { let all = ''
      for (const kind in makers) for (const v of values) {
        for (const f of [a => fill(a, 6, v), a => field({ a, count: 24 }, 6, v), a => { for (let i = 5; i >= 0; i--) one(a, i, v); return a }]) { const a = makers[kind](); try { f(a) } catch (e) { all += e.name + ' ' } all += show(a) + ' ' }
      }
      let h = 0; all += hits; for (let i = 0; i < all.length; i++) h = h * 31 + all.charCodeAt(i) | 0
      console.log(name + ' ' + h + ' ' + hits + ' ' + all.slice(0, 160))
    }
    const warm = () => { let k = 0; for (let i = 0; i < 6000; i++) { k += fill(new Array(4), 4, i).length; k += field({ a: new Array(4), count: i % 26 }, 4, 1)[3]; one(new Array(4), i & 3, i) } return k }
    console.log('warm ' + warm()); round('first'); console.log('warm ' + warm()); round('second')
    Object.defineProperty(Array.prototype, 3, { set(v) { hits++ }, get() { return 'p' }, configurable: true })
    console.log('setter ' + show(fill(new Array(5), 5, 1)) + show(field({ a: new Array(5), count: 1 }, 5, 1)) + one(new Array(5), 3, 1) + ' ' + hits); console.log('warm ' + warm()); round('setter')
    delete Array.prototype[3]; Object.defineProperty(Object.prototype, 1, { value: 7, writable: false, configurable: true })
    round('readonly'); delete Object.prototype[1]; console.log('warm ' + warm()); round('last')
  `,

  // Read, change and store packed integers in place.
  String.raw`
    function digits(a, n, c) { for (let k = 0; k < n; k++) for (let i = 0; i < a.length; i++) { const v = (a[i] | 0) * 3 + c; a[i] = v & 0xffff; c = v >> 16 } return a }
    function halves(a, n) { for (let k = 0; k < n; k++) for (let i = 0; i < a.length; i++) a[i] = a[i] * 0.5 + 1; return a }
    function boxed(o, n, c) { for (let k = 0; k < n; k++) { for (let i = 0; i < o.a.length; i++) { const b = o.a; b[i] = (b[i] * 3 + c) & 0xffff; o.c = c = b[i] & 7 } } return o.a }
    const ints = () => { const a = []; for (let i = 0; i < 12; i++) a.push(i * 7); return a }, text = a => a.map(String).join()
    for (let i = 0; i < 300; i++) { digits(ints(), 40, i); halves(ints().map(x => x * 64), 5); boxed({ a: ints(), c: 0 }, 40, i) }
    console.log('packed ' + text(digits(ints(), 900, 3)) + ' ' + text(halves(ints(), 60)) + ' ' + text(boxed({ a: ints(), c: 0 }, 900, 5)))
  `,
  // Whole functions with several loops: loops that run late, loops at the join
  // of a condition, breaks in either arm, untrained tails and nested exits.
  String.raw`
    function P(v, n) { this.v = v; this.n = n } P.prototype.cost = function (k) { return this.v * k + 1 }
    const fs = {
      tail: function (l, k, box) { let s = 0; for (let i = 0; i < l.length; i++) s += l[i].v * k; let b = s > 40 ? 1 : s < -40 ? -1 : 0; if (b === 0) { box[0] = s; return s } let at = b, c = s; for (;;) { const e = l[at < 0 ? l.length - 1 : 0].cost(at) + c / 2; if (e < c) { c = e; at += b } else break } box[0] = at; return c },
      header: function (l, k, box) { let a = 0, x = 0; for (const p of l) a += p.v; if (a > 50) { x = 1; a = 3 } else if (a > 20) { x = 2; a = 4 } else { box[0] = a; return a } for (;;) { const y = x + l[0].cost(a); if (y > 60) { box[0] = x; break } x = y; a-- ; if (a < -9) return x } return x + a },
      list: function (l, k, box) { if (k < 0 && l.length < 2) return false; for (let c = box.head; c; c = c.n) if (c.v == k) if (c.on == false) return false; return true },
      after: function (l, k, box) { let s = 0; for (let i = 0; i < l.length; i++) s += l[i].v; if (s < 45) return s; const q = box.extra; return q.a + q.b.c },
      swap: function (l, k, box) { let a = 1, b = 2, s = 0; for (let i = 0; i < 3; i++) s += i; for (;;) { const t = a; if (s < 20) { a = b; b = t; s += a } else break } return a * 100 + b * 10 + s },
      nest: function (l, k, box) { let s = 0; for (let j = 0; j < 3; j++) { const w = l.slice(); while (w.length > 0) { const p = w.pop(); if (p.v > 6) { s += p.v; continue } for (let c = p; c; c = c.n) { if (c.v < 0) break; s += c.v + k; if (s > 1e6) return s } for (let i = 0; i < 2; i++) s += i * p.v } } return s }
    }
    for (const name in fs) {
      const f = fs[name], out = [], box = { head: null, extra: { a: 1, b: { c: 2 } } }
      const mk = (n, d) => { const l = []; for (let i = 0; i < n; i++) l.push(new P(i + d, i % 3 ? l[i - 1] : null)); return l }
      const go = (l, k, b = box) => { let r; try { r = f(l, k, b) } catch (e) { r = e.name } out.push(Object.is(r, -0) ? '-0' : r, b[0]) }
      const small = mk(5, 0); for (let i = 0; i < 12000; i++) f(small, 1, box)
      go(small, 1); for (let i = 0; i < 6; i++) { go(mk(10 + i, i), 2); go(mk(6, -9 - i), 3.5) }
      box.head = small[4]; for (let i = 0; i < 9000; i++) { f(small, i & 7, box); if (i % 9 == 0) f(mk(11, 1), 3, box) }
      go(small, 3); go(small, 4); small[3].on = false; go(small, 3); go(mk(11, 1), NaN); go(mk(11, 1), -0); go(mk(12, 0.5), 1e300)
      const odd = mk(11, 2); odd[0].cost = function (k) { odd[1].v++; return k }; go(odd, 1); odd[4].v = 'x'; go(odd, 1); odd[5].v = { valueOf() { odd[6].v = 1; return 3 } }; go(odd, 1)
      odd[7] = null; go(odd, 1); go(mk(11, 1), 1, { head: { v: 1, get n() { return null } }, extra: null }); go(mk(11, 1), 1, { head: undefined, get extra() { return { a: 'q', b: { c: 1n } } } }); go([], -1); go(small, 1)
      console.log(name + ' ' + out.map(String).join(' '))
    }
  `,
  // Setters called from optimized code: exceptions, recursion, allocation and
  // changes of the prototype, the receiver and the setter itself.
  String.raw`
    let h = 0; const add = x => { h = (h * 31 + (typeof x === 'number' ? x * 8 | 0 : String(x).length)) | 0 }
    class A { constructor() { this._k = 0; this.n = 0 } set k(v) { if (v === undefined) v = 0; this._k = v; this.n++; if (v === 77) throw Error('x'); if (v === 5) this.s = [v, { v }] } get k() { return this._k } }
    class B { constructor() { this.a = new A } set all(v) { this.a.k = v; this.last = v } }
    function f(b, v) { const r = b.a.k = v; b.all = v + 1; return r }
    function g(b, v) { let t = 0; try { b.a.k = v; t = 1; b.all = v; t = 2 } catch (e) { t += 10 } return t }
    function lp(b, n) { let s = 0, d = 0.5; for (let i = 0; i < n; i++) { b.a.k = i; d += 0.25; s += b.a.k + d; b.a.k = undefined } return s }
    const b = new B, tr = (fn, ...a) => { try { return fn(...a) } catch (e) { return e.constructor.name } }
    for (let i = 0; i < 9000; i++) { add(tr(f, b, i & 127)); add(b.a.n); add(tr(g, b, i % 100)); if (i % 1500 == 0) { b.a = new A; add(tr(lp, b, 4000)) } }
    // a setter that grows arguments, deletes itself, recurses, or replaces the prototype
    class C { set k(v) { this.v = arguments.length + v; if (v > 90) Object.defineProperty(C.prototype, 'k', { set(x) { this.v = -x }, configurable: true }) } }
    const c = { a: new C, all: 0 }; for (let i = 0; i < 20000; i++) { add(tr(f, c, i & 63)); add(c.a.v) } add(tr(f, c, 95)); add(c.a.v); for (let i = 0; i < 100; i++) { add(tr(f, c, i)); add(c.a.v) }
    class D { set k(v) { if (v > 0) { const d = new D; d.k = v - 1; this.d = d } else this.z = [1.5] } }
    const d = { a: new D, all: 0 }; for (let i = 0; i < 9000; i++) add(tr(f, d, i & 7)); add(tr(f, d, 1e6)); add(tr(f, d, 4))
    class E { set k(v) { 'use strict'; this.w = v } }
    const e = { a: new E, all: 0 }; for (let i = 0; i < 9000; i++) add(tr(f, e, i / 3)); Object.freeze(e.a); add(tr(f, e, 1)); e.a = null; add(tr(f, e, 1)); e.a = 5; add(tr(f, e, 1)); e.a = new Proxy(new E, {}); add(tr(f, e, 1)); e.a = Object.create(new E); add(tr(f, e, 3)); add(e.a.w)
    console.log(h)
  `,
  // Conditions of several parts around inlined short-circuit predicates, with
  // a store to a second object of the same shape inside the loop.
  String.raw`
    const digit = c => c >= 48 && c <= 57, word = c => c === 95 || c >= 97 && c <= 122
    class Scan {
      constructor(s) { this.s = s; this.pos = 0; this.col = 0; this.ch = s.charCodeAt(0) }
      odd() { return this.ch > 200 && this.ch < 300 }
      next() { this.pos++; this.col++; this.ch = this.pos < this.s.length ? this.s.charCodeAt(this.pos) : -1 }
      run(other) {
        const from = this.pos
        for (;;) {
          while (word(this.ch) || digit(this.ch) || (this.ch >= 128 && this.odd())) { this.next(); other.col = this.col }
          if (this.ch == 92) { this.next(); if (this.ch == 117) { this.next(); continue } return 'bad' + this.pos }
          break
        }
        return this.s.substring(from, this.pos) + ':' + this.col
      }
    }
    const out = [], text = ['abc123_x9', 'a\\u12b', 'q\\x', '\u00ff\u0100zz9', '', '99 a', 'z'.repeat(300) + '-']
    for (let i = 0; i < 6000; i++) { const s = new Scan(text[i % 2 ? 0 : 5]), r = s.run(i & 4 ? s : new Scan('b')); if (i % 1000 == 0) out.push(r) }
    for (let k = 0; k < 40; k++) for (const t of text) { const s = new Scan(t), o = k % 3 ? new Scan('b') : s, r = s.run(o); if (k % 13 == 0) out.push(r.length, r.slice(-9), o.col) }
    const s = new Scan(text[0]); s.ch = NaN; out.push(s.run(s)); s.ch = '97'; s.pos = 0; out.push(s.run(s)); s.ch = { valueOf() { s.col = 50; return 98 } }; s.pos = 1; out.push(s.run(s))
    const p = new Scan(text[6]); let n = 0; Object.defineProperty(p, 'ch', { get() { return n++ < 40 ? 97 : 0 }, set(v) { p.last = v } }); out.push(p.run(p), p.last)
    Scan.prototype.odd = function () { return this.pos < 2 }; for (const t of text) out.push(new Scan(t).run(new Scan('b')).length)
    console.log(out.join(' '))
  `,
  // Text keys made at run time on dictionaries, layouts and their prototypes:
  // own and inherited hits, misses that become hits, getters, holes and GC.
  String.raw`
    const fresh = (s, i) => { const t = '<' + s + '>' + (i & 1); return t.substring(1, 1 + s.length) }
    const get = (o, k) => { const d = o[k]; return d != undefined ? d : null }, put = (o, k, v) => { if (o[k] != undefined) return 0; o[k] = v; return 1 }
    const show = v => typeof v === 'function' ? 'f' + v.name : typeof v === 'object' ? v === null ? 'null' : 'obj' : Object.is(v, -0) ? '-0' : String(v)
    class Base { constructor() { this.a = 1; this.toString = undefined } own() {} get acc() { return this.a } }
    const names = ['a', 'acc', 'own', 'toString', 'valueOf', 'constructor', '__proto__', 'length', '', '7', '-0', 'k1', 'k8', 'k9', 'k40', 'k41', 'averyveryverylongpropertynamewithmanyunits', 'averyveryverylongpropertynamewithmanyunitt', 'näme', '\u0416', '\ud83d\ude00', 'late']
    const makes = [n => { const o = {}; for (let i = 0; i < n; i++) o['k' + i] = i; return o }, n => { const o = new Base; for (let i = 0; i < n; i++) o['k' + i] = -i; return o }, n => { const o = Object.create(null); for (let i = 0; i < n; i++) o['k' + i] = i / 2; o['averyveryverylongpropertynamewithmanyunits'] = NaN; o['näme'] = 'x'; return o }, n => { const p = Object.create(new Base); p.k1 = 'p'; const o = Object.create(p); for (let i = 2; i < n; i++) o['k' + i] = i; o['\u0416'] = undefined; return o }]
    const out = []
    for (const make of makes) for (const n of [0, 8, 9, 10, 41, 300]) {
      const o = make(n); let h = 0
      const all = () => { let r = ''; for (let i = 0; i < names.length; i++) { let v; try { v = get(o, fresh(names[i], i)) } catch (e) { v = e.name } r += show(v) + ',' } return r }
      out.push(all()); for (let i = 0; i < 400; i++) all().length
      for (let i = 0; i < 60; i++) { h += put(o, fresh('n' + i % 40, i), i); if (i % 7 == 0) delete o[fresh('n' + (i - 3), i)]; h = h * 3 + (get(o, fresh('n' + (i - 1), i)) ?? -5) | 0 }
      Object.defineProperty(o, 'late', { get() { h++; return this === o ? 'g' : 'bad' }, configurable: true }); out.push(h, all())
      delete o.late; Object.prototype.late = 'P'; out.push(all()); Base.prototype.late = -0; out.push(all()); delete Object.prototype.late; delete Base.prototype.late; out.push(all())
      let junk = []; for (let i = 0; i < 3000; i++) { junk.push({ ['j' + i]: i }); if (i % 500 == 0) all() } out.push(all(), h)
      Object.setPrototypeOf(o, { late: 5, k9: 'q' }); out.push(all()); Object.setPrototypeOf(o, new Proxy({}, { get(t, k) { return 'x' + String(k).length } })); out.push(all()); Object.setPrototypeOf(o, [1, 2]); out.push(all())
    }
    for (const v of [null, undefined, 5, 'str', [1, 2], () => 1, true, 3n, new Map, new Date(0), globalThis]) for (const k of ['length', 'size', 'name', 'zz', '1']) for (let i = 0; i < 3; i++) { try { out.push(show(get(v, fresh(k, i)))) } catch (e) { out.push(e.name) } }
    let h = 0; for (const c of out.join(';')) h = h * 31 + c.charCodeAt(0) | 0
    console.log(h)
  `,

  // Whole functions that leave for their baseline, and two loops with one header.
  String.raw`
    const shown = [];
    // Exits of a whole optimized function that go on in its baseline.
    function Leave(kind, items, o) {
      let sum = 0, text = '';
      for (let i = 0; i < items.length; i++) sum += items[i];
      if (kind & 1) { try { sum += o.get(kind); } catch (e) { text += e.message; } }
      const live = sum + kind;
      if (kind & 2) { text += [...items].join(); for (const k in o) text += k; }
      return live + ':' + (kind & 4 ? o.missing ?? -0 : sum) + text;
    }
    {
      const o = {get(k) { if (k % 5 == 0) throw Error('e' + k); return k / 2; }, a: 1};
      let out = 0, last = '';
      for (let i = 0; i < 120000; i++) {
        const r = Leave(i % 40 ? 0 : i / 40 & 7, i % 1000 ? [1, 2, 3] : [1, , NaN], o);
        out = (out * 31 + r.length + r.charCodeAt(0)) | 0;
        if (i % 9973 == 0) last += r + '|';
      }
      for (let k = 0; k < 8; k++) for (let i = 0; i < 9000; i++) {
        const r = Leave(k, [i, -0], o);
        out = (out * 31 + r.length + r.charCodeAt(r.length - 1)) | 0;
        if (i == 8999) last += r + '|';
      }
      shown.push(out + last);
    }
    // An inner and an outer loop start at the same header.
    function Shared(text, at) {
      let n = 0;
      for (;;) {
        while (at < text.length && text.charCodeAt(at) > 64) { at++; n += 2; }
        if (at < text.length && text.charCodeAt(at) == 32) { at++; n = -n; continue; }
        break;
      }
      return n + at / 2;
    }
    {
      let out = 0;
      for (let i = 0; i < 60000; i++) out += Shared('ab cde f  ghij' + (i % 7 ? '' : ' k-l'), i % 5);
      shown.push(out);
    }
    console.log(shown.join(' '));
  `,

  // Constructors with fewer or more arguments, a changed prototype or another
  // closure, and lists that a call changes between two checks.
  String.raw`
    function A(a, b, c) { this.a = a; this.f = [a]; this.b = b; this.c = c; this.n = arguments.length }
    function B(a, b) { this.f = [a, b]; if (a === 5) return { a: 'other' }; if (a === 6) return 7; if (a === 7) throw new Error('b' + b); this.a = a; this.b = b }
    function Wide(a) { this.f = [a]; this.a = a; this.b = 1; this.c = 2; this.d = 3; this.e = 4; this.g = 5; this.h = 6; this.i = 7; this.j = 8; this.k = 9 }
    function Bare(a, b) { if (b === undefined) Bare.last = this; Bare.sum = (Bare.sum | 0) + a }
    A.prototype.sum = function () { return this.a + this.f.length + (this.b === undefined ? 1 : 2) }
    let k = 0
    function go(n, m) { let s = 0; for (let i = 0; i < n; i++) { const x = new A(i), y = new B(i % m), z = new A(1, 2, 3, 4), w = new Wide(i), v = new Bare(1); s += x.sum() + x.n + z.n + z.sum() + w.k + w.a + (v === Bare.last ? 1 : 0) + (y.b === undefined ? 1 : 0) + (y instanceof B ? 3 : 0) } return s }
    const run = m => { try { return go(500, m) } catch (e) { return e.message } }, show = t => console.log(t + ' ' + run(5) + ' ' + run(7) + ' ' + run(9) + ' ' + Object.keys(new Wide(1)) + ' ' + Bare.sum + ' ' + k)
    for (let i = 0; i < 60; i++) k += go(500, 5)
    show('warm'); A.prototype = { sum() { return 1000 } }; show('prototype'); show('again')
    Object.defineProperty(B.prototype, 'a', { set(v) { k++ }, configurable: true }); show('setter'); delete B.prototype.a; show('deleted')
    A.prototype = null; A.prototype = 5; try { go(2, 5) } catch (e) { console.log('primitive ' + e.name) }
    { const C = A; A = function (a) { this.f = 1; this.a = a; this.n = 2 }; A.prototype.sum = () => 5; show('closure'); A = C; A.prototype = B.prototype; B.prototype.sum = () => 3; show('shared') }
    const make = i => function (a, b) { this.f = [i]; this.a = a; this.b = b }, kinds = [make(1), make(2), make(3)]
    function each(n) { let s = 0; for (let i = 0; i < n; i++) { const o = new kinds[i % 3](i); s += o.f[0] + (o.b === undefined ? 1 : 0) + (Object.getPrototypeOf(o) === kinds[i % 3].prototype ? 1 : 0) } return s }
    for (let i = 0; i < 60; i++) k += each(300)
    console.log('closures ' + each(300) + ' ' + k)
    // Arrays and objects are checked once, also when a call changes them.
    function List() { this.v = new Array() }
    List.prototype.add = function (x) { this.v.push(x) }; List.prototype.size = function () { return this.v.length }; List.prototype.take = function () { return this.v.pop() }
    let change = null
    const visit = (l, x) => { if (change) change(l); if (x > 0) l.add(x - 1); return x }
    function drain(x) { const l = new List(); l.add(x); let s = 0, n = 0; while (l.size() > 0) { const y = l.take(); s += visit(l, y); if (++n > 50) break } return s + n }
    for (let i = 0; i < 3000; i++) k += drain(i % 9)
    console.log('drain ' + k)
    let once = 0
    const changes = { extra: l => { l.x = 1 }, prototype: l => { if (!once++) Object.setPrototypeOf(l.v, { __proto__: Array.prototype, pop() { return 0 } }) }, field: l => { if (!once++) l.v = { length: 0, push() { }, pop() { } } }, method: l => { l.take = () => { l.v.pop(); return 0 } }, shape: l => { delete l.v; l.y = 1; l.v = [2] } }
    for (const name in changes) { change = changes[name]; once = 0; let s = ''; for (let i = 0; i < 40; i++) { once = 0; try { s += drain(i % 5) + ',' } catch (e) { s += e.name + ',' } } console.log(name + ' ' + s) }
    change = null; console.log('end ' + drain(8))
  `,

  // A cached method whose record expires before or after the loop compiles, and
  // a method that changes later.
  String.raw`
    class A { constructor(v) { this.v = v } get() { return this.v } }
    class B extends A { }
    const bump = () => { const p = { w: 1 }, o = Object.create(p); let s = o.w; delete p.w; Object.setPrototypeOf(o, { w: 2 }); return s + o.w }
    const list = [1, 2, 3], own = { max: Math.max }, read = o => o.get() + 1, big = i => own.max(i & 7, 3)
    const sites = [(o, i) => Math.max(i & 7, 3), (o, i) => o.get(), (o, i) => list.at(1), (o, i) => 'abcd'.charCodeAt(i & 3), (o, i) => read(o) + big(i), (o, i) => { list.push(i); return list.length > 3 ? list.pop() : 0 }]
    const make = body => new Function('o', 'n', 'from', 'bump', 'site', 'list', 'own', 'read', 'big', 'let s = 0; for (let i = 0; i < n; i++) { if (i === 3 || i % 7001 === 0) bump(i); if (i < 2 || i > from) s += ' + body + '; s = s + (i & 1) | 0 } return s')
    const bodies = ['Math.max(i & 7, 3)', 'o.get()', 'list.at(1)', '"abcd".charCodeAt(i & 3)', 'read(o) + big(i)', 'site(o, i)', '(list.push(i), list.pop())']
    for (const body of bodies) for (let k = 0; k < sites.length; k++) { const f = make(body), o = new B(k); console.log(body + ' ' + k + ' ' + f(o, 30000, 9000, bump, sites[k], list, own, read, big)); if (!body.includes('site')) break }
    // The method itself changes after its record expired.
    const change = [i => { if (i === 21003) B.prototype.get = () => 100 }, i => { if (i === 21003) Math.max = (a, b) => a - b }, i => { if (i === 21003) Array.prototype.at = () => 7 }, i => { if (i === 21003) own.max = Math.min }]
    const max = Math.max, at = Array.prototype.at
    for (const body of bodies) if (!body.includes('site')) for (const c of change) { const f = make(body); console.log(body + ' changed ' + f(new B(1), 60000, 9000, i => { bump(); c(i) }, null, list, own, read, big)); delete B.prototype.get; Math.max = max; Array.prototype.at = at; own.max = max }
  `,

  // Stores into the holes of an array that the loop keeps, and arrays or
  // prototypes that do not allow it.
  String.raw`
    const fill = (o, n, v) => { for (let i = 0; i < n; i++) o.a[i] = v; return o.a }
    const copy = (a, b, n) => { for (let i = 0; i < n; i++) b[i] = a[i]; return b }
    const text = a => a.length + ':' + Array.from({ length: Math.min(a.length, 9) }, (_, i) => (i in a ? '' : '-') + String(a[i])).join()
    let sum = 0
    for (let k = 0; k < 4000; k++) { const v = k % 3 ? k : 'x' + k, a = fill({ a: new Array(8) }, 8, v); sum += a.length + (a[7] === v ? 1 : 0) + copy(a, new Array(8), 8).indexOf(v) }
    console.log('holes ' + sum)
    const show = (name, make) => { let s = ''; for (const v of [1, 1.5, 'a', null]) { try { s += text(fill({ a: make() }, 4, v)) + ' ' } catch (e) { s += e.name + ' ' } } console.log(name + ' ' + s) }
    const kinds = { plain: () => new Array(4), long: () => new Array(9), sealed: () => Object.seal([1, , 3, , 5]), fixed: () => Object.preventExtensions([, 1, , 2]), frozen: () => Object.freeze([1, , 2, 3]), mixed: () => [1, , 'b', , 2.5] }
    for (const name in kinds) show(name, kinds[name])
    let hits = 0
    Object.defineProperty(Array.prototype, 1, { set(v) { hits++ }, get() { return 'p' }, configurable: true })
    for (const name in kinds) show('setter ' + name, kinds[name])
    delete Array.prototype[1]; console.log('hits ' + hits)
    Object.prototype[2] = 'q'; show('value', kinds.plain); console.log(text(copy(new Array(4), [], 4))); delete Object.prototype[2]
    show('after', kinds.plain)
  `,
  // An exit in the middle of the first inner loop, next to an inner loop with
  // too many live values to be entered.
  String.raw`
    globalThis.fuel = 0; globalThis.last = 2; globalThis.end = 2
    const small = new Uint16Array(64), floats = new Float32Array(64), words = new Int32Array(64), bytes = new Uint8Array(64)
    function fail() { throw 1 }
    function wide(a) {
      let i = 0, j = 0, k = 0, n = 0, z = 0, b = 1, c = 1, d = 1000003, e = a, f = 2147483647, g = 0, h = 65535, l = 1.5, m = 1, x = 21, o = 4294967295, p = 2147483647, q = 8, r = b
      for (i = 0; i < 3; i = i + 1 | 0) {
        if (--fuel < 0) throw 2
        j = 10; do { if (1 === a) globalThis.made = fail(e, p, 1) & small[1 & 31]; else x = (m - g | 0) * 1 } while ((j = j - 1 | 0) > 0)
        k = 9; do { small[d + 6 >> 1] } while ((k = k - 1 | 0) > 0 && (h + o | 0) === last)
        end
      }
      bytes[-f & 63] = floats[(q !== c ? 1e10 : x) & 63]; words[41] = l
      return [b, r, x, i, n].join()
    }
    const seen = new Map()
    for (let i = 0; i < 1500; i++) { let r; fuel = 9; try { r = wide(i * 7 + 1) } catch (e) { r = 'threw ' + e } seen.set(r, (seen.get(r) ?? 0) + 1) }
    console.log([...seen].join(' '))
  `,
  // Constructors that run in place, alone and in chains, with exits in each
  // body, fewer arguments, escapes, exceptions and later changes.
  String.raw`
    let conf = { z: 1, one: { q: 2 } }, seen = [], hook = null, boom = -1
    function Bag() { this.v = new Array() }
    Bag.prototype.add = function (x) { this.v.push(x) }
    function Var(name, value) { this.value = value || 0; this.bag = new Bag(); this.from = null; this.mark = 0; this.z = conf.z; this.stay = true; this.name = name }
    function Base(s) { this.s = s; if (hook) hook(this) }
    Base.prototype.kind = function () { return 'base' }
    function Mid(a, s) { Base.call(this, s); this.a = a; this.q = conf.one.q; this.add() }
    Mid.prototype = Object.create(Base.prototype); Mid.prototype.kind = function () { return 'mid' }
    Mid.prototype.add = function () { this.a.bag.add(this) }
    function Top(a, b, s) { this.b = b; this.w = a.value + b.value; Mid.call(this, a, s); this.end = this.w * 2 }
    Top.prototype = Object.create(Mid.prototype); Top.prototype.kind = function () { return 'top' }
    function Few(a, b, c) { this.a = a; this.b = b; this.c = c === undefined ? 'none' : c }
    function Wrap(a) { this.few = new Few(a); this.pair = new Few(a, this.few); this.a = this.pair.b.a }
    function Back(a) { this.a = a; if (a === boom) throw new RangeError('at ' + a); this.b = a + 1 }
    const text = o => Object.keys(o).map(k => { const v = o[k]; return k + '=' + (v === null || typeof v !== 'object' ? typeof v + ':' + String(v) : v instanceof Bag ? 'bag' + v.v.length : v.name || v.constructor.name) }).join() + '/' + (o.kind ? o.kind() : '') + (o instanceof Base)
    function build(n, x) {
      const first = new Var('first', x), second = new Var('second', 1000)
      let src = null, dst = null, top = null, wrap = null, k = 0
      for (let i = 0; i < n; i++) {
        src = new Var('s' + i, i); dst = new Var('d' + i, x)
        new Mid(src, 'm'); top = new Top(src, dst, first); wrap = new Wrap(i)
        k += src.bag.v.length + wrap.a + (wrap.few.b === undefined ? 1 : 0)
      }
      return [first, second, src, dst, top, wrap, wrap.pair].map(text).join(' ') + ' ' + k
    }
    function single(x) { const v = new Var('v', x), w = new Few(v), t = new Top(v, new Var('w', 2), w); return text(v) + text(w) + text(t) }
    function chain(x) { const v = new Var('v', x), w = new Var('w', 2), c = new Mid(v, 'm'), t = new Top(v, w, c); return [v, w, c, t] }
    function wraps(x) { const a = new Wrap(x), b = new Wrap(a); return [a, b, a.few, b.pair] }
    function backs(n) { let k = 0; for (let i = 0; i < n; i++) k += new Back(i).b; return k }
    const small = x => { let s = ''; for (const f of [chain, wraps]) s += f(x).map(text).join(' ') + ' '; return s + backs(7) }
    let sum = 0
    for (let i = 0; i < 400; i++) sum += build(30, i & 7).length + single(i & 3).length
    for (let i = 0; i < 4000; i++) sum += chain(i & 7)[2].q + wraps(i).length + backs(9)
    console.log(sum + ' ' + build(5, 1) + single(2) + small(3))
    const show = name => { let s = ''; for (let i = 0; i < 3; i++) { try { s += small(i) + build(6, 3) + single(i) + ' ' } catch (e) { s += e.name + ' ' } } console.log(name + ' ' + s + seen.join()); seen = []; for (let i = 0; i < 1500; i++) try { sum += chain(i & 3).length } catch (e) { break } seen = [] }
    show('warm')
    for (const x of [1.5, -0, NaN, 2147483647, 'a', null, undefined, {}]) console.log('value ' + small(x) + build(4, x) + single(x))
    conf = { y: 0, z: 2.5, one: { q: 'q' } }; show('config')
    conf = { get z() { return seen.length }, one: { r: 1, q: 1 } }; show('getter'); conf = { z: 1, one: { q: 2 } }
    boom = 3; show('throw'); boom = -1
    hook = o => { if (seen.length < 4) seen.push(text(o)) }; show('escape')
    hook = o => { o.extra = 1 }; show('shape')
    hook = o => { Object.freeze(o) }; show('freeze')
    let turn = 0
    hook = () => { if (++turn === 9) Mid.prototype = { add() { }, kind: () => 'new' } }; show('prototype'); hook = null
    { const V = Var; Var = function (name, value) { this.name = name; this.value = value; this.bag = { add() { } } }; show('closure'); Var = V }
    Object.defineProperty(Object.prototype, 'mark', { set(v) { seen.push('mark' + v) }, get() { return 'm' }, configurable: true }); show('setter'); delete Object.prototype.mark
    Bag.prototype.add = null; show('type'); Bag.prototype.add = function (x) { this.v.push(x, x) }; show('back')
    conf = null; show('null'); conf = { z: 1, one: null }; show('inner')
  `,

  // Stores to a new object after calls and conditionals, some of which can
  // reach and change it.
  String.raw`
    let mode = 0, kept = null, log = 0
    const noise = x => { log += x; if (mode === 1) Object.defineProperty(Late.prototype, 'c', { set(v) { log += 1000 }, get() { return 'set' }, configurable: true }); return x }
    const reach = o => { kept = o; if (mode === 2) o.extra = 1; if (mode === 3) Object.freeze(o); if (mode === 4) Object.setPrototypeOf(o, { set c(v) { log += 7 } }); return 1 }
    function Late(x) { this.a = x || 0; noise(x); this.b = x > 3 ? 'big' : 'small'; this.c = x; this.d = noise(1) }
    function Arm(x) { this.a = x; if (x & 1) this.odd = x; this.b = x; this.c = noise(x); this.d = x }
    function Both(x) { this.a = x; if (x & 1) { this.p = 1; this.q = 2 } else { this.q = 1; this.p = 2 } this.c = x }
    function Out(x) { this.a = x; reach(this); this.b = x; this.c = x }
    function Box(x) { this.a = x; this.box = { o: this }; reach(this.box.o); this.c = x }
    function Pick(x) { const o = x & 1 ? this : { }; this.a = x; o.z = x; noise(x); this.c = x }
    const kinds = [Late, Arm, Both, Out, Box, Pick], show = o => Object.keys(o).map(k => k + '=' + (typeof o[k] === 'object' ? 'o' : String(o[k]))).join()
    const make = K => new Function('K', 'n', 'let o = null, s = 0; for (let i = 0; i < n; i++) { o = new K(i & 7); s += typeof o.c === "number" ? o.c : 1 } return [o, s]')
    const loops = kinds.map(make), one = kinds.map(K => new Function('K', 'x', 'const o = new K(x); return [o, 0]'))
    const run = (name, x) => { let s = ''; kinds.forEach((K, i) => { for (const f of [() => loops[i](K, x), () => one[i](K, x)]) { try { const [o, k] = f(); s += show(o) + ':' + k + ' ' } catch (e) { s += e.name + ' ' } } }); console.log(name + ' ' + s + log + ' ' + (kept ? show(kept) : '')) }
    for (let i = 0; i < 2000; i++) kinds.forEach((K, k) => { loops[k](K, 20); one[k](K, i & 7) })
    run('warm', 9); run('even', 8)
    for (const m of [2, 3, 4, 1, 0]) { mode = m; run('mode ' + m, 7); run('again ' + m, 6); if (m === 1) { mode = 0; run('setter', 5); delete Late.prototype.c } }
    run('end', 9)
  `,
  // Whole functions with loops in the arms of conditions, stores in arms, many
  // merged values and failed checks on entry that are followed by new code.
  String.raw`
    const P = function (v, n) { this.v = v; this.n = n }; P.prototype.at = function (i) { return this.v * i }
    const fs = {
      arms: function (l, k, b) { let s = 0; switch (k & 3) { case 2: for (let i = 0; i < l.length; i++) s += l[i].v; break; case 0: for (let i = l.length - 1; i >= 0; i--) s -= l[i].v; s *= 2; break; case 1: { let p = l[0]; while (p) { s += p.v; p = p.n } } break } b.r = s; return s },
      both: function (l, k, b) { let s = 1; if (k > 2) { for (let i = 0; i < l.length; i++) s += l[i].at(k); for (let i = 0; i < 2; i++) s -= i } else if (k < -2) { for (let i = 0; i < l.length; i++) { if (l[i].v == 3) continue; s ^= l[i].v } } else s = k; for (let i = 0; i < 2; i++) s += b.o[i]; return s },
      store: function (l, k, b) { const o = b.o; if (k > 0) { o[0] = k; o[1] = l.length } else { o[1] = k; if (k < -5) o[o.length] = k } return o[0] * 3 + o[1] },
      merge: function (l, k, b) { let a = 1, c = 2, d = 3, e = 4, f = 5, g = 6, h = 7; if (k > 0) { a = k; c = l[0].v; d = k * 2; e = a + c; f = k - 1; g = c * 2 } else if (k < 0) { a = -k; d = l[1].v; c = d + 1; f = 0.5; g = k; h = a } return a + c * 3 + d * 5 + e * 7 + f * 11 + g * 13 + h * 17 },
      first: function (l, k, b) { const o = b.o, m = o[0]; let s = 0; for (let i = 0; i < l.length; i++) { s += l[i].v * m; if (s > 1e5) return -s } for (let i = 0; i < k && i < 9; i++) s += o[1]; return s }
    }
    const list = (n, d) => { const l = []; for (let i = 0; i < n; i++) l.push(new P(i + d, i ? l[i - 1] : null)); return l }
    for (const name in fs) {
      const f = fs[name], out = [], box = { o: [1, 2], r: 0 }
      const go = (l, k, b = box) => { let r; try { r = f(l, k, b) } catch (e) { r = e.name } out.push(Object.is(r, -0) ? '-0' : r, b.o.length > 9 ? 'long' : String(b.o)) }
      const small = list(5, 0)
      // All arms, then other kinds of input again and again.
      for (let i = 0; i < 9000; i++) f(small, i % 7 - 3, box)
      const odd = [
        () => go(small, 4), () => go(small, -0), () => go(small, NaN), () => go(small, 1.5), () => go(small, 2 ** 31), () => go([], 1), () => go(list(40, 2), 4),
        () => go(small, 3, { o: [1.5, 'x'], r: 0 }), () => go(small, 5, { o: [, 2], r: 0 }), () => go(small, -9, { o: [], r: 0 }), () => go(small, 5, { o: Object.freeze([7, 8]), r: 0 }),
        () => go(small, -9, { o: { length: 2, 0: 4, set 1(v) { out.push('set ' + v) }, get 1() { return 6 } }, r: 0 }), () => go(small, 5, { o: new Int8Array(2), r: 0 }),
        () => { const l = list(5, 1); l[2] = { get v() { out.push('get'); return 1 }, at: k => k, n: null }; go(l, 4); go(l, 2); go(l, -4) },
        () => { const l = list(5, 1); l[1].v = { valueOf() { throw new RangeError } }; go(l, 4); go(l, 2); go(l, -4) },
        () => { const l = list(5, 1); delete l[3]; go(l, 4); go(l, 2) }
      ]
      for (let turn = 0; turn < 12; turn++) { for (const x of odd) x(); for (let i = 0; i < 700; i++) f(small, i % 7 - 3, box) }
      Object.defineProperty(Array.prototype, 0, { get() { return 9 }, set(v) { out.push('proto ' + v) }, configurable: true })
      go(small, 5, { o: [, 2], r: 0 }); go(small, 1, { o: [], r: 0 }); delete Array.prototype[0]
      P.prototype.at = function (i) { return i }; go(small, 4); P.prototype.at = function (i) { return this.v * i }; go(small, 4)
      console.log(name + ' ' + out.map(String).join(' '))
    }
  `,
  // Whole functions with loops inside loops: exits, returns and breaks at each
  // depth, inner loops in arms and loops that run for the first time late.
  String.raw`
    const P = function (v, n) { this.v = v; this.n = n }; P.prototype.at = function (i) { return this.v * i }
    const fs = {
      two: function (l, k) { let s = 0; for (let i = 0; i < k; i++) { let t = 0; for (let j = 0; j < l.length; j++) t += l[j].v * i; s += t } return s },
      late: function (l, k) { let s = 1; for (let i = 0; i < k; i++) { if (i > 1) for (let p = l[i]; p; p = p.n) s += p.v; else s -= i } return s },
      pair: function (l, k) { let s = 0; for (let i = 0; i < k; i++) { for (let j = i; j < l.length; j++) s += l[j].v; if (s > 900) return -s; for (let j = 0; j < i; j++) { if (l[j].v == 2) continue; s ^= l[j].at(j) } } for (let i = 0; i < 2; i++) s++; return s },
      three: function (l, k) { let s = 0, h = 0; for (let i = 0; i < 3; i++) { for (let j = 0; j < k; j++) { for (let m = l[j & 1]; m; m = m.n) { s += m.v + i; if (s > 1e6) return 'big' } h = s } s -= j3(i) } return s + h },
      swap: function (l, k) { let a = 1, b = 2, c = 3; for (let i = 0; i < k; i++) { for (let j = 0; j < 3; j++) { const t = a; a = b; b = c; c = t + l[j].v } b = a + i } return a * 100 + b * 10 + c },
      hit: function (l, k) { for (let i = 0; i < l.length; i++) for (let p = l[i]; p; p = p.n) if (p.v === k) return i * 10 + p.v; return -1 },
      store: function (l, k) { const o = []; for (let i = 0; i < k; i++) { o[i] = 0; for (let j = 0; j <= i; j++) { o[i] += l[j].v; if (o[i] > 1e9) break } } return o.join() }
    }
    const j3 = i => i * 3, list = (n, d) => { const l = []; for (let i = 0; i < n; i++) l.push(new P(i + d, i ? l[i - 1] : null)); return l }
    for (const name in fs) {
      const f = fs[name], out = []
      const go = (l, k) => { let r; try { r = f(l, k) } catch (e) { r = e.name } out.push(Object.is(r, -0) ? '-0' : r) }
      const small = list(6, 0)
      for (let i = 0; i < 6000; i++) f(small, i % 6)
      const odd = [
        () => go(small, 6), () => go(small, 0), () => go(small, NaN), () => go(small, 2.5), () => go(small, -1), () => go([], 3), () => go(list(40, 2), 9), () => go(list(9, 0.5), 7), () => go(list(9, 2 ** 31 - 4), 5), () => go(list(6, -3), 4),
        () => { const l = list(6, 1); l[2] = { get v() { out.push('get'); return 1 }, at: k => -k, n: l[1] }; go(l, 4); go(l, 6) },
        () => { const l = list(6, 1); l[1].v = { valueOf() { if (out.length % 3 == 0) throw new RangeError; return 7 } }; go(l, 4); go(l, 5) },
        () => { const l = list(6, 1); delete l[3]; go(l, 4); go(l, 5) }, () => { const l = list(6, 1); l[4].v = '9'; go(l, 6) }
      ]
      for (let turn = 0; turn < 8; turn++) { for (const x of odd) x(); for (let i = 0; i < 1200; i++) f(small, i % 6) }
      P.prototype.at = function (i) { return i }; go(small, 5); P.prototype.at = function (i) { return this.v * i }; go(small, 5)
      console.log(name + ' ' + out.map(String).join(' '))
    }
  `,
  String.raw`
    // A comparison of two unknown values that decides a branch.
    const f = (o, i) => { let a = o.a, b = o.b, n = 0; if (i > 1) n = 1; if (a != b) n += 2; if (a == b) n += 4; else n += 8; if (o.c != (i > 2)) n += 16; return n }
    const x = {}, y = [], s = Symbol(), values = [true, false, null, undefined, x, y, f, 0, 1, NaN, '', '1', 'true', 1n, s, { valueOf() { return 1 } }], out = []
    const o = (a, b, c) => ({ a, b, c })
    for (let i = 0; i < 4000; i++) f(o(i % 3 > 0, i % 2 > 0, i % 5 > 1), i & 3)
    for (let turn = 0; turn < 3; turn++) {
      for (const a of values) for (const b of values) out.push(f(o(a, b, a), 3), f(o(b, a, true), 2))
      for (let i = 0; i < 2000; i++) f(turn == 1 ? o(x, i & 1 ? x : y, null) : o(i % 3 > 0, i % 2 > 0, true), i & 3)
    }
    console.log(out.join(' '))
  `,
  String.raw`
    // Comparisons with literals in arms that run for the first time late.
    const f = (o, i) => { let q = o.a, n = 0; if (i > 2) { if (q == false) n += 1; if (q != true) n += 2; if (q === true) n += 4; if (q !== null) n += 8; if (q == undefined) n += 16 } return n + (o.a == false && q != false ? 100 : 0) }
    const values = [true, false, null, undefined, 0, 1, NaN, -0, '', '1', 'x', 1n, {}, [], [0], { valueOf() { return 1 } }], out = []
    for (let i = 0; i < 3000; i++) f({ a: i % 2 > 0 }, i % 3)
    for (let turn = 0; turn < 4; turn++) { for (const a of values) out.push(f({ a }, 3), f({ a }, 0)); for (let i = 0; i < 1500; i++) f({ a: i % 2 > 0 }, i & 3) }
    console.log(out.join(' '))
  `,

  // Classes that share constructors through a captured base. Each class has
  // its own prototype, so the stores of the base see many of them.
  String.raw`
    let conf = { mark: 1 }, hook = null, seen = 0, trash = null
    const litter = n => { for (let i = 0; i < n; i++) trash = { a: [i, i + 1, i + 2], b: 'x' + i } }
    const extend = (d, b) => { function F() { this.constructor = d } F.prototype = b.prototype; d.prototype = new F() }
    const Root = (function () { function Root() { this.min = -1; this.lim = conf.mark } Root.prototype.kind = function () { return 'root' }; return Root })()
    const Node = (function (up) { extend(Node, up); function Node(type) { up.call(this); this.type = type; this.link = null; this.flag = conf.mark; if (hook) hook(this); this.open = false } Node.make = x => x; Node.prototype.self = function () { return this.type }; return Node })(Root)
    const Mid = (function (up) { extend(Mid, up); function Mid(type) { up.call(this, type) } Mid.prototype.kind = function () { return 'mid' }; return Mid })(Node)
    let swap = null
    const make = (i, base) => (function (up) {
      extend(K, up)
      function K(x, y) { up.call(this, i); this.x = x; this.y = y; this.z = conf.mark }
      if (i & 1) for (let k = 0; k < 9; k++) K.prototype['m' + k] = function () { return k }
      if (i === 2) swap = b => { up = b }
      return K
    })(base)
    const kinds = []; for (let i = 0; i < 9; i++) kinds.push(make(i, i % 3 ? Node : Mid))
    const text = o => Object.keys(o).map(k => { const v = o[k]; return k + '=' + (v === null || typeof v !== 'object' ? String(v) : 'o') }).join() + '/' + o.kind() + (o instanceof Node)
    const spin = kinds.map(K => new Function('K', 'n', 'let s = 0, o = null; for (let i = 0; i < n; i++) { o = new K(i, i + 1); s += o.x + o.y + o.lim } return [o, s]'))
    const one = kinds.map(K => new Function('K', 'x', 'return new K(x, x)'))
    const all = () => { let s = ''; for (let i = 0; i < kinds.length; i++) { try { const [o, k] = spin[i](kinds[i], 5); s += text(o) + ':' + k + ' ' + text(one[i](kinds[i], 'a')) + ' ' } catch (e) { s += e.name + ' ' } } return s }
    const warm = n => { for (let r = 0; r < n; r++) for (let i = 0; i < kinds.length; i++) try { seen += spin[i](kinds[i], 40)[1]; seen += one[i](kinds[i], r).x } catch (e) { seen++ } }
    const show = name => { console.log(name + ' ' + all()); warm(30); console.log(name + ' again ' + all() + (seen !== seen)) }
    warm(400); show('warm'); litter(300000); show('collected')
    // The base runs on objects that it has not made.
    const other = { min: 'old', keep: 1 }; Node.call(other, 7); console.log(Object.keys(other).join() + other.min + other.type)
    const used = one[1](kinds[1], 5); used.extra = 1; for (let i = 0; i < 60; i++) kinds[1].call(used, i, 'again'); console.log(text(used))
    const frozen = Object.freeze(new kinds[3](1, 2)); kinds[3].call(frozen, 8, 9); console.log(text(frozen))
    for (let i = 0; i < 50; i++) kinds[4].call(Object.create(kinds[5].prototype), i, i)
    const mixed = Object.create(kinds[5].prototype); kinds[4].call(mixed, 1, 2); console.log(text(mixed)); show('called')
    for (const x of [1.5, 'a', null, -0]) { conf = { mark: x }; show('value ' + String(x)) }
    conf = { pad: 1, get mark() { return ++seen & 0 } }; show('getter'); conf = { mark: 1 }
    hook = o => { o.late = 1 }; show('shape'); hook = o => { Object.setPrototypeOf(o, kinds[0].prototype) }; show('parent')
    hook = o => { if (o.type === 3) throw new RangeError('stop') }; show('throw'); hook = null; show('back')
    swap(Root); show('swap'); swap(Node); show('swap back')
    kinds.push(make(9, Node)); spin.push(spin[0]); one.push(one[0]); show('class')
    kinds[0].prototype = { kind: () => 'new', set x(v) { seen++ } }; show('prototype')
    Object.defineProperty(kinds[1].prototype, 'y', { set(v) { this.hidden = v }, get() { return 'y' }, configurable: true }); show('setter')
    Object.defineProperty(kinds[6].prototype, 'link', { value: 1, writable: false, configurable: true }); show('fixed')
    delete kinds[1].prototype.y; delete kinds[6].prototype.link; show('deleted')
    Object.defineProperty(Root.prototype, 'flag', { set(v) { this.caught = v }, configurable: true }); show('root'); delete Root.prototype.flag
    Object.defineProperty(Object.prototype, 'open', { set(v) { this.shut = v }, configurable: true }); show('object'); delete Object.prototype.open; show('end')
    Node.call = function (o, t) { o.type = 'own' + t; o.min = o.lim = 0 }; show('own call'); delete Node.call; show('call')
    const call = Function.prototype.call; Function.prototype.call = function (o, t) { o.type = 'mine'; o.lim = 2 }; const mine = all(); Function.prototype.call = call; console.log(mine); show('restored')
  `,

  // Leave a function that runs in place of f.call, at each depth.
  String.raw`
    let conf = { z: 1 }, box = null
    function A(k) { this.k = k } A.prototype.get = function (q, r) { this.k = q; return conf.z + this.k + (r === undefined ? 0 : r) }
    A.prototype.twice = function (q) { const x = this.get.call(this, q, 1); return x + this.get.call(this, q + 1) }
    A.prototype.who = function (a, b, c) { box = conf.z; return this.k + ':' + a + b + c + box }
    const use = (o, i) => o.get.call(o, i) + 1, deep = (o, i) => o.twice.call(o, i) + i
    const pass = (o, p, i) => o.who.call(p, i, o === p, i + 1) + o.k
    const o = new A(0), p = new A('p')
    const run = n => { let s = 0; for (let i = 0; i < n; i++) s += use(o, i & 7) + deep(p, i & 3) + pass(p, o, i & 1).length; return s }
    console.log(run(60000))
    for (const c of [{ y: 1, z: 2.5 }, { get z() { return 7 } }, { q: 1, y: 1, z: 3 }, { z: 'text' }, { z: null }]) { conf = c; console.log([run(9), pass(o, p, 4), pass(p, o, 5), deep(o, 2), use(p, 1)].join(' ')) }
    conf = { z: 1 }; o.get = function (q) { return q * 100 }; console.log(run(9)); delete o.get
    A.prototype.get = function (q, r) { return [q, r] + '' }; console.log(run(9)); conf = null
    try { pass(o, p, 1) } catch (e) { console.log(e.name) }
  `,

  // Lookups that a collection expires while only machine code uses them.
  String.raw`
    let trash = null
    const litter = n => { for (let i = 0; i < n; i++) trash = { a: [i, i + 1, i + 2], b: 'x' + i } }
    const space = { }; for (let i = 0; i < 12; i++) space['p' + i] = i
    space.names = { }; for (let i = 0; i < 12; i++) space.names['q' + i] = i * 2
    function Base() { this.v = 1 } for (let i = 0; i < 12; i++) Base.prototype['m' + i] = function () { return this.v + i }
    function Mid() { this.v = 2 } Mid.prototype = Object.create(Base.prototype); for (let i = 0; i < 12; i++) Mid.prototype['n' + i] = function () { return this.v - i }
    function Top(v) { this.v = v } Top.prototype = Object.create(Mid.prototype); for (let i = 0; i < 12; i++) Top.prototype['t' + i] = function () { return i }
    function Tool(x) { return x + 1 } Tool.half = function (x) { return x / 2 }
    const inner = o => o.m3() + o.n4() + o.t5() + space.names.q7 + space.p3
    const outer = (o, x) => inner(o) + Tool.half(x) + Tool.call(null, x) + Tool.half.call(null, x)
    const top = new Top(5), run = n => { let s = 0; for (let i = 0; i < n; i++) s += outer(top, i & 7); return s }
    const step = name => { const a = run(7); litter(120000); const b = run(7); let s = 0; for (let i = 0; i < 1500; i++) s += run(3); console.log([name, a, b, s, run(7)].join(' ')) }
    step('start'); for (let i = 0; i < 6; i++) step('round ' + i)
    space.names.q7 = 'q'; step('value'); space.names.q7 = 1; delete space.p3; step('missing'); space.p3 = 2.5; step('added')
    space.names = { q7: 9 }; step('object'); Object.defineProperty(space, 'p3', { get() { return 4 }, configurable: true }); step('getter')
    Mid.prototype.m3 = function () { return 50 }; step('hidden'); delete Mid.prototype.m3; step('shown')
    Top.prototype.m3 = () => 60; step('hidden again'); top.n4 = () => 70; step('own'); delete top.n4; step('own gone')
    Object.setPrototypeOf(Top.prototype, { m3: () => 1, n4: () => 2 }); step('parent'); Object.setPrototypeOf(Top.prototype, Mid.prototype); step('parent back')
    Tool.half = x => x * 10; step('tool'); Tool.call = (a, x) => 1000; step('own call'); delete Tool.call; step('call back')
  `,

  // A first test that rarely fails, before a condition with arms of its own.
  String.raw`
    const o1 = { k: 1 }, o2 = { k: 2 }, vals = [o1, o2, 0, 1, 4, -0, NaN, '', 'a', 'ab', '4', null, undefined, true, false, []]
    let z = 9
    const rnd = n => { z = Math.imul(z, 1103515245) + 12345 | 0; return (z >>> 8) % n }
    const heads = ['', 'if (a) r += 2; else r++;', 'if (n < i) n++;', 'if (b != c && r < 9) { r += 3 } else { r ^= 5 }']
    const tests = ['a != c && (!a || !b)', 'a !== c && (b || !c)', 'n < 90 && (a || b)', 'a != c && (a && b)', 'a != c && !(b && c)']
    for (const h of heads) for (const t of tests) {
      const f = Function('o1', 'return function (a, b, c, n) { let r = 0, i = 5; do { ' + h + ' o1.k = r; if (' + t + ') { n++; o1.k = r } else { r = r + 1 | 0 } } while (i-- > 0); return r * 100 + n }')(o1)
      let s = 0
      for (let i = 0; i < 2000; i++) { const few = i < 200 ? 2 : i < 400 ? 6 : vals.length; s = Math.imul(s, 31) + f(vals[rnd(few)], vals[rnd(few)], vals[rnd(few)], 1) | 0 }
      console.log(h + t + s)
    }
  `,
  // A loop of a longer callee inlined into a function with a handler
  String.raw`
    function long(o, n) {
      let s = 0
      for (let i = 0; i < n; i++) { s += o.a; s += o.b; s += o.c; s ^= i; s += o.a; s += o.b; s += o.c; s &= 65535 }
      return s
    }
    function once(o, n) { let kept = n + 1; try { return long(o, n) } catch (e) { return e.name + kept } }
    function often(o, n) { let t = 0; try { for (let i = 0; i < 9; i++) t += long(o, n) } catch (e) { return e.name + t } return t }
    let t = 0
    for (let i = 0; i < 20000; i++) t += once({ a: i, b: 2, c: 3 }, 4) + often({ a: i, b: 2, c: 3 }, 2)
    console.log(t)
    let reads = 0
    for (const f of [once, often]) for (const o of [{ a: 1.5, b: 'x', c: 3 }, { a: NaN, b: -0, c: 2 ** 31 }, null, { a: 1, b: 2, get c() { if (++reads % 5 == 0) throw new RangeError; return reads } }])
      for (const n of [0, 1, 3]) console.log(f(o, n) + ' ' + reads)
  `
]

// A random function with nested loops, conditions, switches, breaks and returns
// on objects. Many arms and loops stay cold at first and run later.
export const nested = seed => {
  const rnd = n => { seed ^= seed << 13; seed ^= seed >>> 17; seed ^= seed << 5; return (seed >>> 0) % n }
  const pick = a => a[rnd(a.length)]
  let loops = 0
  const value = vars => pick([...vars, 's', 't', 'c', 'l[' + pick([...vars, 's']) + ' & 7].k', 'l[' + pick([...vars, 's']) + ' & 7].v', '1', '3'])
  const test = vars => value(vars) + pick([' < ', ' > ', ' === ', ' !== ', ' <= ']) + pick([value(vars), 'c', '2', '5']) + (rnd(4) ? '' : pick([' && ', ' || ']) + 'c > ' + rnd(6))
  const block = (depth, vars, loop) => Array.from({ length: 1 + rnd(3) }, () => step(depth, vars, loop)).join(' ')
  const step = (depth, vars, loop) => {
    const kind = rnd(100)
    if (kind < 30 || !depth) return pick(['s = s + # | 0;', 't = #;', 'o.a = #;', 's ^= #;', 'o.list[# & 3] = s;', 's -= o.a; o.b = #;', 't = l[# & 7].at(1);']).replace('#', value(vars))
    if (kind < 40 && loop) return 'if (' + test(vars) + ') ' + pick(['break', 'continue', 'return s']) + ';'
    if (kind < 60) return 'if (' + test(vars) + ') { ' + block(depth - 1, vars, loop) + ' }' + (rnd(5) < 3 ? ' else { ' + block(depth - 1, vars, loop) + ' }' : '')
    if (kind < 67) return 'switch (' + value(vars) + ' & 3) { ' + pick([[2, 0], [1, 3, 0], [3, 2, 1], [0, 1]]).map(n => 'case ' + n + ': ' + block(depth - 1, vars, false) + ' break;').join(' ') + ' }'
    const i = 'i' + loops++
    if (kind < 93) return 'for (let ' + i + ' = 0; ' + i + ' < ' + pick(['c', '(c & 3)', '3', '2', 'l.length']) + '; ' + i + '++) { if (--fuel < 0) return -1; ' + block(depth - 1, [...vars, i], true) + ' }'
    return 'for (let ' + i + ' = l[' + value(vars) + ' & 7]; ' + i + '; ' + i + ' = ' + i + '.n) { s += ' + i + '.v; ' + (rnd(2) ? '' : 'if (' + test(vars) + ') break;') + ' }'
  }
  return String.raw`
    let fuel = 0
    class P { constructor(k, v, n) { this.k = k; this.v = v; this.n = n } at(i) { return this.k + i } }
    function f(l, o, c) { let s = 0, t = 1; ${block(4, [], false)} return s * 3 + t }
    const l = []; for (let i = 0; i < 8; i++) l.push(new P(i, i * 2, i % 3 ? l[i - 1] : null))
    const run = c => { const o = { a: 1, b: 2, list: [1, 2, 3, 4] }; fuel = 3000; let r; try { r = f(l, o, c) } catch (e) { r = e.name } return [r, o.a, o.b, o.list].join() }
    for (let i = 0; i < 1500; i++) { const r = run(${pick(['0', 'i & 1', 'i & 3', '1'])}); if (i % 100 == 0) console.log(r) }
    for (let i = 0; i < 1500; i++) { const r = run(i % 7); if (i % 90 == 0) console.log(r) }
    for (const c of [0, 6, -1, 2.5, NaN, 9]) console.log(run(c))
    l[3].v = 1.5; for (let i = 0; i < 300; i++) { const r = run(i & 7); if (i % 40 == 0) console.log(r) }
  `
}
