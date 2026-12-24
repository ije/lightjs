import assert from 'node:assert/strict'
import { exec, run } from './run.mjs'

const classes = String.raw`
// Random class hierarchies with fields, private names, accessors, statics, computed keys and super.
for (let n = 0; n < 1500; n++) {
  let src = 'const log = [], out = []; let calls = 0\n'
  const count = 1 + rnd(4)
  for (let c = 0; c < count; c++) {
    const parent = c && rnd(4) ? 'C' + rnd(c) : rnd(8) ? '' : pick(['Array', 'Map', 'Error', 'Object', 'null', 'Function', 'Promise'])
    const priv = [], body = []
    const val = st => pick(['1', '"s' + c + '"', st ? 'this.name' : 'this.f' + rnd(3), st ? 'this.s' + rnd(3) : '(calls++ < 20 && this.m' + rnd(3) + '?.(2))', 'log.push("i' + c + '")',
      'new.target === undefined', '(calls++ < 20 && super.m' + rnd(3) + '?.(1))', '(calls++ < 20 && super.g' + rnd(3) + ')', priv.length ? '(#' + pick(priv) + ' in this)' : '9',
      priv.length ? 'this.#' + pick(priv) : 'typeof this', 'this?.constructor?.name'])
    for (let k = 1 + rnd(7); k--;) {
      const i = rnd(3), st = rnd(4) ? '' : 'static ', p = 'p' + c + priv.length
      switch (rnd(11)) {
        case 0: body.push(st + (st ? 's' : 'f') + i + ' = ' + val(st)); break
        case 1: body.push(st + '#' + p + ' = ' + val(st), st + 'get r' + priv.length + '() { return this.#' + p + ' }'), priv.push(p); break
        case 2: body.push(st + 'm' + i + '(x) { return [' + val(st) + ', x, ' + val(st) + '].join() }'); break
        case 3: body.push(st + 'get g' + i + '() { return ' + val(st) + ' }'); break
        case 4: body.push(st + 'set g' + i + '(v) { log.push("set' + c + '" + v) }'); break
        case 5: body.push('static { log.push("static' + c + '", ' + val(1) + ') }'); break
        case 6: body.push(st + '#' + p + '(x) { return x + ' + val(st) + ' }', st + 'm' + i + '(x) { return this.#' + p + '(x) }'), priv.push(p); break
        case 7: body.push(st + '[(log.push("key' + c + '"), "k' + i + '")] = ' + val(st)); break
        case 8: body.push(st + '*m' + i + '(x) { yield ' + val(st) + '; yield x }'); break
        case 9: body.push(st + 'f' + i); break
        default: body.push('static has(o) { return ' + (priv.length ? '#' + pick(priv) + ' in o' : 'false') + ' }')
      }
    }
    if (rnd(2)) body.push('constructor(a, b) { log.push("ctor' + c + '"); ' + (parent ? pick(['super(a, b); ', 'super(); ', 'log.push(typeof this); super(b); ', '',
      'super(...arguments); log.push(this.f0); ', 'return {}; ', 'super(a); return 1; ', 'super(); super(); ']) : pick(['', 'this.f1 = a; ', 'return [a]; ', 'return 5; ']))
      + 'log.push(new.target === C' + c + ') }')
    // V8 runs computed keys before it rejects a bad heritage, so a failed class becomes an empty one.
    src += 'var C' + c + ' = attempt(() => class C' + c + (parent && ' extends ' + parent) + ' { ' + body.join('; ') + ' })\n'
    src += 'if (typeof C' + c + ' != "function") out.push(C' + c + '), C' + c + ' = class { }\n'
    src += ('out.push([() => new C(1, "b"), o => Object.keys(o), o => Reflect.ownKeys(C.prototype).map(String), o => Reflect.ownKeys(C).map(String), o => o.m0?.(3), o => [...o.m1(4)],'
      + ' o => o.g0, o => o.g1, o => o.r1, o => o.r2, o => o.f0, o => o.k1, o => (o.g2 = 5), o => C.m0?.(1), o => C.s0, o => C.has?.(o), o => C.has?.({}), o => JSON.stringify(o),'
      + ' o => o instanceof C0, o => C.length + C.name, o => Object.getPrototypeOf(C) === Function.prototype, o => o.m2.call(Object.create(C.prototype), 1), o => C.r1, o => C.g0, o => C(1)]'
      + '.reduce((all, f, i) => { const v = attempt(() => f(all[0])); all.push(i ? view(v) : v); return all }, []).slice(1).join("|"))\n').replace(/\bC\b/g, 'C' + c)
  }
  src += 'return out.join("\\n") + log.join()'
  add(src), add(attempt(() => Function('attempt', 'view', src)(attempt, view)))
}
done()
`

const iterators = String.raw`
// Who calls next and return, and when: loops, destructuring, spread, yield*, built-ins and iterator helpers.
const log = []
let K = 0
function source(n, tag, bad) {
  let i = 0
  const it = {
    [Symbol.iterator]() { log.push(tag + 'i'); return this },
    next(v) {
      log.push(tag + 'n' + (v === undefined ? '' : v))
      if (bad == 1 && i == 2) throw new RangeError('next')
      return bad == 2 && i == 1 ? 5 : i < n ? { value: i++, done: false } : { done: true, value: tag + 'end' }
    },
    return(v) { log.push(tag + 'r' + (v === undefined ? '' : v)); if (bad == 3) throw new EvalError('return'); return bad == 4 ? 7 : { value: v, done: true } }
  }
  if (bad == 5) delete it.return
  return it
}
function* gen(n, tag) {
  try { for (let i = 0; i < n; i++) { const x = yield i; log.push(tag + 'g' + x) } return tag + 'done' }
  catch (e) { log.push(tag + 'c' + (e?.name ?? e)); yield tag + 'caught' }
  finally { log.push(tag + 'f'); if (n % 3 == 0) yield tag + 'fin'; if (n % 4 == 0) return tag + 'over' }
}
function* outer(inner) { const r = yield* inner; log.push('o' + r); return r }
const make = () => {
  const n = rnd(6), tag = pick('abc'), bad = rnd(3) ? 0 : rnd(6)
  return [() => source(n, tag, bad), () => gen(n, tag), () => outer(gen(n, tag)), () => outer(source(n, tag, bad)), () => Array.from({ length: n }, (v, i) => i),
    () => new Set([n, tag]), () => 'x'.repeat(n), () => Iterator.from(source(n, tag, bad)), () => [1, 2, 3, 4].values(), () => new Map([[n, tag]]).entries(),
    () => new Map([[n, tag], [1, 2]]), () => gen(n, tag).map(v => v + 1), () => outer(outer(source(n, tag, bad)))][rnd(13)]()
}
const use = [
  it => { const r = []; for (const v of it) { r.push(v); if (r.length == K) break } return r },
  it => { for (const v of it) if (v == K) throw new SyntaxError('body') },
  it => { const r = []; l: for (const v of it) for (const w of it) { r.push(v, w); if (w == K) continue l } return r },
  it => (() => { for (const v of it) if (v == K) return v })(),
  it => { const [a, b = log.push('default'), ...c] = it; return [a, b, c] },
  it => { const [a, , b] = it; return [a, b] },
  it => { let a, b; [a, b] = it; return [a, b] },
  it => { const [] = it },
  it => { const [a, { x }] = it; return x },
  it => { const o = {}; [o.a, o[log.push('target')]] = it; return o },
  it => [...it, ...it],
  it => Array.from(it, v => v * 2),
  it => new Set(it),
  it => new Map(it),
  it => Math.max(...it),
  it => Object.fromEntries(it),
  it => new Int8Array(it),
  it => { const g = outer(it); return [g.next('p'), g.next('q'), g.return('z'), g.next()] },
  it => { const g = outer(it); return [g.next(), g.throw(new URIError('t')), g.next()] },
  it => { const g = it[Symbol.iterator](), r = []; for (let k = 0; k < 4; k++) r.push(attempt(() => g[pick(['next', 'next', 'return', 'throw'])]?.(k))); return r },
  it => Iterator.from(it).map(v => v + 1).filter(v => v % 2).take(K).toArray(),
  it => Iterator.from(it).drop(K).flatMap(v => [v, v]).some(v => v == 2),
  it => Iterator.from(it).take(K).reduce((a, v) => a + v, 0),
  it => Iterator.from(it).find(v => v == K),
  it => Iterator.from(it).every(v => v < K),
  it => Iterator.from(it).forEach(v => log.push('e' + v)),
  it => { const h = Iterator.from(it).map(v => { if (v == K) throw new SyntaxError('map'); return v }); return [h.next(), h.next(), h.return?.(), h.next()] },
  it => [...Iterator.from(it).flatMap(v => source(2, 'z', 0)).take(3)],
  it => { const h = Iterator.from(it).filter(v => v != 1).drop(1); return [h.next(), h.return(), h.next()] },
  it => { const h = Iterator.from(it).take(K); return [h.return(), h.next()] },
  it => { const h = Iterator.from(it).flatMap(v => gen(2, 'y')); return [h.next(), h.next(), h.return(), h.next()] }
]
for (let i = 0; i < 40000; i++) {
  log.length = 0, K = rnd(4)
  const it = make(), f = rnd(use.length)
  add(f + ' ' + view(attempt(() => use[f](it))) + ' ' + log.join())
}
done()
`

