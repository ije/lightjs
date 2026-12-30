// Comparisons with a literal on either side, as values and as conditions.
export default function (r) {
  const literal = () => r.pick(['null', 'null', 'void 0', 'void 0', '0', '-0', '1', '-1', '2.5', '!0', '!1', `'a'`, `''`, `'1'`, `'long text'`, '1n', '-1n', 'NaN'])
  const value = () => r.any(literal, literal, () => r.pick(['undefined', 'true', 'S', '{ a: i }', '[]', '[1]', `'a' + i`, `'long ' + 'text'`, '() => i', 'Object(1)', `Object('a')`, 'O', 'O', 'P', 'T']))
  const subject = () => r.pick(['v', 'v', 'v', 'w', 'w', '(n++, v)', 'list[i % list.length]', 'o.a', 'v?.a', 'g(v)'])
  const test = () => {
    const l = literal(), s = subject(), op = r.pick(['===', '===', '!==', '==', '!='])
    return r.chance(0.7) ? `${l} ${op} ${s}` : r.chance(0.8) ? `${s} ${op} ${l}` : r.pick([`v ${op} w`, `${l} ${op} ${literal()}`])
  }
  const cond = () => r.any(test, test, () => `!(${test()})`, () => `!!(${test()})`, () => `(${test()}) ${r.pick(['&&', '||'])} ${test()}`, () => `!(${test()} ${r.pick(['&&', '||'])} ${test()})`, () => `(${test()} ? ${test()} : ${test()})`, () => 'b')
  const part = d => r.any(() => `if (${cond()}) n += ${r.int(9)}; else n--;`, () => `if (${cond()}) n ^= ${r.int(9)};`, () => `if (${cond()}) return n;`, () => `b = ${cond()};`, () => `n += ${cond()} ? 1 : 2;`, () => `n += ${cond()};`,
    () => `w = ${cond()} ? ${r.pick(['v', 'w', literal()])} : ${r.pick(['o.a', 'w', literal()])};`, () => `o.a = ${r.pick(['v', test()])};`, () => `while (${cond()}) { if (++n > ${r.int(60)}) break; }`,
    () => d ? `if (${cond()}) { ${part(d - 1)} ${part(d - 1)} } else { ${part(d - 1)} }` : 'n++;')
  const fns = 1 + r.int(3)
  return `const S = Symbol('s'); let i = 0, calls = 0;
const O = { valueOf() { calls++; return 1 }, toString() { calls += 10; return 'a' } };
const P = { valueOf() { calls++; return this }, toString() { calls += 10; return 'a' } };
const T = { valueOf() { calls++; throw new RangeError } };
const g = x => ${r.pick([test, cond])().replace(/\bw\b|\bb\b|\bg\(v\)|\bo\.a\b/g, 'x').replace(/\(n\+\+, v\)|\bv\b/g, 'x')};
${r.times(fns, n => `function f${n}(v, w) { let n = 0, b = false; const o = { a: w }; ${r.times(1 + r.int(4), () => part(2)).join(' ')} return ${r.pick(['n', 'b', 'w', '[n, b, w]', cond()])} }`).join('\n')}
const run = f => { try { return f(list[i % list.length], list[i * 7 % list.length]) } catch (e) { return e.name } };
const list = [${r.times(1 + r.int(8), value).join(', ')}];
for (i = 0; i < ${r.pick([60, 300, 1500])}; i++) {
  const out = [${r.times(fns, n => `run(f${n})`).join(', ')}, calls];
  if (i % ${r.pick([7, 13, 50])} === 0) show(i, ...out);
  if (i === ${r.int(900)}) list.push(${value()});
}
for (i = 0; i < list.length; i++) show(${r.times(fns, n => `run(f${n})`).join(', ')}, calls);
`
}
