// Functions whose operands get other types only after a failed guess gave them their checked code.
export default function (r) {
  const values = ['1', '0', '-0', '-3', '2.5', 'NaN', '1e10', '-2147483648', '4294967295', '"4"', '"x"', '""', 'null', 'undefined', 'true', 'false',
    '3n', '-2n', 'boxed', 'thrower', 'Symbol.iterator', '[7]', '{}']
  const numbers = values.slice(0, 9)
  const operand = () => r.pick(['a', 'b', 'c', 'a', 'b', String(r.int(5)), '2.5'])
  const operator = () => r.pick(['+', '-', '*', '/', '%', '|', '&', '^', '<<', '>>', '>>>', '<', '>', '<=', '>=', '==', '!=', '===', '!=='])
  const expression = () => r.any(
    () => `${operand()} ${operator()} ${operand()}`,
    () => `${operand()} ${operator()} ${operand()}`,
    () => `(${operand()} ${operator()} ${operand()}) ${operator()} ${operand()}`,
    () => `-${r.pick(['a', 'b'])}`, () => `~${r.pick(['a', 'b'])}`, () => `+${r.pick(['a', 'b'])}`,
    () => `${r.pick(['a', 'b'])}${r.pick(['++', '--'])}`, () => `${r.pick(['++', '--'])}${r.pick(['a', 'b'])}`)
  // A shift of c by c in a loop makes a BigInt of a size that only V8 allows.
  const loop = () => { for (;;) { const text = expression(); if (!/c .*(<<|>>)|(<<|>>).* c/.test(text)) return text } }
  const statement = () => r.any(
    () => `c = ${expression()};`,
    () => `t.push(${expression()});`,
    () => `if (${operand()} ${operator()} ${operand()}) t.push(${r.int(9)}); else c = ${expression()};`,
    () => `try { c = ${expression()}; t.push(c) } catch (e) { t.push(e.constructor.name, typeof c, typeof a) }`,
    () => `for (let i = 0; i < 3; i++) { c = ${loop()} }`,
    () => `switch (${operand()}) { case 1: t.push(1); break; case a: t.push(2); break; default: t.push(3) }`)
  const list = n => Array.from({ length: n }, () => `[${r.pick(values)}, ${r.pick(values)}]`).join(', ')
  return `const boxed = { valueOf() { return 6 } }, thrower = { valueOf() { throw new RangeError() } }
const text = v => typeof v === 'symbol' ? 'symbol' : v
${r.times(3, i => `function f${i}(a, b, g) { let c = g - 1; const t = []; ${r.times(2 + r.int(4), statement).join(' ')} t.push(a, b, c); return t }`).join('\n')}
const fs = [f0, f1, f2], warm = [${Array.from({ length: 4 }, () => `[${r.pick(numbers)}, ${r.pick(numbers)}]`).join(', ')}], late = [${list(8)}]
const run = (f, [a, b], g) => { try { return f(a, b, g).map(text) } catch (e) { return e.constructor.name } }
for (const f of fs) {
  for (let i = 0; i < 200; i++) run(f, warm[i & 3], 2)
  for (let i = 0; i < 40; i++) run(f, warm[i & 3], '2')
  for (let i = 0; i < 100; i++) { const v = run(f, warm[i & 3], 2); if (i > 95) show(v) }
  for (let i = 0; i < ${r.pick([16, 80, 640])}; i++) { const v = run(f, late[i & 7], 2); if (i < 8 || i % 61 === 0) show(v) }
}
`
}
