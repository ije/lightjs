// Functions that the program makes, heats and drops: from new Function, eval and
// closures. Their sites learn layouts, also inside the code of a caller, and the
// collector runs while some are dead and others wait in a WeakMap.
const layouts = ['{a: i}', '{b: i, a: 1}', '{a: i, c: 2, d: 3}', '{e: 1, f: 2, g: 3, a: i}', '{a: i, h: 1}', 'new K(i)', 'new S(i)',
  'Object.create(P, {a: {value: i, writable: true, enumerable: true, configurable: true}})', '[i]', '{a: i, [`k${i & 3}`]: 1}']

export default function (r) {
  const store = () => r.any(
    () => `o.x = v;`,
    () => `o.a = v;`,
    () => `o.${r.pick(['m', 'n', 'p'])} = ${r.pick(['v', '1', 'o'])};`,
    () => `o[${r.pick(['key', '"x"', '"a"', 'v & 3'])}] = v;`,
    () => `o.w = v;`,
    () => `o.a += 1;`,
    () => `Object.assign(o, {${r.pick(['x', 'a', 'q'])}: v});`,
    () => `Object.assign(o, ${r.pick(['T', '{}', '{a: v, x: 1}'])});`,
    () => `o = {...o, ${r.pick(['z', 'a'])}: v};`,
    () => `o = Object.assign({}, o, {t: v});`,
    () => `({a: o.x = 0} = {a: v});`,
    () => `put(o, v);`,
    () => `s += get(o) | 0;`,
    () => `s += o.a | 0;`,
    () => `s += o.size?.() | 0;`,
    () => `s += o.w | 0;`,
    () => `s += new K(v).a;`,
    () => `if (v & ${r.pick([1, 7, 63])}) { o.late = v; s += Object.keys(o).length }`,
    () => `try { o.nothing.x = 1 } catch { s++ }`)
  const body = () => `let s = 0; ${r.times(1 + r.int(4), store).join(' ')} return s + (o.x | 0) + (o.a | 0);`
  const make = text => r.any(
    () => `new Function('o', 'v', ${JSON.stringify(text)})`,
    () => `new Function(${JSON.stringify(`return function (o, v) { ${text} }`)})()`,
    () => `(0, eval)(${JSON.stringify(`(function (o, v) { ${text} })`)})`,
    () => `local(${JSON.stringify(`(function (o, v) { key; ${text} })`)})`,
    () => `(() => function (o, v) { ${text} })()`,
    () => `new Function('put', 'get', ${JSON.stringify(`return (o, v) => { ${text} }`)})(put, get)`)
  const used = r.times(2 + r.int(4), () => r.pick(layouts))
  const round = () => {
    const first = r.int(used.length), heat = r.pick([70, 400, 1200, 2500])
    const after = r.any(
      () => 'f = null;',
      () => 'weak.set(keys[round % keys.length], f);',
      () => 'kept[round & 3] = f;',
      () => '')
    return `f = ${make(body())};
for (let i = 0; i < ${heat}; i++) sum = sum + f(make[${first}](i), i) | 0;
for (let i = 0; i < ${r.pick([8, 200])}; i++) sum = sum + f(make[i % make.length](i), i) | 0;
${after}
${r.chance(0.7) ? 'sum += churn();' : ''}
${r.chance(0.5) ? 'for (const k of keys) sum = sum + (weak.get(k)?.(make[round % make.length](round), round) | 0) | 0;' : ''}
${r.chance(0.5) ? 'for (const g of kept) sum = sum + (g?.(make[0](round), round) | 0) | 0;' : ''}
${r.chance(0.5) ? 'for (let i = 0; i < make.length; i++) sum = sum + (get(put(make[i](i), round)) | 0) | 0;' : ''}`
  }
  return `var key = 'x', sum = 0, f;
const P = {get w() { return this.a }, set w(v) { this.a = v }, size() { return 1 }}, T = {t: 1, u: 2};
class K { constructor(a) { this.a = a; this.b = 2 } get w() { return this.a + 1 } set w(v) { this.b = v } size() { return 2 } }
class S extends K { constructor(a) { super(a); this.c = 3 } set w(v) { super.w = v } get w() { return super.w } }
const make = [${used.map(l => `i => (${l})`).join(', ')}];
function put(o, v) { o.x = v; ${r.pick(['', 'o.y = 1;', 'Object.assign(o, T);'])} return o }
function get(o) { return o.x + ${r.pick(['o.a', '(o.w | 0)', 'Object.keys({...o}).length'])} }
function local(text) { var key = 'a'; return eval(text) }
function churn() { const a = []; for (let i = 0; i < ${r.pick([300, 6000, 6000])}; i++) a.push(new Array(1000).fill(i)); return a.length }
const weak = new WeakMap, keys = [{}, {}, {}], kept = [];
for (let round = 0; round < ${2 + r.int(3)}; round++) {
${r.times(1 + r.int(3), round).join('\n')}
show(round, sum);
}
show(sum, kept.length, key);
`
}
