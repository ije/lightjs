// Arms that never ran, or whose guess failed, and are taken later: ?. and ??, literals, calls and rare operations.
export default function (r) {
  const name = () => r.pick(['a', 'b', 'c', 'd']), local = () => r.pick(['x', 'y', 'o', 'n'])
  const value = () => r.any(
    () => local(), () => local(), () => String(r.int(9)), () => `o.${name()}`, () => `o?.${name()}`, () => `o.${name()}?.${name()}`,
    () => `(o.${name()} ?? ${local()})`, () => `(${local()} ?? o.${name()})`, () => `o.${name()}?.m?.(${local()})`, () => `(o.${name()}?.m(n) ?? ${local()})`,
    () => `o.${name()}?.[${r.pick(['0', 'n & 1', "'a'"])}]`, () => `(o.${name()} == null ? ${local()} : o.${name()})`)
  const effect = () => r.any(
    () => `x = { ${name()}: ${value()}, q: y };`,
    () => `keep = { p: ${value()}, q: { r: ${local()} } };`,
    () => `y = take({ v: ${value()}, w: n }).v;`,
    () => `x = take({ v: x, w: ${value()} }).w ?? n;`,
    () => 'o.m?.clear();',
    () => 'if (o.m.size > 0) o.m.clear();',
    () => 'x = o.m.size;',
    () => `y = o.list.concat(${local()}).length;`,
    () => `o.${name()} ??= ${value()};`,
    () => `{ const { ${name()}: z = ${value()} } = o; x = z }`,
    () => `x = [${value()}, y];`,
    () => `delete o.${name()};`,
    () => `x = { ...o.${name()}, n };`,
    () => `keep = () => n;`,
    () => `if (n % 5 === 0) throw new RangeError;`,
    () => `return ${value()};`,
    () => `x = \`\${typeof ${value()}}\`;`)
  const test = () => r.any(() => `n > ${r.pick([20, 300, 900])}`, () => `n % ${2 + r.int(5)} === 0`, () => `o.${name()}`, () => `o.${name()} != null && n > ${r.int(900)}`, () => `!o.${name()}`, () => 'y')
  const plain = () => r.any(() => `x = ${value()};`, () => `y = ${value()};`, () => `o.${name()} = ${value()};`, () => 'y = (n | 0) + 1;')
  const statement = depth => r.any(
    plain, plain, effect,
    () => `if (${test()}) { ${block(depth)} }`,
    () => `if (${test()}) { ${block(depth)} }`,
    () => `if (${test()}) { ${block(depth)} } else { ${block(depth)} }`,
    () => `${test()} && (x = take({ v: ${value()}, w: y }));`,
    () => `for (let i = 0; i < ${1 + r.int(4)}; i++) { ${block(depth)} }`)
  const block = depth => r.times(1 + r.int(2), () => depth > 0 ? statement(depth - 1) : r.any(plain, effect)).join(' ')
  const field = () => r.pick(['undefined', 'undefined', 'null', '0', '1.5', "'t'", 'false', '{ a: 1, m() { return this.a } }', '{ m: undefined }', '[3, 4]', 'NaN'])
  const object = () => `{ a: ${field()}, b: ${field()}, c: ${field()}, d: ${field()}, m: new Map([[1, 2]].slice(${r.int(2)})), list: [1] }`
  return `let keep
const take = l => { keep = l; return l }
const text = v => v === null || typeof v !== 'object' ? typeof v === 'function' ? 'function' : v : Array.isArray(v) ? v.map(text).join() : v instanceof Map ? 'map' + v.size : Object.entries(v).map(([k, w]) => k + ':' + (typeof w === 'object' && w ? '{}' : typeof w === 'function' ? 'f' : String(w))).join()
${r.times(3, i => `function f${i}(o, n) { let x = n, y = o.${name()}; ${r.times(2 + r.int(4), () => statement(2)).join(' ')} return ${r.pick(['x', 'y', '[x, y]', 'x ?? y'])} }`).join('\n')}
const early = [${r.times(2, () => `() => (${object()})`).join(', ')}], late = [${r.times(5, () => `() => (${object()})`).join(', ')}]
const run = (f, o, n) => { try { return text(f(o, n)) } catch (e) { return e.constructor.name } }
for (const f of [f0, f1, f2]) {
  let o
  for (let i = 0; i < 1200; i++) {
    if (i % ${r.pick([1, 3, 50])} === 0) o = i < 700 ? early[i & 1]() : late[i % 5]()
    const v = run(f, o, i)
    if (i < 4 || i % 53 === 0 || i > 698 && i < 706) show(v, text(o), text(keep))
  }
}
`
}