const destructuring = String.raw`
// Random patterns with defaults and rests against random values, in every binding form.
let names, K = 0
function value(d) {
  if (d <= 0 || !rnd(3)) return pick(['1', '"ab"', 'null', 'undefined', '0', 'true', '""', 'NaN', '5n'])
  return rnd(2) ? '[' + Array.from({ length: rnd(4) }, () => rnd(5) ? value(d - 1) : '').join(', ') + ']'
    : '{ ' + Array.from({ length: rnd(4) }, () => pick(['a', 'b', 'c', '0', '"x y"']) + ': ' + value(d - 1)).join(', ') + ' }'
}
function target(decl) {
  const n = 'v' + names.length
  if (decl || rnd(4)) return names.push(n), n
  // V8 evaluates a member target before it rejects null and undefined, so targets have no side effects.
  return pick(['o.' + n + K, 'o["' + n + ++K + '"]', 'o[' + rnd(3) + ']'])
}
function pattern(d, decl) {
  const def = () => rnd(3) ? '' : ' = (log.push(' + ++K + '), ' + value(1) + ')'
  if (d <= 0 || !rnd(3)) return target(decl)
  if (rnd(2)) {
    const parts = Array.from({ length: rnd(4) }, () => rnd(6) ? pattern(d - 1, decl) + def() : '')
    if (!rnd(4)) parts.push('...' + pattern(d - 1, decl))
    return '[' + parts.join(', ') + ']'
  }
  const parts = Array.from({ length: rnd(4) }, () => {
    const key = pick(['a', 'b', 'c', '0', '"x y"', '[(log.push("k' + ++K + '"), "a")]'])
    return rnd(3) || key.length > 1 ? key + ': ' + pattern(d - 1, decl) + def() : key + def()
  })
  if (!rnd(4)) parts.push('...' + target(decl))
  return '{ ' + parts.join(', ') + ' }'
}
const show = v => JSON.stringify(v, (k, x) => x === undefined ? 'U' : typeof x == 'bigint' ? x + 'n' : x !== x ? 'NaN' : x)
for (let n = 0; n < 30000; n++) {
  names = []
  const form = rnd(9), P = pattern(3, form != 1 && form != 7), V = value(3), log = [], o = {}
  const R = 'show([' + ['a', 'b', 'c', ...names].map(n => 'attempt(() => ' + n + ')').join(', ') + ', o])'
  const src = [
    'var ' + P + ' = ' + V + '; return ' + R,
    'var ' + ['a', 'b', 'c', ...names].join(', ') + '; (' + P + ' = ' + V + '); return ' + R,
    'let ' + P + ' = ' + V + '; return ' + R,
    'for (const ' + P + ' of [' + V + ']) return ' + R,
    'return (function (' + P + ') { return ' + R + ' })(' + V + ')',
    'return ((' + P + ') => ' + R + ')(' + V + ')',
    'try { throw ' + V + ' } catch (' + P + ') { return ' + R + ' }',
    'var ' + ['a', 'b', 'c', ...names].join(', ') + '; for (' + P + ' of [' + V + ']) return ' + R,
    'return (function (x, ' + P + ' = ' + V + ') { return ' + R + ' + arguments.length })(1)'
  ][form]
  add(src), add(attempt(() => Function('log', 'attempt', 'show', 'o', src)(log, attempt, show, o)) + log.join())
}
done()
`

const scopes = String.raw`
// Random mixes of var, let, functions in blocks, eval, with and catch, in sloppy and strict code.
// c holds what the rules below need: the current block, loop and with state, catch names.
let K = 0, withRefs
function stmts(d, strict, c) { let s = ''; for (let n = 1 + rnd(4); n--;) s += stmt(d, strict, c) + ' '; return s }
// A block records its function names, the ones of blocks inside it, its var names and its eval var names.
function block(d, strict, c, more) {
  const b = { up: c.b, fns: new Set(), deep: new Set(), vars: new Set(), evals: new Set() }, s = stmts(d - 1, strict, { ...c, ...more, b })
  if (c.b) for (const n of [...b.fns, ...b.deep]) c.b.deep.add(n)
  for (const n of b.evals) (c.b ? c.b.evals : c.fe).add(n)
  return s
}
function stmt(d, strict, c) {
  const x = 'x' + rnd(3), f = 'f' + rnd(2), k = ++K, inner = more => block(d, strict, c, more)
  const fn = { b: null, catches: [], params: [], defaults: false, fe: new Set(), refs: new Set(), fnInWith: c.inWith || c.fnInWith }
  // V8 deviation: V8 applies Annex B to a block function when an enclosing block of the same function also declares it.
  const nested = (u, n) => { for (; u; u = u.up) if (u.fns.has(n)) return true }
  const ref = n => { if (c.inWith) withRefs.add(n); c.refs.add(n); return n }
  const evals = c.b ? c.b.evals : c.fe
  switch (d > 0 ? rnd(24) : rnd(12)) {
    // LightJS gap: a closure in with resolves a name before a later declaration of it (cases 0, 1 and 22).
    // LightJS gap: in a function with a parameter initializer, a closure misses a later var of a name bound outside.
    case 0: if (withRefs.has(x) || c.defaults && c.refs.has(x)) return ';'; c.b?.vars.add(x); return 'var ' + x + ' = ' + k + ';'
    // LightJS gap: let, const or class after a var of the same name in its block misses the SyntaxError
    // inside with, or when the var redeclares a parameter.
    // LightJS gap: an eval var that a later lexical declaration in an enclosing block makes throw still declares the name.
    case 1: if (withRefs.has(x) || evals.has(x) || c.b?.vars.has(x) && (c.inWith || c.params.includes(x))) return ';'; return pick(['let ', 'const ']) + x + ' = ' + k + ';'
    case 2:
      if (!strict && c.b && (nested(c.b.up, f) || c.b.deep.has(f))) return ';'
      c.b?.fns.add(f)
      return 'function ' + f + '() { return ' + k + ' }'
    case 3: case 4: return 'log.push(typeof ' + f + ' == "function" ? ' + f + '() : typeof ' + f + ');'
    case 5: case 6: return 'log.push(attempt(() => ' + ref(x) + '));'
    case 7: return 'log.push(attempt(() => { ' + ref(x) + ' = ' + k + ' }));'
    case 8: return 'log.push(attempt(() => typeof ' + ref(x) + '));'
    // LightJS gap: an eval var or function in a loop is visible before the call. In a function inside with,
    // it does not hide the with object or an outer binding. An eval var of a catch name misses a later conflict.
    case 9: if (c.loop || c.fnInWith || c.catches.includes(x)) return ';'; evals.add(x); return 'try { eval("var ' + x + ' = ' + k + '") } catch (e) { log.push(e.name) }'
    case 10: if (c.loop || c.fnInWith) return ';'; return 'try { eval("function ' + f + '() { return ' + k + ' }") } catch (e) { log.push(e.name) }'
    case 11: return 'try { eval("let ' + x + ' = ' + k + '; log.push(' + x + ')") } catch (e) { log.push(e.name) }'
    case 12: return '{ ' + inner() + '}'
    case 13:
      if (strict) return '{ function ' + f + '() { return ' + k + ' } }'
      if (nested(c.b, f)) return ';'
      c.b?.deep.add(f)
      return 'if (' + rnd(2) + ') function ' + f + '() { return ' + k + ' }'
    case 14: { const p = pick([x, '{ 0: ' + x + ' = ' + k + ' }', '[' + x + ']']); return 'try { throw [' + k + '] } catch (' + p + ') { ' + inner(p == x ? { catches: [...c.catches, x] } : {}) + '}' }
    case 15: { const v = pick(['let ', 'var ', 'const ']); if (v == 'var ' && c.defaults && c.refs.has(x)) return ';'; return 'for (' + v + x + ' of [' + k + ']) { ' + inner({ loop: true }) + '}' }
    case 16: return strict ? ';' : 'with ({ ' + x + ': ' + k + ', ' + f + ': () => ' + k + ' }) { ' + inner({ inWith: true }) + '}'
    case 17: { const p = pick(['', x, x + ' = ' + k, f]); return '(function ' + pick(['', x]) + '(' + p + ') { ' + stmts(d - 1, strict, { ...c, ...fn, params: [p.split(' ')[0]], defaults: p.includes('=') }) + '})();' }
    case 18: return '(() => { ' + stmts(d - 1, strict, { ...c, ...fn }) + '})();'
    case 19: {
      const b = { up: c.b, fns: new Set(), deep: new Set(), vars: new Set(), evals: new Set() }, cc = { ...c, b }
      const s = 'switch (' + k + ') { case ' + k + ': ' + stmts(d - 1, strict, cc) + 'default: ' + stmts(0, strict, cc) + '}'
      if (c.b) for (const n of [...b.fns, ...b.deep]) c.b.deep.add(n)
      for (const n of b.evals) (c.b ? c.b.evals : c.fe).add(n)
      return s
    }
    case 20: return 'for (let ' + x + ' = 0; ' + x + ' < 1; ' + x + '++) { ' + inner({ loop: true }) + '}'
    case 21: return strict ? ';' : 'log.push(attempt(() => delete ' + ref(x) + '));'
    case 22: if (withRefs.has(x) || evals.has(x) || c.b?.vars.has(x) && (c.inWith || c.params.includes(x))) return ';'; return 'class ' + x + ' { static v = ' + k + ' }'
    default: return 'label' + k + ': { ' + inner() + 'break label' + k + '; }'
  }
}
for (let n = 0; n < 6000; n++) {
  const strict = !rnd(4), log = []
  withRefs = new Set()
  const src = (strict ? '"use strict"; ' : '') + stmts(3, strict, { b: null, catches: [], params: [], fe: new Set(), refs: new Set() }) + 'return [typeof x0, typeof x1, typeof x2, typeof f0, typeof f1].join()'
  add(src), add(attempt(() => Function('log', 'attempt', src)(log, attempt)) + '|' + log.map(v => typeof v == 'function' ? 'F' + v.name : v).join())
  for (const k of ['x0', 'x1', 'x2', 'f0', 'f1']) delete globalThis[k]
}
// The body of a function with parameter expressions has its own var scope.
const many = Array.from({ length: 12 }, (v, i) => 'p' + i)
for (const s of [
  'function f(a, g = () => a) { eval("var a = 2"); return [a, g()] } return f(1)',
  'function f(a, b = 1) { eval("var a"); return [a, delete a, a] } return f(5)',
  'function f(a, g = () => a) { var s = "var a = 2"; eval(s); return [a, g(), (() => a)(), delete a, a] } return f(5)',
  'function f(a, g = () => a) { eval("function a() {}"); return [typeof a, g()] } return f(5)',
  'function f(a, g = () => a) { var a; eval("var a = 7"); return [a, g(), delete a] } return f(5)',
  'function f(a, b = 1) { for (let i = 0; i < 2; i++) { let q = i; eval("var a = 7 + i"); var h = () => a + q } return [a, h()] } return f(5)',
  'function f(a, g = () => a) { a = 3; function a() {} return [a, g()] } return f(1)',
  'function f(a, g = () => a) { return [typeof a, g()]; function a() {} } return f(1)',
  'function f(a, b = 1) { a = 3; function a() {} return a } return f(1)',
  'function f(a, g = () => 1) { let x = 1; { var x } }',
  'return ((p, g = () => 1) => { var h = () => p; eval("1"); for (let i = 0; i < 2; i++) p += i; return p + h() })(26)',
  'function f(' + many + ', g = () => [' + many + ']) { var ' + many.map(n => n + ' = "v' + n + '"') + '; return [' + many + ', g()] } return f(' + many.map((n, i) => i) + ')',
  'var t = 0; ' + many.map(n => '{ let x = 1; { try { x } catch (e) { t++ } let x = 2 } }').join(' ') + ' return t',
  'var o = { f(s, v) { return this === o && s[0] + v } }; with (o) { return f\x60a\x24{1}b\x60 }',
  'class A {} A.prototype.x = 5; A.prototype.q = { y: 1 }; class B extends A { m() { return [++(super.x), this.x, --((super["x"])), ++super.q.y, ++(super.q.y), --super["q"]["y"]] } } return new B().m()',
  'class A { f() { return this.o } } class B extends A { o = { y: 1 }; m() { return [++(super.o).y, --((super.o)["y"]), ++super.f().y, ++(super.f()).y, ++super.f\x60a\x60.y] } } return new B().m()',
  'var o = { y: 1, p: { z: 1 } }, f = () => o; return [++(f()).y, ++((f)()).y, ++f\x60a\x60.y, --(f\x60a\x60).y, ++f()\x60a\x60.p.z, ++(o, o).y, ++(o || 0)["y"], ++(this.o || o).p.z, ++(o.p).z, ++(o).p.z]',
  'var c = 1; return [++(this.c), ++( this ).c, --(globalThis.c)]',
  // A var from a sloppy direct eval also changes references compiled before the call.
  'function o(a) { return (function () { var h = () => a; eval("var a = 7"); return [h(), a] })() } return o(5)',
  'function o(a) { return (function () { var h = () => { a = 9 }, s = "var a = 7"; eval(s); h(); return a })() + "/" + a } return o(5)',
  'function o(a) { return (() => { for (var i = 0, r = []; i < 2; i++) { r.push(a); eval("var a = 7") } return r })() } return o(5)',
  'function f(a, g = () => a) { var h = () => () => a; for (var i = 0, r = []; i < 2; i++) { r.push(a, h()()); eval("var a = 7 + i") } return [r, g(), delete a, a] } return f(5)',
  'function o() { try { throw 1 } catch (a) { return (function () { var h = () => a, r = a, s = "var a = 7"; eval(s); return [r, a, h(), delete a, a] })() } } return o()',
  'function o() { try { throw 1 } catch (a) { return (function () { var r = a; eval("var a = 7"); return [r, a] })() } } return o()',
  'return (function a() { var h = () => typeof a, r = typeof a; eval("var a = 7"); a++; return [r, a, h(), delete a, typeof a] })()',
  'var q = { m(a) { return (function () { var h = () => a; if (a) eval("var a = 7"); return h() })() } }; return [q.m(0), q.m(5)]',
  'for (x => 0 in 1;;) break'
]) add(attempt(() => Function(s)()))
done()
`

