// Closures, shadowed names, temporal dead zones, eval, with and mapped arguments.
export default function (r) {
  const names = ['a', 'b', 'c', 'd']
  const strict = r.chance(0.3)
  let functions = 0
  const name = () => r.pick(names)
  const value = () => r.any(() => String(r.int(9)), name, () => `typeof ${name()}`, () => `(() => ${name()})()`, () => `${name()} + 1`)
  const guard = s => `try { ${s} } catch (e) { log(e.name) }`
  const block = d => `{ ${r.times(1 + r.int(4), () => statement(d - 1)).join('\n')} }`
  // Names that a scope declares only once
  function lexical(d) {
    const list = names.filter(() => r.chance(0.35))
    const lines = r.times(1 + r.int(3), () => statement(d - 1))
    for (const n of list) lines.splice(r.int(lines.length + 1), 0, r.any(
      () => `let ${n} = ${value()};`,
      () => `const ${n} = ${value()};`,
      () => `let ${n};`,
      () => `class ${n} { static x = typeof ${n} }`,
      () => `let [${n} = ${value()}] = [];`))
    return `try { ${lines.join('\n')} } catch (e) { log(e.name) }`
  }
  function statement(d) {
    if (d <= 0) return r.any(() => guard(`log(${value()});`), () => guard(`${name()} = ${value()};`), () => guard(`${name()}++;`))
    return r.any(
      () => guard(`log(${value()});`),
      () => guard(`${name()} = ${value()};`),
      () => guard(`later.push(() => ${value()});`),
      () => guard(`later.push(() => { ${name()} = ${value()}; return ${name()} });`),
      () => lexical(d),
      () => lexical(d),
      () => lexical(d),
      () => { const n = name(); return guard(`for (let ${n} = 0; ${n} < 3; ${n}++) { later.push(() => ${n}${r.pick(['', '++', ' + 1'])}); ${statement(d - 1)} if (count++ > 300) break }`) },
      () => guard(`for (const ${name()} of [1, 2]) ${block(d)}`),
      () => guard(`for (let [${name()}] in {xy: 1, zw: 2}) ${block(d)}`),
      () => `try { throw [${value()}] } catch ([${name()}]) ${block(d)}`,
      () => `try { throw 4 } catch (${name()}) ${block(d)}`,
      () => guard(`switch (${r.int(3)}) { case 0: let ${name()} = 1; case 1: ${statement(d - 1)} default: ${statement(d - 1)} }`),
      () => guard(`eval(${JSON.stringify(statement(d - 1))});`),
      () => guard(`(0, eval)(${JSON.stringify(`typeof ${name()}`)});`),
      () => guard(`log(eval(${JSON.stringify(value())}));`),
      () => strict ? ';' : guard(`with ({${name()}: ${value()}, get ${name()}() { return 'w' }}) ${block(d)}`),
      () => strict ? ';' : guard(`with ({${name()}: 3, [Symbol.unscopables]: {${name()}: true}}) ${block(d)}`),
      () => functions++ < 6 ? fn(d - 1) : ';')
  }
  function fn(d) {
    const parameters = names.filter(() => r.chance(0.4)), f = r.name('f')
    const simple = strict || r.chance(0.5)
    const list = parameters.map(p => simple ? p : r.any(() => p, () => `${p} = ${value()}`, () => `[${p}] = [${value()}]`, () => `${p} = (later.push(() => ${name()}), 5)`))
    const locals = r.times(r.int(3), () => `var ${name()}${r.pick(['', ` = ${value()}`])};`)
    const extra = r.pick(['', 'log(arguments.length, arguments[0]);', 'arguments[0] = 7;', `if (typeof arguments === 'object') later.push(() => arguments[0]);`])
    const text = r.any(
      () => `function ${f}(${list.join(', ')})`,
      () => `const ${f} = (${list.join(', ')}) =>`)
    const args = r.times(r.int(5), value).join(', ')
    return `${text} { ${guard(extra)} ${locals.join(' ')} ${r.times(2 + r.int(3), () => statement(d)).join('\n')} return [${parameters.join(', ')}] }
${guard(`for (let z = 0; z < ${r.pick([1, 1, 3, 80])}; z++) log(${f}(${args}));`)}`
  }
  return `{ let logged = 0, count = 0; const later = [];
const log = (...v) => { if (logged++ < 300) show(...v.map(x => typeof x === 'object' && x && !Array.isArray(x) ? 'object' : x)) };
(function () { ${strict ? "'use strict';" : ''}
var a = 'a', b = 'b'; let c = 'c';
${r.times(3, () => fn(3)).join('\n')}
})();
for (let i = 0; i < 3; i++) for (const f of later.slice(0, 60)) try { log(f()) } catch (e) { log(e.name) }
}
`
}
