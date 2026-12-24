const proxies = String.raw`
// The order of traps for every operation on plain objects, arrays, functions and nested proxies.
const log = []
const handler = tag => new Proxy({}, { get(t, name) {
  return (target, ...args) => { log.push(tag + name + (typeof args[0] == 'string' || typeof args[0] == 'symbol' ? ':' + String(args[0]) : '')); return Reflect[name](target, ...args) }
} })
const targets = [() => ({ a: 1, b: 2, 5: 3 }), () => [1, 2, 3], () => [, 'x', , 'y'], () => function f(a) { return this === undefined ? a : [a] },
  () => class { constructor(a) { this.a = a } }, () => Object.freeze({ z: 1, a: 2 }), () => Object.create({ inherited: 1 }, { own: { value: 2, enumerable: true }, hidden: { value: 3 } }),
  () => new Proxy({ n: 1, a: 2 }, handler('in.')), () => new Map([[1, 2]]), () => new Date(0), () => Object.assign([5, 6], { extra: 1 }), () => new Uint8Array(3), () => /re/g,
  () => Object.preventExtensions({ q: 1 }), () => ({ get a() { return 1 }, set a(v) { }, [Symbol.toPrimitive]: () => 'prim', [Symbol.iterator]: function* () { yield 1 } }),
  () => Object.seal([1, 2])]
const call = (name, ...args) => p => Array.prototype[name].call(p, ...args)
const ops = [p => p.a, p => p[0], p => (p.a = 1), p => (p[5] = 1), p => 'a' in p, p => delete p.a, p => delete p[0], p => Object.keys(p),
  p => { const r = []; for (const k in p) r.push(k); return r }, p => JSON.stringify(p), p => ({ ...p }), p => [...p], p => Object.assign({}, p), p => Object.assign(p, { a: 1, n: 2 }),
  p => Object.entries(p), p => Object.values(p), p => Object.getOwnPropertyNames(p), p => Reflect.ownKeys(p).map(String), p => Object.freeze(p) === p, p => Object.isFrozen(p),
  p => Object.seal(p) === p, p => Object.isSealed(p), p => Object.preventExtensions(p) === p, p => Object.isExtensible(p), p => Object.defineProperty(p, 'd', { value: 1, configurable: true }) === p,
  p => Object.getOwnPropertyDescriptor(p, 'a'), p => Object.getOwnPropertyDescriptors(p), p => Object.getPrototypeOf(p) === null, p => Object.setPrototypeOf(p, null) === p,
  p => p(1), p => new p(1), p => p instanceof Object, p => Object.prototype.toString.call(p), p => Array.isArray(p), p => p.length, call('concat', [9]), p => [0].concat(p),
  call('map', x => x), call('push', 7), call('pop'), call('shift'), call('unshift', 0), call('splice', 1, 1, 's'), call('includes', 2), call('indexOf', 2), call('join'),
  call('reverse'), call('slice', 1), call('fill', 0), call('copyWithin', 0, 1), call('flat'), call('at', -1), call('toSpliced', 0, 1), call('toReversed'), call('with', 0, 9),
  call('find', x => x == 2), call('lastIndexOf', 2), call('filter', x => x), call('reduce', (a, x) => a + x, 0), call('every', x => x), call('keys'),
  p => [...Array.prototype.entries.call(p)], p => Array.from(p), p => Object.fromEntries(Object.entries(p)), p => String(p), p => p + '', p => p == 'x', p => typeof p,
  p => Object.hasOwn(p, 'a'), p => Object.prototype.hasOwnProperty.call(p, 'a'), p => Object.prototype.propertyIsEnumerable.call(p, 'a'),
  p => Reflect.get(p, 'a', {}), p => Reflect.set(p, 'a', 1, {}), p => Reflect.set(p, 'a', 1, p), p => { class D extends p { } return new D(1).a },
  p => Function.prototype.bind.call(p, null, 2)(3), p => Function.prototype.call.call(p, null, 3), p => JSON.stringify([p]), p => JSON.stringify({ p }, ['a', 'p']),
  p => Object.is(p, p), p => new Map(p), p => new Set(p).size, p => Math.max(...p), p => { const { a, ...rest } = p; return rest }, p => { const [x, y] = p; return [x, y] },
  p => Object.groupBy(p, x => x), p => p.toString(), p => p.valueOf() === p, p => Reflect.construct(Array, p), p => Reflect.apply(Math.max, null, p), p => p.then,
  p => { p.length = 1; return p.length }, p => Object.defineProperties({}, p), p => Object.create(null, p), p => Object.defineProperty({}, 'k', p), p => Symbol.iterator in p,
  p => p.a++, p => p.b ??= 5, p => p?.a?.b, p => Object.entries(p).length, p => Reflect.has(p, 'zz'), p => Reflect.deleteProperty(p, 'zz'), p => Reflect.isExtensible(p),
  p => Reflect.defineProperty(p, 'a', { get() { return 4 } }), p => Reflect.getOwnPropertyDescriptor(p, 'length'), p => Array.prototype.concat.call([], p, p)]
for (let i = 0; i < targets.length; i++) for (let j = 0; j < ops.length; j++) for (const wrap of [p => p, p => Object.create(p), p => new Proxy(p, handler('out.'))]) {
  log.length = 0
  // V8 drops the inherited keys of a proxy that is a prototype.
  if (i == 6 && j == 8) continue
  const p = wrap(new Proxy(targets[i](), handler(''))), r = attempt(() => ops[j](p)), order = log.join()
  add(i + ',' + j + ' ' + order + ' ' + attempt(() => view(r)))
}
done()
`