const nesting = String.raw`
// Captured variables of nested and neighboring loops, blocks, classes, with, catch and switch share iteration slots.
for (let n = 0; n < 1200; n++) {
  let id = 0, budget = 14
  const body = (depth, seen) => {
    let s = ''
    for (let k = 1 + rnd(4); k--;) {
      const v = 'v' + id++, use = () => seen.length ? pick(seen) : '0'
      const inner = () => budget-- > 0 && depth < 6 ? body(depth + 1, seen.concat(v)) : ''
      switch (rnd(13)) {
        case 0: s += 'for (let ' + v + ' = 0; ' + v + ' < 2; ' + v + '++) { keep(() => ' + v + '); ' + inner() + (rnd(3) ? '' : 'if (' + v + ') break; ') + '}'; break
        case 1: s += 'for (const ' + v + ' of [1, 2]) { keep(() => ' + v + ' + ' + use() + '); ' + inner() + (rnd(4) ? '' : 'continue; ') + '}'; break
        case 2: s += 'for (let ' + v + ' in { a: 1, b: 2 }) { keep(() => ' + v + ' += "x"); ' + inner() + '}'; break
        case 3: s += '{ let ' + v + ' = ' + use() + '; keep(() => ' + v + '++); ' + inner() + '}'; break
        case 4: s += 'try { throw ' + use() + ' } catch (' + v + ') { keep(() => ' + v + '?.name ?? ' + v + '); ' + v + ' = ' + v + '?.name ?? ' + v + '; ' + inner() + '}'; break
        case 5: s += 'switch (' + rnd(2) + ') { case 0: let ' + v + ' = 1; keep(() => ' + v + '); default: keep(() => typeof ' + v + '); ' + (rnd(2) ? inner() : '') + '}'; break
        case 6: s += 'with ({ w: ' + use() + ' }) { keep(() => w); const ' + v + ' = 5; ' + inner() + 'keep(() => w = [w, ' + v + ']) }'; break
        case 7: s += '{ class ' + v + ' { static #p = ' + use() + '; static q() { return ' + v + '.#p } }; keep(() => ' + v + '.q()) }'; break
        case 8: s += 'keep(' + use() + '); '; break
        case 9: s += '{ function ' + v + 'f() { return ' + use() + ' } keep(' + v + 'f); ' + inner() + '}'; break
        case 10: if (seen.length) s += 'keep(() => ' + use() + ' + "' + v + '"); '; break
        case 11: s += 'keep(eval("let ' + v + ' = ' + rnd(9) + '; () => [' + v + ', ' + use() + ']")); '; break
        default: s += 'for (let ' + v + ' = 0, g' + v + ' = () => ' + v + '; ' + v + ' < 2; ' + v + '++) { keep(g' + v + '); ' + inner() + '}'
      }
    }
    return s
  }
  const wrap = pick(['', 'for (let z = 0; z < 2; z++) { keep(() => z); ', 'for (const z of [3, 4]) '])
  const source = wrap + '{ ' + body(0, []) + ' }' + (wrap.includes('keep') ? ' }' : '')
  const kept = []
  const v = attempt(() => { Function('keep', source)(f => { if (kept.length < 400) kept.push(f) }) })
  add([v, kept.map(f => typeof f === 'function' ? attempt(f) : f), kept.map(f => typeof f === 'function' ? attempt(f) : f)])
}
done()
`

