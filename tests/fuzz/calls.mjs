// Calls that the JIT can inline: missing, default and extra arguments, receivers,
// closures, and exits from inlined functions after a change of types.
const values = ['1', '2.5', '-0', 'undefined', 'null', '"s"', 'NaN', '7n', 'true', '[1, 2]', '{q: 3}', '2147483647']

export default function (r) {
  const functions = []
  let calls = 0 // of other functions in this one, or the time grows exponentially
  const parameter = i => r.any(
    () => `p${i}`,
    () => `p${i}`,
    () => `p${i} = ${r.pick([...values, 'count++', i ? `p${i - 1}` : 'this'])}`)

  function expression(names, depth) {
    const a = () => depth ? expression(names, depth - 1) : r.chance(0.8) ? r.pick(names) : r.pick(['1', '2', 'undefined', '"t"'])
    return r.any(
      a,
      () => `(${a()} + ${a()})`,
      () => `(${a()} ${r.pick(['===', '!==', '==', '<', '>='])} ${a()})`,
      () => `(${a()} === undefined ? ${a()} : ${a()})`,
      () => `(${a()} ${r.pick(['??', '||', '&&'])} ${a()})`,
      () => `typeof ${a()}`,
      () => `(${a()} | 0)`,
      () => functions.length && calls++ < 2 ? call(r.pick(functions), names, a) : a())
  }
  function call(f, names, a) {
    const list = r.times(r.int(f.count + 2), a)
    return r.any(
      () => `${f.name}(${list.join(', ')})`,
      () => `${f.name}(${list.join(', ')})`,
      () => `${f.name}.call(${['O', ...list].join(', ')})`,
      () => `${f.name}.apply(O, [${list.join(', ')}])`,
      () => `${f.name}(...[${list.join(', ')}])`,
      () => `O.${f.name}(${list.join(', ')})`)
  }
  function define() {
    const count = r.int(4), name = r.name('f')
    calls = 0
    const simple = r.chance(0.5)
    const list = r.times(count, i => simple ? `p${i}` : parameter(i))
    const names = [...r.times(count, i => `p${i}`), 'g', 'this?.q']
    if (r.chance(0.2)) names.push('arguments.length')
    if (r.chance(0.15)) names.push('arguments[1]')
    if (r.chance(0.15)) {
      list.push('...rest')
      names.push('rest.length')
    }
    const lines = r.times(r.int(3), () => r.any(
      () => `if (${expression(names, 1)}) return ${expression(names, 1)};`,
      () => `g = ${r.pick(['g + 1', 'count', expression(names, 0)])};`,
      () => {
        const text = `let ${names.length ? 'v' + names.length : 'v'} = ${expression(names, 1)};`
        names.push('v' + names.length)
        return text
      },
      () => count ? `p${r.int(count)} = ${expression(names, 1)};` : ';',
      () => `try { if (${expression(names, 0)} === 7n) throw 1 } catch { count++ }`))
    const strict = simple && !list.includes('...rest') && r.chance(0.3) ? '"use strict";\n' : ''
    const text = `function ${name}(${list.join(', ')}) {\n${strict}${lines.join('\n')}\nreturn ${expression(names, 2)};\n}\nO.${name} = ${name};`
    functions.push({ name, count }) // Only later functions call it.
    return text
  }

  const text = r.times(2 + r.int(4), define).join('\n')
  const go = r.times(2, () => {
    const f = r.pick(functions)
    const constant = () => r.pick(values)
    return `run((a, b) => ${call(f, [], () => r.pick(['a', 'b', constant()]))}, ${constant()}, ${constant()}, ${constant()});`
  }).join('\n')
  return `var g = 0, count = 0, q = 5;
const O = {q: 1};
${text}
function run(f, x, y, z) {
let last;
const step = (a, b) => { try { return f(a, b) } catch (e) { return e.name } };
for (let i = 0; i < ${r.pick([200, 2000])}; i++) { g = 0; last = step(x, i) }
show(last, count, g);
show(step(y, x), step(z, y), step(), count, g);
for (let i = 0; i < 300; i++) { g = i & 1; last = step(i & 3 ? x : z, y) }
show(last, count, g);
}
${go}
`
}