const operators = String.raw`
// Random expressions over values that log their conversions: every operator, assignment form and property key.
const log = [], T = String.fromCharCode(96)
const prims = [0, -0, 1, -1, 1.5, NaN, Infinity, 2 ** 31, 2 ** 53, '', '0', '1', ' 12 ', 'abc', '0x10', '1e3', '-', null, undefined, true, false, 1n, -1n, 2n ** 64n, 0n,
  Symbol.iterator, [], [1], [1, 2], {}, 'a']
function operand(tag) {
  let v = pick(prims)
  const kind = rnd(9)
  // V8 compares a BigInt with '1e3' from an object as a number.
  if (kind < 4 && v === '1e3') v = '12'
  switch (kind) {
    case 0: return { valueOf() { log.push(tag + 'v'); return v }, toString() { log.push(tag + 's'); return String(v) } }
    case 1: return { [Symbol.toPrimitive](hint) { log.push(tag + hint[0]); return v } }
    case 2: return { valueOf() { log.push(tag + 'v'); return {} }, toString() { log.push(tag + 's'); return v } }
    case 3: return Object(v)
    default: return v
  }
}
// V8 converts a computed key twice in updates and compound assignments, so those use plain targets.
const target = key => pick(['l0', 'l1', 't.a', 't.g', key ? 't[X[' + rnd(6) + ']]' : 't.b'])
function expr(d) {
  if (d <= 0 || !rnd(4)) return rnd(3) ? 'X[' + rnd(6) + ']' : target(1)
  const x = expr(d - 1), y = expr(d - 1)
  switch (rnd(16)) {
    case 0: case 1: case 2: return '(' + x + ' ' + pick(['+', '-', '*', '/', '%', '**', '<<', '>>', '>>>', '&', '|', '^', '+', '+']) + ' ' + y + ')'
    case 3: case 4: return '(' + x + ' ' + pick(['==', '!=', '===', '!==', '<', '>', '<=', '>=', 'in', 'instanceof']) + ' ' + y + ')'
    case 5: return '(' + x + ' ' + pick(['&&', '||', '??', ',']) + ' ' + y + ')'
    case 6: return '(' + pick(['+', '-', '~', '!', 'typeof ', 'void ']) + x + ')'
    case 7: return '(' + pick(['++', '--']) + target() + ')'
    case 8: return '(' + target() + pick(['++', '--']) + ')'
    case 9: return '(' + target(1) + ' = ' + y + ')'
    case 10: return '(' + target() + ' ' + pick(['+=', '-=', '*=', '/=', '%=', '**=', '<<=', '>>=', '>>>=', '&=', '|=', '^=', '&&=', '||=', '??=']) + ' ' + y + ')'
    case 11: return '(' + x + ' ? ' + y + ' : ' + expr(d - 1) + ')'
    case 12: return T + 'a$' + '{' + x + '}b$' + '{' + y + '}' + T
    case 13: return pick(['String(', 'Number(', 'Boolean(', 'Object.keys({ [', 'isNaN(', 'Math.max(1, ', '[0, 1][', 'BigInt(', 'parseInt(', 'Symbol.keyFor('])
      .replace(/.$/, c => c + x + ({ '(': ')', '[': c == '[' && 0 }[c] || ']')).replace('{ [' + x + ']', '{ [' + x + ']: 1 })[0]')
    case 14: return '(' + x + ')?.' + pick(['length', '[' + y + ']', 'a?.b', 'toString()'])
    default: return 'delete ' + pick(['t.a', 't[' + x + ']', 'l0'])
  }
}
for (let n = 0; n < 60000; n++) {
  log.length = 0
  const X = Array.from({ length: 6 }, (v, i) => operand('x' + i)), src = 'return ' + expr(3)
  const t = { a: operand('a'), _g: operand('h'), get g() { log.push('gg'); return this._g }, set g(v) { log.push('gs'); this._g = v } }
  add(src), add(view(attempt(() => Function('X', 't', 'l0', 'l1', src)(X, t, operand('l'), operand('m')))) + ' ' + log.join() + ' ' + view([t.a, t._g]))
}
done()
`

