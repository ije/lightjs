// Pools of similar objects that sites share, some of them frozen, sealed or changed
// into dictionaries, with copies that grow again. Names and symbols also change their
// attributes, turn into accessors and back, or go.
const makes = ['{x: i, y: 2}', '{y: 2, x: i}', '{x: i, y: 2, z: 3}', '{a: 1, x: i}', '{x: i, [A]: 5}', '{x: i, get y() { return this.x }}',
  'Object.assign(Object.create(null), {x: i, y: 1})', 'new P(i)', 'new Q(i)', '{...{x: i}, y: 2}', 'JSON.parse(\'{"x":1,"y":2}\')',
  'wide({x: i, y: 1}, 12)', 'wide({x: i, y: 1}, 70)', 'full(i)', 'new Full(i)', '((o) => (delete o.w, o))({x: i, w: 1, y: 2})', 'Object.create({x: i, y: 1})', '{}',
  '{[A]: i, x: i, [B]: 2}', '{x: i, [Symbol.iterator]: 3, y: 1}', '{[Symbol(i % 3)]: 1, x: i}', '{[A]: i, ...{x: i, [B]: 2}}',
  '{__proto__: null, x: i, y: 2}', '((o) => (o.x = i, o.y = 1, o))(Object.create(null))', '{x: i, get y() { return this.x }, set y(v) { this.z = v }, a: 1}',
  '{get [A]() { return this.x }, x: i, y: 1}', '{x: i, get p() { return this }, y: 2}', 'Object.defineProperty({x: i}, "y", {value: 2})',
  'Object.defineProperties({}, {x: {value: i, writable: true}, [A]: {value: 2, enumerable: true}, y: {get() { return 5 }, configurable: true}})',
  'new R(i)', 'made(i)', 'Object.defineProperties({x: i, a: 1}, {y: {value: i, enumerable: true}, z: {get() { return i }, set(v) { this.x = v }}})',
  '((o) => (delete o.y, o))({x: i, y: 1})', '((o) => (delete o.z, delete o.y, o.y = 3, o))({x: i, y: 1, z: 2})']

// More of them than a layout has inline.
const fields = Array.from({ length: 66 }, (_, i) => 'f' + i)

