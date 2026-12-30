// switch over strings: equal names, default anywhere, fall-through, and values whose text has another address.
export default function (r) {
  const stem = r.pick(['on', 'aria-', '', 'x'.repeat(30), 'é', 'default']), pool = ['a', 'b', '', '7', 'é', '😀', 'ab', 'ba', 'abc', 'length', 'constructor', '__proto__', 'x\0y', 'x', '\ud800', 'a string of more than twenty-four bytes', 'a string of more than twenty-five bytes']
  const name = () => r.chance(0.5) ? r.pick(pool) : stem + r.int(40)
  const text = s => JSON.stringify(s)
  const odd = () => r.any(() => String(r.int(9)), () => 'null', () => '`a`', () => "'a' + 'b'", () => 'other')
  const make = () => {
    const mixed = r.chance(0.15), names = r.times(1 + r.int(r.pick([4, 16, 60])), name), at = r.chance(0.7) ? r.int(names.length + 1) : -1
    const body = i => `out += '${i},'; ${r.pick(['break;', 'break;', 'break;', '', `if (n++ > 3) break;`, 'continue;', 'return out;'])}`
    const cases = names.map((s, i) => `case ${mixed && r.chance(0.2) ? odd() : text(s)}: ${r.chance(0.2) ? '' : body(i)}`)
    if (at >= 0) cases.splice(at, 0, `default: ${body('d')}`)
    const value = r.pick(['v', 'v', 'v', '(n++, v)', 'o.v', 'typeof v', "v + ''"])
    const inner = r.chance(0.2) ? `switch (out.length % 2 ? 'a' : v) { case 'a': out += 'A'; break; case 'b': out += 'B'; case stem: out += 'S'; break; case 'ab': out += 'C' }` : ''
    return { names, code: `{ let out = '', n = 0; const o = { v }; for (let i = 0; i < 2; i++) { ${inner} switch (${value}) { ${cases.join(' ')} } out += ';' } return out }` }
  }
  const fns = r.times(1 + r.int(3), make), all = [...new Set([...fns.flatMap(f => f.names), ...pool, ...r.times(5, name)])]
  return `const stem = ${text(stem)}, other = ${text(name())}, names = [${all.map(text).join(', ')}];
const pad = '#'.repeat(40), gc = globalThis.gc ?? (() => {});
const forms = [s => s, s => s.slice(0, 1) + s.slice(1), s => (pad + s + pad).slice(40, 40 + s.length), s => [...s].join(''), s => Object.keys({ [s]: 1 })[0], s => JSON.parse(JSON.stringify(s)), s => s + pad, s => new String(s), s => s.length, s => [s]];
const run = (f, v) => { try { return f(v) } catch (e) { return e.name } };
${fns.map((f, n) => `const f${n} = ${r.chance(0.2) ? `eval(${text(`(v => ${f.code})`)})` : `v => ${f.code}`};`).join('\n')}
for (let i = 0; i < ${r.pick([40, 150, 400])}; i++) {
  const s = names[i * 7 % names.length], v = i % 31 === 30 ? [undefined, null, 1, {}, true, 7n, Symbol()][i % 7] : forms[(i * ${r.pick([1, 3, 10])} + (i >> 5)) % forms.length](s);
  ${fns.map((_, n) => `const r${n} = run(f${n}, v);`).join(' ')}
  if (i % ${r.pick([1, 3, 7])} === 0) show(i, ${fns.map((_, n) => `r${n}`).join(', ')});
  if (i % 97 === 50) gc();
}
`
}
