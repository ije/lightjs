// Warm loops over iterators, keys and entries that a later run changes: another next
// method, other results, or keys that come, go, move and hide while a loop runs.
const objects = ['{a: 1, b: 2, c: 3}', '{b: 2, a: 1}', '{a: 1}', '{}', '{a: 1, 5: 2, b: 3, 1: 4}', '[4, , 6]', "'xy'", 'new K(i)', 'new L(i)', '{__proto__: {a: 7, p: 8}, a: 1, b: 2}',
  '{__proto__: null, a: 1, c: 2}', '{a: 1, [S]: 2, get b() { log.push("get b"); return this.a }}', 'hide({a: 1, b: 2, c: 3})', 'wide(3)', 'wide(40)', 'wide(70)', 'Object.create({a: 1})',
  'new Proxy({__proto__: null, a: 1, b: 2}, trap)', '{__proto__: new Proxy({__proto__: null, a: 1, q: 2}, trap), a: 5, b: 6}', '((o) => (delete o.w, o))({a: 1, w: 1, b: 2})', 'Object.freeze({a: 1, b: 2})', 'new Uint8Array(2)', 'Object.assign(() => 1, {a: 1, b: 2})', '{b: 1, get a() { delete this.b; return 1 }}', 'Object.create(TypeError)', 'Object.create(Math)', 'new M(i)', '{b: 1, __proto__: {a: 7, p: 8, __proto__: {z: 1, c: 2}}}', '{__proto__: hide({a: 1, b: 2, p: 3, __proto__: {b: 4, c: 5}}), x: 1}', 'Object.assign(Object.create({b: 1, p: 2}), {a: 1, 7: 2, 3: 4})', '{a: Function.prototype, b: [Function.prototype, Math.max], c: K}', 'null', '7']

