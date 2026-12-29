// Ordinary objects with indexes: dense, sparse and mixed with names, with attributes,
// prototypes that have indexes, and sites that see several kinds of objects.
const objects = ['{}', '{}', '{a: 1}', '[]', '[1, 2, 3]', '{1: 1, 2: 2, name: "n"}', 'Object.create(null)', 'Object.create(proto)', 'new C', 'new Float64Array(20)',
  'Object.freeze({1: 1, 2: {}})', 'Object.preventExtensions({4: 4, 5: 5})', 'fill(100, 1)', 'fill(-99, 3)', 'fill(20, 1000)', '{n: 0, 1000000000: 1}', '{4294967294: 1, 4294967295: 2, "01": 3, [S]: 4}',
  'names({})', 'names({a: 1})', 'names(new C)', 'moved(300, 20)', 'moved(-300, 9)', '{a: 1, b: 2, 5: 5}', 'Object.create({2: "p2", 60: 1, a: 3})', 'Object.create(names({}))',
  'JSON.parse(\'{"2":1,"b":2,"0":3,"01":4}\')', 'Object.fromEntries([[9, 1], ["x", 2], [3, 3]])', '(function () { return arguments })(1, 2, 3)']
const indexes = ['i', 'i & 7', 'i % 10', 'i & 63', '(i * 7) % 50', 'i >> 3', '5', '"5"', 'String(i & 15)', 'i % 40 ? i & 15 : "k"', 'i * 3', 'i + 0.5', 'i % 100 ? i & 31 : 1e6', 'i % 200 ? i & 31 : -1',
  '4294967294', '"4294967295"', '"01"', '-0', 'S']

