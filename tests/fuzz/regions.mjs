// Hot functions with instructions that only the interpreter runs, between values that machine code keeps in registers.
export default function (r) {
  const name = () => r.pick(['a', 'b', 'c']), local = () => r.pick(['x', 'y', 'z', 'n']), num = () => r.pick(['n', 'z', 'x', '1.5', '(n | 0)', 'o.a'])
  const value = () => r.any(() => local(), () => local(), () => `o.${name()}`, () => `${num()} * ${num()} + 1`, () => `(${local()} === ${local()})`, () => `u.${name()}`)
  const effect = () => r.any(
    () => `x = [${value()}, ${value()}, y].length + z;`,
    () => `y = [${r.times(1 + r.int(5), value).join(', ')}];`,
    () => `u = { [n & 1 ? '${name()}' : 'k']: ${value()}, b: ${value()} };`,
    () => `u = { get ${name()}() { return n }, b: ${value()}, ['c' + (n & 1)]: x };`,
    () => `u = {}; u.${name()} = ${value()}; u['b' + (n & 3)] = z;`,
    () => `keep = () => ${local()};`,
    () => `keep = function () { ${local()} = ${value()}; return n };`,
    () => `x = (() => ${value()})();`,
    () => `x = /${r.pick(['a+', '1', '\\\\d'])}/${r.pick(['', 'g'])}.test(String(${local()}));`,
    () => `{ const { ${name()}: q, ...rest } = o; x = q; u = rest; }`,
    () => `y = [...list, ${value()}];`,
    () => `z = Math.max(...list, n);`,
    () => `x = sum(${value()}, ...list);`,
    () => `u = new Pair(...[${value()}, y]);`,
    () => `{ class A { m() { return ${local()} } static s = ${value()} } x = new A().m(); y = A.s; }`,
    () => `x = [...(function* () { yield ${value()}; yield n })()][0];`,
    () => `for (let i = 0; i < ${1 + r.int(4)}; i++) { const v = ${value()}; keep = () => [i, v]; z += i; }`,
    () => `for (let i = 0; i < ${1 + r.int(4)}; i++) { keep = () => i; if (n % 3 === 0) { i++; } z += keep(); }`,
    () => `for (const k in o) { count++; z += k.length; if (n % 7 === 0) break; }`,
    () => `for (const k in ${r.pick(['o', 'u', 'y', 'list'])}) { count++; if (k === '${name()}') { ${r.pick(['continue', 'break', 'z += 1', 'delete o.' + name()])}; } x = o[k]; z += ${r.pick(['1', 'k.length', '(o[k] | 0)'])}; }`,
    () => `for (const k in o) { count++; ${r.pick(['keep = () => k', 'y = k', 'o[k] = ' + value(), 'u = [k, z]'])}; ${r.any(() => '', () => `for (const j in ${r.pick(['o', 'list'])}) { if (j > k) z += ${num()}; }`, () => `for (let i = 0; i < n % 4; i++) z += i;`, () => `if (n % 9 === 0) return k;`)} }`,
    () => `for (x in o) z++;`,
    () => `for (const v of ${r.pick(['list', 'list', '[x, 2, n]', '[1, , 3]', 'new Map([[1, n], [2, z]])', "'a\u{1F600}b'", 'list.values()', 'steps(n)'])}) { count++; ${r.pick(['z++', 'x = v', 'keep = () => v', 'y = [v, z]', 'z += v | 0'])}; ${r.any(() => '', () => `if (n % ${2 + r.int(6)} === 0) ${r.pick(['break', 'continue', 'return v', 'throw [z]'])};`, () => `for (const w of list) z += w;`, () => `for (const k in o) z += k.length;`, () => `if (v === ${r.int(4)}) { ${effect()} }`)} }`,
    () => `try { for (const v of steps(3)) { count++; z += v; if (n % ${2 + r.int(5)} === 0) throw [v] } } catch (e) { y = e.length }`,
    () => `for (const [p, q] of Object.entries(o)) { count++; x = p; z += q | 0; }`,
    () => `for (const v of new Set([${local()}, 3, n & 1])) { count++; if (typeof v === 'number') z += v; if (n % 5 === 0) continue; x = v; }`,
    () => `if (Brand.has(${r.pick(['o', 'brand', 'brand'])})) x = 7;`,
    () => `if (n % ${3 + r.int(400)} === 0) throw [${value()}, z];`,
    () => `try { x = [${value()}, y]; if (n % ${2 + r.int(5)} === 0) throw x; u = { [n & 1]: x } } catch (e) { y = e.length } finally { z++; }`,
    () => `o.${name()} = ${value()};`,
    () => `x = ${value()}; z = ${num()} - 1;`)
  const statement = depth => r.any(effect, effect, effect,
    () => `if (n % ${2 + r.int(6)} === 0) { ${block(depth)} }`,
    () => `if (n > ${r.pick([30, 500, 800])}) { ${block(depth)} } else { ${block(depth)} }`,
    () => `for (let j = 0; j < ${1 + r.int(3)}; j++) { ${block(depth)} }`)
  const block = depth => r.times(1 + r.int(2), () => depth > 0 ? statement(depth - 1) : effect()).join(' ')
  const make = i => {
    const body = `let x = ${value().replace(/\b[uxyz]\b/g, 'n')}, y = o.${name()}, z = n + 1, u = o; ${r.times(2 + r.int(4), () => statement(1)).join(' ')} return ${r.pick(['[x, y, z]', 'x', 'z', '[u.a, u.b, x]', '[u, y]'])}`
    return r.any(() => `function f${i}(o, n) { ${body} }`, () => `function f${i}(o, n) { ${body} }`,
      () => `function f${i}(o, n, ...more) { ${body.replace('return ', 'z += more.length; return ')} }`,
      () => `function f${i}(o, n) { ${body.replace('return ', 'z += arguments.length + arguments[1]; return ')} }`,
      () => `const f${i} = Function('keep', 'list', 'sum', 'Pair', 'Brand', 'brand', ${JSON.stringify(`return function (o, n) { ${body.replace('return ', 'n = z; x = arguments[1]; return ')} }`)})(0, list, sum, Pair, Brand, brand)`)
  }
  return `let keep
const list = [3, 1, 2]
const sum = (...a) => { let s = 0; for (const v of a) s += typeof v === 'number' ? v : 1; return s }
let closed = 0, count = 0
function* steps(n) { try { yield 1; yield 2; if (n % 11 === 0) throw [7]; yield 3 } finally { closed++ } }
class Pair { constructor(a, b) { this.a = a; this.b = b } }
class Brand { #q = 1; static has(v) { return #q in v } }
const brand = new Brand
const text = (v, d = 0) => typeof v === 'function' ? 'function' : v === null || typeof v !== 'object' ? String(v) : d > 2 ? '..' : Array.isArray(v) ? '[' + v.map(w => text(w, d + 1)).join() + ']' : '{' + Object.entries(v).map(([k, w]) => k + ':' + text(w, d + 1)).join() + '}'
${r.times(3, make).join('\n')}
const objects = [() => ({ a: 1, b: 2.5, c: 3 }), () => ({ a: 1, b: 2.5, c: 3 }), () => ({ b: 't', a: 4, c: null }), () => ({ c: [1], a: -1 })]
for (const f of [f0, f1, f2]) {
  for (let i = 0; i < 1100; i++) {
    let v
    try { v = f(objects[i < 700 ? i & 1 : i & 3](), i) } catch (e) { v = Array.isArray(e) ? e : e.constructor.name }
    if (i < 4 || i % 61 === 0 || i > 698 && i < 706) show(text(v), closed, count, typeof keep === 'function' && i % 2 ? text(keep()) : 0)
  }
}
`
}
