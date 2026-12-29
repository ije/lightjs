// Fields, private names, accessors, super, new.target and parents that change.
const values = ['1', '"s"', 'undefined', 'this', 'new.target', '() => this', '[1]', 'count++', 'typeof this']

// A chain of classes that hot loops construct while its parents change.
function chain(r) {
  const n = 3 + r.int(4), step = r.pick([40, 300, 2000])
  const parents = ['A', 'B', 'D', 'E'], names = r.times(n, i => `C${i}`)
  // Often read a captured parameter behind a join and other effects.
  const captured = i => `const g${i} = () => ${r.pick(['a', 'a', 'a++', 'b'])}; keep = g${i}; ${r.pick(['', 'if (hook) hook(a);', 'if (hook) hook(a);', 'if (b === -1) sum = 0;'])} ${r.pick(['', 'sum++;', 'sum++;', 'this.n = sum++;'])} ${r.pick(["if (a < 0) throw new Error('never');", 'if (a < 0) sum += 1000;', 'if (b > 1e6) hook();', 'this.m = a * 2;', 'if (a > 1e6) keep = new Pair(a);'])} `
  const parts = i => (r.chance(0.4) ? captured(i) : '') + r.times(1 + r.int(2), () => r.any(
    () => `this.${r.pick(['x', 'y', `k${i}`])} = ${r.pick(['a', 'b', '1', 'this.x', 'sum'])};`,
    () => `sum += ${i + 1};`,
    () => `if (a === ${step >> 1}) this.q = b;`,
    () => `const f${i} = () => ${r.pick(['this', 'a'])}; keep = f${i};`,
    () => 'if (hook) hook(a);',
    () => "if (a < 0) throw new Error('never');",
    () => `if (a % ${r.pick([5, 64, 700])} === 3) ${rare()};`)).join(' ')
  const rare = () => r.pick(['this.q = new Pair(a, b).p', 'this.q = new Map().size', 'keep = new Array(3)', 'keep = new Error(a)', 'keep = new Pair(a)'])
  const define = (name, i) => `class ${name} extends ${names[i - 1] || r.pick(parents)} {
${r.chance(0.3) ? `f${i} = ${r.pick(['1', 'sum', 'this.x'])};\n` : ''}${r.chance(0.8) ? `constructor(a, b${r.pick(['', ' = 2', ', c = 3'])}) { ${r.chance(0.3) ? r.pick(['if (b) a = a + 1;', 'if (hook) hook(a);', 'sum++;']) : ''} super(${r.pick(['a, b', 'b, a', 'a', '', 'a, b, 1, 2'])}); ${parts(i)} }` : ''}
}`
  const change = () => {
    const part = r.pick(['', '', '', '.prototype'])
    return `Object.setPrototypeOf(${r.pick(names)}${part}, ${r.pick(parents)}${part});`
  }
  const probes = () => r.times(1 + r.int(2), () => `probe(${r.times(2, () => r.pick(['undefined', "'x'", 'null', '-1', '1.5', '{}'])).join(', ')});`).join(' ')
  return `Error.stackTraceLimit = 0;
let sum = 0, hook = null, keep, calls = 0;
class A { constructor(a) { this.a = a } }
class B { constructor(a, b) { this.b = b; sum += 100 } }
class D { constructor() { sum += 1000 } }
class E extends B { e = 1 }
class Pair { constructor(p, q = 7) { this.p = p; this.r = q } }
const guard = (v, i) => { ${r.any(
    () => `if (i % ${r.pick([9, 500, 1e9])} !== 5) return v + 1; throw ${r.pick(["new RangeError('at ' + i)", 'i', 'v', "'at ' + i", '{message: i + v}'])};`,
    () => `if (i % ${r.pick([9, 500, 1e9])} === 5) throw new RangeError('at ' + i); return v | 0;`,
    () => `if (i & 1) return v; if (i % ${r.pick([9, 500, 1e9])} === 5) return new Pair(i).p; return v - 1;`)} };
${names.map(define).join('\n')}
const text = o => Object.keys(o).map(k => k + ':' + (typeof o[k] === 'object' ? 'object' : o[k])).join();
const make = (a, b) => new ${names[n - 1]}(a, b);
const probe = (a, b) => { try { show(text(make(a, b)), sum) } catch (e) { show(e.name, sum) } };
const run = m => { let o, h = 0; for (let i = 0; i < m; i++) { o = ${r.pick([`new ${names[n - 1]}(i, i & 3)`, 'make(i, i & 3)', `i % 3 ? make(i, 1) : new ${r.pick(names)}(i, 2)`])}; h = h * 31 + (o.x | 0) + (o.k${n - 1} | 0) | 0; ${r.pick(['', 'try { h = guard(h, i) } catch (e) { h ^= String(e.message ?? e).length }', 'if (i >= 0) h = guard(h, i * 9);'])} } show(text(o), h, sum, calls) };
const swap = () => { ${change()} };
run(${step}); run(${step});
${probes()}
${r.times(3, () => `${r.any(change, change, () => `hook = a => { if (++calls % ${step} === 0) { ${change()} ${r.chance(0.3) ? 'hook = null;' : ''} } };`, () => 'hook = null;')} run(1); run(${step}); probe(3, 4); ${probes()}`).join('\n')}
${probes()}
swap();
run(${step});
`
}

