// Calls that the JIT can inline: missing, default and extra arguments, receivers,
// closures, and exits from inlined functions after a change of types. The
// arguments object is mapped to simple parameters of sloppy functions.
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
      () => `Reflect.apply(${f.name}, O, [${list.join(', ')}])`,
      () => `${f.name}(...[${list.join(', ')}])`,
      () => `O.${f.name}(${list.join(', ')})`,
      () => `O.${f.name}?.(${list.join(', ')})`,
      () => `new ${f.name}(${list.join(', ')}).a0`,
      () => `Reflect.construct(${f.name}, ${r.pick([`[${list.join(', ')}]`, `{length: ${r.int(3)}, 0: ${a()}}`])}).a0`,
      () => `Reflect.apply(${r.pick([f.name, `${f.name}.bind(O, 1)`, `new Proxy(${f.name}, {})`, 'O'])}, ${r.pick(['O', 'null', '5'])}, ${r.pick([`[${list.join(', ')}]`, `[${a()}, , 3]`, `{length: ${r.int(4)}, 0: ${a()}, 1: 4}`, 'null', '"st"'])})`,
      () => `(count & ${r.pick([0, 1, 256])} ? ${r.pick(['null', 'undefined', '5'])} : ${f.name})?.(${list.join(', ')})`)
  }
  function define() {
    const count = r.int(4), name = r.name('f')
    calls = 0
    const simple = r.chance(0.5)
    const list = r.times(count, i => simple ? `p${i}` : parameter(i))
    const names = [...r.times(count, i => `p${i}`), 'g', 'this?.q']
    if (r.chance(0.2)) names.push('arguments.length')
    if (r.chance(0.15)) names.push('arguments[1]')
    if (r.chance(0.15)) names.push('arguments[0]', `arguments[${count ? 'p0' : 'arguments[0]'}]`)
    const mapped = r.chance(0.3)
    if (mapped) names.push('arguments[0]', 'arguments[2]', 'arguments.length', 'arguments[KEY]')
    if (r.chance(0.15)) {
      list.push('...rest')
      names.push('rest.length', 'rest[0]')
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
      () => mapped && count ? `p${r.int(count)}${r.pick(['++', '--', ' += 1', ' += "x"'])};` : ';',
      () => mapped ? r.any(
        () => `g = arguments[KEY]; ${count ? `g = p${r.int(count)};` : ''}`,
        () => `for (let i = 0; i < arguments.length; i++) { g = arguments[i]; ${count ? `p${r.int(count)} = i;` : ''} }`,
        () => `for (var i = 0; i < arguments.length; i++) g = String(g) + typeof arguments[i];`,
        () => count ? `if (KEEP) KEEP[${r.int(3)}] = ${r.pick(['"kept"', '8'])};` : ';',
        () => r.chance(0.4) ? r.pick(['arguments[0] = 5;', 'arguments[1] = "w";', 'delete arguments[0];', 'KEEP = arguments;', 'arguments.length = 1;',
          'g = [].slice.call(arguments).length;', 'g = LIST.apply(this, arguments);']) : ';') : ';',
      () => `try { if (${expression(names, 0)} === 7n) throw 1 } catch { count++ }`))
    const strict = simple && !list.includes('...rest') && r.chance(0.3) ? '"use strict";\n' : ''
    const text = `function ${name}(${list.join(', ')}) {\n${strict}${lines.join('\n')}\nreturn ${expression(names, 2)};\n}\nO.${name} = ${name};`
    functions.push({ name, count }) // Only later functions call it.
    return text
  }

  // Calls that need more stack than there is. The engines have other limits, so
  // a call may also pass.
  const large = () => {
    const count = r.pick([60000, 245000, 500000, 1000000])
    const callee = r.pick(['(...p) => p.length', 'function () { return arguments.length }', 'function (p0) { "use strict"; return p0 + many.length - 1 }',
      'function () { this.length = arguments.length }', 'class { constructor(...p) { this.length = p.length } }'])
    const way = callee[0] === '(' ? 'f(...many)' : callee.includes('this') ? r.pick(['new f(...many).length', 'Reflect.construct(f, many).length'])
      : r.pick(['f(...many)', 'f.apply(null, many)', 'Reflect.apply(f, null, many)', 'f.bind(null, ...many)()'])
    const locals = r.times(r.pick([10, 400, 3000]), i => `v${i} = d + ${i}`)
    const again = r.pick(['deep(d + 1)', '[d + 1].map(deep)[0]', 'deep.apply(null, [d + 1])', 'deep(...[d + 1])'])
    return `const many = new Array(${count}).fill(1), f = ${callee};
let passed; try { passed = ${way} === many.length } catch (e) { passed = e.name === 'RangeError' }
show(passed);
function deep(d) { let ${locals.join(', ')}; return ${again} + v${locals.length - 1} }
for (let i = 0; i < 3; i++) try { deep(0) } catch (e) { show(e.name) }
`
  }

  const text = r.times(2 + r.int(4), define).join('\n')
  const go = r.times(2, () => {
    const f = r.pick(functions)
    const constant = () => r.pick(values)
    return `run((a, b) => ${call(f, [], () => r.pick(['a', 'b', constant()]))}, ${constant()}, ${constant()}, ${constant()});`
  }).join('\n')
  return `var g = 0, count = 0, q = 5;
const O = {q: 1};
var KEY = 1, KEEP;
const LIST = function (a, b) { return typeof a + typeof b + arguments.length };
${r.chance(0.3) ? `Object.defineProperty(Object.prototype, ${r.pick(['"peek"', '"7"'])}, { configurable: true, get() {
  if (Object.prototype.toString.call(this) !== '[object Arguments]') return;
  KEEP = this; this[0] = 'peeked'; if (count & 1) delete this[1]; return this.length } });` : ''}
${text}
function run(f, x, y, z) {
let last;
const step = (a, b) => { try { return f(a, b) } catch (e) { return e.name } };
for (let i = 0; i < ${r.pick([200, 2000])}; i++) { g = 0; last = step(x, i) }
show(last, count, g);
KEY = ${r.pick(['1', '"peek"', '"peek"', '"1"', '7', '-1', '1.5', '"callee"', '"length"'])};
show(step(y, x), step(z, y), step(), count, g);
for (let i = 0; i < 300; i++) { g = i & 1; last = step(i & 3 ? x : z, y) }
show(last, count, g);
}
${go}
${r.chance(0.04) ? large() : ''}`
}