// Hot loops over one to eight layouts whose accessors and attributes differ. Then objects get another
// accessor, lose it, hold data instead, freeze, or a new layout comes to the site.
function accessors(r) {
  const step = r.pick([300, 3000]), size = r.pick([1, 4, 12, 40])
  const get = () => r.pick(['return this.v', 'return this.v + 1', 'return i', 'return this.w | 0', 'if (this.v < 0) return -1; return this.v', 'return hits++ & 1', `if (hits++ === ${step}) throw new RangeError('get'); return 2`, 'return this.v * 1.5', "return 's' + this.w"])
  const set = () => r.pick(['this.v = v', 'this.w = v', 'this.v = v; hits++', 'if (v & 1) return; this.v = v', 'i = v', `if (v === ${step >> 1}) throw new RangeError('set'); this.v = v`, 'this.v = v * 0.5'])
  const pair = () => r.pick([`get x() { ${get()} }, set x(v) { ${set()} }`, `get x() { ${get()} }, set x(v) { ${set()} }`, `get x() { ${get()} }`, `set x(v) { ${set()} }`])
  const hidden = () => r.pick(['', ', writable: true', ', writable: true, configurable: true', ', enumerable: true'])
  // The accessors of a class have no i of their own.
  const shared = () => pair().replace(/},/, '}').replace(/return i\b|\bi = v/g, 'return 5')
  const layout = () => r.any(
    () => `{v: i, w: 1, ${pair()}}`, () => `{w: 2, ${pair()}, v: i}`, () => `{${pair()}, a: 1, v: i, w: 3}`,
    () => `{v: i, x: 1, w: 4}`,
    () => `Object.freeze({v: i, w: 5, ${pair()}})`,
    () => `new K${r.int(4)}(i)`,
    () => `new ${r.pick(['L0', 'L1', 'M', 'M', 'N'])}(i)`,
    () => `new M${r.int(4)}(i)`,
    () => `Object.defineProperty({v: i, w: 6}, 'x', {${pair()}, configurable: true})`)
  const change = () => r.any(
    () => `Object.defineProperty(o, 'x', {${pair()}, configurable: true})`,
    () => `Object.defineProperty(o, 'x', {value: 7${r.pick(['', ', writable: true'])}, configurable: true})`,
    () => 'delete o.x', () => 'delete o.v', () => 'Object.freeze(o)', () => 'o.more = 1',
    () => `Object.setPrototypeOf(o, {${pair()}})`,
    () => `os[j] = ((i) => (${layout()}))(j)`,
    () => `Object.defineProperty(${r.pick(['L0', 'L1', 'M', 'N'])}.prototype, 'x', {${pair()}, configurable: true})`,
    () => `Object.defineProperty(${r.pick(['L0', 'M', 'N'])}.prototype, 'x', {value: 8${r.pick(['', ', writable: true'])}, configurable: true})`,
    () => `delete ${r.pick(['L0', 'M', 'N'])}.prototype.x`, () => `Object.freeze(${r.pick(['L0', 'M', 'N'])}.prototype)`,
    () => `Object.setPrototypeOf(M.prototype, ${r.pick(['L1', 'N'])}.prototype)`,
    () => `Object.defineProperty(${r.pick(['L0', 'L1', 'M0', 'M2', 'M3'])}.prototype, 'x', {${pair()}, configurable: true})`,
    () => `Object.setPrototypeOf(M${2 + r.int(2)}.prototype, {${pair()}})`, () => `delete M${r.int(4)}.prototype.x`,
    () => `M${r.int(4)}.prototype.other = 1`)
  const use = r.pick(['s = s + o.x | 0', 's += o.x', 's = s + (o.x | 0) + (o.v | 0) | 0', 'o.x = j', 'o.x = j; s = s + (o.v | 0) | 0', 'o.x = j; s = s + (o.x | 0) | 0', 'o.x += 1', 't = o.x = j; s += t', 's += o.x; s += o.w', 'if (j & 1) o.x = j; else s = s + (o.x | 0) | 0',
    // Setters that call others, and objects that inherit one or get the property
    'o.x = j; o.x = o.w', 'for (let k = 0; k < 2; k++) o.x = k', 'const n = new N(j); n.x = j; s = s + (n.x | 0) + (n.v | 0) | 0', 'const n = new M(j); n.x = o.x = j; s = s + (n.v | 0) | 0',
    // The literal is compiled before it makes an object.
    `if (j > m - ${r.pick([5, 200])}) { const i = j; const n = ${layout()}; n.k = 1; n.l = 2; os[j % os.length] = n } s = s + (o.x | 0) | 0`])
  return `let hits = 0;
class K0 { constructor(i) { this.v = i; this.w = 1; Object.defineProperty(this, 'x', {${pair()}, configurable: true}) } }
class K1 { constructor(i) { this.w = i; Object.defineProperty(this, 'x', {${pair()}, enumerable: true}); this.v = i } }
class K2 { constructor(i) { this.a = 1; Object.defineProperty(this, 'x', {value: i${hidden()}}); this.v = i } }
class K3 { constructor(i) { this.v = i; Object.defineProperty(this, 'x', {value: 2${hidden()}}); this.w = 3 } }
class L0 { constructor(i) { this.v = i; this.w = 1 } ${shared()} }
class L1 { constructor(i) { this.a = 1; this.v = i; this.w = 1 } ${shared()} }
class M0 { constructor(i) { this.w = 2; this.v = i } ${shared()} }
class M1 extends M0 { constructor(i) { super(i); this.b = 1 } }
class M2 extends L0 { constructor(i) { super(i); this.c = 1; if (i & 1) this.d = 2 } }
class M3 extends M0 { constructor(i) { super(i); this.e = 1 } ${shared()} }
class M extends L0 { constructor(i) { super(i); this.m = i } }
class N { constructor(i) { this.v = i; this.w = 2 } }
const make = [${r.times(r.pick([1, 2, 3, 4, 5, 7, 8]), () => `i => (${layout()})`).join(', ')}];
const os = Array.from({length: ${size}}, (_, i) => make[i % make.length](i));
const loop = ${r.pick(['m => { "use strict"; ', 'm => { '])}let s = 0, t = 0; for (let j = 0; j < m; j++) { const o = os[j % os.length]; ${use}; } return s };
const names = () => show(os.map(o => { const d = Object.getOwnPropertyDescriptor(o, 'x'); return d && [d.get, d.set].map(f => f && [f.name, f.length, Reflect.ownKeys(f)]) }));
// The functions on the stack of an error that an accessor or its caller throws.
const frames = e => String(e.stack).split('\\n').map(l => /(\\w+)$/.exec(l.split(' (')[0].replace(/ \\[as .*/, ''))?.[1]).filter(f => f === 'x' || f === 'loop' || f === 'run');
const run = m => { try { show(loop(m)) } catch (e) { show(e.name, frames(e)) } show(JSON.stringify(os), hits) };
${r.pick(['', 'names();\n'])}run(${step}); run(${step});
${r.times(4, () => `for (let j = ${r.int(3)}; j < os.length; j += ${r.pick([1, 1, 3, 9])}) try { const o = os[j]; ${change()} } catch (e) { show(e.name) }\nrun(${r.pick([1, 30])}); run(${step});`).join('\n')}
names();
`
}