// Hot loops that assign through inherited setters while the accessors change.
function setters(r) {
  const step = r.pick([300, 2000]), depth = 1 + r.int(4), owner = r.int(depth)
  const name = r.pick(['x', 'x', '#x'])
  const body = () => r.any(
    () => 'this.v = v;',
    () => 'if (v < 0) v = 0; this.v = v;',
    () => 'this.v = v; count++;',
    () => `if (v % ${r.pick([7, 900, 1e9])} === 5) throw new RangeError('no'); this.v = v;`,
    () => 'if (v & 1) return; this.w = v;',
    () => 'this.v = v * 1.5; return 7;',
    () => 'v = this.v + v | 0; this.v = v;',
    () => `this.v = v; if (v === ${step >> 1}) hook?.();`)
  const accessor = `get ${name}() { return this.v } set ${name}(v) { ${body()} }`
  const classes = r.times(depth, i => `class C${i}${i ? ` extends C${i - 1}` : ''} {
${i ? '' : 'v = 1; w = 2; go(i) { o.x = i } '}${i === owner ? accessor : ''}${i > owner && r.chance(0.2) && name === 'x' ? ` set x(v) { ${r.pick(['super.x = v', 'this.w = v', body()])} } get x() { return ${i} }` : ''}
${i === owner && name === '#x' ? 'put(v) { this.#x = v; return this.#x }' : ''} }`)
  const prototype = () => `C${r.int(depth)}.prototype`
  const change = () => r.any(
    () => `Object.defineProperty(${prototype()}, 'x', {set(v) { ${body()} }, get() { return this.w }, configurable: true});`,
    () => `Object.defineProperty(${prototype()}, 'x', {${r.pick(['value: 3, writable: true', 'value: 4', 'get() { return 5 }', 'set: undefined'])}, configurable: true});`,
    () => `delete ${prototype()}.x;`,
    () => `Object.setPrototypeOf(${prototype()}, {set x(v) { this.w = v }});`,
    () => 'Object.setPrototypeOf(o, {set x(v) { this.v = -v }, v: 1, w: 1});',
    () => 'Object.freeze(o);',
    () => `Object.defineProperty(o, 'x', {set(v) { ${body()} }, get() { return this.w }, configurable: true});`,
    () => `Object.defineProperty(q, 'x', {${r.pick(['get() { return 6 }', 'set(v) { this.w = v }', 'value: 2, writable: true'])}, configurable: true});`,
    () => `${r.pick(['q', 'e'])} = {${r.pick(['', 'b: 1, '])}v: 0, w: 0, set x(v) { this.${r.pick(['v', 'w'])} = v }, get x() { return this.w }};`,
    () => "Object.defineProperty(o, 'x', {value: 1, writable: true, configurable: true});",
    () => 'o.extra = 1;',
    () => 'o = make();')
  const store = name === '#x' ? 'o.put(i)' : r.pick(['o.x = i', 'o.x = i', 'o.x += i', 'o.x++', 't = o.x = i', 'p.o.x = i', '(i & 1 ? o : q).x = i', 'o.go?.(i)', 't = ++o.x', 't = o.x += i', 't = (i & 3 ? o : d).x = i', '[d, o, q, e][i & 3].x = i', '[o, d][i & 1].x = i'])
  // The same at the top level, where the statements have values and the variables are properties.
  const loopTop = () => `for (${r.pick(['var j', 'let j', 'j'])} = 0; j < ${step}; j++) { ${r.pick(['o.x = j', 'o.x = j;', 't = o.x = j', 'q.x = o.x = j;', '[o, d][j & 1].x = j', 'o.x += j; q.x = j'])} } show(t, j, o.v, o.w, d.x, q.v);`
  return `let count = 0, hook = null;
${classes.join('\n')}
const make = () => new C${depth - 1};
let o = make();
let q = {v: 0, w: 0, set x(v) { this.v = v }, get x() { return this.v }}, d = {x: 1}, e = {a: 1, x: 1};
var t, j;
const strict = ${r.pick(['m => { "use strict"; ', 'm => { '])}let s = 0, t = 0; const p = {o}; for (let i = 0; i < m; i++) { ${store}; s = s + (o.v | 0) + (t | 0) | 0; } return s };
const run = m => { try { show(strict(m)) } catch (e) { show(e.name) } show(o.v, o.w, q.v, d.x, e.x, count, Object.keys(o)) };
run(${step}); run(${step});
${r.chance(0.5) ? `try { ${loopTop()} } catch (e) { show(e.name) }` : ''}
${r.times(5, () => `${r.any(change, change, () => `hook = () => { hook = null; ${change()} };`)} run(2); run(${step});${r.chance(0.3) ? ` ${loopTop()}` : ''}`).map(s => `try { ${s} } catch (e) { show(e.name) }`).join('\n')}
`
}