const members = String.raw`
// Class fields share an initializer. They define properties and never call setters.
const log = []
class Base { set a(v) { log.push('set') } get b() { return 1 } constructor() { this.z = 9 } }
Object.defineProperty(Base.prototype, 'ro', { value: 1 })
class Many extends Base {
  a = 1; b = 2; ro = 3; c = this.a + this.b; fn = () => this.c; an = function() {}; k = class {}
  "str key" = 5; 7 = 8; ["x" + 1] = 6; d; e = this.x1; __proto__ = 4; get = 1; set; async = 2; static = 3
}
let o
for (let i = 0; i < 300; i++) if ((o = new Many).ro !== 3 || o.fn() !== 3) throw i
add([log.length, JSON.stringify(Object.getOwnPropertyDescriptors(o)), o.an.name, o.k.name, o.fn.name])
class Static { static a = 1; static b = this.a + 1; static name = 'nm'; static c = () => this.b; static #p = 5; static d = Static.#p; static length = 7; static f = function() {} }
add([Static.c(), Static.d, Static.length, Object.getOwnPropertyNames(Static), Static.f.name])

// Every kind of receiver at one site.
class Return { constructor(o) { return o } }
class On extends Return { x = 1; y = 2 }
const trace = [], proxy = new Proxy({}, {
  defineProperty(t, k, d) { trace.push(k, JSON.stringify(d)); return Reflect.defineProperty(t, k, d) }, set() { trace.push('set') }
})
const receivers = [() => ({}), () => [], () => function() {}, () => ({ y: 5, set x(v) { throw 1 } }), () => new Map, () => Object.create(null), () => proxy,
  () => Object.freeze({}), () => Object.preventExtensions({ x: 1 }), () => Object.defineProperty({}, 'x', { value: 0 }), () => Object.freeze([]), () => new Uint8Array(2),
  () => Object.defineProperty({}, 'x', { value: 0, writable: true, configurable: true }), () => new Proxy({}, { defineProperty() { return false } })]
for (let i = 0; i < 60; i++) for (const f of receivers) {
  const v = attempt(() => JSON.stringify(Object.getOwnPropertyDescriptors(new On(f()))))
  if (i % 59 === 0) add(v)
}
add([trace.length, trace.slice(0, 4)])

// The order of evaluation, direct eval, super and an initializer that throws.
const order = [], note = x => (order.push(x), x)
class Mixed extends Base {
  p1 = note('p1'); [note('k')] = note('v'); #q = note('q'); p2 = this.#q; p3 = eval('this.p2 + "e"'); p4 = eval('new.target') === undefined
  p5 = super.b; static s = note('s'); p6 = new.target === undefined; p7 = (() => { let t = this.p5; return t + 1 })()
}
add([JSON.stringify(new Mixed), order])
let seen
class Throws { a = (seen = this, 1); b = 2; c = (() => { throw Error('q') })(); d = 4 }
add([attempt(() => new Throws), Object.keys(seen)])
const made = []
for (let i = 0; i < 3; i++) made.push(class { v = i; w = () => i + this.v; r = /a/g; o = { i }; n = new (class { u = i; w = this.u + 1 }) })
add(made.map(c => { const o = new c; return [o.v, o.w(), o.r.source, JSON.stringify(o)] }))
function* yields() { class A { [yield 1] = 2; y = 3; z = 4 } return new A }
const it = yields()
it.next()
add(JSON.stringify(it.next('kk').value))
let source = ''
for (let i = 0; i < 3000; i++) source += 'f' + i + '=' + (i % 3 ? i + .5 : '"s' + i + '"') + ';'
add(JSON.stringify(new (Function('return class{' + source + '}')())))
for (const s of ['a=arguments', 'constructor=1', '"constructor"=1', 'a b', 'a=1 b=2', 'x=await 1;', 'static prototype=1', 'a=super()', 'a\nb\na=2;*c(){}', 'a\n*b(){}'])
  add(attempt(() => typeof Function('class A{' + s + '}')))

// Private methods.
{
class A{#a(){return 'a'+this.v}get #b(){return this.v}set #b(x){this.v=x}#c(x){return x+1}#x=5;v=1;static #s(){return 's'}static t(){return A.#s()}
 #d(){} #e(){} #f(){} set #only(x){} get #g(){return 7}
 r(){return[this.#a(),this.#b,this.#b=4,this.#b,this.#c(1),this.#x,this.#a.name,this.#c.length,this.#g,this.#a===new A().#a].join()}
 static has(o){return[#a in o,#b in o,#g in o,#x in o,#s in o].join()} w(){this.#a=1} q(){return this.#only} z(){this.#g=1} static get(o){return o.#c(3)} o(){return this?.#a()}
 nm(){return Object.getOwnPropertyNames(this).join()}}
const o=[];const t=f=>{try{return f()}catch(e){return e.name}}
for(let i=0;i<300;i++){const a=new A;o.push([a.r(),A.t(),A.has(a),A.has({}),A.has(A),t(()=>a.w()),t(()=>a.q()),t(()=>a.z()),t(()=>A.get({})),t(()=>A.get(1)),A.get(a),a.o(),a.nm()].join('|'))}
class R{constructor(o){return o}} class B extends R{#m(){return 1}static c(o){return o.#m()}}
const p={};new B(p);o.push(B.c(p),t(()=>new B(p)));const fz=Object.preventExtensions({});
const pr=new Proxy({},{});new B(pr);o.push(B.c(pr))
const mk=()=>class{#m(){return 1}c(o){return o.#m()}};const X=mk(),Y=mk();o.push(new X().c(new X),t(()=>new X().c(new Y)))
class D extends A{#a(){return 'D'}k(){return this.#a()+super.r()}};o.push(new D().k())
const big=new Function('return class{'+Array.from({length:300},(_,i)=>'#m'+i+'(){return '+i+'}get #g'+i+'(){return '+i+'*2}').join('')+'s(){let s=0;'+Array.from({length:300},(_,i)=>'s+=this.#m'+i+'()+this.#g'+i+';').join('')+'return s}}')();o.push(new big().s())
class F{f=this.#m();#m(){return 9}};o.push(new F().f);Object.freeze(new F)
class S{static x=S.#p(1);static #p(v){return v+1}};o.push(S.x)
for(const x of new Set(o))add(x)
}
done()
`

export default { classes, iterators, destructuring, scopes, nesting, members }

