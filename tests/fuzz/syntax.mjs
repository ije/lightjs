// Valid snippets with a token removed, replaced or swapped. Both engines must accept
// or reject the same programs.
const snippets = [
  'let [a, {b = 1, ...c}, ...d] = [1, {x: 2}, 3];', 'var {a, b: {c} = {c: 3}} = {a: 1};', '({a: x.y, b: x[0], ...x.z} = {a: 1});', '[x.a, x.b = 2, ...x.c] = [1];',
  'async function f(a, b = await1) { for await (const x of a) await x; }', 'function* g() { const x = yield* [1]; yield; yield x ? yield 1 : 2 }',
  'async function* h() { yield await 1; return }', 'const f = async (a, {b}) => await a;', 'const f = async x => x;', '((a, b = 2, ...c) => { return a })(1);',
  'class A extends B { #x = 1; static #y; get #z() { return this.#x } static { this.#y = 2 } m() { return #x in this } }',
  'class C { static async *[x]() {} static = 1; get; set; async; "constructor"() {} get a() { return 1 } set a(v) {} }',
  'label: for (var i = 0; i < 2; i++) { if (i) continue label; else break label }', 'for (let of of [1]) ;', 'for (const x in {a: 1}) { }', 'for (var i = 0 in {}) ;', 'for (let i, j = 0; j < 1; j++) ;',
  'switch (1) { case 1: let q = 1; break; default: function w() {} }', 'try { x } catch { y } finally { }', 'try { } catch ({a, b}) { let c }', 'do x++; while (0) y;',
  'if (1) function f() {} else ;', 'x = a ? b : c ? d : e;', 'x = a ?? b;', 'x = (a && b) ?? c;', 'x = a || b && c;', 'x = -(1) ** 2;', 'x = (-1) ** 2;', 'x ??= y ||= 1;', 'x = a?.b?.[c]?.(d).e;', 'delete x?.a;', 'x = new a.b(1)(2);', 'x = new new a()();', 'x = new.target;',
  'x = `a${1}b${`c${2}`}`;', 'x = String.raw`\\u${1}\\xg`;', 'x = /[/]\\/(?<a>b)/giu.test("a") / 2;', 'x = a / b / c;', 'x\n++\ny', 'x = a\n(b)', 'return', 'throw\n1', 'x = {get a() { return 1 }, set a(v) {}, async b() {}, *c() {}, async *d() {}, [e]: 1, "f": 2, 3: 4, g, __proto__: null};',
  'x = {a = 1};', 'x = {__proto__: 1, "__proto__": 2};', '"use strict"; x = 010;', 'function f() { "use strict"; with (a) b }', 'function f(a, a) { }', '(a, a) => 1;', 'function f(a = 1) { "use strict" }', 'x = 1_000 + 0b11 + 0o17 + 0xfn;', 'x = 08.5;', 'x = "\\08\\u{41}";',
  'let let_ = 1; var yield_, async, of, get, set, static_;', 'var await = 1, yield = 2, let = 3;', 'let\nx1 = 1', 'async\nfunction f() {}', 'async () => { await\n1 }', '{ using a = null; }', 'async () => { await using a = null; for (using b of []) ; }', 'for (using of of []) ;',
  'if (a) { let b } else { const b = 1 }', 'let a1; { var a2 } var a3;', '{ function a() {} function a() {} }', '{ let a; { var b } }', 'x = function* () { yield\n/ 1 };', 'x = async function await_() {};', 'x = class { static { var a; } };', '<!-- a', 'x = 1 --> 2;', 'x = \\u0061 + a\\u{62};', 'debugger;', 'x = import.meta;', 'x = (1, 2, 3);', 'x = [, , 1, ];', 'f(...a, ...b, );', 'super.x;', 'x = {m() { return super.x }};', 'break;', 'a: { break a }', 'a: a: ;', 'x = (a, b);', '(a) = 1;', '(a.b) = 1;', '[(a), (a.b)] = [];', '({a: (b)} = {});', '({a}) = 1;', 'a => {} ()', 'x = a => {}, b;', '() => {} || 1;', 'x = async (a) \n => 1;'
]
const tokens = ['(', ')', '[', ']', '{', '}', ',', ';', ':', '=', '=>', '...', '.', '?.', '?', '??', '||', '**', '*', '/', '+', '++', '-', '!', '`', '\n', 'a', 'b', '1', '"s"', '#x', 'let', 'const', 'var', 'yield', 'await', 'async', 'of', 'in', 'static', 'get', 'function', 'class', 'super', 'this', 'new', 'delete', 'typeof', 'return', 'arguments', 'eval', 'using', 'enum', 'null', 'if', 'else']
const split = /\s+|\/\[.*?\]\S*|"(?:\\.|[^"])*"|`(?:\\.|[^`])*`|#?[\w$\\]+|\.\.\.|=>|\?\?=|\?\?|\|\|=|\?\.(?!\d)|\*\*|&&|\|\||\+\+|--|./gs
// V8 accepts a call as a target in strict code, a?.#b as a target and await as a
// name or return in a static block, and rejects arguments as a label there.
const wrong = /\?\.[^;]*=(?![=>])|arguments\s*:|static\s*\{[^}]*(?:await|return)/
const target = /\)\s*(?:\*\*|>>>?|<<|\?\?|\|\||&&|[-+*/%&|^]|\+\+|--)?=(?![=>])|\)[ \t]*(?:\+\+|--)|(?:\+\+|--)[^;]*\(|for[^;]*\)\s*(?:of|in)\b/
const wraps = [s => s, s => s, s => `function w() { ${s} }`, s => `async function w() { ${s} }`, s => `function* w() { ${s} }`, s => `"use strict"; ${s}`, s => `class W { m() { ${s} } }`, s => `class W { static { ${s} } }`, s => `(a, b = () => { ${s} }) => 1`, s => `{ ${s} }`]

export default function (r) {
  const program = () => {
    const list = r.times(1 + r.int(2), () => r.pick(snippets)).join(r.pick([' ', '\n'])).match(split)
    for (let n = r.int(4); n; n--) {
      const i = r.int(list.length)
      r.any(() => list.splice(i, 1), () => list.splice(i, 0, r.pick(tokens)), () => { list[i] = r.pick(tokens) },
        () => { const j = r.int(list.length); [list[i], list[j]] = [list[j], list[i]] }, () => list.splice(i, 0, list[i]))
    }
    const text = list.join('')
    return wrong.test(text) || target.test(text) && /use strict|class/.test(text) ? '1' : target.test(text) ? text : r.pick(wraps)(text)
  }
  return `function accepts(s) {
try { new Function(s) } catch (e) { return e.name }
return true;
}
function script(s) {
try { (0, eval)('if (0) {' + s + '\\n}') } catch (e) { return e.name === 'SyntaxError' ? e.name : true }
return true;
}
${r.times(60, () => { const s = JSON.stringify(program()); return `show(${s}, accepts(${s}), script(${s}));` }).join('\n')}
`
}
