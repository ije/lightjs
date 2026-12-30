// Rare ways in warm code: a value that ?. or ?? finds missing in some turns or from some turn on, an arm
// that throws, and at() with any index.
export default function (r) {
  const when = () => r.pick(['false', 'false', 'i === 2500', 'i > 2500', 'i % 500 === 499', 'i & 1', 'i % 3 === 0', 'i < 40', 'true'])
  const base = () => r.pick(['o', 'o', 'o.n', 'o.f', 'a', 'g', 'm', 'o.n?.n', 'x'])
  const term = depth => r.any(
    () => `${base()}?.v`,
    () => 'o.n?.n?.v',
    () => 'o?.n.v',
    () => 'g?.(i)',
    () => 'o.f?.(i)',
    () => 'o?.f(i)',
    () => 'o.n?.f?.(i)',
    () => 'a?.[i & 3]',
    () => 'a?.length',
    () => `a?.at(${index()})`,
    () => `big.at(${index()})`,
    () => `${r.pick(['ints', 'doubles', 'holes'])}.at(${index()})`,
    () => 'm?.get(i & 3)',
    () => 'o?.[k]',
    () => `(${base()} ?? ${r.pick(['i', '0', 'o', 'null', 'undefined'])})`,
    () => `(o.v ?? ${depth ? term(depth - 1) : 'i'})`,
    () => `(${depth ? term(depth - 1) : 'x'} ?? ${depth ? term(depth - 1) : '1'})`,
    () => `(${when()} ? ${depth ? term(depth - 1) : 'x'} : o?.v)`,
    () => `(o?.v || ${depth ? term(depth - 1) : 'i'})`,
    () => `(o && ${depth ? term(depth - 1) : 'o.v'})`)
  const index = () => r.pick(['-1', '-1', '0', '1', 'i & 3', '(i & 7) - 4', '-(i & 3)', '1.5', 'NaN', '-0', "'1'", '9', '-9', 'i', 'undefined', '2 ** 32', 'k'])
  const statement = depth => r.any(
    () => `tally(${term(2)});`,
    () => `tally(${term(2)});`,
    () => `x = ${term(2)};`,
    () => `x ??= ${term(1)};`,
    () => `if (o) o.c ??= ${term(1)};`,
    () => `if (${term(1)}) s++; else s -= 2;`,
    () => `${term(1)} ?? s++;`,
    () => `if (${when()}) throw new ${r.pick(['Error', 'TypeError', 'RangeError'])}('x' + i);`,
    () => `if (${term(1)} === ${r.pick(['undefined', 'null', '3'])}) throw new Error(k);`,
    () => `o?.n?.f?.(${term(1)});`,
    () => `try { tally(o.n.f(i) ?? ${term(1)}) } catch (e) { errors++ }`,
    () => depth ? `if (${when()}) { ${statement(depth - 1)} } else { ${statement(depth - 1)} }` : 's++;',
    () => depth ? `for (let j = 0; j < 3; j++) { ${statement(depth - 1)} }` : 's--;')
  const pick = (full, less) => `${when()} ? ${less} : ${full}`
  const body = r.times(2 + r.int(4), () => statement(2)).join('\n    ')
  const inline = r.chance(0.5)
  return `let s = 0, u = 0, n = 0, other = 0, errors = 0, calls = 0, x
const tally = t => { if (typeof t === 'number') s = (s + t) | 0; else if (t === undefined) u++; else if (t === null) n++; else other++ }
const f = function (i) { calls++; return ${r.pick(['i', 'this?.v', 'undefined', 'null', 'this'])} }
const inner = { v: 3, f, n: null }, full = { v: 1, n: { v: 2, f, n: inner }, f, c: undefined }
const less = [null, undefined, { v: null, n: null }, { n: { n: undefined, f: null } }, { v: 0, f: null, n: {} }, 0, '']
const list = [1, undefined, null, 4], ints = [1, 2, 3], doubles = [0.5, 1.5, -2.5, 4], holes = [1, , 3, , 5]
const big = Array.from({ length: 300 }, (_, i) => i * 2)
const map = new Map([[0, 5], [1, null], [2, undefined]]), keys = ['v', 'n', 'q', 'f']
${inline ? '' : 'function step(o, a, g, m, k, i) {\n    ' + body + '\n}'}
for (let i = 0; i < 3000; i++) {
  const o = ${pick('full', `less[i % ${1 + r.int(7)}]`)}, a = ${pick('list', r.pick(['null', 'undefined', '[]']))}
  const g = ${pick('f', r.pick(['null', 'undefined']))}, m = ${pick('map', r.pick(['null', 'undefined']))}, k = keys[i & 3]
  try {
    ${inline ? body : 'step(o, a, g, m, k, i)'}
  } catch (e) { errors++ }
  if (i < 4 || i % 499 === 0) show(s, u, n, other, errors, calls, typeof x)
}
show(s, u, n, other, errors, calls, typeof x, full.c, inner.c)
`
}