const descriptors = String.raw`
// Random defineProperty, Reflect.set with a receiver, freeze and delete on ordinary and exotic objects.
const makers = [() => ({ a: 1 }), () => [1, 2, 3], () => function (a, b) { 'use strict' }, () => (function () { return arguments })(1, 2),
  () => (function (...rest) { return arguments })(1, 2), () => new String('ab'), () => new Uint8Array(2),
  () => Object.create({ a: 1, set s(v) { this.t = v }, get s() { return 7 } }), () => /x/g, () => new Map, () => class { static m() { } }, () => [, 1], () => Object.freeze([1]),
  () => () => 1, () => new Float64Array(new ArrayBuffer(16, { maxByteLength: 32 })), () => (function (a, b) { b = 3; return arguments })(1, 2, 3), () => Object.seal({ a: 1 }),
  () => Object.preventExtensions([1, 2]), () => new Number(5), () => function* () { }, () => Object.create(null), () => Object.create([7, 8])]
const keys = ['a', '0', '1', '5', 'length', 'name', 'prototype', 'callee', 'lastIndex', 's', '-0', '1.5', '4294967295', '4294967294', 't', Symbol.iterator, Symbol.toStringTag]
const desc = () => {
  const d = {}
  if (rnd(2)) d.value = pick([0, 1, 'v', undefined, 2 ** 32, -1, 1.5])
  if (!rnd(3)) d.writable = !rnd(2)
  if (!rnd(3)) d.enumerable = !rnd(2)
  if (!rnd(3)) d.configurable = !rnd(2)
  if (!rnd(6)) d.get = pick([undefined, () => 1])
  if (!rnd(6)) d.set = pick([undefined, function (v) { }])
  return d
}
const show = (o, k) => { const d = Object.getOwnPropertyDescriptor(o, k); return d ? ['value' in d ? view(d.value) : typeof d.get + typeof d.set, d.writable, d.enumerable, d.configurable].join('/') : '-' }
for (let i = 0; i < 12000; i++) {
  const m = rnd(makers.length), o = makers[m](), r = pick([o, o, {}, [], Object.create(o), makers[rnd(makers.length)]()])
  const lock = pick([Object.freeze, Object.seal, Object.preventExtensions])
  let s = m + ''
  for (let n = 0; n < 12; n++) {
    // V8 does not throw when the callee of unmapped arguments is assigned.
    const k = pick(keys.slice(m == 4 ? 8 : 0)), v = pick([0, 1, 'v', 2 ** 32, -1, 1.5]), op = rnd(14)
    const res = attempt(() => {
      switch (op) {
        case 0: case 1: return Object.defineProperty(o, k, desc()) === o
        case 2: return Reflect.defineProperty(o, k, desc())
        case 3: return Reflect.set(o, k, v, r)
        case 4: return Reflect.set(o, k, v)
        case 5: return view(Reflect.get(o, k, r))
        case 6: return delete o[k]
        case 7: return (() => { 'use strict'; o[k] = v; return 's' })()
        case 8: o[k] = v; return 'w'
        // V8 seals typed arrays, reports arrays and functions with a writable property as frozen,
        // omits some keys of arguments objects, does not freeze all of their elements
        // and leaves properties writable when it freezes a sealed or non-extensible object.
        case 9: return (ArrayBuffer.isView(o) || typeof o == 'function' || [3, 4, 15].includes(m) || !Object.isExtensible(o) ? Object.preventExtensions : lock)(o) === o
        case 10: return [!Array.isArray(o) && !ArrayBuffer.isView(o) && typeof o != 'function' && Object.isFrozen(o), !ArrayBuffer.isView(o) && Object.isSealed(o), Object.isExtensible(o)].join('')
        case 11: return Reflect.has(o, k) + '' + Object.hasOwn(o, k)
        case 12: return (() => { 'use strict'; return delete o[k] })()
        default: return [3, 4, 15].includes(m) || Reflect.ownKeys(o).map(String).join('.')
      }
    })
    s += ' ' + op + String(k) + ':' + res + '=' + attempt(() => show(o, k)) + (r !== o ? '~' + attempt(() => show(r, k)) : '')
  }
  add(s)
}
done()
`