export function checks() {
  const forwarding = `
  function Point() { this.init.apply(this, arguments) }
  Point.prototype.init = function(x, y) { this.sum = x + y; return {} }
  function target(x, y) { return [this === o, arguments.length, x, y, arguments[arguments.length - 1]].join(':') }
  function forward(a, b) { return target.apply(this, arguments) }
  function strict(x) { 'use strict'; return target.apply(this, arguments) }
  function captured(f) { return function() { return f.apply(this, arguments) } }
  function native() { return Math.max.apply(this, arguments) }
  function changed(x) { x++; return target.apply(this, arguments) }
  function hoisted(x) { function x() {} return arguments[0] === x }
  function shadow(arguments) { return target.apply(this, arguments) }
  function count(a, b) { return arguments.length }
  function third() { return arguments[2] }
  var o = { f: forward, g: captured(target) }, sum = 0
  for (var i = 0; i < 2000; i++) {
    sum += new Point(i, 2).sum + native(1, i, 3)
    sum += count(1, 2, 3) + third(1, 2, i)
    if (o.f(i, 3, 5) !== o.g(i, 3, 5)) throw 1
  }
  print(sum, o.f(), o.f(1), o.g(1, 2, 3, 4), changed(5), hoisted(6), shadow([6, 7]))
  var many = []
  for (var j = 0; j < 500; j++) many.push(j)
  print(o.f.apply(o, many))
  var reads = 0
  Object.defineProperty(target, 'apply', {
    configurable: true,
    get: function() {
      reads++
      return function(receiver, a) {
        if (this !== target || receiver !== o) throw 2
        return a
      }
    }
  })
  var saved = o.f(9, 8, 7)
  saved[1]++
  print(saved.callee === forward, saved.length, saved[0], saved[1], saved[2])
  try { strict.call(o, 4).callee } catch (e) { print(e.name) }
  delete target.apply
  print(reads, o.f(4, 5))
  var original = Function.prototype.apply
  Function.prototype.apply = function(receiver, a) { return a.length + ':' + a[0] }
  var result = o.f(12, 13)
  Function.prototype.apply = original
  print(result, o.f(4, 5))
  print(count(), count(1), third(1) === undefined)
  Object.defineProperty(Object.prototype, '2', {
    configurable: true,
    get: function() { return this.callee === third ? this.length : -1 }
  })
  var inherited = third(1)
  delete Object.prototype[2]
  print(inherited, third(1, 2, 3))
`
  const forwarded = []
  Function('print', forwarding)((...args) => forwarded.push(args.join(' ')))
  assert.equal(run(forwarding), forwarded.join('\n'))

  assert.equal(run(`
  var fs = []
  for (var i = 0; i < 3; i++) {
    function f() { return f }
    fs.push(f)
  }
  print(fs[0]() === fs[0], fs[1]() === fs[1])
`), 'true true')

  assert.equal(run(`
  var catches = []
  for (var i = 0; i < 3; i++) {
    try { throw i } catch (e) { catches.push(() => e) }
  }
  print(catches[0](), catches[1]())
`), '0 1')

  assert.equal(run(`
  try { eval('var untouched; function NaN() {}') } catch (e) { print(e.name) }
  print('untouched' in this)
`), 'TypeError\nfalse')

  assert.equal(run(`
  function f(a) { return eval('let b = a + 1; ' + 'b + 2') }
  print(f(3))
  try { eval('var ;') } catch (e) { print(e.name) }
`), '6\nSyntaxError')

  assert.equal(run(`
  print(08.1_1, 09e1_0, 08.5e1_1)
  print(.5, 1_2.3_4e+1, 0x1_0, 0b10_10, 0o1_7, 077, 08, 0xF_Fn + 1n)
  for (const literal of ['0b_1', '1__2', '0x1_n', '1.2n', '1e+_2', '077', '08.1_1']) {
    try { eval('"use strict"; ' + literal) } catch (e) { print(e.name) }
  }
  for (const literal of ['08_1', '08_1.5', '08.1__1', '01.5_1']) try { eval(literal) } catch (e) { print(e.name) }
`), '8.11 90000000000 850000000000\n0.5 123.4 16 10 15 63 8 256\n' + Array(11).fill('SyntaxError').join('\n'))

  // The runner runs a module twice when given a second argument.
  assert.equal(exec([`
  const o = { m() { return 2 } }
  function h() { return 3 }
  function f(n) { return n ? f(n - 1) : Math.max(1, 4) }
  function g() { return o.m() + h() + JSON.stringify(o).length + f(1e5) }
  print(g())
`, 'dep.js']).trim(), '11\n11')

  // A branch over more than 128 MB of ARM64 code is out of range.
  let far
  try {
    far = run(`var a = { b() {} }, x = 0
    function g() { if (x) { ${'a.b();'.repeat(300000)} } return 1 }
    print(g())`)
  } catch (e) {
    far = e.stderr.trim()
  }
  assert.ok(far === '1' || far === 'engine limit', far)

  const scopes = `
  const out = []
  const t = f => { try { out.push(String(f())) } catch (e) { out.push(e.name) } }
  t(() => { switch (1) { case 0: let x = 1; case 1: return typeof x } })
  t(() => { switch (0) { case 0: let x = 1; case 1: return x } })
  t(() => { switch (1) { case 0: class C {} default: return C } })
  t(() => { const r = []; for (let i = 0; i < 2; i++) switch (i) { case 0: let y = 42; break; case 1: try { r.push(y) } catch (e) { r.push(e.name) } } return r })
  t(() => { switch (1) { case 0: const z = 1; case 1: z = 5 } })
  t(() => { switch (1) { case 0: let x = 3; case 1: return (() => x)() } })
  t(() => { switch (1) { case 0: let x = 3; default: function g() { return x } return g() } })
  t(() => { { try { return f() } catch (e) { return e.name } let a = 1; function f() { function g() { return a } return g() } } })
  const s = 'var q = 1; function h() { return q }'
  for (let i = 0; i < 1; i++) eval(s)
  t(() => typeof q + h())
  t(() => { for (const k of [1]) eval(s.replace(/q/g, 'w')); return typeof w + h() })
  t(() => { for (let k in { a: 1 }) eval('var v = k; function m() { return v }'); return m() })
  print(out.join())
`
  const want = []
  Function('print', scopes)((...args) => want.push(args.join(' ')))
  assert.equal(run(scopes), want.join('\n'))

  // A parenthesized member or super reference is still a reference. A var of
  // the body is apart from a parameter that a parameter expression closes over.
  const groups = `
  const out = []
  const t = f => { try { out.push(JSON.stringify(f())) } catch (e) { out.push(e.name) } }
  t(() => (((x) => x + 1)(2)))
  t(() => ((((2)) + 3) * 4))
  t(() => { let x = 2; return [(((x)) *= 3), x, [[x][0], [1, 2].length]] })
  t(() => { let x; [[x] = [1]] = []; return [[[[x]]], [[,]], [[x].map(v => v * 3)]] })
  t(() => { var a = { b: 8 }, c = 1; (a.b)++; ((a['b']))--; (a.b) /= 2; if (a.b) ++c; if ((a.b)) --c; while ((a.b) > 9) --c; return [a.b, c, (a.b)++ + (a.b)-- / 2] })
  t(() => { var a = { b: 8 }, x = 2, g = 1, c = 0; if (a.b) /=x/g.test('=x') && c++; return c })
  t(() => { var a = { b: 8 }, c = 1; var r = (a.b)
    ++c; return [r, c] })
  t(() => { var o = { v: 4, f(s) { return this.v } }; return [(o.f)\`\`, ((o.f))\`\`, (0, o.f).call({ v: 1 })] })
  class A { f(s) { return this.v } set y(v) { this.z = v * 2 } }
  class B extends A {
    m() { this.v = 3; (super.x) = 1; ((super['x'])) += 2; (super.x)++; (super.y) = 4; return [this.x, this.z, (super.f)(), super.f\`\`, (super.f)\`\`, (1, super.f) === A.prototype.f, typeof (super.q)] }
    n() { return delete (super.x) }
    p() { return new (super.constructor)() instanceof A }
  }
  t(() => new B().m())
  t(() => new B().n())
  t(() => new B().p())
  t(() => (function (a, g = () => a) { var a; var r = a; a = 5; return [r, g(), a] })(1))
  t(() => (function (a, g = () => a, s = v => a = v) { a = 3; var h = () => a; { var a = 4 } s(9); return [g(), h(), a] })(1))
  t(() => (function ({ a }, g = () => a) { for (var a of [3, 4]); return [g(), a] })({ a: 1 }))
  t(() => ((a, b, g = () => a + b) => { var b = 10, a = 20; return [g(), a + b] })(1, 2))
  t(() => (function (a, g = () => a) { a = 3; return [g(), a] })(1))
  t(() => (function (a, g = 2) { var a = a + g; return a })(1))
  print(out.join())
`
  {
    const want = []
    Function('print', groups)((...args) => want.push(args.join(' ')))
    assert.equal(run(groups), want.join('\n'))
  }

  // Nested literals and groups compile in linear time.
  const deep = 100000
  assert.equal(run(`var x = ${'['.repeat(deep) + ']'.repeat(deep)}, y = ${'('.repeat(deep)}1${')'.repeat(deep)}
  var z = ${'({a:'.repeat(5000)}1${'})'.repeat(5000)}
  var n = 0
  while (x.length) { x = x[0]; n++ }
  print(y, z.a.a.a.a.a.a === undefined, n)`), '1 false 99999')

  // Scans cross class bodies with private names. Pattern and rest parameters allow var.
  // Only member names declare private names. A parenthesized member is a target.
  assert.equal(run(`
  const out = []
  const t = s => { try { out.push(String((0, eval)(s))) } catch (e) { out.push(e.name) } }
  t('[function(){class C1{#r(){}}{({t(){}})}}].length')
  t('[class {#r}, {}].length')
  t('({} = class {#r; m() { return this.#r }}).name')
  t('((a = class {#r}) => typeof a)()')
  t('(function (x = class {static #r = 2; static g() { return this.#r }}) { return x.g() })()')
  t('var [b = class {#r}] = []; typeof b')
  t('#x in {}')
  t('[class {m() { return this.#y }}]')
  t('({ #x: 1 })')
  t('(function ({x}) { var x; return x })({x: 3})')
  t('(function ([x], ...y) { var x, y; return x + y.length })([4], 1, 2)')
  t('(({a: [x]}) => { var x = 5; return x })({a: [1]})')
  t('(function ({x}) { eval("var x = 7"); return x })({x: 1})')
  t('(function ({x}) { let x })')
  t('(function (...x) { const x = 1 })')
  t('class C { f = #y in {} }')
  t('class C { f = a?.#y }')
  t('class C { #x\\n in() { return this.#x } }; new C().in()')
  globalThis.o = { a: 1, b: [2] }
  t('(o.a) = 3; ((o.b[0])) += 4; (o["c"]) ??= 5; [o.a, o.b[0], o.c].join()')
  t('(0, o.a) = 1')
  t('(o?.a) = 1')
  t('1 + (o.a) = 1')
  t('if (o.a) ++o.a; o.a')
  print(out.join('\\n'))
`), `1
2

function
2
function
SyntaxError
SyntaxError
SyntaxError
3
6
5
7
SyntaxError
SyntaxError
SyntaxError
SyntaxError
undefined
3,6,5
SyntaxError
SyntaxError
SyntaxError
4`)

  // The host runs the same module graph twice. Both the namespace and the
  // imported binding must follow writes, and each run gets fresh meta objects.
  assert.equal(exec([`
  import bump, { value } from 'counter'
  import * as counter from 'counter'
  print(this === undefined, value, bump(), counter.value, value)
  print(import.meta === import.meta, counter.meta === import.meta, import.meta.before)
  import.meta.before = 1
  try { value = 0 } catch (e) { print(e.name, value) }
  print((await import('counter')).default(), value)
`, 'counter'], `
  export let value = 1
  export const meta = import.meta
  export default function() { return ++value }
`), 'true 1 2 2 2\ntrue false undefined\nTypeError 2\n3 3\n'.repeat(2))

  // Primitives are not callable, even with a callback argument.
  assert.equal(run(`
  for (const f of [0, '', 1n, Symbol(), []]) try { f(() => print('ran')); print('called') } catch (e) { print(e.name) }
`), Array(5).fill('TypeError').join('\n'))

  // Direct eval sees module variables and imports, with TDZ and const checks.
  assert.equal(exec([`
  import bump, { value } from 'counter'
  let a = 1; const c = 2
  const name = f => { try { return f() } catch (e) { return e.name } }
  print(eval('[a, c, value, bump(), value]').join(), name(() => eval('late')), name(() => eval('c = 1')))
  let late = 3
  eval('a = 5')
  print(a, (() => eval('eval("a + late")'))(), typeof Function('return typeof a')())
`, 'counter'], 'export let value = 1; export default () => ++value'), '1,2,1,2,2 ReferenceError TypeError\n5 8 string\n'.repeat(2))

  // A block function creates no outer var when a lexical declaration has its name,
  // even a later one.
  assert.equal(run('{ function x() {} } let x = 1; print(x)'), '1')

  assert.equal(run(`
  function type(source) {
    try { return Function(source)() } catch (e) { return e.name }
  }
  print(type('{ function x() {} } const x = 1; return x'))
  print(type('{ let y; { function x() {} } class x {} } return typeof x'))
  print(type('{ if (0) function x() {} async function x() {} } return x'))
  print(type('{ function x() { return 2 } } var x; return x()'))
  print(type('let f = () => x; { function x() { return 3 } } return f()()'))
  print(type('let d = 4; eval("{ function d() {} }"); return d'))
  print(type('{ function d() { return 5 } eval("{ function d() {} }"); return d() }'))
  print(type('eval("{ function d() { return 6 } } let d"); return d'))
  print(type('let d = 7; eval("{ function d() {} } var d"); return d'))
`), '1\nundefined\nReferenceError\n2\n3\n4\n5\nReferenceError\nSyntaxError')

  assert.equal(run('let g = 1; (0, eval)("{ function g() {} }"); print(g)'), '1')

  // Variables past the register range live in the context.
  assert.equal(run(`print((function() { ${'{ let a = 0; a++ }'.repeat(33000)} return 1 })())`), '1')

  // Parameters stay uninitialized for a direct eval in an earlier default.
  assert.equal(run(`
  const name = f => { try { f(); return 'none' } catch (e) { return e.name } }
  print(name(() => ((b = eval('y'), { y }) => 1)(undefined, {})),
    name(() => (([b = eval('y = 1'), y]) => 1)([])),
    name(() => { eval("{ let c; { eval('var c = 4') } }") }))
`), 'ReferenceError ReferenceError SyntaxError')

  // Nested arrow heads take linear memory, and the table of names can grow.
  assert.equal(run(`
  let f = 'a'
  for (let i = 0; i < 60; i++) f = '(a = ' + (i ? f : 1) + ') => a'
  print(typeof eval(f)()()(), eval('((a = ' + '(b = c => c) => b' + ') => a)()()(7)'))
  let names = 'const a = {};'
  for (let i = 0; i < 40000; i++) names += 'a.p' + i + '=1;'
  print(eval(names + 'Object.keys(a).length'))
`), 'function 7\n40000')

  // Long lists of names, keys and properties use an index with the same rules.
  assert.equal(run(`
  const n = 40000, list = f => Array.from({ length: 12000 }, (_, i) => f(i)).join('')
  const run = source => { try { return (0, eval)(source) } catch (e) { return e.name } }
  print(run('(function(){' + list(i => 'function f' + i + '(){return ' + i + '}') + 'return f11999()})()'))
  print(run('(function(){' + list(i => 'let a' + i + ';') + 'let a7})'), run('(function(){' + list(i => 'var a' + i + ';') + 'let a7})'))
  print(run('(function(){' + list(i => 'let a' + i + '=1;') + '{function a5(){}}return typeof a5})()'))
  const f = () => {}, m = new Map, keys = {}, d = new Date(0)
  for (let i = 0; i < n; i++) f['p' + i] = m['p' + i] = d['p' + i] = keys[n - i] = i
  delete f.p5
  f.p5 = 'new'
  print(f.p39999 + m.p1 + d.p2, Object.keys(f).at(-1), Object.keys(f).length, 'p6' in f, 'p' in f)
  keys.b = keys.a = keys[4294967295] = 0
  print(Object.keys(keys).slice(0, 3).join(), Object.keys(keys).slice(-4).join())
  for (let i = 0; i < n; i++) Symbol.for('s' + i)
  print(Symbol.for('s9') === Symbol.for('s' + 9), Symbol.keyFor(Symbol.for('s39999')), Symbol.keyFor(Symbol('s1')))
  const text = '[' + Array.from({ length: n }, (_, i) => '{"a":' + i + '.0,"a":' + i + '.50}').join() + ']'
  let sources = 0
  JSON.parse(text, function(k, v, c) { if (c.source === (this.a | 0) + '.50') sources++; return v })
  print(sources)
`), `11999
SyntaxError SyntaxError
number
40002 p5 40000 true false
1,2,3 40000,4294967295,a,b
true s39999 undefined
40000`)

  // A new global and a new prototype method are found before the index has them.
  assert.equal(run(`
  (function() { this.added = 5; print(this.added, added) })()
  const base = {}, child = { __proto__: base }
  for (let i = 0; i < 100; i++) base['m' + i] = i
  print(base.m50, child.m50)
  base.later = 6
  print(child.later, child.m99, child.m100)
`), '5 5\n50 50\n6 99 undefined')

  // More constants than a 16-bit index reaches.
  {
    const names = f => Array.from({ length: 100000 }, (_, i) => f(i)).join('')
    const tail = `
    a.p5 += 2; a.p6++; a.g = 'x'; delete a.p7
    const o = { m() { return super.valueOf() === this }, get g() { return 1 }, f: function n() {}, h() {}, __proto__: { i: 2 }, ['c']: 3 }
    let s = 0
    for (let i = 0; i < 3000; i++) { o.n = i; s += o.n + [i, [1]].length + { k: i }.k }
    print(Object.keys(a).length, a.p5, a.p6, a.p99999, 'p7' in a, o.m(), o.g, o.f.name, o.h.name, o.i, o.c, s, /z+/g.flags)`
    const expected = '100000 3 2 1 false true 1 n h 2 3 9003000 g'
    const sets = names(i => `a.p${i}=1;`)
    assert.equal(run(`const a = {}; ${sets}${tail}`), expected)
    assert.equal(run(`const a = {}; (function() { 'use strict'; ${sets}${tail} })()`), expected)
    assert.equal(run(`const a = {${names(i => `p${i}:1,`)}}; ${tail}`), expected)
    assert.equal(run(`const a = {}; let s = 0; for (let i = 0; i < 1e5; i++) a['p' + i] = i; ${names(i => `s+=a.p${i};`)} print(s)`), '4999950000')
  }

  // One function can use more than 65,535 undeclared names and RegExp literals.
  assert.equal(run(`
  const text = f => Array.from({ length: 66000 }, (_, i) => f(i)).join('\\n')
  const names = text(i => i & 1 ? 'n' + i + ' = 1;' : 'n += typeof n' + i + ' === "undefined";')
  const tail = \`
    n66000 = 5; n66000 += 2; n66000++
    const list = [], self = function () { return this === undefined || this === globalThis }
    n66001 = self
    for (let i = 0; i < 2; i++) list.push(/a+/g)
    let hot = 0
    for (let i = 0; i < 2000; i++) { n66002 = i; hot += n66002 }
    const out = [n, n66000, n66001(), list[0] !== list[1], list[1].flags, hot]
    for (const f of [() => n66003, () => { n66004 += 1 }, () => { late }]) try { f() } catch (e) { out.push(e.name) }
    try { n66005; } catch (e) { out.push(e.name) }
    try { late; } catch (e) { out.push(e.name) }
    let late
    return out.join()\`
  const sloppy = 'let n = 0;' + names + 'n66006 = 1; const gone = delete n66006;' + tail + ' + gone + typeof n66006'
  print(new Function(sloppy)())
  for (let i = 0; i < 66010; i++) delete globalThis['n' + i]
  print((0, eval)('(function () {' + sloppy + '})()'))
  for (let i = 0; i < 66010; i++) globalThis['n' + i] = 0
  for (let i = 0; i < 66000; i += 2) delete globalThis['n' + i]
  for (let i = 66003; i < 66010; i++) delete globalThis['n' + i]
  print(new Function('"use strict"; let n = 0;' + names + 'try { n66007 = 1 } catch (e) { n += e.name }' + tail)())
  print(new Function('let s = 0;' + text(i => 's += /^x' + i + '$/.test("x' + i + '");') + 'return s')())
  const scope = { f() { return this === scope } }
  for (let i = 0; i < 66000; i++) scope['n' + i] = 1
  print(new Function('o', 'with (o) {' + text(i => 'n' + i + ' += 1;') + 'return [f(), n65999, delete n0, typeof n0].join() }')(scope), scope.n65999)
  print(new Function('eval("var n3 = 7");' + text(i => 'n' + i + ' = ' + i + ';') + 'n3 += 1; return [n3, eval("n3 + 1"), n65999].join()')())
`), `33000,8,true,true,g,1999000,ReferenceError,ReferenceError,ReferenceError,ReferenceError,ReferenceErrortrueundefined
33000,8,true,true,g,1999000,ReferenceError,ReferenceError,ReferenceError,ReferenceError,ReferenceErrortrueundefined
33000ReferenceError,8,true,true,g,1999000,ReferenceError,ReferenceError,ReferenceError,ReferenceError,ReferenceError
66000
true,2,true,undefined 2
4,5,65999`)

  // Functions with more variables than 16-bit register and slot operands reach.
  assert.equal(run(`
  const list = (n, f) => Array.from({ length: n }, (x, i) => f(i)).join('')
  const n = 70000, lets = list(n, i => 'let a' + i + '=' + i + ';')
  const test = (body, ...args) => { try { print(new Function(body)(...args)) } catch (e) { print(e.name) } }
  test(lets + 'a69999 += a32768; return (() => a69999 + a65535)()')
  test('try { a69999 } catch (e) { var r = e.name }' + lets + 'try { throw a69998 } catch (e) { r += e } finally { r += a69999 } return r')
  test('const r = []; for (let k = 0; k < 2; k++) {' + lets + 'r.push(() => [a69999 + k, a69999++][0]); with ({ k: 5 }) r.push(() => k + a69999) }' +
    'const keep = () => 0; r[0](); return r.map(f => f()).join()')
  test('const r = []; for (let k = 0; k < 2; k++) {' + lets + 'r.push(() => a69999 += k, () => [' + list(n, i => 'a' + i + ',') + '].length) } r[2](); return r.map(f => f()).join()')
  test('function* g() {' + lets + 'a69999 += yield a69999; yield a69999 } const i = g(); return i.next().value + i.next(2).value')
  test(lets + 'eval("a69999 = 1; var b = 2"); return eval("(() => a69999 + a69998 + b)()")')
  test('return new class { x = 4; m() {' + lets + 'return (() => this.x + a69999 + eval("this.x"))() } }().m()')
  test('let d = 0; function f() {' + lets + 'd++; f(); return a69999 } try { f() } catch (e) { return e.name + (d > 2) }')
  test(lets + 'let t = 0; const f = () => a69999 ^= 1; for (let i = 0; i < 1e5; i++) t += f() + a5; return t')
  test('var {' + list(n, i => 'a' + i + ',') + '} = arguments[0]; return a69999 + a0', { a0: 1, a69999: 2 })
  const names = list(n, i => (i ? ',a' : 'a') + i), values = Array.from({ length: n }, (x, i) => i)
  print(new Function(names, 'a69998++; arguments[69999] = 5; return [a69999, arguments[69998], a0, (() => a69997)()].join()')(...values))
  print(new Function(names, '"use strict"; let b = a69999; a69999 = 1; return b + arguments[69999] + arguments.length')(...values))
  print(new Function('[' + names + ']', 'return a69999 + a0')(values))
  // Incoming values wait in the context while defaults, patterns and rest arrays use the registers.
  print(new Function(names, 'z = a69999 + (() => a0)()', 'return [z, a69998, arguments.length].join()')(...values))
  const late = (i, p, body, ...args) => { const v = names.split(','); v[i] = p; const f = new Function(v, body); try { print(f(...args), f.length) } catch (e) { print(e.name) } }
  late(n - 1, '...a69999', 'return [a69999.length, a69999[1], a69998].join()', ...values, 7)
  late(n - 1, '...[a69999, q = () => a2]', 'return a69999 + q()', ...values)
  late(40000, '{ a40000, ...q } = { a40000: 3, k: a5 }', 'return [a40000, q.k, a69999, a39999].join()', ...values.slice(0, 40000))
  late(24576, 'a24576 = a30000', 'return a24576')
  late(32768, 'a32768 = a32767 + a1', '"no simple list"; a69999 = 1; return (() => a32768 + a69999)()', ...values.slice(0, 32768))
`), `168302
ReferenceError6999869999
70000,70006,70000,70005
69999,70000,70001,70000
140000
70001
70007
RangeErrortrue
7000350000
3
5,69999,0,69997
209998
69999
69999,69998,70000
2,7,69998 69999
70001 69999
3,5,,39999 40000
ReferenceError
32769 32768`)

  // More global variables than 16-bit slots reach, and hot code that uses late ones.
  for (const n of [5000, 70000]) assert.equal(run(`
  ${Array.from({ length: n }, (x, i) => ['var', 'let', 'const', 'var'][i % 4] + ' g' + i + '=' + i + ';').join('')}
  function late() { return g${n - 1} }
  function P(x) { this.a = g${n - 1}; this.b = x; this.c = g${n - 2} }
  let count = 0
  function step(n) { let t = 0; for (let i = 0; i < n; i++) { count = count + g${n - 3} | 0; const p = new P(i); t = t + p.a + p.c ^ p.b } return t }
  const other = () => { for (let i = 0; i < 300; i++) step(100); return step(100) }
  print(late(), g0, g${n >> 1}, other(), count, typeof g${n})
  g${n - 1} = 'x'; g${n - 3} = 1
  print(late(), step(3), eval('g${n - 1} + g${n - 3}'), new Function('g${n - 3}++; return g${n - 3} + g1')(), globalThis.g${n - 1}, globalThis.g${n - 3})
  try { g${n - 2} = 1 } catch (e) { print(e.name) }
`), n === 5000 ? `4999 0 2500 1000084 150409700 undefined
x 2 x1 3 x undefined
TypeError` : `69999 0 35000 13999956 2106909700 undefined
x 2 x1 3 x undefined
TypeError`)

  assert.equal(run(String.raw`
  class A { m(i) { return i + 1 } get g() { return this.k } }
  A.prototype.v = 5
  class B extends A { constructor() { super(); this.k = 7 } m(i) { return super.m(i) * 2 } n() { return super.v + super.g } static s() { return super.name } }
  const b = new B(), out = []
  for (let i = 0; i < 300; i++) {
    if (i === 100) A.prototype.m = i => i - 1
    if (i === 150) Object.setPrototypeOf(B.prototype, { m: i => 100, v: 1, get g() { return this.k * 3 } })
    if (i === 200) Object.defineProperty(Object.getPrototypeOf(B.prototype), 'v', { get() { return this.k } })
    if (i === 250) delete Object.getPrototypeOf(B.prototype).m
    try { out.push(b.m(i) + b.n()) } catch (e) { out.push(e.constructor.name) }
  }
  const mk = k => class extends A { m(i) { return super.m(i) + k } }
  let u = 0
  for (let i = 0; i < 50; i++) u += new (mk(i))().m(i)
  const lit = { __proto__: { f() { return 1 }, get h() { return this.z } }, z: 4, f() { return super.f() + 1 }, get h() { return super.h * 2 } }
  let w = 0
  for (let i = 0; i < 40; i++) { if (i === 20) Object.setPrototypeOf(lit, { f() { return 10 }, h: 3 }); w += lit.f() + lit.h }
  print(out.slice(95, 105).join(), out.slice(145, 155).join(), out.slice(195, 205).join(), out.at(-1), u, w, B.s())
`), `204,206,208,210,212,210,212,214,216,218 300,302,304,306,308,222,222,222,222,222 222,222,222,222,222,228,228,228,228,228 TypeError 2400 540 A`)

  assert.equal(run(String.raw`
  const out = []
  class A { constructor(x) { this.x = x; this.t = new.target.name } }
  class B extends A { constructor(x) { super(x); this.y = x } }
  class C extends B { z = 3 }
  class D extends A {}
  class E extends C { constructor() { try { this.q = 1 } catch (e) { out.push(e.constructor.name) } super(4); try { super(5) } catch (e) { out.push(e.constructor.name) } } }
  class F extends A { constructor() { } }
  class G { constructor() { return { g: 1 } } }
  class H extends G { h = 2 }
  class I extends Array { constructor(...a) { super(...a); this.i = 1 } }
  class J extends Error { constructor(m) { super(m); this.j = 1 } }
  class K extends Map { k = 1 }
  class L extends Promise {}
  for (let i = 0; i < 200; i++) { new B(i); new C(i); new D(i) }
  const o = [new B(1), new C(2), new D(3), new E()]
  try { new F() } catch (e) { out.push(e.constructor.name) }
  const h = new H(), ia = new I(1, 2, 3), j = new J('m'), k = new K([[1, 2]]), l = new L(r => r(1))
  print(o.map(v => JSON.stringify(v) + Object.getPrototypeOf(v).constructor.name).join(' '), out.join(), JSON.stringify(h), h instanceof H,
    ia.length, ia.i, ia instanceof I, Array.isArray(ia), j.message, j.j, j instanceof J, k.get(1), k.k, l instanceof L, typeof l.then)
`), `{"x":1,"t":"B","y":1}B {"x":2,"t":"C","y":2,"z":3}C {"x":3,"t":"D"}D {"x":4,"t":"E","y":4,"z":3}E ReferenceError,ReferenceError,ReferenceError {"g":1,"h":2} false 3 1 true true m 1 true 2 1 true function`)

  assert.equal(run(String.raw`
  const out = []
  class A { constructor(k) { if (k === 1) Object.preventExtensions(this); if (k === 2) Object.defineProperty(this, 'y', { value: 0 }); if (k === 3) this.y = 'own' } }
  class B extends A { y = 2; z = 3 }
  for (let i = 0; i < 100; i++) new B(0)
  for (const k of [0, 1, 2, 3]) { try { const o = new B(k); out.push(JSON.stringify(Object.getOwnPropertyDescriptor(o, 'y'))) } catch (e) { out.push(e.constructor.name) } }
  Object.defineProperty(A.prototype, 'z', { set(v) { out.push('setter') }, configurable: true })
  const b = new B(0); out.push(b.z, Object.keys(b).join())
  Object.defineProperty(Object.prototype, 'y', { value: 9, writable: false, configurable: true })
  const c = new B(0); out.push(c.y)
  delete Object.prototype.y
  class C extends B { w = this.y + this.z }
  for (let i = 0; i < 50; i++) new C(0)
  Object.setPrototypeOf(B.prototype, { set w(v) { out.push('w setter') } })
  out.push(JSON.stringify(new C(0)))
  print(out.join(' '))
`), `{"value":2,"writable":true,"enumerable":true,"configurable":true} TypeError TypeError {"value":2,"writable":true,"enumerable":true,"configurable":true} 3 y,z 2 {"y":2,"z":3,"w":5}`)

  // Object.prototype misses must follow additions, deletions and accessors.
  assert.equal(run(`
  const p = Object.prototype, o = { n: 7 }, s = Symbol('key')
  function read(k) { return o[k] }
  for (let i = 0; i < 5000; i++) read('key' + i)
  for (const k of ['key0', 'key1', 'é', '', s]) {
    if (read(k) !== undefined) throw 1
    Object.defineProperty(p, k, { configurable: true, get() { return this.n } })
    if (read(k) !== 7) throw 2
    delete p[k]
    if (read(k) !== undefined) throw 3
  }
  print(read('constructor') === Object, read('toString') === p.toString)
`), 'true true')

  // super.x = v and Reflect.set define on the receiver without walking its prototypes.
  assert.equal(run(`
  const out = []
  const t = f => { try { out.push(f()) } catch (e) { out.push(e.name) } }
  class A extends Array { set w(v) { super.w = v + 1 } m() { super.x = 1; super[2] = 3; super.length = 4; return this.length + ':' + this.x } static s() { super.z = 4; return this.z + ':' + Array.z } }
  const a = new A(); a.w = 5
  t(() => Object.keys(a).join() + ' ' + a.w + ' ' + a.m() + ' ' + A.s())
  const P = { set q(v) { this.seen = v } }
  t(() => { const o = {}; return Reflect.set(Object.setPrototypeOf([], P), 'q', 1, o) + ':' + o.seen })
  t(() => { const r = [], o = {}; return [Reflect.set(r, 'x', 1, o), Reflect.set(r, 0, 2, o), Reflect.set([7], 'length', 0, o), r.length, o.x, o[0], o.length].join() })
  t(() => { const r = Object.setPrototypeOf([], { set q(v) { throw 1 } }); return Reflect.set({}, 'q', 2, r) + ':' + r.q })
  t(() => { const r = []; Object.defineProperty(r, 0, { get() { return 1 }, set(v) { throw 1 }, configurable: true }); return Reflect.set({}, 0, 1, r) })
  t(() => { const r = []; Object.defineProperty(r, 'x', { value: 1, writable: true, enumerable: false }); return Reflect.set({}, 'x', 2, r) + JSON.stringify(Object.getOwnPropertyDescriptor(r, 'x')) })
  t(() => { const r = Object.freeze([1]); return Reflect.set({}, 0, 2, r) + ':' + Reflect.set({}, 1, 2, r) })
  t(() => (function (x) { Reflect.set({}, 0, 9, arguments); return x })(1))
  t(() => Reflect.set({}, 'x', 9, Math.max) + ':' + Math.max.x + ':' + Reflect.set({}, 'length', 9, Math.max))
  t(() => { class T extends Uint8Array { m() { super[0] = 300; super.k = 1; return this[0] + ':' + this.k } } return new T(1).m() })
  t(() => { 'use strict'; class F { m() { super.x = 1 } } F.prototype.m.call(Object.freeze([])) })
  print(out.join('\\n'))
`), `w 6 4:1 4:undefined
true:1
true,true,true,0,1,2,0
true:2
false
true{"value":2,"writable":true,"enumerable":false,"configurable":false}
false:false
9
true:9:false
44:1
TypeError`)

  // Class code keeps its registers after the enclosing function is compiled.
  assert.equal(run(`
  class A { set p(v) { this.w = v } get p() { return typeof this } }
  class B extends A {
    constructor() { (() => super())() }
    set(k) { this.v = 3; super.p = k; return this.v }
    get() { return (() => super.p)() }
  }
  const make = k => typeof new (class { m() { return k } })().m
  let bad = 0
  for (let i = 0; i < 400; i++) {
    const b = new B
    if (b.set(i) !== 3 || b.get() !== 'object' || make(i) !== 'function') bad++
  }
  print(bad)
`), '0')

  // Decorators run after all keys, and the inner name is the replaced class.
  assert.equal(run(`
  const log = [], d = n => (log.push('e' + n), () => { log.push('c' + n) }), key = n => (log.push(n), n)
  let first
  const replace = c => { log.push('class'); first = c; return class {} }
  @replace class A {
    @d(1) [key('a')]() {}
    @d(2) static [key('b')] = log.push('field')
    @d(3) static [key('c')]() {}
    static self() { return A }
  }
  print(log.join(), first.self() === A)
  const twice = (v, c) => ({ get() { return v.get.call(this) * 2 }, set(x) { v.set.call(this, x + 1) }, init: x => x + 10 })
  class B { @twice accessor x = 1; @twice static accessor #y = 2; static y() { B.#y = 3; return B.#y } }
  const b = new B, x = b.x
  b.x = 5
  print(x, b.x, B.y())
  try { class C { @(() => 1) accessor x } } catch (e) { print(e.name) }
  class D { @((v, c) => { c.addInitializer(parseInt) }) m() {} }
  print(typeof new D)
`), 'e1,a,e2,b,e3,c,c3,c1,c2,class,field true\n22 12 8\nTypeError\nobject')

  // A class in the target of a loop has fresh private names in each iteration.
  assert.equal(run(`
  const list = []
  let x
  for ([x = class { #p; static has(o) { return #p in o } }] of [[], []]) list.push(x)
  print(list.map(a => list.map(b => a.has(new b))).join())
`), 'true,false,false,true')

  // Decorator contexts and dead hot functions are collected.
  assert.equal(run(`
  const decorate = () => {}
  for (let i = 0; i < 3e6; i++) { class A { @decorate m() {} } }
  let sum = 0
  const live = [], junk = []
  for (let i = 0; i < 2000; i++) {
    const f = new Function('n', 'let s = ' + i + '; for (let i = 0; i < 400; i++) s += n; return s')
    if (i % 200 === 0) live.push(f)
    for (let j = 0; j < 100; j++) sum += f(j) === i + 400 * j
    for (let j = 0; j < 3000; j++) junk[j & 63] = [j]
  }
  print(sum, live.map(f => f(1)).join())
`), '200000 400,600,800,1000,1200,1400,1600,1800,2000,2200')

  // A rest element in parentheses is only valid before an arrow.
  assert.equal(run(`
  for (const source of ['(a, ...b)', 'x = (a, ...[b])', '(a = (b, ...c)) => 1', '(a, ...b) => 1']) {
    try { print(typeof Function(source)) } catch (e) { print(e.name) }
  }
`), 'SyntaxError\nSyntaxError\nSyntaxError\nfunction')

  // An object and a built-in function are compared without a conversion.
  assert.equal(run(`
  let calls = 0
  const o = { valueOf() { calls++; return 1 } }
  Function.prototype.valueOf = () => 1
  for (let i = 0; i < 3000; i++) if (o == Math.max || Math.max == o || Array == Date || !(o != Array)) throw i
  print(calls, Math.max == Math.max, Array == 1)
`), '0 true true')

  // Private names are checked even where no code is generated.
  assert.equal(run(`
  for (const source of ['f() = this.#a', 'f() += (#a in {})', 'for (f() of this.#a);', '(class { #a; m() { return this.#a } })']) {
    try { print(typeof Function(source)) } catch (e) { print(e.name) }
  }
`), 'SyntaxError\nSyntaxError\nSyntaxError\nfunction')

  // The first use of a prototype can follow a static property.
  assert.equal(run(`
  let bad = 0
  for (let i = 0; i < 3000; i++) {
    function V(x) { this.x = x }
    V.zero = i
    if (i & 1) V.one = 1
    const a = new V(i), b = new V(1)
    if (a.x !== i || !(a instanceof V) || a.constructor !== V || Object.getPrototypeOf(b) !== V.prototype) bad++
    if (Object.getOwnPropertyNames(V).join() !== 'length,name,' + (i & 1 ? 'prototype,zero,one' : 'prototype,zero')) bad++
  }
  print(bad)
`), '0')

  // A long literal in a generator does not grow its frame.
  assert.equal(run(`
  const list = n => Array.from({ length: n }, (_, i) => i % 7 === 3 ? '' : 'f(' + i + ')').join()
  const sizes = []
  for (const n of [30, 31, 32, 33, 300]) {
    const source = '[' + list(n) + ',yield,' + list(n) + ']'
    const a = Function('f', 'return ' + source.replace('yield', '5'))(x => x)
    const g = Function('f', 'return function*() { return ' + source + ' }')(x => x)()
    g.next()
    const b = g.next(5).value
    sizes.push(a.length === b.length && JSON.stringify(a) === JSON.stringify(b) && !(3 in b))
  }
  print(sizes)
`), 'true,true,true,true,true')

  // Many functions waiting for their first call, and many finally targets.
  assert.equal(run(`var a = [${'function(){return 1},'.repeat(320000)}0]; print(a.length, a[319999]() + a[0]())`), '320001 2')
  assert.equal(run(`print(Function('s', '${'try{if(s<0)return 1;s++}finally{s++}'.repeat(40000)}return s')(0))`), '80000')

  // Many numeric cases are searched. The first of equal cases wins, minus
  // zero is zero and other values reach the default without a conversion.
  assert.equal(run(`
  const cases = [-0, 5, -5, 0.5, 1e12, 7, -1e12, 5]
  for (let i = 0; i < 40; i++) cases.push((i * 37 % 100) - 50)
  const f = Function('x', 'switch (x) {' + cases.map((c, i) =>
    (i === 9 ? 'default: return -1;' : '') + 'case ' + (Object.is(c, -0) ? '-0' : c) + ': ' + (i % 6 === 4 ? '' : 'return ' + i + ';')).join('') + '} return -2')
  const slow = x => { let i = cases.indexOf(x); if (i < 0) return -1; if (i % 6 === 4) i++; return i }
  let bad = 0
  const odd = [NaN, 0, -0, 0.25, 1 / 0, -1 / 0, 1e12, -1e12, 5n, '5', null, undefined, true, Symbol(), { valueOf() { bad++; return 5 } }]
  for (let k = 0; k < 300; k++) {
    for (let i = -60; i < 60; i++) if (f(i) !== slow(i)) bad++
    for (const x of odd) if (f(x) !== slow(x)) bad++
  }
  print(bad)
`), '0')
}
