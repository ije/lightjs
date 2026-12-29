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
  // Direct eval in code that is hot before it runs, or never runs. It declares
  // names around the machine code and reads and writes all others.
  function hotEval() {
    const shown = s => `try { ${s} } catch (e) { hotLog(e.name ?? e) }`
    const f = r.name('hot'), own = r.chance(0.3) ? "'use strict'; " : ''
    const evaluated = () => r.any(
      () => `var ${name()} = ${r.int(50)}`,
      () => `var ${name()}`,
      () => `${name()} = i`,
      () => `u += i`,
      () => `u + p`,
      () => `arguments[0] = i; arguments.length`,
      () => `function ${name()}() { return i }`,
      () => `late.push(() => ${name()} + i)`,
      () => `delete ${name()}`,
      () => `typeof ${name()}`,
      () => `throw ${r.pick(['i', 'new RangeError(i)'])}`,
      () => `let ${name()} = i; ${name()}`)
    const when = () => r.any(() => 'i === m', () => 'i === m', () => 'i < 0', () => `(i & 31) === ${r.int(40)}`, () => `i > m`)
    const call = () => r.any(() => `eval(${JSON.stringify(evaluated())})`, () => `eval(...[${JSON.stringify(evaluated())}])`)
    const step = () => r.any(
      () => `u = u * 3 + g${r.int(3)} | 0;`,
      () => `t = '' + typeof ${name()} + ${name()};`,
      () => `g${r.int(3)} = u & 7;`,
      () => `g${r.int(3)} += 2;`,
      () => `${name()} = i;`,
      () => `u = u + Math.abs(i - p) | 0;`,
      () => `if (${when()}) ${call()};`,
      () => `if (${when()}) t = ${call()};`,
      () => `if (${when()}) try { ${call()} } catch (e) { t = e.name ?? e }`,
      () => `u = u + inner(i) | 0;`)
    const body = `let u = 0, t; ${r.pick(['', 'const q = p + 1; '])}const inner = v => v + (${r.pick(['p', 'g0', 'g1'])} | 0);
for (${r.pick(['let', 'var'])} i = 0; i < n; i++) { ${r.times(2 + r.int(4), step).join('\n')} if (${when()}) ${call()}; }
return [u, t, p, arguments.length, typeof a, typeof b, typeof c, typeof d]`
    const text = r.any(
      () => `function ${f}(p, n, m) { ${own}${body} }`,
      () => `const ${f} = function (p, n, m) { ${own}return (() => { ${body} })() }`,
      () => `function ${f}(p, n, m) { ${own}const it = (function* (p, n, m) { ${body.replace('u = u * 3', 'u = (yield u) * 3')} })(p, n, m); let v; do v = it.next(1); while (!v.done); return v.value }`,
      () => `class ${r.name('Base')} { constructor(p) { this.p = p } }
class ${f}C extends Object { constructor(p, n, m) { if (n > ${r.int(100)}) eval('p += 1; ${r.pick(['', `var ${name()} = 3`])}'); ${r.pick(['super()', "eval('super()')"])}; this.v = (() => { ${body} })() } }
const ${f} = (p, n, m) => new ${f}C(p, n, m).v`)
    return `${text}
${shown(`for (let z = 0; z < ${r.pick([30, 60])}; z++) { const v = ${f}(z, ${r.pick([40, 90])}, z > ${r.pick([5, 25])} ? z : -1); if (z % 5 === 0 || z > 25) hotLog(v) }`)}
${shown(`${f}(1, 2000, ${r.pick([-1, 1900])}); hotLog(${f}(2, 3000, 2990))`)}`
  }
  // The left reference is resolved, and its value read, before the right side
  // runs eval. V8 resolves names of an outer scope or an object environment
  // again for the store, so code that evals a declaration owns the name here,
  // and not as a parameter beside a default value.
  function evalOrder() {
    const v = r.name('v'), f = r.name('order'), declares = r.chance(0.5)
    const text = declares
      ? r.pick([`var ${v} = 50`, `if (1) { var ${v} = 50 }`, `function ${v}() {}`, `let ${v} = 9; ${v} = 8`])
      : r.pick([`${v} = 50`, `${v}++`, `delete ${v}`])
    const e = `(go && ${r.pick(['eval', 'eval', '(0, eval)', ...(declares ? [] : ['(() => eval', '(0, eval)'])])}`
    const run = `${e}(${JSON.stringify(text)})${e.includes('=>') ? ')()' : ''})`
    const n = r.int(9), op = r.pick(['+', '-', '*', '**', '&', '??', '&&', '||', ''])
    const use = () => r.any(
      () => `${v} ${op}= (${run}, ${n})`,
      () => `${v} = ${v} + (${run}, ${n})`,
      () => `${v} += ${v} + (${run}, ${v})`,
      () => `out.push(${v}++ + (${run}, ${v}))`,
      () => `out.push([${v}, ${run}, ++${v}, ${v}])`,
      () => `[${v}] = [(${run}, ${n})]`,
      () => `[${v} = (${run}, ${n})] = []`,
      () => `({[(${run}, 'k')]: ${v}} = {k: ${n}})`,
      () => `for ([${v} = (${run}, ${n})] of [[], [2]]);`,
      () => `${run}; out.push(typeof ${v}); ${v}--`)
    const body = `try { ${r.times(1 + r.int(2), use).join('; ')}; out.push(${v}) } catch (e) { out.push(e.name) }`
    const own = r.any(
      () => `function ${f}(go) { var ${v} = 1; ${body} }`,
      () => `function ${f}(go, ${v}) { ${v} ??= 1; ${body} }`,
      () => `function ${f}(go) { 'use strict'; var ${v} = 1; ${body} }`,
      () => `function ${f}(go) { { let ${v} = 1; ${body} } }`,
      () => `function ${f}(go) { for (let ${v} = 1, k = 0; k < 2; k++) { ${body} } }`,
      () => `function ${f}(go) { eval('var ${v} = 1'); ${body} }`,
      () => declares ? `function ${f}(go) { let ${v} = 1; ${body} }` : `function ${f}(go) { let ${v} = 1; (() => { ${body} })(); out.push(${v}) }`)
    const call = r.any(
      () => `${own}\nfor (let i = 0; i < ${r.pick([2, 60, 400])}; i++) { out = []; ${f}(false) } show(out); out = []; ${f}(true); show(out);`,
      () => `var ${v} = 1; go = true; out = []; ${body} show(out);`,
      () => `var ${v} = 1; out = []; for (let i = 0; i < ${r.pick([3, 300])}; i++) { go = i === 2; ${body} if (out.length > 40) out.length = 9; if (String(${v}).length > 40) ${v} = 1 } show(out);`)
    return `try { ${call} } catch (e) { show(e.name) }`
  }
  // Bindings of loops that a closure or an eval holds only in some iterations.
  // The others can use their cells again.
  function loopCells() {
    const f = r.name('loop'), vars = []
    const any = () => r.pick([...vars, 's'])
    const when = () => r.pick([`i === ${r.int(40)}`, 'i < 0', '(i & 63) === 5', 'i === at', 'i === n - 1', 'i > at + 90', 'true'])
    const make = () => {
      const v = any(), w = any()
      return r.pick([`() => ${v}`, `() => ${v} + ',' + ${w}`, `() => ${v}++`, `() => [${v} += 2, ${w}] + ''`, `function () { return eval('${v} + 1') }`])
    }
    const step = () => r.any(
      () => `s = (s * 3 + ${any()}) | 0;`,
      () => `s ^= ${any()};`,
      () => `if (${when()}) keep(${make()});`,
      () => `if (${when()}) eval(${JSON.stringify(r.any(() => `keep(${make()})`, () => `${any()} += 3`, () => `s ^= ${any()}`))});`,
      () => `if (${when()}) { ${any()} += 7; keep(${make()}); s++ } else ${any()}--;`,
      () => `if (${when()}) continue;`,
      () => `if (i > at + 200) break;`,
      () => `if (${when()}) { class C { static x = keep(${make()}); [(keep(${make()}), 'k')]() {} } }`,
      () => `if (${when()}) try { late; } catch (e) { keep(() => e.name) }`,
      () => `try { ${when()} && keep(() => { try { return late } catch (e) { return e.name } }) } finally { s++ }`,
      () => r.chance(0.5) ? 'yield s;' : ';')
    const block = d => {
      const v = r.name('b'), size = vars.length
      const before = step(), first = `${r.pick(['let', 'let', 'const'])} ${v} = [${any()} | 0];`
      const second = r.name('b'), next = `let ${second} = ${r.pick(['i', 's', `${any()}`])} | 0;`
      vars.push(second)
      const inner = d ? loop(d - 1) : ''
      const text = `if (fuel-- < 0) break; ${before} ${first} ${next} ${r.times(1 + r.int(4), step).join('\n')} ${inner} ${step()} ${v}[0]++; if (${when()}) keep(() => ${v}[0]++);`
      vars.length = size
      return text
    }
    const loop = d => {
      const v = r.name('i'), size = vars.length
      const count = r.pick([2, 3, 5])
      const head = r.any(
        () => `for (let ${v} = 0; ${v} < ${count}; ${v}++)`,
        () => `for (let ${v} = 0, q = () => ${v}; ${v} < ${count}; ${v}++, s ^= q())`,
        () => `for (let ${v} of [1, i, 3])`,
        () => `for (let ${v} in {1: 1, 2: 2})`,
        () => `for (const [${v} = 2] of [[], [s]])`)
      if (!head.startsWith('for (const')) vars.push(v)
      const text = `${head} { ${block(d)} }`
      vars.length = size
      return text
    }
    vars.push('i')
    const body = `let s = 1; for (let i = 0; i < n; i++${r.pick(['', '', `, ${when()} && keep(() => i++)`])}) { ${block(r.int(3))} let late = 1 } return s`
    const text = body.includes('yield') || r.chance(0.1)
      ? `function ${f}(n, at) { const it = (function* () { ${body} })(); let v; do v = it.next(); while (!v.done); return v.value }`
      : `function ${f}(n, at) { ${body} }`
    return `${text}
try { for (let z = 0; z < 30; z++) { fuel = 200; ${f}(20, -1) } for (const [n, at] of [[5, 2], [300, 250], [3000, 2900], [9, 8]]) { kept.length = 0; fuel = 9000; show(${f}(n, at)); for (let z = 0; z < 2; z++) show(kept.map(f => f()).join()) } } catch (e) { show(e.name) }`
  }
  const cells = r.chance(0.3) ? `{ let fuel; const kept = [], keep = f => { if (kept.length < 40) kept.push(f); else kept[39] = f };
${r.times(2, loopCells).join('\n')} }` : ''
  const hot = r.chance(0.3) ? `{ let shown = 0; const late = [], hotLog = v => { if (shown++ < 60) show(v) };
var g0 = 1, g1 = 2, g2 = 3, a = 1, b = 2, c = 3, d = 4; try { ${r.times(2, hotEval).join('\n')} } catch (e) { show(e.name) }
for (const f of late.slice(0, 40)) try { hotLog(f()) } catch (e) { hotLog(e.name) } }` : ''
  const order = r.chance(0.3) ? `var out = [], go; ${r.times(4, evalOrder).join('\n')}` : ''
  return `${hot}
${order}
${cells}
{ let logged = 0, count = 0; const later = [];
const log = (...v) => { if (logged++ < 300) show(...v.map(x => typeof x === 'object' && x && !Array.isArray(x) ? 'object' : x)) };
(function () { ${strict ? "'use strict';" : ''}
var a = 'a', b = 'b'; let c = 'c';
${r.times(3, () => fn(3)).join('\n')}
})();
for (let i = 0; i < 3; i++) for (const f of later.slice(0, 60)) try { log(f()) } catch (e) { log(e.name) }
}
`
}