export default function (r) {
  const key = () => r.pick(indexes)
  const value = () => r.pick(['i', 'i * 0.5', '"s" + i', '{i}', '[i]', 'undefined', 'null', 'i & 1 ? i : "x"'])
  const object = () => `o[${r.int(5)}]`
  // V8 takes a sealed array with holes for a frozen one, and seals the names of a typed
  // array before it throws. A long array takes all time.
  const plain = f => { const x = object(); return `if (!Array.isArray(${x}) && !ArrayBuffer.isView(${x})) ${f(x)};` }
  const short = f => { const x = object(); return `if (!(${x}.length > 5000)) ${f(x)};` }
  const change = () => r.any(
    () => `for (let i = 0; i < ${r.int(70)}; i++) ${object()}[i * ${1 + r.int(4)}] = i;`,
    () => `for (let i = ${r.int(300)}; i >= 0; i--) ${object()}[i] = i;`,
    () => `for (let i = 0; i < ${r.int(70)}; i++) delete ${object()}[i];`,
    () => `Object.defineProperty(${object()}, ${key()}, {${r.pick(['value: 9', 'get() { return 7 }', 'set(v) { show(typeof v) }', 'value: 8, writable: true'])}, configurable: ${r.chance(0.8)}, enumerable: ${r.chance(0.5)}});`,
    () => plain(x => `Object.${r.pick(['freeze', 'seal', 'preventExtensions'])}(${x})`),
    () => `Object.setPrototypeOf(${object()}, ${r.pick(['null', 'proto', 'Object.prototype', 'fill(9, 2)'])});`,
    () => `${object()} = {...${object()}, [${key()}]: ${value()}};`,
    () => `${object()} = Object.assign({}, ${object()});`,
    () => short(x => `${object()} = JSON.parse(JSON.stringify(${x}))`),
    () => `Reflect.set(${object()}, ${key()}, ${value()}, ${object()});`,
    () => `new Proxy(${object()}, {})[${key()}] = ${value()};`,
    () => short(x => `Array.prototype.${r.pick(['push', 'unshift', 'fill', 'indexOf'])}.call(${x}, i)`),
    () => short(x => `Array.prototype.${r.pick(['pop', 'shift', 'reverse', 'sort'])}.call(${x})`))
  const names = r.times(2 + r.int(3), () => r.name('f'))
  const hot = names.map(name => `function ${name}(x, y, i) {${r.pick([' "use strict";', ''])} let z = 0;
for (let j = 0; j < ${1 + r.int(12)}; j++, i++) {
${r.times(1 + r.int(4), n => r.any(
    () => `x[${key()}] = ${value()};`,
    () => `{ const v = x[${key()}]; z = typeof v === 'number' ? z + v : z + 1 }`,
    () => `if (${key()} in x) z++;`,
    () => `delete x[${key()}];`,
    () => `x[${key()}]++;`,
    () => `y[${key()}] = x[${key()}];`,
    () => `x.name = i; z += x.name | 0;`,
    () => `if (x[${key()}] === undefined) z += 3;`,
    () => `x[i] = i; delete x[i - ${1 + r.int(20)}];`,
    () => `x[-i + 5000] = i; delete x[-i + 5000 + ${1 + r.int(20)}];`,
    () => `x[${key()}] = (x[${key()}] ${r.pick(['|', '||'])} 0) + 1;`,
    () => `x.${r.pick(['a', 'b', 'head'])} = i; z += x.a | 0;`,
    () => `if (j === 0) { const c = {...x}, {a, ...rest} = c; z += Object.keys(rest).length + (c[${key()}] === x[${key()}] ? 1 : 0); }`,
    () => `if (j === 0) { const c = Object.assign({a: 1, ...x}, ${r.pick(["{'0': i, q: 2}", "JSON.parse('{\"1\":4,\"q\":5}')", '{[S]: i}'])}); c[0] = 6; ${r.pick(['delete c.a', 'delete c[S]', 'delete c.q', 'delete c[0]'])}; z += Reflect.ownKeys(c).length + JSON.stringify(c).length; }`,
    () => `if (j === 0) { const c = {a: 1, b: 2, c: 3}; ${r.pick(['', 'c[7] = 7; c[2] = 2;'])} let t = '', n = 0;
for (const k in c) { t += k + c[k]; if (n++ === ${r.int(3)}) { ${r.pick(['c[1] = i', 'delete c[7]', 'delete c.b; c[0] = 1', 'c[1] = 1; delete c[1]', 'c.d = 4; c[9] = 9', 'c[1e9] = 1', 'Object.freeze(c)'])} } }
z += t.length; if (i % 40 === 0) show(t, Object.keys(c), Object.entries(c), Object.values(c), JSON.stringify(c)); }`,
    () => `if (j === 0) { const l = Object.keys(x); z += l.length + (l[0] === '0' ? 1 : 0) + Object.values(x).length + Object.entries(x).length; }`,
    () => `x[S] = i; ${r.pick(['delete x[S]', 'delete x.a', 'delete x.name', 'z += x[S]'])};`,
    () => `if (j === 0) for (const k in x) z += x[k] === undefined ? 2 : 1;`,
    () => { const k = key(); return `const t${n} = {a: i, b: 2}; t${n}[${k}] = ${value()}; t${n}[${key()}] = 1;
if (i % ${r.pick([7, 50])} === 6) { ${r.any(
      () => `Object.${r.pick(['freeze', 'seal', 'preventExtensions'])}(t${n});`,
      () => `Object.defineProperty(t${n}, ${k}, {${r.pick(['writable: false', 'enumerable: false', 'configurable: false', 'get() { return 5 }'])}});`,
      () => `Object.setPrototypeOf(t${n}, proto);`,
      () => `delete t${n}[${k}];`,
      () => `delete t${n}.a;`)} }
try { t${n}[${k}] = i; t${n}[${key()}] = 2; t${n}.a = 3; } catch { z += 9 }
z += JSON.stringify([t${n}, t${n}[${k}] === i, t${n}.a, ${k} in t${n}, Object.isFrozen(t${n}), Object.isSealed(t${n})]).length;` },
    () => `const t${n} = {}; t${n}[${key()}] = ${value()}; z += Object.keys(t${n}).length;`)).join('\n')}
} return z }`)
  return `const S = Symbol('s');
const proto = Object.create(null, {3: {get() { return 'g3' }, set(v) { show('set', typeof v) }, configurable: true},
4: {value: 'ro', configurable: true}, 7: {value: 'p7', writable: true, enumerable: true, configurable: true}});
class C { constructor() { this.head = 0; this[0] = 1 } }
const fill = (n, step) => { const x = {}; for (let i = Math.abs(n); i--;) x[(n < 0 ? i : n - 1 - i) * step] = i; return x };
const names = x => { for (let i = 0; i < 6; i++) x[x['N' + i] = i] = 'N' + i; return x };
const moved = (n, width) => { const x = {n}; for (let i = 0; i < Math.abs(n); i++) { x[1000 + i * Math.sign(n)] = i; delete x[1000 + (i - width) * Math.sign(n)] } return x };
const o = [${r.times(5, () => r.pick(objects)).join(', ')}];
${hot.join('\n')}
const all = () => {
for (const x of o) {
const names = [], keys = Reflect.ownKeys(x), last = keys.slice(-40);
for (const k in x) names.push(k);
let sum = 0;
for (const k of keys) sum = sum * 31 + String(k).length + (typeof x[k]).length | 0;
show(names.length, names, keys.length, keys, last, sum, Object.isFrozen(x));
show(last.map(k => Object.getOwnPropertyDescriptor(x, k)));
}
};
${r.times(6, () => `for (let i = 0, bad = 0; i < ${r.pick([30, 300, 2000])} && bad < 3; i++) { try { const z = ${r.pick(names)}(o[${r.pick(['0', 'i % 5', 'i % 2', '1'])}], o[${r.pick(['1', '(i >> 2) % 5'])}], i); if (i % 97 === 0) show(z) } catch (e) { bad++; show(e.name) } }
{ const i = ${r.int(20)}; try { ${change()} } catch (e) { show(e.name) } }
all();`).join('\n')}
`
}