// Hot loops that read inherited properties around an operation that runs user code.
// Now and then that code changes what the reads depend on.
function effects(r) {
  const at = r.pick([40, 700]), steps = r.pick([300, 1500, 3000])
  const effect = () => r.pick(['side.s = i;', 'side.s = i;', 'side[key] = i;', 'list.s = i;', 'side.s += 1;', 'this.s = i;', 'side.r;', 'side.m();', 't = value + 1;', 't = -value;', 't = value < 1;',
    'proxy.p = 1;', 't = proxy.p;', "t = 'p' in proxy;", '[1].forEach(fire);', '[side.s] = [1];', '`${value}`;', 'new Side(1);', 'for (const z of iterable) t = z;', 'Reflect.set(side, "s", 1);'])
  const use = () => r.pick(['o.x += i;', 'n = n + (o.x | 0) | 0;', 't = o.x; o.x = t + i;', 'o.x = i;', 'n += o.m() | 0;', 'n += p.o.y | 0;', "n += 'x' in o ? 1 : 9;", "n += 'none' in o ? 1 : 9;", 'n += {a: i}.none === undefined ? 1 : 7;',
    'n += list[i & 1].m() | 0;', 'n += map.size | 0;', 'n += more.size | 0;', 'n += date.getTime() | 0;', 'n += G;', 'n += Math.abs(-3);', 'n += o instanceof C1 ? 1 : 5;', 'n += new C2().m() | 0;', 'n += [4, 5].at(-1) | 0;'])
  const proto = () => r.pick(['C0.prototype', 'C1.prototype', 'C2.prototype', 'C2.prototype', 'o'])
  const change = () => r.any(
    () => `Object.setPrototypeOf(${proto()}, {set x(v) { this.w = v }, m() { return 40 }, none: 1});`,
    () => `Object.setPrototypeOf(${proto()}, ${r.pick(['null', '{get x() { return this.w }, y: 6}'])});`,
    () => `Object.defineProperty(${proto()}, 'x', {${r.pick(['get() { return 60 }', 'get() { return this.w }, set(v) { this.w = v * 2 }', 'value: 61, writable: true', 'value: 62'])}, configurable: true});`,
    () => `delete ${proto()}.${r.pick(['x', 'm', 'y'])};`,
    () => `${proto()}.${r.pick(['m = () => 42', 'none = 1', 'y = 3'])};`,
    () => 'Object.prototype.none = 5;',
    () => 'G = G + 1; o = new C2;',
    () => "Object.defineProperty(Map.prototype, 'size', {get() { return 70 }, configurable: true});",
    () => 'Object.setPrototypeOf(more, {get size() { return 71 }});',
    () => 'Date.prototype.getTime = () => 72; Math.abs = () => 73; Array.prototype.at = () => 74;')
  const body = () => r.times(1 + r.int(2), use).join(' ') + ` ${r.pick(['', '', `if (i % ${r.pick([2, 100])} === 1) `])}{ ${effect()} } ` + r.times(1 + r.int(2), use).join(' ')
  const loop = r.any(
    () => `for (let i = 0; i < m; i++) { ${body()} }`,
    () => `const step = function (o, i) { ${body()} }; for (let i = 0; i < m; i++) step.call(this, o, i);`,
    () => `[1, 2].forEach(() => { for (let i = 0; i < m; i++) { ${body()} } });`)
  return `let hook = null, hits = 0, G = 7, warm = 0;
const fire = () => { if (++hits === ${at} && hook) hook(); return 0 };
class C0 { w = 2; get y() { return 5 } m() { return 1 } }
class C1 extends C0 { set x(v) { this.w = v } get x() { return 1 } }
class C2 extends C1 {}
class Side { constructor() { fire() } }
let o = new C2;
const p = {o}, map = new Map([[1, 1]]), more = new (class extends Map {})([[1, 1]]), date = new Date(5), key = 's';
const list = [o, o], side = {set s(v) { fire() }, get s() { return 1 }, get r() { return fire() }, m() { return fire() }};
Object.defineProperty(list, 's', {set(v) { fire() }});
const value = {valueOf: fire, toString: fire}, iterable = {[Symbol.iterator]() { fire(); return [1][Symbol.iterator]() }};
const proxy = new Proxy({}, {get: fire, set: () => !fire(), has: fire});
const run = function (m) { let n = 0, t = 0; ${loop} return n };
const test = f => { hook = f; hits = 0; try { show(run.call(side, ${steps})) } catch (e) { show(e.name) } show(o.w, G, warm) };
test(${r.pick(['null', '() => { warm++ }'])});
${r.times(3, () => `test(() => { ${change()} });\ntest(null);`).join('\n')}
`
}