// Built-in functions are objects wherever an operation needs one.
const natives = String.raw`
const show = f => add(String(attempt(f)))
const P = v => { const F = function () {}.bind(); F.prototype = v; return F }
class Base { constructor(o) { return o } }
class Field extends Base { x = 5 }
class Private extends Base { #p = 6; static get(o) { return o.#p } static has(o) { return #p in o } }
class Derived extends Base { constructor(o) { super(o); this.y = 7 } }
for (const f of [Math.abs, Object, [].push, parseInt, Promise, function () {}, [], new Error('e')]) {
  show(() => [new Base(f) === f, new Derived(f) === f, f.y, new Field(f) === f, f.x, Reflect.construct(Base, [f]) === f, new Object(f) === f])
  show(() => [new Private(f) === f, Private.get(f), Private.has(f)])
  show(() => new (new Proxy(function () {}, { construct() { return f } })) === f)
  show(() => [Object.getPrototypeOf({ __proto__: f }) === f, Object.getPrototypeOf(Object.create(f)) === f, Reflect.getPrototypeOf(new Proxy({}, { getPrototypeOf() { return f } })) === f])
  show(() => { function F() {} F.prototype = f; class G extends F {} return [new F instanceof F, new G instanceof F, Object.getPrototypeOf(G.prototype) === f] })
  for (const C of [Map, Object, Error, Promise, ArrayBuffer, Uint8Array]) show(() => Object.getPrototypeOf(Reflect.construct(C, [C === Promise ? () => 1 : 8], P(f))) === f)
}
for (const v of [1, 'x', null, undefined, true, Symbol.iterator, 10n]) show(() => typeof new Base(v))
const own = (f, o) => Object.assign(f, o)
show(() => new Error('x', own(Math.sin, { cause: 5 })).cause)
show(() => Object.defineProperties({}, own(Math.cos, { foo: { value: 3 } })).foo)
show(() => new ArrayBuffer(8, own(Math.tan, { maxByteLength: 16 })).maxByteLength)
show(() => [...new Map([own(Math.pow, [1, 2])])])
show(() => [...new Set([1]).union(own(Math.exp, { size: 1, has: () => true, keys: () => [2][Symbol.iterator]() }))])
show(() => [...{ [Symbol.iterator]() { return own(Math.min, { next: () => ({ done: true }) }) } }].length)
show(() => [...{ [Symbol.iterator]: () => ({ next: () => own(Object, { done: true }) }) }].length)
show(() => { for (const x of { [Symbol.iterator]: () => ({ next: () => ({ done: false }), return: () => Object }) }) break; return 'ok' })
show(() => Reflect.apply((...a) => a.length, null, parseFloat))
show(() => { const r = /a/; r.exec = () => Object; return r.test('a') })
show(() => RegExp.prototype.test.call(Object.assign([], { exec: () => ({}) }), 'a'))
show(() => RegExp.prototype.toString.call(Math.abs) + Object.getOwnPropertyDescriptor(RegExp.prototype, 'flags').get.call(Object.assign([], { global: 1 })))
show(() => structuredClone(Math.abs))
done()
`

export default { proxies, operators, descriptors, natives }
