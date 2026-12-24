const scale = String.raw`
// Repeated calls share a name but must look up the callee each time.
add(Function('let n = 0, f = x => { n += x; f = x => n -= x };' +
  'f(1);f(2);'.repeat(5000) + '{ let f = () => n++; f();f() } return n')())
add(Function('let n = 0; with ({ get f() { return () => ++n } }) { f();f() } return n')())
add(eval('let f = x => x; f(1); (x = f(2)) => x; f(3); f(4)'))
add(eval('let x = 0; for (x = 1; x < 3; x++) x; x?.toString()'))
// Large function bodies put jumps out of the range of short branches.
const forms = [
  'if (c) {P} else {P x++}',
  'while (c-- > 0) {P if (x > 1e9) break; if (x & 1) continue; x += 2}',
  'for (var i = 0; i < 2; i++) {P}',
  'do {P} while (c-- > 0)',
  'try {P if (c) throw x} catch (e) {P x += e} finally {P}',
  'switch (c) { case 0: P case 1: P break; default: P }',
  'L: {P if (c) break L; P}',
  'for (var k in { a: 1, b: 2 }) {P if (c) break}',
  'for (var v of [1, 2]) {P if (c) continue; x += v}',
  'x = c ? E : x',
  'x = c && E',
  'x = c || E',
  'x = c ?? E',
  'x = [E, c ? E : 1].length + (() => E)()',
  'x += (function () { if (c) {P} return x })()',
  'if (c == 2) return x; P',
  'var o = { m() {P return c ? x : this }, x }; x = c ? o.m() : o.m().x'
]
for (const n of [1, 300, 5000, 40000]) {
  const P = 'x = x + 1 | 0;'.repeat(n), E = '(x' + ' + 1'.repeat(n) + ')'
  for (const form of forms) {
    const f = Function('x', 'c', form.replace(/P/g, P).replace(/E/g, E) + '; return x')
    for (let i = 0; i < 12; i++) add(f(i, i % 3) + ' ' + f(1, null))
  }
}
// Sizes that hand-written tests do not reach.
const N = 3000, list = (n, f) => Array.from({ length: n }, (v, i) => f(i))
add(Function(list(N, i => 'var v' + i + ' = ' + i).join(';') + '; return ' + list(N, i => 'v' + i).join('+'))())
add(Function(list(N, i => 'let v' + i + ' = ' + i).join(';') + '; return () => ' + list(N, i => 'v' + i).join('+'))()())
add(Function('x', 'switch (x) {' + list(N, i => 'case ' + i * 3 + ': return ' + i + ';').join('') + '} return -1')(2997))
add(Function('x', 'switch (x) {' + list(N, i => 'case "s' + i + '": x += ' + i + ';').join('') + '} return x')('s2990'))
add(JSON.stringify(Function('return {' + list(20000, i => 'k' + i + ': ' + i).join() + '}')()).length)
add(Function('return [' + list(100000, i => i % 7 ? i : '').join() + ']')().length)
add(Function('return "' + 'ab\\n'.repeat(250000) + '".length')())
add(Function('var ' + 'a'.repeat(100000) + ' = 5; return ' + 'a'.repeat(100000))())
add(Function(list(N, i => 'function f' + i + '() { return ' + i + ' }').join(';') + '; return f2999() + f0()')())
add(Function('return [' + list(100000, i => 'function () { return ' + i + ' }').join() + ']')()[99999]())
add(Function('return ' + '(function () { return '.repeat(300) + '1' + ' })()'.repeat(300))())
add(Function('{'.repeat(2000) + 'var x = 3' + '}'.repeat(2000) + '; return x')())
add(Function('return ' + '['.repeat(2000) + '5' + ']'.repeat(2000))().flat(Infinity)[0])
add(Function('return ' + '{a:'.repeat(500) + '5' + '}'.repeat(500))().a.a.a.a !== undefined)
add(Function('x', 'return ' + 'x ? 1 : '.repeat(5000) + '2')(0))
add(Function('x', 'return x' + '.x'.repeat(100) + '.x()[0]'.repeat(1000))((() => { const o = () => o; return o.x = o[0] = o })()) !== undefined)
add(Function('x', 'return x' + '?.()'.repeat(3000))(function f() { return f }) !== undefined)
add(Function('x', 'return \x60' + '$' + '{x}-'.repeat(3000) + '\x60.length')(7))
add(Function('f', 'a', 'return f(' + list(250, i => i).join() + ') + new f(...a, ...[' + list(N, i => i).join() + ']).n')(function () { return this.n = arguments.length }, list(1000, i => i)))
add(Function('return (0, ' + '1,'.repeat(100000) + ' 2)')())
add(Function('return ' + '9'.repeat(5000) + ' + 0.' + '1'.repeat(5000))())
add(Function('return /' + list(20000, i => 'w' + i).join('|') + '/.exec("xw19999")[0]')())
add(Function('class C {' + list(N, i => 'm' + i + '() { return ' + i + ' } static s' + i + ' = ' + i + '; #p' + i + ' = ' + i + '; f' + i + ' = this.#p' + i + ';').join('') +
  '} return new C().m2999() + C.s2999 + new C().f2999 + Object.keys(new C).length')())
add(Function('x', list(500, i => 'L' + i + ': ').join('') + 'for (;;) { if (x) break L0; x++ } return x')(0))
add(Function(list(300, i => 'for (var i' + i + ' = 0; i' + i + ' < 1; i' + i + '++) {').join('') + 'var deep = 1' + '}'.repeat(300) + '; return deep')())
add(Function('return ' + list(300, i => 'x' + i + ' => ').join('') + list(300, i => 'x' + i).join('+'))()(1)(2) !== undefined)
add(Function('"use strict"; var a = [' + list(1000, i => '{ a: [' + i + ', { b: "' + i + '" }] }').join() + ']; return a.map(({ a: [x, { b }] }) => x + b).join("").length')())
done()
`

