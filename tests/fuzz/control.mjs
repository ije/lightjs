// Loops, labels, switch, finally, destructuring, generators and the order of jobs.
export default function (r) {
  let labels = [], loops = 0, inside = 'function'
  const number = () => r.pick(['n', 'n + 1', 'n & 3', 'x', 'x + n', '7', 'y ?? 2'])
  const test = () => r.pick(['n & 1', 'n % 3 === 0', 'x > 4', 'n > 20', 'y', 'x === n'])
  const block = d => `{\n${r.times(1 + r.int(3), () => statement(d)).join('\n')}\n}`

  function loop(d) {
    if (loops > 3) return 'n++;'
    loops++
    const name = r.name('l'), i = r.name('i')
    labels.push(name)
    const body = block(d - 1)
    labels.pop()
    return `${name}: ` + r.any(
      () => `for (let ${i} = 0; ${i} < ${2 + r.int(4)}; ${i}++) ${body}`,
      () => `for (const ${i} of [1, 2, 3]) ${body}`,
      () => `for (const ${i} of items(3)) ${body}`,
      () => `for (const ${i} in {a: 1, b: 2}) ${body}`,
      () => `do ${body} while (n++ < 9);`)
  }
  function statement(d) {
    if (!d) return r.pick(['n++;', 'x = ' + number() + ';', 'log.push(' + number() + ');', 'y = ' + number() + ';'])
    return r.any(
      () => `x = ${number()};`,
      () => `log.push(n, ${number()});`,
      () => `if (${test()}) ${block(d - 1)}${r.chance(0.4) ? ` else ${block(d - 1)}` : ''}`,
      () => loop(d),
      () => loop(d),
      () => labels.length ? `if (${test()}) ${r.pick(['break', 'continue'])} ${r.pick(labels)};` : 'n++;',
      () => `try ${block(d - 1)} catch (e) { log.push('c' + (e?.name ?? e)) }`,
      () => `try ${block(d - 1)} finally ${block(d - 1)}`,
      () => `if (${test()}) throw ${number()};`,
      () => `if (${test()}) return ${number()};`,
      () => `switch (${number()}) { case 1: n++; case 2: ${statement(d - 1)} break; default: x++; case 3: n += 2 }`,
      () => `{ const [p = ${number()}, ...q] = items(${r.int(4)}); log.push(p, q.length) }`,
      () => `{ const {a: p = ${number()}, ...q} = {a: ${r.pick(['1', 'undefined'])}, b: n}; log.push(p, q.b) }`,
      () => `calls.push(() => n + x);`,
      () => inside === 'function' ? 'n++;' : inside === 'generator' ? `x = yield ${number()};` : `x = await ${r.pick([number(), `Promise.resolve(${number()})`, `{then(f) { f(${number()}) }}`])};`)
  }
  const define = kind => {
    inside = kind
    loops = 0
    const name = r.name(kind)
    const star = kind === 'generator' ? '*' : ''
    const text = `${kind === 'async' ? 'async ' : ''}function${star} ${name}(n, x = 3, y) {\nif (count++ > 5000) return;\n${r.times(3 + r.int(4), () => statement(3)).join('\n')}\nreturn [n, x, y];\n}`
    return { name, text }
  }
  const f = define('function'), g = define('generator'), a = define('async'), b = define('async')
  return `let log = [], calls = [], count = 0;
function* items(k) { try { for (let i = 0; i < k; i++) yield i } finally { log.push('end') } }
const flush = () => { show(log.slice(0, 60), log.length, calls.slice(0, 5).map(f => f())); log = []; calls = [] };
${f.text}
${g.text}
${a.text}
${b.text}
for (let i = 0; i < 60; i++) {
let v;
try { v = ${f.name}(i, i & 7, i & 1 ? undefined : i) } catch (e) { v = 'thrown ' + (e?.name ?? e) }
if (i < 5 || i > 57) { show(v); flush() } else { log = []; calls = [] }
}
for (let i = 0; i < 4; i++) {
const it = ${g.name}(i);
for (let k = 0; k < 6; k++) { try { const s = k === ${r.int(6)} ? it.${r.pick(['return', 'throw'])}(k) : it.next(k); show(s.value, s.done) } catch (e) { show('thrown', e?.name ?? e) } }
flush();
}
for (let i = 0; i < 3; i++) for (const f of [${a.name}, ${b.name}]) f(i).then(v => { show(i, f.name, v); flush() }, e => show(i, f.name, 'rejected', e?.name ?? e));
`
}
