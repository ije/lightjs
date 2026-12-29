// Property reads and writes through chains of prototypes at hot sites, with changes
// of the objects between the runs.
const keys = ["'m'", "'k'", "'x'", "'y'", "'0'", "'toString'", "'constructor'", 'A', 'A', 'B']

export default function (r) {
  const depth = r.chance(0.2) ? 10 + r.int(14) : 1 + r.int(9)
  const value = () => r.pick(['1', '2.5', '"s"', 'undefined', 'null', '() => 4', '[1]'])
  const object = () => `o[${r.int(depth + 1)}]`
  const key = () => r.pick(keys)
  const make = r.pick(['literal', 'create', 'class'])
  const chain = make === 'class' ?
    `class C0 { constructor() { this.x = 1 } m() { return 'm' + this.x } get k() { return this.x } set k(v) { this.x = v } static s() { return 's' } }
o.push(C0.prototype);
${r.times(depth - 1, i => `class C${i + 1} extends C${i} { ${r.chance(0.2) ? `m() { return super.m() + ${i} }` : ''} ${r.chance(0.2) ? `y = ${i};` : ''} }
o.push(C${i + 1}.prototype);`).join('\n')}
o.push(new C${depth - 1});
show(C${depth - 1}.s());` :
    `o.push({m() { return 'm' + this.x }, get k() { return this.x }, set k(v) { this.y = v }, x: 1});
${r.times(depth, i => make === 'create' ? `o.push(Object.create(o[${i}]));` : `o.push({__proto__: o[${i}]${r.chance(0.4) ? `, ${r.pick(['y', 'z', 'w' + i])}: ${i}` : ''}});`).join('\n')}`
  const change = () => r.any(
    () => `${object()}[${key()}] = ${value()};`,
    () => `${object()}[${key()}] = ${value()};`,
    () => `delete ${object()}[${key()}];`,
    () => `Object.defineProperty(${object()}, ${key()}, {${r.pick(['value: 9', 'get() { return this.y }', 'set(v) { this.y = v }', 'set: undefined', 'value: 8, writable: true'])}, configurable: ${r.chance(0.8)}, enumerable: ${r.chance(0.5)}});`,
    () => `Object.setPrototypeOf(${object()}, ${r.pick(['null', '{m: 5, z: 6}', 'Array.prototype', object()])});`,
    () => `Object.${r.pick(['freeze', 'seal', 'preventExtensions'])}(${object()});`,
    () => `${object()}.w${r.int(5)} = ${value()};`,
    () => `for (let i = 0; i < 40; i++) ${object()}['d' + i] = i;`)
  const body = r.times(2 + r.int(3), () => r.any(
    () => `r += x.${r.pick(['x', 'y', 'k', 'z', 'none'])};`,
    () => `r += typeof x.${r.pick(['m', 'constructor', 'toString'])};`,
    () => `if (typeof x.m === 'function') r += x.m();`,
    () => `x.${r.pick(['x', 'y', 'k'])} = i;`,
    () => `r += ${key()} in x;`,
    () => `r += ${r.pick(["'none'", key()])} in ${r.pick(['o[i % o.length]', 'p.x', 'o[0]'])};`,
    () => `{ const f = {${r.pick(['x: i', 'x: i, z: 2', '__proto__: x, w: i', ''])}}; r += f.${r.pick(['none', 'm', 'y', 'w0'])} === undefined ? 1 : typeof f.x; if (i === ${r.pick([200, 1e9])}) keep = f; }`,
    () => `r += Object.hasOwn(x, ${key()});`,
    () => `r += x.hasOwnProperty(${key()});`,
    () => `r += typeof x[${key()}];`,
    () => `x[${r.pick(['A', 'B'])}] = i;`))
  return `const o = [], A = Symbol('a'), B = Symbol.iterator;
${chain}
let keep;
function hot(x) { let r = ''; const p = {x}; for (let i = 0; i < ${r.pick([5, 300])}; i++) {
r = '';
${body.join('\n')}
} return r }
const last = o[o.length - 1];
const all = () => {
for (const x of [last, last, o[o.length >> 1], last]) { try { show(hot(x)) } catch (e) { show(e.name) } }
const names = [];
for (const k in last) names.push(k);
show(names, Object.keys(o[0]));
};
all();
${r.times(8, () => `try {\n${change()}\n} catch (e) { show(e.name) }\nall();`).join('\n')}
`
}