export default function (r) {
  const key = () => r.pick(["'a'", "'b'", "'c'", "'p'", "'z'", "'1'", '1', 'k', 'k', "k + 'x'"])
  const change = () => r.any(
    () => `delete o[${key()}]`,
    () => r.pick(["o[S] = i", "delete o[S]"]),
    () => `o[${key()}] = i`,
    () => `o[k] = o[k] + 1`,
    () => `Object.defineProperty(o, ${key()}, {value: i, enumerable: ${r.chance(0.5)}, configurable: true})`,
    () => `Object.defineProperty(o, ${key()}, {get() { return log.length }, enumerable: ${r.chance(0.5)}, configurable: true})`,
    () => `Object.setPrototypeOf(o, ${r.pick(['{p: 1, a: 2}', 'null', 'K.prototype'])})`,
    () => `Object.${r.pick(['freeze', 'seal'])}(o)`,
    () => `Object.prototype.${r.pick(['z', 'a'])} = 1`,
    () => `delete Object.prototype.${r.pick(['z', 'a'])}`)
  const now = () => r.chance(0.5) ? `if (hot && i % ${2 + r.int(5)} === 0) ${change()};` : ''
  const read = () => r.pick(['s += k;', 's += o[k];', 's += k + o[k];', 'n += o[k];', 'o[k] = i; s += o[k];', 's += o[k]; s += o[k];', 's += (k in o) + typeof o[k];', 'n++;', 'const t = o; s += t[k];', 's += q[k] + o[k];', 'let j = k; if (hot) j = "b"; s += o[j];', 'if (o.hasOwnProperty(k)) s += o[k];'])
  const keys = () => r.any(
    () => `for (const k in o) { ${read()} ${now()} ${r.chance(0.3) ? read() : ''} }`,
    () => `for (var k in o) { ${read()} ${now()} if (k === ${key()}) ${r.pick(['break', 'continue'])}; ${read()} }`,
    () => `for (const k in o) { for (const j in o) { if (j === k) s += o[j] + ';'; } ${now()} }`,
    () => `for (const k in o) for (const j in q) { s += o[k] + q[j]; ${now()} }`,
    () => `for (const k of Object.keys(o)) { ${read()} ${now()} }`,
    () => `{ const l = Object.keys(o); for (let j = 0; j < l.length; j++) { const k = l[j]; ${read()} ${now()} } l.push('t'); n += l.length; }`,
    () => `for (const [k, v] of Object.entries(o)) { s += k + v; ${now()} }`,
    () => `for (const v of Object.values(o)) s += v;`,
    () => `n += Object.keys(o).length; s += Object.${r.pick(['keys', 'values', 'entries', 'getOwnPropertyNames'])}(o).join();`,
    () => `s += JSON.stringify(${r.pick(['o', 'o', '[o, Function.prototype]', '{o, f: Function.prototype}'])});`)
  const result = () => r.pick(['{value: j, done: j++ >= m}', '{done: j++ >= m, value: j}', '{value: j++, done: j > m, extra: 1}', 'j++ < m ? {value: j, done: false} : {value: undefined, done: true}',
    'j++ < m ? {value: j} : {done: 1}', '{get value() { log.push("v"); return j }, get done() { log.push("d"); return j++ >= m }}', 'new R(j++, j > m)', '{["x" + j % 5]: 1, value: j, done: j++ >= m}',
    '[Object.assign([], {value: j, done: j++ >= m})][0]', 'Object.assign(() => 0, {value: j, done: j++ >= m})', '{__proto__: {value: 5}, done: j++ >= m ? "y" : ""}'])
  const wrong = () => r.pick(['j', 'null', 'undefined', "'text'", 'fail()', '{get done() { return fail() }}', '{done: false, get value() { return fail() }}', '{done: true, get value() { return fail() }}'])
  const iterator = () => `(m) => ({[Symbol.iterator]() { let j = 0; return {${r.chance(0.2) ? 'get next() { log.push("next"); return () => (' : 'next() { return ('}${r.chance(0.2) ? `j === 3 && hot ? ${wrong()} : ` : ''}${result()})}${
    r.chance(0.4) ? `, return() { log.push('return'); return ${r.pick(['{}', '{}', '1', 'fail()'])} }` : ''}} }})`
  const items = () => r.any(iterator, iterator, iterator, () => 'm => [1, 2, 3, , 5].slice(0, m)', () => 'm => new Set([1, m, 3])', () => 'function* (m) { try { for (let j = 0; j < m; j++) yield j } finally { log.push("end") } }', () => "m => 'abcdef'.slice(m)")
  const step = () => r.any(
    () => `s += v;`, () => `n += v;`, () => `if (v === ${r.int(6)}) ${r.pick(['break', 'continue', 'return s', 'throw v'])};`,
    () => `for (const w of make[(i + 1) % make.length](2)) { n += w; ${r.chance(0.3) ? 'if (w === v) continue outer;' : ''} }`,
    () => `calls.push(() => v);`)
  const loop = () => {
    const head = r.pick(['const v', 'let v', 'var v', 'last.v'])
    const body = `outer: for (${head} of x) { ${head === 'last.v' ? 'const v = last.v; ' : ''}${r.times(1 + r.int(3), step).join(' ')} }`
    return `function f(x, i) { let s = '', n = 0; ${r.chance(0.2) ? `try { ${body} } finally { log.push('finally') }` : body} return s + n }`
  }
  const g = `function g(o, i, q) { let s = '', n = 0; ${r.times(1 + r.int(2), keys).join(' ')} return s + n }`
  // Places of @@iterator, next and return that change between runs
  const place = () => r.pick(['It.prototype', 'Sub.prototype', 'Top.prototype', 'Bottom.prototype', 'G.prototype', 'bare', 'own', 'Object.prototype', 'Set.prototype', 'setIterator', 'anyIterator', 'Object.getPrototypeOf(G)'])
  const name = () => r.pick(['Symbol.iterator', "'next'", "'return'", "'return'"])
  const method = k => k === 'Symbol.iterator' ? r.pick(['function* () { log.push("own"); yield 8; yield 9 }', 'function() { return new Sub(2) }', 'function() { log.push("open"); return own }', 'Set.prototype.keys', '5'])
    : k === "'next'" ? r.pick(['function() { log.push("next"); return {value: 7, done: (this.n = (this.n | 0) + 1) > 3} }', 'function() { return {value: 3, done: (this.n = (this.n | 0) + 1) > 1} }', '() => 1', 'undefined'])
    : r.pick(['function() { log.push("return"); return {} }', '() => { log.push("return"); return 1 }', 'undefined', 'null'])
  const move = () => {
    const k = name(), p = place()
    return r.any(
      () => `${p}[${k}] = ${method(k)};`, () => `${p}[${k}] = ${method(k)};`,
      () => `delete ${p}[${k}];`,
      () => `Object.defineProperty(${p}, ${k}, {get() { log.push('get'); return ${method(k)} }, configurable: true});`,
      () => `${p}.other${r.int(3)} = 1;`,
      () => `Object.setPrototypeOf(${r.pick(['Sub.prototype', 'Bottom.prototype', 'bare', 'own', 'G.prototype'])}, ${r.pick(['It.prototype', 'Top.prototype', 'setIterator', 'anyIterator', 'null'])});`,
      () => `G.prototype = ${r.pick(['{}', '{return() { log.push("return"); return {} }}', 'null'])};`)
  }
  const use = () => r.pick(['for (const v of x) s += v;', 'for (const v of x) { s += v; break }', 'const [a, b] = x; s += a + b;', 'const [a, ...b] = x; s += a + b.length;', 's += [...x];', 's += Array.from(x);', 's += [...function* () { yield* x }()];', 's += new Set(x).size;', 's += Math.max(...x);', 'let j = 0; for (const v of x) { s += v; if (++j > 1) return s }', 'if (x.next) s += JSON.stringify([x.next(), x.return?.(7), x.next()]);', 'if (x.return) s += JSON.stringify([x.return(8), x.next()]) + [...x];'])
  // A return ends a body at a yield, inside or outside of a finally block or a loop over another iterator
  const body = () => r.pick(['for (let j = 0; j < m; j++) yield j', 'yield 1; yield 2; yield 3', 'yield m; return 5', 'try { yield 1; yield 2 } finally { log.push("end") }', 'try { yield 1; yield m } finally { yield 7 }',
    'try { yield 1; yield 2 } finally { return 6 }', 'yield* [m, 1, 2]', 'yield* G2(m)', 'for (const v of G2(m)) yield v', 'yield 1; try { yield 2 } catch { yield 3 }', 'const t = yield 1; log.push(t); yield t'])
  const methods = () => `
{
class It { constructor(m) { this.m = m; this.j = 0 } next() { return {value: this.j, done: this.j++ >= this.m} } }
class Sub extends It {}
class Top { constructor(m) { this.m = m } [Symbol.iterator]() { return new Sub(this.m) } }
class Bottom extends Top { constructor(m) { super(m); this.x = 1 } }
const G2 = function* (m) { try { yield m; yield 4 } finally { log.push('inner') } }, G = function* (m) { ${body()} };
const bare = Object.create(Top.prototype), own = new Bottom(3), set = new Set([1, 2, 3]);
const setIterator = Object.getPrototypeOf(set.values()), anyIterator = Object.getPrototypeOf(setIterator);
const from = [${r.times(2 + r.int(4), () => r.pick(['m => new Top(m)', 'm => new Bottom(m)', 'm => own', 'm => G(m)', 'm => G(m)', 'm => G(m)', 'm => set', 'm => new Map([[m, 1]])', 'm => Object.assign(Object.create(bare), {m})', 'm => new Set([m]).values()', 'm => ({[Symbol.iterator]() { return new It(m) }})', 'm => ({m, [Symbol.iterator]() { let j = 0; return {next: () => ({value: j, done: j++ >= m})} }})', 'm => [m, 2]'])).join(', ')}];
const uses = [${r.times(1 + r.int(3), () => `x => { let s = ''; ${use()} return s }`).join(', ')}];
const go = count => {
for (let i = 0; i < count; i++) for (const h of uses) {
let v;
try { v = h(from[i % from.length](i % 5)) } catch (e) { v = 'thrown ' + (e?.name ?? e) }
if (i > count - 9) put(v, log.splice(0, 20).join());
log.length = 0;
}
};
const put = (function(print) { return (a, b) => print(String(a), b) })(show);
go(${r.pick([20, 300])});
${r.times(2 + r.int(4), () => `${move()}\ngo(${r.pick([9, 9, 60])});`).join('\n')}
}`
  // Loops over plain arrays that the body or a later run changes
  const entry = () => r.pick(['1', '2', '3', '2.5', '-0', '7', '1e10', '2147483647', "'t'", 'undefined', '{x: 4}', 'NaN'])
  const plain = () => r.pick([`[${r.times(r.int(9), () => r.int(9)).join(', ')}]`, `[${r.times(r.int(9), () => r.int(9)).join(', ')}]`, `[${r.times(r.int(6), entry).join(', ')}]`, `[1, 2, , 4${r.pick(['', ', '])}]`,
    'Array.from({length: 30}, (_, j) => j)', 'Array.from({length: 30}, (_, j) => j / 2)', 'Array.from({length: 12}, (_, j) => ({x: j}))', 'new Uint8Array([3, 4, 5])', 'new Float64Array([1.5, 2])', 'new Set([1, 2])', "'text'", 'new Array(3)'])
  const alter = () => r.pick(['if (a.length < 40) a.push(n)', 'a.pop()', 'a.shift()', 'if (a.length < 40) a.unshift(3)', 'a.length = 0', 'a.length = 2', 'delete a[2]', 'delete a[a.length - 1]', 'a[1] = v', 'a[3] = 1.5', "a[2] = 'u'", 'a[a.length + 5] = 1',
    'a[100000] = 1; a.length = 6', 'Object.freeze(a)', 'a = [6, 7]', 'a = b', 'b = a', 'b.push(1); b.length %= 20', 'a.reverse()', 'a.splice(1, 1)', 'Object.defineProperty(a, 2, {get() { return 9 }, configurable: true})', 'Object.setPrototypeOf(a, {__proto__: Array.prototype, 2: 8})',
    'Array.prototype[2] = 5', 'Array.prototype[Symbol.iterator] = function* () { yield 4; yield this.length }', 'steps.next = function() { log.push("next"); return next.call(this) }', 'steps.return = function() { log.push("return"); return {} }'])
  const visit = d => r.any(
    () => 's += v;', () => 's += v;', () => 'n += v;', () => 'n ^= v;', () => 's += v.x;', () => 's += a.length;', () => 't = v;', () => 'n++;',
    () => `if (v === ${r.int(9)}) ${r.pick(['break', 'continue', 'break outer', 'continue outer', 'return s + n', 'throw v', '{ t = v; break }', '{ s++; continue }'])};`,
    () => `if (v ${r.pick(['<', '>', '!=='])} ${r.int(9)}) { ${r.pick(['s += 2', 'n -= v', 't = n', 's = -s'])} }${r.pick(['', ' else n++;'])}`,
    () => `if (hot && i % ${1 + r.int(4)} === 0 && ++c === ${1 + r.int(9)}) { ${alter()} }`,
    () => `if (hot && i % ${1 + r.int(4)} === 0 && ++c === ${1 + r.int(9)}) { ${alter()} }`,
    () => 's += add(v, n);', () => `for (let j = 0; j < ${r.int(4)}; j++) s += v;`, () => 'calls.push(() => v);', () => 'b[n & 7] = v;', () => 'o.x += v;',
    () => d ? each(d - 1) : 's++;', () => d ? each(d - 1) : 's--;')
  const each = d => {
    const [name, list] = d === 2 ? ['outer: ', 'a'] : ['', r.pick(['b', 'b', 'a', 'v', '[1, n, 3]', 'a.slice(1)'])]
    const loop = `${name}for (${r.pick(['const v', 'const v', 'let v'])} of ${list}) { ${r.times(1 + r.int(3), () => visit(d)).join(' ')} }`
    return r.chance(0.15) ? `try { ${loop} } finally { s++ }` : loop
  }
  const arrays = () => `
{
const steps = Object.getPrototypeOf([][Symbol.iterator]()), next = steps.next, values = Array.prototype[Symbol.iterator];
const add = (v, n) => v + n;
let a, b, c;
function h(i, o) { let s = 0, n = 0, t; ${each(2)} ${r.chance(0.3) ? each(2) : ''} return s + n + ';' + t }
const from = [${r.times(1 + r.int(3), () => `() => ${plain()}`).join(', ')}], second = () => ${plain()};
const go = count => {
for (let i = 0; i < count; i++) {
let v, k = 0;
a = from[i % from.length](); b = second(); c = 0;
const o = {x: i};
try { v = h(i, o) } catch (e) { v = 'thrown ' + (e?.name ?? e) }
steps.next = next; delete steps.return; Array.prototype[Symbol.iterator] = values; delete Array.prototype[2];
if (i > count - 9) show(v, o.x, c, a.length, b.length, log.splice(0, 9), calls.map(f => f()));
log.length = 0; calls.length = 0;
}
};
go(${r.pick([20, 300, 2000])});
hot = true;
go(${r.pick([20, 300])});
hot = false;
go(${r.pick([20, 1000])});
}`
  // The same over typed arrays, maps and sets
  const view = () => r.pick([`new ${r.pick(['Uint8Array', 'Int8Array', 'Uint8ClampedArray', 'Int16Array', 'Int32Array', 'Uint32Array', 'Float32Array', 'Float64Array', 'BigInt64Array', 'Float16Array'])}(new ArrayBuffer(${r.pick([16, 32])}, {maxByteLength: 64})${r.pick(['', '', ', 8', ', 0, 1', ', 8, 1'])})`,
    `new ${r.pick(['Uint8Array', 'Int32Array', 'Uint32Array', 'Float64Array'])}([1, 200, -3, 2.5])`, 'new Float32Array([NaN, -0, 1e10])', '[1, 2, 3]', 'new Uint8Array(0)'])
  const reshape = () => r.pick(['a.buffer?.resize?.(8)', 'a.buffer?.resize?.(0)', 'a.buffer?.resize?.(64)', 'a.buffer?.resize?.(32)', 'a.buffer?.transfer?.()', 'a = [6, 7]', 'a = b', 'a = new Uint8Array([5, 6])', 'a[1] = n', 'a.fill?.(1)', 'a.reverse?.()',
    'steps.next = function() { log.push("next"); return next.call(this) }', 'a.constructor.prototype.__proto__[Symbol.iterator] = function* () { yield 4 }', 'Array.prototype[Symbol.iterator] = function* () { yield 4 }'])
  const table = () => r.pick([`new Set([${r.times(r.int(7), entry).join(', ')}])`, `new Set([${r.times(r.int(9), () => r.int(9)).join(', ')}])`, 'new Set(Array.from({length: 40}, (_, j) => j))', `new Map([${r.times(r.int(6), () => `[${entry()}, ${r.int(9)}]`).join(', ')}])`,
    'new Map(Array.from({length: 40}, (_, j) => [j, j / 2]))', 'new Set', 'new Map', '[1, 2]', `new Map(Array.from({length: ${r.pick([3, 40])}}, (_, j) => [j, j * 3])).${r.pick(['keys', 'values', 'entries'])}()`, `new Map(Array.from({length: ${r.pick([3, 40])}}, (_, j) => [j, j * 3])).${r.pick(['keys', 'values', 'entries'])}()`,
    `new Set(Array.from({length: ${r.pick([3, 40])}}, (_, j) => 't' + j % 9)).${r.pick(['keys', 'values', 'entries'])}()`])
  const rekey = () => r.pick(['a.delete?.(v)', 'a.delete?.(v)', 'a.delete?.(v + 1)', 'a.delete?.(v - 1)', 'a.delete?.(0)', 'a.delete?.(v?.[0])', 'a.clear?.()', 'a.clear?.(); a.add?.(1); a.add?.(8)', 'a.delete?.(v); a.add?.(v)', 'if (a.size < 60) a.add?.(n)', 'if (a.size < 60) a.set?.(n, v)',
    'for (let j = 50; j < 90; j++) (a.add ?? a.set)?.call(a, j, j)', 'for (let j = 0; j < 40; j++) a.delete?.(j)', 'a = new Set([5])', 'a = b', 'a = [1]', 'tables.next = function() { log.push("next"); return walk.call(this) }', 'pairs.next = function() { log.push("next"); return pace.call(this) }',
    'Set.prototype[Symbol.iterator] = function* () { yield 4 }', 'Map.prototype[Symbol.iterator] = function* () { yield [4, 5] }', 'tables.return = function() { log.push("return"); return {} }'])
  const tour = (d, change) => {
    const [name, list] = d ? ['outer: ', 'a'] : ['', r.pick(['a', 'b'])]
    const inner = () => r.any(() => 's += v;', () => 's += v;', () => 'n++;', () => 't = v;', () => 's += v?.[1];', () => 'n += v;', () => 's += typeof w;', () => 's += a.size ?? a.length;', () => `if (n === ${r.int(9)}) ${r.pick(['break', 'continue outer', 'return s + n', 'throw v'])};`,
      () => `if (hot && ++c === ${1 + r.int(12)}) { ${change()} }`, () => `if (hot && ++c === ${1 + r.int(12)}) { ${change()} }`, () => d ? tour(d - 1, change) : 's--;')
    return `${name}for (const ${change === rekey && r.chance(0.4) ? '[v, w]' : 'v'} of ${list}) { ${r.times(1 + r.int(3), inner).join(' ')} }`
  }
  const lists = () => {
    const [make, change] = r.pick([[view, reshape], [table, rekey], [table, rekey]])
    return `
{
const steps = Object.getPrototypeOf([][Symbol.iterator]()), next = steps.next, values = Array.prototype[Symbol.iterator];
const base = Object.getPrototypeOf(Uint8Array.prototype), views = base[Symbol.iterator], sets = Set.prototype[Symbol.iterator], maps = Map.prototype[Symbol.iterator];
const tables = Object.getPrototypeOf(new Set().values()), pairs = Object.getPrototypeOf(new Map().values()), walk = tables.next, pace = pairs.next;
let a, b, c;
function h(i) { let s = 0, n = 0, t; ${tour(1, change)} return s + ';' + n + ';' + String(t) }
const from = [${r.times(1 + r.int(2), () => `() => ${make()}`).join(', ')}], second = () => ${make()};
const go = count => {
for (let i = 0; i < count; i++) {
let v;
a = from[i % from.length](); b = second(); c = 0;
try { v = h(i) } catch (e) { v = 'thrown ' + (e?.name ?? String(e)) }
steps.next = next; tables.next = walk; pairs.next = pace; delete tables.return; delete steps.return;
Array.prototype[Symbol.iterator] = values; base[Symbol.iterator] = views; Set.prototype[Symbol.iterator] = sets; Map.prototype[Symbol.iterator] = maps;
if (i > count - 9) show(v, c, a.size, a.length, [...a].length, log.splice(0, 9));
log.length = 0;
}
};
go(${r.pick([20, 300, 1500, 1500])});
hot = true;
go(${r.pick([20, 300])});
hot = false;
go(${r.pick([20, 500])});
}`
  }
  // Short functions with a loop, which run in place of their calls
  const helpers = () => {
    const list = () => r.chance(0.5) ? `[1, i % ${r.pick([5, 9])}, 3, 4]` : r.pick(['[1, 2, 3]', '[4, i % 5, 6, 7]', '[1.5, -0, i]', '[]', "['a', 'b']", '[1, , 3]', '[{x: 1}, {x: 2}]', 'Array.from({length: 12}, (_, j) => j)', '[[1, 2], [3, i]]', 'new Set([1, i % 7])', 'new Uint8Array([1, 2, 300])', "'xyz'", 'new Map([[1, 2]])'])
    const change = () => r.pick(['a.push?.(9)', 'a.length = 1', 'a[1] = {valueOf() { log.push("value"); return 2 }}', 'a[2] = "t"', 'a[0] = 2147483647', 'delete a[1]', 'throw v', 'steps.return = function() { log.push("return"); return {} }; throw 5', 'steps.next = function() { log.push("next"); return next.call(this) }'])
    const step = () => r.any(() => 's += v;', () => 's += v;', () => 's = v;', () => 'o.x += v;', () => 'o.x++;', () => 'p.push(v);', () => 's += twice(v);', () => 's += v[0];', () => 's = s + p.length;', () => 's ^= v;', () => 'touch(a, v);', () => 'touch(a, v);', () => `if (s === ${r.int(6)}) ${r.pick(['break', 'return s', 'continue'])};`)
    const loop = k => `function e${k}(a, o, p) { let s = ${r.pick(['0', '0', '1.5', "''"])}; for (const ${r.chance(0.15) ? '[v, w]' : 'v'} of a) { ${r.times(r.pick([1, 1, 2]), step).join(' ')} } return ${r.pick(['s', 's', 's + o.x', 'a.length'])} }`
    const use = () => r.pick([`n += e${r.int(3)}(a, o, p);`, `n += e${r.int(3)}(a, o, p);`, `t = e${r.int(3)}(b, o, p);`, `if (j & 1) n += e${r.int(3)}(b, o, p);`, `try { t = e${r.int(3)}(a, o, p) } catch (e) { t = 'caught ' + (e?.name ?? String(e)) }`, `n = n + 1 | 0;`])
    // A long loop is compiled on its own and takes the loop of a callee.
    const long = r.chance(0.7)
    return `
{
const steps = Object.getPrototypeOf([][Symbol.iterator]()), next = steps.next;
let c = 0;
const twice = v => v * 2;
const touch = (a, v) => { if (hot && ++c === ${1 + r.int(long ? 9000 : 12)}) { ${change()} } };
${[0, 1, 2].map(loop).join('\n')}
function h(i, a, b) { const o = {x: i}, p = []; let n = 0, t; for (let j = 0; j < ${long ? 3000 : r.pick([3, 10, 40])}; j++) { if (p.length > 50) p.length = 0; ${r.times(r.pick([1, 1, 2, 3]), use).join(' ')} } return [n, String(t), o.x, p.length].join(';') }
const go = count => {
for (let i = 0; i < count; i++) {
let v;
const a = ${list()}, b = ${list()};
c = 0;
try { v = h(i, a, b) } catch (e) { v = 'thrown ' + (e?.name ?? String(e)) }
steps.next = next; delete steps.return;
if (i > count - 9) show(v, c, log.splice(0, 9));
log.length = 0;
}
};
go(${long ? 4 : r.pick([300, 1500])});
hot = true;
go(${long ? 6 : r.pick([20, 300])});
hot = false;
go(${long ? 2 : r.pick([20, 500])});
}`
  }
  // Loops with numbers in most slots, which optimized code keeps in registers
  const sums = () => {
    const step = () => r.pick(['s++;', 's += 2;', 's += i;', 't += 0.5;', 't = s;', 's = t + 1;', 'u = i;', 's += o[k];', 'if (s & 1) t++;', 's |= 1;'])
    const inner = () => `for (const k in o) { ${r.times(1 + r.int(3), step).join(' ')} }`
    return `{
let o;
const sum = n => { let s = 0, t = 1, u = 2; for (let i = 0; i < n; i++) { ${r.times(1 + r.int(2), inner).join(' ')} ${step().replace('o[k]', 'n')} } return [s, t, u]; };
for (o of [{a: 1, b: 2, c: 3}, ${r.pick(objects.slice(0, 7).filter(o => o !== "'xy'"))}]) for (const n of [5, ${r.pick([200, 700])}, 3000]) show(sum(n));
}`
  }
  return `let hot = false, log = [], calls = [];
const S = Symbol('s'), last = {}, q = {x: 1, y: 2};
const fail = () => { throw new RangeError };
const trap = {ownKeys(o) { log.push('keys'); return Reflect.ownKeys(o) }};
const hide = o => Object.defineProperty(o, 'b', {enumerable: false});
const wide = n => { const o = {}; for (let i = 0; i < n; i++) o['f' + i] = i; return o };
class K { #p = 1; constructor(i) { this.a = i; this.b = 2 } m() { return this.#p } }
class L extends K { c = 3 }
class M extends L { d = 4; n() {} }
class R { constructor(value, done) { this.value = value; this.done = done } }
const make = [${r.times(1 + r.int(4), items).join(',\n')}];
const list = [${r.times(1 + r.int(5), () => `i => (${r.pick(objects)})`).join(', ')}];
${loop()}
${g}
const run = count => {
for (let i = 0; i < count; i++) {
let v, w;
try { v = f(make[i % make.length](i % 7), i) } catch (e) { v = 'thrown ' + (e?.name ?? e) }
try { w = g(list[i % list.length](i), i, q) } catch (e) { w = 'thrown ' + (e?.name ?? e) }
if (i > count - 9) show(v, w, log.slice(0, 40), calls.map(f => f()));
log = []; calls = [];
}
delete Object.prototype.z; delete Object.prototype.a;
};
run(${r.pick([20, 300, 1500])});
hot = true;
run(${r.pick([20, 100])});
hot = false;
run(${r.pick([20, 300])});
${r.pick([methods, arrays, arrays, lists, lists, helpers, helpers, sums, sums, () => ''])()}
`
}