export default function (r) {
  if (r.chance(0.3)) return accessors(r)
  const key = () => r.pick(['.x', '.x', '.y', '.z', '.n', '.a', '[A]', '[B]', '[Symbol.iterator]'])
  const name = (k = key()) => k[0] === '.' ? `'${k.slice(1)}'` : k.slice(1, -1)
  const flags = () => ['writable', 'enumerable', 'configurable'].map(f => r.chance(0.6) ? `, ${f}: ${r.chance(0.8)}` : '').join('')
  const level = () => r.pick(['Object.freeze', 'Object.freeze', 'Object.seal', 'Object.preventExtensions'])
  const change = () => r.any(
    () => `${level()}(o)`, () => `${level()}(o)`,
    () => `delete o${key()}`,
    () => `o${key()} = i`,
    () => `delete o${key()}; delete o${key()}; o${key()} = i`,
    () => `Object.defineProperty(o, ${name()}, {value: i${flags()}})`,
    () => `Object.defineProperty(o, ${name()}, {${r.pick(['get() { return this.x }', 'set(v) { this.n = v }', 'get() { return 4 }, set(v) { s = v }'])}, configurable: true${r.pick(['', ', enumerable: true'])}})`,
    () => { const k = name(); return `Object.defineProperty(o, ${k}, {get() { return 3 }, configurable: true}); Object.defineProperty(o, ${k}, {value: 8, writable: true, enumerable: true})` },
    () => { const k = name(); return `Object.defineProperty(o, ${k}, {writable: false}); Object.defineProperty(o, ${k}, {writable: true, enumerable: true, configurable: true, value: 9})` },
    () => `Object.setPrototypeOf(o, ${r.pick(['{x: 7, q: 8}', 'null', 'Object.freeze({y: 7, n: 8})'])})`)
  const copy = () => r.pick(['{...o}', '{n: 1, ...o}', '{...o, x: 5}', 'Object.assign({}, o)', 'Object.assign({y: 0}, o)', '(({x, ...t}) => t)(o)', 'Object.create(o)'])
  const step = () => r.any(
    () => `s += o${key()};`, () => `s += o${key()} + o${key()};`,
    () => `o${key()} = i; s += o${key()};`,
    () => `o[k] = i; s += o[k];`,
    () => `s += (${name()} in o) + ',' + Object.hasOwn(o, k);`,
    () => `s += Object.is${r.pick(['Frozen', 'Sealed', 'Extensible'])}(o);`,
    () => `{ const c = ${copy()}; c${key()} = 6; c${key()} = 7; s += JSON.stringify(c) + Object.isExtensible(c); }`,
    () => `s += JSON.stringify(o);`,
    () => `s += Reflect.ownKeys(o).map(String);`,
    () => `s += JSON.stringify(Object.getOwnPropertyDescriptor(o, ${name()}));`,
    () => `s += Object.getOwnPropertySymbols(o).map(k => Object.hasOwn(o, k) + k.toString());`,
    () => `s += Object.entries(o) + Object.keys(o).length;`,
    () => `for (const k in o) s += k;`,
    () => `for (const k in o) { s += k + o[k]; if (i % ${2 + r.int(4)} === 0) ${r.pick([`delete o${key()}`, `o${key()} = 1`, `Object.defineProperty(o, ${name()}, {value: 1, enumerable: ${r.chance(0.5)}, configurable: true})`, 'o[i % 7] = 2'])}; }`,
    () => `s += o.propertyIsEnumerable?.(${name()}) + ',' + (${name()} in o) + ',' + o.hasOwnProperty?.(${name()});`,
    () => `{ const d = Object.getOwnPropertyDescriptor(o, ${name()}); if (d) { ${r.pick(['d.enumerable = !d.enumerable', 'd.extra = 1', 'delete d.configurable', 'Object.setPrototypeOf(d, {writable: true, enumerable: true})'])}; Object.defineProperty(o, ${name()}, d); s += Object.keys(d) + JSON.stringify(d); } }`,
    () => `s += JSON.stringify(Object.getOwnPropertyDescriptors(o)).slice(-150);`,
    () => `s += JSON.stringify(${r.pick(['[o, {o}]', '{o, p: o}', 'o, (k, v) => k === "y" ? undefined : v', 'o, ["y", "x"]', 'o, null, 1'])});`,
    () => `{ let left = 1; Object.defineProperty(o, ${name()}, {get() { if (left-- > 0) { ${change().replaceAll('this', 'o')}; } return ${r.pick(['5', '{toJSON: k => k}', '[1]', 'undefined'])} }, enumerable: true, configurable: true}); s += ${r.pick(['JSON.stringify(o)', 'JSON.stringify({...o})', 'JSON.stringify(Object.entries(o))', 'JSON.stringify(Object.assign({}, o))'])}; }`,
    () => `${change()};`)
  const sites = r.times(3, i => `function f${i}(o, k, i) { ${r.chance(0.5) ? "'use strict'; " : ''}let s = ''; ${r.times(1 + r.int(3), step).join(' ')} return s }`)
  const kinds = r.times(1 + r.int(6), () => r.pick(makes))
  // What a function outside the script learned goes when the function dies.
  const dead = r.chance(0.05) ? `new Function('let t = 0; for (let i = 0; i < 9; i++) t += Object.assign({x: 1}, {y: 1, z: 2}).z; return t')();
for (let n = 0, junk = []; n < 20; n++) {
for (let i = 0; i < 3e5; i++) junk[i & 1023] = {i};
for (let i = 0; i < 200; i++) { const f = new Function('o', 'o.a' + i + ' = 1; return Object.assign({q' + n + ': 1}, o)'); for (let j = 0; j < 3; j++) f({b: 1}) }
}
` : ''
  // A site reads each dictionary in runs, which decide whether it caches the next one.
  const runs = r.chance(0.4) ? `{
const pool = Array.from({length: ${2 + r.int(12)}}, (_, i) => ${r.pick(['Object.assign(Object.create(null), {x: i, y: 1, m(v) { return this.x + v }})', '((o) => (delete o.w, o))({x: i, w: 1, m(v) { return v - this.x }})'])});
${r.chance(0.3) ? `pool.splice(1, 0, ${r.pick(makes).replace(/\bi\b/g, '3')});` : ''}
const read = (o, i) => o.x + '|' + o.y + '|' + (o.m ? o.m(i) : 0);
let s = '', at = 0;
for (const n of ${JSON.stringify(r.times(4 + r.int(12), () => r.pick([1, 2, 4, 5, 6, 30, 1500])))}) {
const i = at, o = pool[at++ % pool.length];
try { for (let j = 0; j < n; j++) { const t = read(o, j); if (j > n - 3) s += t } ${change()}; s += read(o, 0) } catch (e) { s += e.name }
${r.chance(0.5) ? 'for (const o of pool) s += read(o, 1);' : ''}
}
show(s);
}
` : ''
  // Many objects with the same accessors and attributes warm a few sites. Then
  // some of them change. The first of them has descriptors from the start.
  const same = r.chance(0.5) ? `{
const os = Array.from({length: 60}, (_, i) => (${r.pick(makes.filter(m => /get|define|new R|made/.test(m)))}));
const get = (o, i) => o${key()} + '|' + o${key()}, set = (o, i) => { o${key()} = i }, more = (o, i) => { ${r.chance(0.5) ? `o${key()} = i` : step()} };
let s = '';
const all = n => { for (let j = 0; j < n; j++) for (let i = ${r.int(3)}; i < 60; i++) { let v; try { v = get(os[i], i); set(os[i], j); more(os[i], j); v += get(os[i], i) } catch (e) { v = e.name } if (j > n - 3) s += v; if (s.length > 2e5) s = s.slice(-1e5) } };
${r.chance(0.2) ? `// Sites know the address of a property, then an accessor. A collection clears them.
os[4] = Object.assign(Object.create(null), {x: 1, y: 2, z: 3});
all(3);
for (let i = 0, junk = []; i < 4e5; i++) junk[i & 1023] = {i};
` : ''}all(${r.pick([3, 40, 200])});
${r.times(3, () => `for (let i = ${r.int(4)}; i < 60; i += ${1 + r.int(5)}) try { const o = os[i]; ${change()} } catch (e) { s += e.name }\nall(${r.pick([1, 3, 60])});`).join('\n')}
show(s.slice(-1e5), s.length);
}
` : ''
  return `${dead}const A = Symbol('a'), B = Symbol('b');
const full = i => ({x: i, ${fields.map(f => `${f}: 1`).join(', ')}, y: 2});
class Full { constructor(x) { this.x = x; ${fields.map(f => `this.${f} = 2;`).join(' ')} } }
const wide = (o, n) => { for (let i = 0; i < n; i++) o['f' + i] = i; return o };
class P { #p = 3; constructor(x) { this.x = x; this.y = 1; ${r.chance(0.6) ? `${level()}(this);` : ''} } get p() { return this.#p++ } }
class R { #q = 1; constructor(x) { this.x = x; Object.defineProperty(this, 'y', {value: x${flags()}}); ${r.chance(0.5) ? 'this.z = 2;' : ''} } get q() { return this.#q++ } n() { return this.x } }
const made = i => { let v = i; return {a: 1, get x() { return v }, set x(n) { v = n }, b: 2, get y() { return this.b }} };
class Q extends P { ${r.chance(0.3) ? 'z = 4;' : ''} constructor(x) { super(x); ${r.chance(0.3) ? 'this.a = 1;' : ''} } }
${sites.join('\n')}
const make = [${kinds.map(k => `i => (${k})`).join(', ')}];
let pool;
const run = (n, change) => {
for (let i = 0; i < n; i++) for (const f of [f0, f1, f2]) { let v;
try { const o = pool ? pool[i % ${r.pick([2, 9, 40])}] ??= make[i % make.length](i) : make[i % make.length](i); if (change && i % 3 === 0) change(o, i); v = f(o, i % 5 ? 'x' : i % 2 ? 'y' : A, i); if (i % 4 === 0) v += f(o, 'x', 9) } catch (e) { v = e.name }
if (i > n - 8) show(v) }
};
run(${r.pick([10, 300, 2000])});
${r.times(3, () => `run(${r.pick([20, 200])}, (o, i) => { ${change()}; ${r.chance(0.4) ? change() + ';' : ''} });`).join('\n')}
run(30);
pool = [];
run(${r.pick([300, 2000])});
${r.times(2, () => `run(20, (o, i) => { ${change()} });\nrun(300);`).join('\n')}
${runs}${same}`
}