const syntax = String.raw`
// Cut and mutate valid sources. Both engines must accept the same programs.
const lines = [
  'var a = 1, b = [1, 2, ...[3]], {c, d: [e = 2, ...f], ...g} = {d: []}',
  'let h = a ?? b?.[0]?.(1) ?? (a || b && !c)',
  'const i = async function* (x = 1, {y}, [z], ...w) { yield* await x; for await (const q of w) yield q }',
  'label: for (var j = 0, k; j < 3; j++) { if (j) continue label; else break label }',
  'class A extends (B = Object) { static #p = 1; #q; static { this.r = #p in this } get [a]() { return super.x } static async *m() {} constructor() { super() } "x"() {} 1() {} set s(v) {} }',
  'var r = /[/\\]]+(?<n>a)\\k<n>|\\//gu.test(a / b / c), t = a++ / 2, u = \x60a$' + '{\x60b$' + '{c}\x60}d$' + '{{}}\x60',
  'try { throw new Error } catch ({message}) { } finally { }',
  'switch (a) { case 1: default: case 2: { break } }',
  'do x => x; while (0)',
  'if (a) function fn() {} else ;',
  'a = b ? c => d : (e, f) => ({ g, h: 1, [i]: 2, j() {}, get k() { return 1 }, async l() {}, *m() {}, ...n })',
  'var o = new.target, p = new A()(), q = new A.B\x60c\x60, s = typeof void delete a.b, v = a ** -b ** c',
  'with (a) b; debugger; ;',
  'x = a\n++b\ny = a /re/g',
  'var let = 1, yield = 2, async = 3, of = 4, get = 5, static = 6, await = 7',
  'for (async of => 1; 0;) ; for (let in {}) ; for (var of of []) ; for (let [a2] of []) ; for (const k2 in a) ;',
  '0b101 + 0o17 + 0xFFn + 1_000.5e-3 + .5 + 5..toString() + 08.5 + 0777',
  '"\\u{1F600}\\x41\\101\\\ncontinued" + \'\\0\'',
  'var \\u0061b = 1, \u212e = 2, a\\u{62}c = 3',
  'a = b\n(c)\na = function () {}\n/x/g',
  'async () => await 1; async x => { await x }; async function f2() { for await (x of y) ; }',
  'function* g2() { const x = yield; yield yield 1; return yield* g2() }',
  '({ a, b = 1, ...c } = d); [a, [b], , ...c] = d; ({ a: [b.c, d[e]] = [] } = f)',
  'if (a) ; else if (b) { } else c',
  'new class { static async *[Symbol.iterator]() {} }',
  'x = a ? b : c ? d : e, y = (a, b), z = a in b instanceof c',
  'x = { if: 1, class: 2, new: 3 }.if + a.class + a?.new',
  'x = a?.b?.[c]?.(d); x ||= 1; y &&= 2; z ??= 3; x **= 2; x >>>= 1',
  'a\n<!-- comment\n--> comment\nb',
  'function f3(a, a) { var arguments, eval; delete a; 010; "\\08" } return'
]
const ok = s => { try { Function(s); return 1 } catch (e) { return e instanceof SyntaxError ? 0 : e.name } }
const all = lines.join('\n')
for (let i = 0; i <= all.length; i++) add(ok(all.slice(0, i)) + ' ' + i)
const tokens = ['(', ')', '{', '}', '[', ']', ';', ',', '=>', '=', '...', '?.', '\x60', '$' + '{', '/', '*', 'async ', 'await ', 'yield ', 'let ', 'static ',
  'get ', 'of ', 'in ', '#x', '\n', '"', "'", '\\', '?', ':', '.', '++', '**', '0', 'x', 'function ', 'class ', 'new ', 'super', 'this', 'return ',
  'break ', 'continue ', 'var ', 'const ', 'for ', 'if ', 'else ', '!', '<', '//', '/*', '*/', '\u2028', 'eval', 'arguments', 'import', 'enum ',
  'extends ', 'case ', 'default', 'typeof ', 'delete ', 'null', '1n', '.5', '0x', '\\u0061', '#', '@', '-->', '<!--', '&&=', '??', '|']
for (let i = 0; i < 40000; i++) {
  let s = pick(lines)
  for (let n = 1 + rnd(2); n--;) {
    const p = rnd(s.length + 1), q = p + rnd(4)
    switch (rnd(5)) {
      case 0: s = s.slice(0, p) + s.slice(q); break
      case 1: s = s.slice(0, p) + pick(tokens) + s.slice(p); break
      case 2: s = s.slice(0, p) + pick(tokens) + s.slice(q); break
      case 3: s = s.slice(0, p) + s.slice(q, q + 9) + s.slice(p, q) + s.slice(q + 9); break
      default: s = s.slice(0, p) + s.slice(p, q + 5) + s.slice(p)
    }
  }
  if (rnd(4) == 0) s = '"use strict"; ' + s
  if (rnd(9) == 0) s = pick(['async function f() {', 'function* f() {', 'class C extends D { constructor() {', '() => {', 'class C { static {']) + s + '}}'
  // V8 accepts a call as an assignment target.
  if (/\)\s*(?:=(?![=>])|[-+*\/%&|^]=|\*\*=|<<=|>>>?=|&&=|\|\|=|\?\?=|\+\+|--)/.test(s)) continue
  if (/use strict|class/.test(s) && /(?:\+\+|--)[\s(]*[\w$.]+\s*\(/.test(s)) continue
  // V8 has no decorators.
  if (s.includes('@') && s.includes('class')) continue
  add(ok(s) + ' ' + JSON.stringify(s))
}
done()
`

export default { scale, syntax }