export default function (r) {
  if (r.chance(0.25)) return effects(r)
  if (r.chance(0.3)) return setters(r)
  if (r.chance(0.4)) return chain(r)
  const classes = []
  const keys = ['a', 'b', 'c', "['a' + 1]", '[S]', '0', "'x y'"]
  const read = ['a', 'b', 'c', 'a1', '[S]', '[0]', "['x y']"]
  const get = o => { const k = r.pick(read); return k[0] === '[' ? o + k : `${o}.${k}` }
  function define() {
    const parent = r.any(() => '', () => r.pick([...classes, '']), () => r.pick([...classes, 'Base', 'Array', 'Map', 'Error', 'null', 'Object', 'Odd']))
    const own = ['#p', '#q'].filter(() => r.chance(0.6))
    const kinds = own.map(() => r.pick(['field', 'method', 'accessor', 'getter', 'static']))
    const expression = () => r.any(
      () => r.pick(values),
      () => get('this'),
      () => get('super'),
      () => own.length ? `this.${r.pick(own)}` : 'this.a',
      () => own.length ? `${r.pick(own)} in this` : "'a' in this",
      () => own.length ? `other?.${r.pick(own)}` : 'other?.a',
      () => 'super.m?.()',
      () => '(() => super.a)()')
    const code = () => r.times(1 + r.int(3), () => r.any(
      () => `log(${expression()});`,
      () => `log(${expression()});`,
      () => `${get('this')} = ${expression()};`,
      () => `${get('super')} = ${expression()};`,
      () => own.length ? `this.${r.pick(own)} ${r.pick(['=', '??=', '+=', '||='])} ${expression()};` : ';',
      () => own.length ? `this.${r.pick(own)}++;` : ';',
      () => own.length ? `[this.${r.pick(own)}, this.a] = [1, 2];` : ';',
      () => own.length ? `({a: this.${r.pick(own)}} = this);` : ';')).join(' ')
    const privates = own.map((p, i) => ({
      field: `${p} = ${expression()};`,
      method: `${p}() { ${code()} }`,
      accessor: `get ${p}() { log('get'); return this.a } set ${p}(v) { log('set'); this.b = v }`,
      getter: `get ${p}() { return 5 }`,
      static: `static ${p} = ${expression()};`
    })[kinds[i]])
    const members = r.times(2 + r.int(5), () => {
      const key = r.pick(keys), s = r.chance(0.25) ? 'static ' : ''
      return r.any(
        () => `${s}${key} = ${expression()};`,
        () => `${s}${key} = ${expression()};`,
        () => `${s}${key};`,
        () => `${s}${key}() { ${code()} }`,
        () => `${s}get ${key}() { ${code()} return ${expression()} }`,
        () => `${s}set ${key}(v) { ${code()} }`,
        () => `${s}*${key}() { yield ${expression()} }`,
        () => `static { ${code()} }`,
        () => `m(other) { ${code()} return ${expression()} }`,
        () => `static m(other) { ${code()} return ${expression()} }`)
    })
    const constructor = r.chance(0.5) ? `constructor(other) { ${parent ? r.pick(['super();', 'super(other);', 'const f = () => super(); f();', 'if (count++ % 3) super(); else return {a: 3};', 'log(1); super(); ']) : ''} ${code()} }` : ''
    const name = r.name('C')
    const body = [...privates, constructor, ...members]
    for (let i = body.length; i > 1;) { const j = r.int(i--); [body[i], body[j]] = [body[j], body[i]] }
    classes.push(name)
    return `var ${name}; tryIt(() => { ${name} = class ${r.pick([name, '', 'K'])} ${parent && 'extends ' + parent} {\n${body.filter(Boolean).join('\n')}\n} });`
  }
  // A built-in constructor takes its prototype and the methods that fill it from new.target.
  const native = () => {
    const target = r.any(() => r.pick([...classes, 'Base', 'Array', 'Map']), () => `${r.pick(classes)}.bind(null)`, () => `new Proxy(${r.pick([...classes, 'Map'])}, traps)`,
      () => `Object.assign(function () {}, {prototype: ${r.pick(['1', 'Set.prototype', '{set: Map.prototype.set}', '{add(v) { log(v) }}', '{get set() { log("set") }, get add() { log("add"); return Set.prototype.add }}'])}})`)
    const [name, list] = r.pick([['Map', '[[1, 2], [3, 4]]'], ['Map', '[]'], ['Map', ''], ['Set', '[1, 2]'], ['Set', '[]'], ['WeakMap', '[]'], ['WeakSet', '[]'], ['Array', '3'], ['Array', '1, 2'], ['Promise', '() => log("run")'],
      ['Promise', '1'], ['Error', 'text'], ['TypeError', 'text'], ['AggregateError', '[1], text'], ['RegExp', '"a", "g"'], ['Date', '5'], ['Uint8Array', '3'], ['Float64Array', '[1, 2]'], ['ArrayBuffer', '8'], ['Boolean', '1'], ['Number', 'text'], ['String', 'text']])
    return `tryIt(() => { const target = ${target}; let o; for (let i = 0; i < ${r.pick([1, 200])}; i++) o = Reflect.construct(${name}, [${list}], target); return [${[...classes, 'Base', 'Map', 'Set', 'Array', name].map(c => `Object.getPrototypeOf(o) === ${c}?.prototype`).join(', ')}, Object.prototype.toString.call(o)].join() });`
  }
  // The order in which constructors read the prototype of new.target and their arguments
  const order = () => {
    const [name, list] = r.pick([['Object', ''], ['Array', '-1'], ['Array', '2'], ['Map', '1'], ['Map', '[]'], ['Set', '[1]'], ['Error', 'text'], ['Promise', '1'], ['Promise', '() => log("run")'], ['Date', 'text'], ['RegExp', '"("'],
      ['String', 'text'], ['String', 'S'], ['Number', 'text'], ['Function', '"("'], ['ArrayBuffer', '-1'], ['DataView', '1'], ['WeakRef', '1'], ['Base', '1'], ['Uint8Array', '-1']])
    const step = () => r.pick(['', '', 'log("before");', 'target.prototype;', 'proto = Set.prototype;'])
    const wrap = c => r.any(() => c, () => `class extends ${c} {}`, () => `class extends ${c} { constructor(...a) { ${step()} super(...a); log("after") } }`,
      () => `class extends ${c} { constructor(...a) { super(...(log("list"), a)) } }`, () => `${c}.bind(null)`, () => `new Proxy(${c}, ${r.pick(['{}', 'traps'])})`)
    const made = `(${wrap(`(${wrap(name)})`)})`
    return `tryIt(() => { let proto = {q: 1}, o; logged = 0; const target = new Proxy(function () {}, {get(t, k) { log(String(k)); return k === 'prototype' ? proto : t[k] }}), C = ${made};
for (let i = 0; i < ${r.pick([1, 60])}; i++) { try { new C(${list}) } catch {} try { o = Reflect.construct(C, [${list}], target); log(Object.getPrototypeOf(o) === proto) } catch (e) { log(e instanceof Error ? e.constructor.name : 'thrown') } } });`
  }
  const change = () => r.any(
    () => `tryIt(() => Object.setPrototypeOf(${r.pick(classes)}, ${r.pick([...classes, 'Base', 'Odd'])}));`,
    () => `tryIt(() => { ${r.pick(classes)}.prototype.${r.pick(['a', 'm'])} = ${r.pick(['1', 'function() { return 6 }'])} });`,
    () => `tryIt(() => Object.defineProperty(${r.pick(classes)}.prototype, 'b', {get() { return 'B' }, configurable: true}));`,
    () => `tryIt(() => Object.freeze(${r.pick(classes)}.prototype));`,
    () => `tryIt(() => Reflect.construct(${r.pick(classes)}, [], ${r.pick([...classes, 'Array'])}));`,
    () => native(),
    () => native(),
    order,
    order,
    () => `tryIt(() => ${r.pick(classes)}());`,
    () => `tryIt(() => ${r.pick(classes)}.prototype.m.call(${r.pick(['1', 'null', '{}', `new ${r.pick(classes)}`])}));`)
  const definitions = r.times(4, define)
  return `Error.stackTraceLimit = 0;
let count = 0, logged = 0;
const S = Symbol('s');
const kind = v => v === null || typeof v !== 'object' && typeof v !== 'function' ? v : typeof v === 'function' ? 'function' : Array.isArray(v) ? 'array' : 'object:' + Reflect.ownKeys(v).filter(k => k !== 'stack').map(String);
const log = v => { if (logged++ < 400) show(kind(v)) };
const tryIt = f => { try { const v = f(); log(v); return v } catch (e) { log(e instanceof Error ? e.constructor.name : 'thrown') } };
function Base(a) { this.a = a; this.t = new.target === Base }
Base.prototype.m = function () { return 'base' };
const text = {toString() { log('text'); return '7' }};
const traps = {get(t, k, r) { log(String(k)); return Reflect.get(t, k, r) }};
function Odd() { return count++ & 1 ? {odd: 1} : undefined }
${definitions.join('\n')}
for (let round = 0; round < 3; round++) {
for (const C of [${classes.join(', ')}]) {
let last;
for (let i = 0; i < 150; i++) {
if (i === 2) logged += 1e6;
if (i === 149) logged -= 1e6;
let o;
try { o = new C(last); o.m(last); last = o } catch (e) { log(e instanceof Error ? e.constructor.name : 'thrown') }
if (o) { log(o); tryIt(() => o.a); tryIt(() => o.b = i); tryIt(() => C.m(o)) }
}
}
${r.times(3, change).join('\n')}
}
`
}
