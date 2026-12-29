// Dense, sparse and frozen arrays with holes, accessors and odd prototypes.
const values = ['1', '2.5', '-0', '0', 'NaN', 'undefined', 'null', '"s"', '"long".repeat(20)', '7n', 'true', '-1', '1e10', 'O']

function callbacks(r, value) {
  const act = () => r.pick(['', '', 'b.length = 2;', 'if (b.length < 12) b.push(i);', 'delete b[i + 1];', `b[i + 1] = ${value()};`, 'if (i === 2) throw new RangeError();', 'Object.freeze(b);', 'if (i < 1 && deep < 3) { deep++; try { n += use([i, 7]).length } finally { deep-- } }'])
  const result = () => r.pick(['v', 'i', 'v > 2', 'i & 1', '[v]', 'n', 'b.length', 'undefined'])
  const act1 = act()
  const call = r.any(
    ...['map', 'filter', 'some', 'every', 'forEach', 'find', 'findIndex'].map(name => () => `x.${name}(${r.pick(['(v, i, b) => { n++; ', 'function (v, i, b) { n += this === undefined ? 1 : 2; ', "function (v, i, b) { 'use strict'; n += arguments.length; "])}${act1} return ${result()} }${r.pick(['', '', '', ', x'])})`),
    () => `x.reduce((p, v, i, b) => { n++; ${act1} return p + ${result()} }${r.pick(['', ', 0', ", ''"])})`)
  const make = r.pick(['[1, 2, 3, 4, 5]', '[1.5, i, 2]', '[1, , 3, , 5]', "['a', i, null, {}]", '[]', 'Array.from({length: 30}, (_, k) => k * i)', 'Object.assign([1, 2], {k: 3})'])
  const change = r.pick(['x.constructor = {[Symbol.species]: function (n) { this.n = n }}', 'Object.setPrototypeOf(x, {__proto__: Array.prototype, 1: 5})', 'x[3000] = 1', 'x.name = 1', 'x = {length: 2, 0: 4, 1: 5, __proto__: Array.prototype}', 'x = new Proxy(x, {})', 'Object.defineProperty(x, 1, {get() { return n }, configurable: true})', 'x = Object.freeze(x)', 'x.length = 0'])
  return `{
let n = 0, deep = 0;
const use = x => { const t = ${call}; return Array.isArray(t) || typeof t === 'string' ? t : [t] };
for (let i = 0; i < ${r.pick([40, 600, 3000])}; i++) { let x = ${make}, t; if (i % ${r.pick([7, 97, 599])} === 6) { ${change} } try { t = use(x) } catch (e) { t = e.name } if (i % 99 < 2) show(t, x, n) }
}`
}

