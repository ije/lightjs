// Resizable buffers, views of all types and callbacks that shrink the buffer.
// The bits of a NaN are free, so floats don't share a buffer with other types.
const all = ['Int8', 'Uint8', 'Uint8Clamped', 'Int16', 'Uint16', 'Int32', 'Uint32', 'Float16', 'Float32', 'Float64', 'BigInt64', 'BigUint64']

export default function (r) {
  const views = [], float = r.chance(0.4) && r.pick(['Float16', 'Float32', 'Float64'])
  const types = float ? [float] : all.filter(t => t[0] !== 'F')
  const number = big => big ? r.pick(['1n', '-1n', '2n ** 63n', '-5n', '255n']) : r.pick(['1', '-1', '0.1', '300', '65535.5', '-0', 'NaN', '1e10', 'Infinity', '70000', '"7"'])
  const index = () => r.pick([0, 1, 2, 3, 5, 8, -1, -3, 30, 'undefined'])
  const resize = () => `resize(${r.pick([0, 1, 7, 8, 16, 24, 40, 64])});`
  function view() {
    const type = r.pick(types), name = r.name('v')
    const size = { 8: 1, 16: 2, 32: 4, 64: 8 }[type.match(/\d+/)[0]]
    const v = { name, big: type[0] === 'B' }
    const text = `var ${name} = new ${type}Array(${r.any(() => 'B', () => `B, ${size * r.int(3)}`, () => `B, ${size * r.int(3)}, ${r.int(16 / size + 1)}`, () => String(r.int(9)))});`
    views.push(v)
    return `resize(64);\n${text}`
  }
  const pre = r.times(5, view)
  function use() {
    const v = r.pick(views), w = r.pick(views), x = () => number(v.big), t = v.name
    const effect = () => `{valueOf() { ${resize()} return ${v.big ? '1n' : '1'} }}`
    const at = () => r.chance(0.15) ? `{valueOf() { ${resize()} return ${r.int(4)} }}` : index()
    return r.any(
      () => `[${t}.length, ${t}.byteLength, ${t}.byteOffset, B.byteLength]`,
      () => `${t}[${r.pick([0, 1, 3, 7, 20, '-1', '"-0"', '1.5'])}] = ${r.chance(0.2) ? effect() : x()}`,
      () => `${t}.fill(${r.chance(0.2) ? effect() : x()}, ${at()}, ${at()})`,
      () => `${t}.set(${r.any(() => `[${x()}, ${x()}]`, () => w.name, () => `{length: 2, get 0() { ${resize()} return ${x()} }, 1: ${x()}}`)}, ${r.int(4)})`,
      () => `${t}.subarray(${at()}, ${at()})`, () => `${t}.slice(${at()}, ${at()})`,
      // The result of slice can share the buffer.
      () => `{ const u = ${t}.subarray(); u.constructor = {[Symbol.species]: function () { return new ${t}.constructor(B, ${8 * r.int(5)}) }}; return u.slice(${at()}, ${at()}) }`,
      () => `${t}.copyWithin(${at()}, ${at()}, ${at()})`,
      () => `${t}.with(${index()}, ${x()})`,
      // V8 checks the index of with() before the resize.
      () => `{ try { ${t}.with(${at()}, ${effect()}) } catch {} }`,
      // V8 doesn't find negative numbers in a Float16Array.
      () => float === 'Float16' ? '1' : `[${t}.indexOf(${x()}, ${at()}), ${t}.lastIndexOf(${x()}), ${t}.includes(${r.pick([x(), 'undefined'])}, ${at()})]`,
      () => `${t}.${r.pick(['map', 'filter', 'some', 'find', 'findLastIndex'])}((x, i) => { if (i === ${r.int(3)}) ${resize()} return ${r.pick(['x', 'typeof x === "bigint"', 'x'])} })`,
      () => `${t}.${r.pick(['sort', 'toSorted'])}(${r.pick(['', `(x, y) => { ${r.chance(0.3) ? resize() : ''} return (x !== x) - (y !== y) || (x < y ? 1 : x > y ? -1 : 0) }`])})`,
      () => `${t}.${r.pick(['reverse', 'toReversed', 'join', 'toString'])}()`,
      () => `[...${t}.${r.pick(['keys', 'values', 'entries'])}()]`,
      () => `{ let k = []; for (const x of ${t}) { k.push(x); if (k.length === 2) ${resize()} } return k }`,
      () => `new ${r.pick(all)}Array(${t})`, () => `Object.keys(${t})`, () => `Reflect.set(${t}, ${index()}, ${x()})`,
      () => `store(${t}, ${r.pick(["'zz'", "'01'", "'1'", "'9'", "'-0'", "'1.5'", "'NaN'", "'length'", 'Symbol.iterator'])}, ${x()}, v => ${r.pick(['v', 'v', 'v', '{}', '[]', 'Object.create(v)', 'Object.setPrototypeOf(new v.constructor(2), null)', '1'])})`,
      () => `Object.defineProperty(${t}, ${index()}, {value: ${x()}, ${r.pick(['', 'writable: true, configurable: true, enumerable: true', 'writable: false'])}}) && 1`,
      () => `new ${types[0]}Array(B.slice(${8 * r.int(4)}, ${8 * r.int(9)}))`,
      () => { const y = r.pick(types.filter(y => y !== 'Uint8Clamped')); return `{ const d = new DataView(B, ${r.int(9)}); d.set${y}(${r.int(9)}, ${number(y[0] === 'B')}, ${r.chance(0.5)}); return [d.get${r.pick(types.filter(y => y !== 'Uint8Clamped'))}(${r.int(12)}, ${r.chance(0.5)}), B.byteLength] }` },
      () => `hot(${t})`, () => `hot(${t})`,
      () => `lose(b => new ${r.pick(['DataView', types[0] + 'Array'])}(b, ${r.pick(['8', '8, 1', '0'])}), b => ${r.pick(['b.transfer()', 'b.resize(0)', 'b.resize(4)', 'b.resize(8)', '{ b.resize(4); b.resize(32) }'])})`,
      () => `new ${types[0]}Array(B.${r.pick(['transferToFixedLength', 'transfer'])}.call(B.slice(), ${r.pick(['', '3', '90'])}))`,
      () => float ? '1' : `new Uint8Array(B).toHex()`, () => float ? '1' : `Uint8Array.fromBase64(new Uint8Array(B).toBase64({omitPadding: ${r.chance(0.5)}}))`)
  }
  // Short arrays, their parts and copies, first in the usual way, then after a change that the fast paths have to notice
  function short() {
    const type = r.pick(all), other = r.chance(0.8) ? type : r.pick(all), big = type[0] === 'B', x = () => number(big), items = () => r.times(r.int(9), x).join(', ')
    const at = () => r.pick(['i % 5', 'i & 3', '-(i % 6)', '0', '2', '-0', '1.5', 'undefined', 'n', '"1"', '99'])
    const make = () => r.any(() => `new ${type}Array(${r.pick(['i % 9', 'n', '3', '16', '21', '22', '170', '-0', '"4"', '2.7', '-1'])})`, () => `new ${type}Array([${items()}])`, () => `new ${type}Array(list)`,
      () => `new ${type}Array(new ${type}Array([${items()}]))`, () => `Reflect.construct(${type}Array, [i % 5], Sub)`, () => 'new Sub(i % 6)')
    const part = () => r.any(() => `v.${r.pick(['slice', 'subarray'])}(${r.pick([at(), `${at()}, ${at()}`, `${at()}, ${at()}`, ''])})`, make)
    const change = () => r.any(
      () => `v.constructor = ${r.pick(['Sub', 'undefined', '{[Symbol.species]: Sub}', '5'])}`, () => `${type}Array.prototype.constructor = ${r.pick(['Sub', `${type}Array`])}`,
      () => `Object.setPrototypeOf(v, Sub.prototype)`, () => `Object.defineProperty(${type}Array, Symbol.species, {value: Sub, configurable: true})`,
      () => `Array.prototype[Symbol.iterator] = function* () { yield 4 }`, () => `Object.getPrototypeOf([][Symbol.iterator]()).next = () => ({done: true})`,
      () => `list = ${r.pick(['[1, , 3]', '[1, {valueOf() { log.push("v"); return 1 }}]', '{length: 2, 0: 1}', '[]', '"12"', 'new Set([1, 2])', '[true, null]'])}; if (${big}) list = [1n, 5n]`,
      () => `list[Symbol.iterator] = function* () { yield ${x()}; yield ${x()} }`, () => `v.buffer.transfer()`, () => `n = ${r.pick(['400', '1.5', 'null', '{valueOf() { log.push("n"); return 2 }}'])}`,
      () => `v = new ${type}Array(new ArrayBuffer(64, {maxByteLength: 128}))`, () => `{ const b = new ArrayBuffer(64, {maxByteLength: 128}); v = new ${type}Array(b, 16); b.resize(${r.pick([8, 24, 32])}) }`,
      () => `v = new ${type}Array(new SharedArrayBuffer(32))`)
    return `test(() => { let v = new ${type}Array(10), w = new ${other}Array(12), n = 3, list = [${items()}]; const log = [];
const Sub = class extends ${type}Array { constructor(...a) { log.push('new'); super(...a) } };
const kept = Object.getOwnPropertyDescriptor(Array.prototype, Symbol.iterator), step = Object.getPrototypeOf([][Symbol.iterator]()), next = step.next;
const f = i => { const p = ${part()}; v[i % 11] = ${big ? 'BigInt(i)' : 'i'}; ${r.any(() => `w.set(p, ${at()});`, () => `v.set(${r.pick(['v.subarray(2, 6)', 'v.subarray(0, 3)', 'w', 'p', 'v'])}, ${at()});`, () => 'p[1] = p[0];')} return [p.length, p.byteOffset, p.buffer.byteLength, p[0], p.at(-1), p instanceof Sub, Object.getPrototypeOf(p) === ${type}Array.prototype] };
const run = (from, m) => { let last; for (let i = from; i < from + m; i++) try { last = f(i); if (i % 97 === 0) log.push(last) } catch (e) { if (i % 97 === 0) log.push(e.name) } log.push(last, Array.from(w), v.length, Array.from(v)) };
try { run(0, ${r.pick([20, 700, 3000])}); ${change()}; run(1, ${r.pick([30, 400])}); ${change()}; run(5, 40) }
finally { Object.defineProperty(Array.prototype, Symbol.iterator, kept); step.next = next; delete ${type}Array[Symbol.species]; ${type}Array.prototype.constructor = ${type}Array }
return log.slice(0, 60) });`
  }
  const lines = r.times(35, () => r.any(resize, () => { const u = use(); return `test(() => ${u});` }, () => { const u = use(); return `test(() => ${u});` }, () => { const u = use(); return `test(() => ${u});` }))
  return `const B = new ArrayBuffer(64, {maxByteLength: 64});
const resize = n => B.resize(n);
new Uint8Array(B).set([1, 2, 255, 128, 0, 0, ${float ? '7, 7' : '240, 127'}, 63]);
${pre.join('\n')}
function hot(v) {
let s = '', t = 0;
for (let i = 0; i < 600; i++) { const x = v${r.pick(['[i & 7]', '[i & 7]', '.at(i & 7)', '.at(-1)', '.at((i & 7) - 4)'])}; if (typeof x === 'number') t += x; else s = typeof x; if (i % 250 === 249) B.resize(i === 249 ? ${r.pick([8, 16, 64])} : 64) }
return [t, s];
}
// Warm the getters of a view, then detach or shrink its buffer.
function lose(make, end) {
const b = new ArrayBuffer(16, {maxByteLength: 32}), v = make(b), data = v instanceof DataView, n = 1500, out = [];
// Without bytes, V8 throws for a DataView where Test262 expects 0.
const get = f => { try { return f(v) } catch (e) { return data && e instanceof TypeError ? 0 : e.name } };
const length = v => { let t = 0; for (let i = 0; i < n; i++) t += v.byteLength; return t }, offset = v => { let t = 0; for (let i = 0; i < n; i++) t += v.byteOffset; return t };
const count = v => { let t = 0; for (let i = 0; i < n; i++) t += v.length; return t }, read = v => { let t = 0; for (let i = 0; i < n; i++) t += v.getInt8(0); return t }, write = v => { for (let i = 0; i < n; i++) v.setInt8(0, i); return 1 };
const all = () => { out.push(get(length), get(offset), get(v => v.byteLength), get(v => v.byteOffset)); for (const f of data ? [read, write] : [count]) try { out.push(f(v)) } catch (e) { out.push(e.name) } };
all(); all(); end(b); all(); all();
return out;
}
// Store under any key of a view that can lack a prototype.
function store(view, k, x, make) {
const v = view.slice(0, 4), receiver = make(v), out = [];
Object.setPrototypeOf(v, ${r.pick(['null', 'null', '{__proto__: null}', 'Object.prototype'])});
for (let i = 0; i < ${r.pick([1, 300])}; i++) out[i & 1] = Reflect.set(v, k, x, receiver);
return [out, ...[v, receiver].map(o => [Reflect.ownKeys(Object(o)).map(String), typeof o[k], o[k] === x])];
}
function test(f) { let v; try { v = f() } catch (e) { v = e.name } show(v) }
${lines.join('\n')}
${r.chance(0.6) ? r.times(2, short).join('\n') : ''}
`
}
