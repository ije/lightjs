// typeof in tests, switches and variables, with every kind of value.
export default function (r) {
  const types = ['undefined', 'object', 'boolean', 'number', 'string', 'function', 'symbol', 'bigint']
  const type = () => r.chance(0.05) ? `'other'` : `'${r.pick(types)}'`
  const value = () => r.pick(['undefined', 'null', 'true', '0', '1.5', 'NaN', '2n', `'a'`, `'b' + i`, 'S', 'Symbol.iterator', '{}', '{ a: i }', '[]', '[i]', 'new Error', 'new Map',
    '() => i', 'function () {}', 'class {}', 'Math', 'Math.max', 'Object', 'Array', 'Function.prototype', 'Object.prototype', 'new Proxy({}, {})', 'new Proxy(() => 1, {})', 'Object(1)', '/x/', '[].map', 'f0.bind(null)', 'globalThis'])
  const subject = () => r.pick(['v', 'v', 'v', '(n++, v)', 'v?.a', 'missing', 'list[i % list.length]', 'arguments[0]'])
  const test = () => `typeof ${subject()} ${r.pick(['===', '!==', '==', '!='])} ${type()}`
  const cond = () => r.any(test, test, () => `${test()} ${r.pick(['&&', '||'])} ${test()}`, () => `${test()} && v !== null`, () => `${type()} === t`)
  const body = () => r.any(() => `n += ${r.int(9)};`, () => `return ${r.int(9)};`, () => 'break;', () => `n++; break;`, () => '{ let v = i; n += v % 3; }', () => `v = ${value()};`)
  const cases = () => {
    const list = r.times(r.int(r.pick([6, 6, 6, 24])), () => `case ${r.chance(0.05) ? `t` : type()}: ${r.chance(0.3) ? '' : body()}`)
    if (r.chance(0.7)) list.splice(r.int(list.length + 1), 0, `default: ${body()}`)
    return list.join(' ')
  }
  const part = () => r.any(() => `if (${cond()}) n += ${r.int(9)}; else n--;`, () => `n += ${cond()} ? 1 : 2;`, () => `sw: switch (typeof ${subject()}) { ${cases()} }`, () => `sw: switch (typeof ${subject()}) { ${cases()} }`,
    () => `try { if (${cond()}) throw n } catch { n++ } finally { switch (typeof v) { ${cases()} } }`, () => `switch (t) { ${cases()} }`)
  const fns = 1 + r.int(3)
  return `const S = Symbol('s'); let i = 0;
${r.times(fns, n => `function f${n}(v) { let n = 0; const t = typeof v; for (let j = 0; j < 2; j++) { ${r.times(1 + r.int(3), part).join(' ')} } return n }`).join('\n')}
const list = [${r.times(1 + r.int(8), value).join(', ')}];
for (i = 0; i < ${r.pick([60, 300, 1500])}; i++) {
  const v = list[i % list.length], out = [${r.times(fns, n => `f${n}(v)`).join(', ')}];
  if (i % ${r.pick([7, 13, 50])} === 0) show(i, out);
  if (i === ${r.int(900)}) list.push(${value()});
}
show(list.map(v => [${r.times(fns, n => `f${n}(v)`).join(', ')}, typeof v]));
`
}
