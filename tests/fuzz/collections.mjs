// Maps, sets, iterator helpers and destructuring, with changes during the iteration.
const keys = ['0', '-0', 'NaN', '1', '2', '1.5', '"1"', '"key"', '"ke" + (n, "y")', 'O', 'S', 'undefined', 'null', '5n', 'true', '2 ** 31', '"é"']

export default function (r) {
  const key = () => r.chance(0.3) ? `${r.int(60)}` : r.pick(keys)
  const change = () => r.any(
    () => `m.set(${key()}, n++);`, () => `m.delete(${key()});`, () => `s.add(${key()});`, () => `s.delete(${key()});`,
    () => r.chance(0.2) ? 'm.clear();' : ';', () => r.chance(0.2) ? 's.clear();' : ';',
    () => `if (n < 900) for (let i = 0; i < ${r.pick([5, 40, 200])}; i++) m.set(i * ${1 + r.int(3)}, n++);`,
    () => `for (let i = 0; i < ${r.pick([5, 40, 200])}; i++) s.delete(i);`,
    () => r.chance(0.3) ? `for (let i = 0; i < ${r.pick([5, 40, 200])}; i++) s.add(i); s.clear(); s.add(${key()});` : ';')
  const source = () => r.any(
    () => 'm.keys()', () => 'm.values()', () => 's.values()', () => 'm.entries()', () => 'take([1, 2, 3, 4, 5, 6].values())',
    () => `items(${r.int(6)})`, () => `odd(${r.int(5)})`, () => `Iterator.from(odd(${r.int(5)}))`, () => `'a😀b'[Symbol.iterator]()`, () => `[3, , 1].entries()`)
  const result = () => r.any(
    () => '{value: k, done: false}', () => '{value: k, done: false}', () => '{done: false, value: k}', () => '{value: k}', () => '{done: 0, value: k, more: 1}',
    () => '{done: "", get value() { log.push("value"); return k }}', () => 'Object.assign(() => 1, {value: k})', () => '{__proto__: {value: k}, done: null}', () => '{__proto__: null, done: NaN, value: k}',
    () => '(o => (delete o.value, o))({value: k, done: false})', () => r.chance(0.2) ? '1' : '[k]')
  const plain = () => `plain(${r.int(9)}, [${r.times(1 + r.int(3), result).map(x => `k => (${x})`).join(', ')}], ${r.pick(['{value: undefined, done: true}', '{done: 1}', '{get value() { log.push("no") }, done: "yes"}'])})`
  const helper = () => r.any(
    () => `.map((x, i) => { ${r.chance(0.2) ? change() : ''} return [x, i] })`,
    () => `.filter((x, i) => i % ${1 + r.int(3)} === 0)`,
    () => `.take(${r.pick([0, 1, 2, 5, 'NaN', -1, 'Infinity'])})`, () => `.drop(${r.pick([0, 1, 2, 5, '"1"', -1])})`,
    () => `.flatMap(x => ${r.pick(['[x, 1]', 'items(2)', 'odd(2)', '[]', '"ab"', '1'])})`)
  const end = () => r.any(
    () => '.toArray()', () => '.toArray()', () => `.reduce((a, x) => [a, typeof x])`, () => `.some(x => x === ${key()})`,
    () => `.find((x, i) => i === ${r.int(4)})`, () => `.every((x, i) => i < ${r.int(4)})`, () => `.forEach((x, i) => { if (i > ${r.int(5)}) throw new RangeError })`)
  const pattern = d => `[${r.times(r.int(4), () => r.any(() => '', () => 'v.a', () => `v.b = (log.push('default'), ${key()})`, () => 'v[log.push("key")]', () => d ? pattern(d - 1) : 'v.c', () => d ? `${pattern(d - 1)} = items(2)` : 'v.d')).join(', ')}${r.pick(['', ', ...v.r', ', ...[v.x, v.y]', ','])}]`
  const other = () => r.any(() => `new Set([${r.times(r.int(6), key).join(', ')}])`, () => 'm', () => 's',
    () => `{size: ${r.pick([0, 3, 100, 'NaN', -1, 'Infinity'])}, has(x) { log.push('has'); ${r.chance(0.3) ? change() : ''} return x === 1 }, keys() { log.push('keys'); return items(4) }}`)
  const lines = r.times(35, () => r.any(
    change, change, change,
    () => `test(() => { const a = []; let i = 0; for (const x of ${r.pick(['m', 's', 'm.keys()', 's.entries()'])}) { a.push(x); if (i++ === ${r.int(5)}) { ${change()} ${change()} } if (i > 300) break } return a });`,
    () => `test(() => { const a = []; for (const x of ${plain()}) a.push(x); return a });`,
    () => `test(() => ${r.chance(0.5) ? `[...${plain()}]` : `Iterator.from(${plain()}).toArray()`});`,
    () => `test(() => { const a = []; let i = 0; ${r.pick(['m', 's'])}.forEach((x, k) => { a.push(k); if (i++ < 9) { ${change()} } }); return a });`,
    () => `test(() => ${source()}${r.times(1 + r.int(3), helper).join('')}${end()});`,
    () => `test(() => ${source()}${r.times(1 + r.int(3), helper).join('')}${end()});`,
    () => `test(() => { const i = ${source()}${helper()}${helper()}; return [i.next(), i.next(), i.return(), i.next()] });`,
    () => `test(() => { ${pattern(2)} = ${r.pick([source(), '[[1, 2], [3]]', 'odd(3)', '"ab"', 'null'])}; return v });`,
    () => `test(() => [...s.${r.pick(['union', 'intersection', 'difference', 'symmetricDifference'])}(${other()})]);`,
    () => `test(() => s.${r.pick(['isSubsetOf', 'isSupersetOf', 'isDisjointFrom'])}(${other()}));`,
    () => `test(() => [m.get(${key()}), m.has(${key()}), s.has(${key()}), m.size, s.size]);`,
    () => `test(() => [m.getOrInsert(${key()}, n++), m.getOrInsertComputed(${key()}, k => { ${change()} return k })]);`,
    () => `test(() => [...Map.groupBy(${source()}, x => typeof x)]);`,
    () => `test(() => ${r.pick(['Array.from', 'new Set', 'new Map', 'Object.fromEntries', 'Math.max', 'new WeakSet'])}(${source()}));`,
    () => `test(() => Math.max(...${source()}));`,
    () => `held = m.keys(); held.next();`, () => `test(() => [held.next(), held.next()]);`))
  return `let n = 0, log = [], v = {}, held = [].values();
const O = {o: 1}, S = Symbol('s'), m = new Map, s = new Set;
function* items(k) { try { for (let i = 0; i < k; i++) yield i } finally { log.push('end') } }
const take = i => { const a = []; for (const x of i) a.push(x); return a.values() };
const odd = k => ({__proto__: {[Symbol.iterator]() { log.push('iterator'); return this }}, get next() { log.push('get'); return () => ({get done() { log.push('done'); return k-- <= 0 }, get value() { log.push('value'); return k }}) }, return() { log.push('return'); return ${r.pick(['{}', '1', '{done: true}'])} }});
const plain = (k, results, end) => ({[Symbol.iterator]() { return this }, next() { return k-- > 0 ? results[k % results.length](k) : end }, return() { log.push('return'); return {} }});
function test(f) {
log = []; v = {};
let x;
try { x = f() } catch (e) { x = 'thrown ' + e?.name }
show(x, log.slice(0, 40));
}
${lines.join('\n')}
show([...m], [...s]);
`
}