export default function (r) {
  const value = () => r.pick(values)
  const index = () => r.pick([0, 1, 2, 3, 5, 8, 20, 100, 3000, 40000, -1, -3])
  const at = () => r.pick([0, 1, 2, 3, 5, 8, 20, 100, 3000, 40000])
  const search = () => `show(a.indexOf(${value()}), a.lastIndexOf(${value()}), a.includes(${value()}), a.indexOf(${value()}, ${index()}), a.lastIndexOf(${value()}, ${index()}), a.includes(${value()}, ${index()}));`
  const lines = r.times(30, () => r.any(
    () => `a[${at()}] = ${value()};`,
    () => `a[${at()}] = ${value()};`,
    () => `a.push(${r.times(r.int(4), value).join(', ')});`,
    () => `show(a.pop(), a.shift());`,
    // Fill a sparse array in order.
    () => r.chance(0.3) ? `{
const d = []; d.length = 300000;
${r.any(() => '', () => '', () => 'd.name = 1;', () => `d[${r.pick([30, 280000])}] = ${value()};`, () => `Object.defineProperty(d, 30, {set(x) { show(x) }, configurable: true});`, () => `Object.setPrototypeOf(d, {__proto__: Array.prototype, set 30(x) { show(x) }});`, () => 'Object.defineProperty(d, "length", {writable: false});')}
for (let i = 0; i < ${r.pick([50, 1000, 20000])}; i++) { d[i] = i % 7 ? i : ${value()}; ${r.any(() => '', () => '', () => `if (i === 20) Object.${r.pick(['preventExtensions', 'freeze', 'seal'])}(d);`, () => 'if (i === 20) d.length = 25;')} }
show(d.length, d.slice(0, 40), d[999], d[19999], d[280000]);
}` : ';',
    () => `a.unshift(${value()});`,
    // Loops pack the elements. Then take some away, with and without machine code.
    () => r.chance(0.3) ? `{
const p = [], n = ${r.pick([5, 20, 300, 2000])}, pack = () => { let s = 0; for (let k = 0; k < 2; k++) for (let i = 0; i < p.length; i++) { p[i] = p[i] ${r.pick(['+ 1', '^ i', '* 0.5', '| 0'])}; s += p[i] } return s };
for (let i = 0; i < n; i++) p.push(${r.pick(['i', 'i & 7', 'i * 0.5', 'i % 90 ? i : 0.5'])});
const take = [() => p.pop(), () => p.shift(), () => p.splice(${index()}, ${r.int(4)}), () => p.splice(-2, 1), () => p.splice(${r.int(4)}, ${r.int(3)}, ${value()}), () => p.push(${value()}), () => p.unshift(${r.int(9)}), () => p.push(1, 2)];
for (let i = 0; i < 400; i++) { if (i % ${r.pick([1, 7, 50])} === 0) pack(); const x = take[${r.pick(['0', 'i & 1', '(i * 7 + 3) % 8', 'i % 4', '(i >> 5) & 7'])}](); if (i % 57 === 0) show(x, p.length, p.slice(0, 5), p.slice(-3)) }
${r.pick(['', 'Object.freeze(p); take[0]();', 'Object.seal(p); take[1]();', 'p.length = 3; p[5] = 1;'])} show(p.length, p.slice(0, 20), p.at(-1), 3 in p);
}` : ';',
    // Calls with a new callback each time run a copy of the method. Then the array, its
    // prototype or the species changes, also in the middle of a call.
    () => r.chance(0.3) ? callbacks(r, value) : ';',
    () => `delete a[${at()}];`,
    () => `a.length = ${r.pick([0, 2, 10, 200, 50000])};`,
    () => `show(a.splice(${index()}, ${r.int(5)}, ${value()}).length);`,
    () => `show(a.slice(${index()}, ${index()}).length);`,
    () => `a = a.concat([${r.times(r.int(4), () => r.chance(0.2) ? '' : value()).join(', ')}]);`,
    () => `a.reverse();`,
    () => `a.fill(${value()}, ${index()}, ${r.int(30)});`,
    () => `a.copyWithin(${r.int(9)}, ${r.int(9)}, ${r.int(30)});`,
    () => `if (a.length < 100) a.sort((x, y) => String(x) < String(y) ? -1 : String(x) > String(y) ? 1 : 0);`,
    () => `if (a.length < 300) show(a.map(x => typeof x), a.filter(x => x));`,
    () => `if (a.length < 300) show(a.flat(), Object.keys(a));`,
    () => `show(a.findLast(x => x === ${value()}), a.at(${index()}), a.length);`,
    () => `if (a.length < 100) show(sum(a));`,
    () => `b = a; a = [${r.times(r.int(6), () => r.chance(0.2) ? '' : value()).join(', ')}];`,
    () => `if (b) show(b.length, b.indexOf(${value()}));`,
    () => `Object.defineProperty(a, ${at()}, {get() { return ${value()} }, configurable: true});`,
    () => r.chance(0.3) ? `Object.freeze(a);` : ';',
    () => r.chance(0.3) ? `Object.setPrototypeOf(a, {__proto__: Array.prototype, 4: ${value()}});` : ';',
    search, search, search))
  const type = r.pick(['Int8Array', 'Uint8ClampedArray', 'Uint16Array', 'Int32Array', 'Float32Array', 'Float64Array', 'BigInt64Array'])
  const number = () => type[0] === 'B' ? r.pick(['1n', '-5n', '2n ** 63n']) : r.pick(['1', '-5', '300.5', 'NaN', '1e10', '-0'])
  const typed = r.times(8, () => r.any(
    () => `t[${r.int(12)}] = ${number()};`,
    () => `t.set([${number()}, ${number()}], ${r.int(9)});`,
    () => `t = t.subarray(${r.int(3)});`,
    () => `t = t.${r.pick(['slice', 'toSorted', 'toReversed'])}();`,
    () => `t.fill(${number()}, ${r.int(8)});`,
    () => `t = new ${type}(t.buffer.${r.pick(['transfer', 'slice'])}());`,
    () => `show(ends(t));`,
    () => `t.at = ${r.pick(['Array.prototype.at', '() => 3'])}; show(ends(t));`,
    () => `show(t, t.indexOf(${number()}), t.includes(${number()}));`))
  const guard = text => `try {\n${text}\n} catch (e) { show(e.name) }`
  return `const O = {q: 1};
function sum(a) {
let h = 0;
for (let i = 0; i < 3000; i++) if (typeof a.at(${r.pick(['-1', '-2', 'i & 1', 'i & 7'])}) === 'number') h += a.at(${r.pick(['0', '-1', 'i & 1', '-(i & 1)'])}) === 1 ? 1 : 2;
return h;
}
// The same method on views and arrays, with an index that changes its sign.
function ends(a) {
let h = 0;
for (let i = 0; i < 2000; i++) { const j = ${r.pick(['-1', '-1 - (i & 3)', 'i & 3', '(i & 7) - 4', '(i & 1) - 0.5', 'i % 500 ? 1 : -90', '(i & 3) - 2'])}, x = a.at(j); h = h * 3 + (x === undefined ? 1 : Number(x) | 0) + (a[j] === x ? 1 : 0) | 0; }
return h;
}
let a = [${r.times(r.int(6), () => r.chance(0.2) ? '' : value()).join(', ')}], b;
${lines.map(guard).join('\n')}
show(a.length, a.slice(0, 30), Object.keys(a).length);
let t = new ${type}(10);
${typed.map(guard).join('\n')}
show(t);
`
}
