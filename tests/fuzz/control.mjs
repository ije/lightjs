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
  // Deep in the stack a tail call replaces its frame. Under a handler it must not.
  const tails = () => {
    const call = r.pick(['fail()', 'fail(...[n])', 'o.fail()', '(n ? fail() : pass(n))', '(0, fail())', 'fail.call(o)', "JSON.parse('{')", 'pass(n)', 'o?.pass(n)'])
    const block = r.pick([
      `try { return ${call} } catch (e) { return 'caught ' + e.name }`,
      `try { return ${call} } finally { log.push('finally') }`,
      `try { try { return ${call} } finally { log.push('finally') } } catch (e) { return pass(e.name) }`,
      `try { throw 1 } catch { return ${call} } finally { log.push('finally') }`,
      `for (const v of items(2)) return ${call};`,
      `{ using a = {[Symbol.dispose]() { log.push('disposed') }}; return ${call} }`,
      `const g = () => { try { return ${call} } catch (e) { return 'arrow ' + e.name } }; return g();`,
      `switch (n) { default: try { return ${call} } catch { return 'switch' } }`,
      `return ${call};`])
    return `function fail() { 'use strict'; throw new TypeError }
function pass(v) { 'use strict'; return v }
const o = {fail, pass};
function last(n) { 'use strict'; if (n < 0) return pass(n); ${block} }
function deep(k, n) { if (k) { const v = deep(k - 1, n); return v } return last(n) }
for (const k of [0, ${r.int(1000)}, ${5500 + r.int(1000)}]) for (const n of [-1, 0, 1]) { let v; try { v = deep(k, n) } catch (e) { v = 'thrown ' + e.name } show(v); flush() }
`
  }
  // A hot loop mixes words with elements, sizes and checked reads.
  const hotSum = () => {
    const at = () => r.pick(['a[i & 7]', 'a[i & 7]', 'q.at(i & 7)', 'q.at(i % 9)', 'm.size', 'w.size', 'new Map().size', 'new Set([i]).size'])
    const step = () => r.any(
      () => `s = (s ${r.pick(['+', '-', '^'])} (i ^ 3) * 7) | 0;`,
      () => `s ^= s >>> ${r.int(5)};`,
      () => `s ${r.pick(['+=', '+=', '-='])} ${at()};`,
      () => `s = ${at()} ${r.pick(['+', '-'])} (s | 0);`,
      () => `if ((i & ${r.pick([7, 127])}) === 1) s += ${at()};`,
      () => `if (i % ${r.pick([5, 90])} === 0) { m.${r.pick(['set(i & 31, i)', 'delete(i & 15)', 'clear()'])}; w.add(i & 7) }`,
      () => `if (i === ${r.pick([90, 3000])}) ${r.pick(['a[3] = 0.5', 'a[2] = -0', "a[1] = 'x'", 'a.length = 5', 'm = w', 'm = {size: 1.5}', "Object.defineProperty(m, 'size', {value: 9})", 'm = new More([[1, 2]])', 'a[4] = 2 ** 31'])};`)
    return `class Checked { constructor(d) { this.d = d; this.n = d.length } at(i) { if (i < 0 || i >= this.n) throw ${r.pick(['new RangeError(i)', 'i', "'r' + i"])}; return this.d[i] } }
class More extends Map { ${r.pick(['', 'get size() { return super.size + 0.5 }'])} }
function sum(n, a) { let s = 0, c = 0, m = new Map([[1, 2]]); const w = new Set, q = new Checked(a);
for (let i = 0; i < n; i++) { try { ${r.times(2 + r.int(4), step).join(' ')} } catch (e) { c++ } if (typeof s === 'string') s = s.length }
return [Object.is(s, -0) ? '-0' : s, c] }
for (let i = 0; i < 6; i++) show(sum(${r.pick([200, 5000])}, ${r.pick(['[1, 2, 3, 4, 5, 6, 7, 8]', '[1, 2, 3, 4, 5, 6, 7, 8]', '[1, 2.5, 3, -0, 5, NaN, 7, 8]', '[2147483647, 1, -2147483648, 4, 5, 6, 7, 8]'])}));
`
  }
  // A hot loop whose arms meet, also in a handler
  const hot = () => {
    const value = () => r.pick(['1', 'i', 's + 1', 'typeof s', 'n', '() => i'])
    const arms = () => r.any(
      () => `switch (${r.pick(['0', 'i & 1', 'i % 3'])}) { case 0: ${r.pick(['let b = ' + value(), 'const b = ' + value(), 'let b', 'class b {}'])}; ${r.pick(['', 'break; '])}case 1: ${r.pick([`b = ${value()}`, 's += typeof b', 'k.push(() => b)'])}; default: s += typeof b }`,
      () => `{ let v; if (${r.pick(['i & 1', 'i === 1', 'n > i'])}) v = ${value()}; else v = ${value()}; s += typeof v === 'function' ? v() : v }`,
      () => `{ const v = i & 1 ? ${value()} : ${value()}; k.push(() => v); s += typeof v }`)
    const loop = `${r.pick(['for (const i of [0, 1, 2, 3])', 'for (let i = 0; i < 4; i++)'])} { ${r.times(1 + r.int(2), arms).join(' ')} }`
    return r.pick([`try { throw n } catch ${r.pick(['', '(e) '])}{ ${loop} }`, `try { s = 1 } finally { ${loop} }`, loop])
  }
  const f = define('function'), g = define('generator'), a = define('async'), b = define('async')
  return `let log = [], calls = [], count = 0;
function* items(k) { try { for (let i = 0; i < k; i++) yield i } finally { log.push('end') } }
const flush = () => { show(log.slice(0, 60), log.length, calls.slice(0, 5).map(f => f())); log = []; calls = [] };
${f.text}
${g.text}
${a.text}
${b.text}
function hot(n, k = []) { let s = 0; ${hot()} return s + '|' + k.map(f => typeof f()) }
for (let i = 0; i < 600; i++) { let v; try { v = hot(i & 1) } catch (e) { v = e.name } if (i > 1 && i < 598) continue; show(v) }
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
${r.chance(0.1) ? tails() : ''}${r.chance(0.3) ? hotSum() : ''}`
}
