const control = String.raw`
// Random nesting of loops, labels, switch, try and finally in plain, generator and async functions.
let labels = 0
function block(d, scope) { let s = ''; for (let n = 1 + rnd(3); n--;) s += statement(d, scope); return s }
function statement(d, scope) {
  const value = 1 + rnd(90), test = '(x >> ' + rnd(6) + ' & 1)'
  const loop = scope.filter(l => l.loop), target = scope.filter(l => l.name)
  switch (d > 0 ? rnd(22) : 12 + rnd(10)) {
    case 0: return 'if ' + test + ' {' + block(d - 1, scope) + '} else {' + block(d - 1, scope) + '}'
    case 1: case 2: {
      const name = 'L' + labels++, inner = [...scope, { name, loop: true }]
      return name + ': ' + pick([
        'for (let i = 0; i < 3; i++) {' + block(d - 1, inner) + '}',
        'for (const k in { p: 1, q: 2 }) {' + block(d - 1, inner) + '}',
        'for (const v of [5, 6]) {' + block(d - 1, inner) + '}',
        '{ let w = 0; ' + name + 'w: while (w++ < 2) {' + block(d - 1, [...scope, { name: name + 'w', loop: true }]) + '} }',
        '{ let w = 0; ' + name + 'd: do {' + block(d - 1, [...scope, { name: name + 'd', loop: true }]) + '} while (w++ < 1) }'
      ])
    }
    case 3: case 4: return 'try {' + block(d - 1, scope) + '} catch (e) { t = t * 31 + e | 0;' + block(d - 1, scope) + '}'
    case 5: case 6: return 'try {' + block(d - 1, scope) + '} finally {' + block(d - 1, scope) + '}'
    case 7: return 'try {' + block(d - 1, scope) + '} catch (e) {' + block(d - 1, scope) + '} finally {' + block(d - 1, scope) + '}'
    case 8: {
      const inner = [...scope, { plain: true }]
      return 'switch (x & 3) { case 0: ' + block(d - 1, inner) + ' case 1: ' + block(d - 1, inner) + ' break; default: ' +
        block(d - 1, inner) + ' case 2: ' + block(d - 1, inner) + '}'
    }
    case 9: { const name = 'L' + labels++; return name + ': {' + block(d - 1, [...scope, { name }]) + '}' }
    case 10: case 11: return 'if ' + test + ' {' + block(d - 1, scope) + '}'
    case 12: return 'if ' + test + ' throw ' + value + ';'
    case 13: return 'if ' + test + ' return ' + value + ';'
    case 14: return target.length ? 'if ' + test + ' break ' + pick(target).name + ';' : ''
    case 15: return loop.length ? 'if ' + test + ' continue ' + pick(loop).name + ';' : ''
    case 16: return scope.length && !scope.at(-1).name || loop.length ? 'if ' + test + ' ' + (loop.length && rnd(2) ? 'continue' : 'break') + ';' : ''
    case 17: return 'STEP;'
    default: return 't = t * 31 + ' + value + ' | 0;'
  }
}
const pending = []
for (let n = 0; n < 240; n++) {
  const body = block(4, [])
  const kind = n % 3
  const source = 'let t = 0; ' + ['function', 'function*', 'async function'][kind] + ' g(x) {' +
    body.replace(/STEP;/g, ['t ^= x;', 't = t * 31 + (yield t) | 0;', 't = t * 31 + await x | 0;'][kind]) + '}\n' + [
      'let r; try { r = g(x) } catch (e) { r = "E" + e } return t + ":" + r',
      'let r = ""; try { for (const v of g(x)) { r += v + ","; if (v % 7 == 3) break } } catch (e) { r += "E" + e } return t + ":" + r',
      'return g(x).then(r => t + ":" + r, e => t + ":E" + e)'
    ][kind]
  let f
  try { f = Function('x', source) } catch (e) { add('invalid ' + n); continue }
  for (let i = 0; i < 400; i++) kind == 2 ? pending.push(f(i & 63)) : add(f(i & 63))
}
Promise.all(pending).then(all => { add(all.join()); done() })
`

export default { control }
