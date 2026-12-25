// Run the syntax of the type annotations proposal, which Test262 does not cover.
import { spawnSync } from 'node:child_process'
import { join } from 'node:path'

const cpu = ['x64', 'x86_64'].includes(process.env.ARCH || process.arch) ? 'x64' : 'arm64'
const engine = join(import.meta.dirname, '..', 'build', cpu, 'test262')

// One program per line, with \n for its line breaks. Each sets r to true.
const good = `
let x: string = 1; r = x === 1
let x: Array<Array<number>>= [2]; r = x[0] === 2
let x: Map<string, Set<Set<number>>>= 3; r = x === 3
var a: number, b: string = 's', {c}: {c: number} = {c: 4}, [d]: [number] = [5]; r = a === undefined && b + c + d === 's45'
let x: A\\n| B\\n& C = 1; r = x === 1
let x: | A | B = 1, y: & A & B = 2; r = x + y === 3
let x: string\\n;[1].forEach(v => r = v === 1)
let x: string\\nr = x === undefined
let x: (a: number, b?: string) => void = () => 1; r = x() === 1
let x: new <T>(a: T) => Foo<T> = 2; r = x === 2
let x: <T>(a: T) => T = v => v; r = x(3) === 3
let x: { a: 1; b(): void; [k: string]: any }[] = [1]; r = x[0] === 1
let x: {a: "}", b: '{', c: \`\${ {a: "\`"} }}\`, /* } */ d: 1 } = 7; r = x === 7
let x: T extends U ? X : Y extends Z ? 1 : -2 = 7; r = x === 7
let x: \`a\${string}b\` | "s" | 5 | -1 | true | null | void | this = 7; r = x === 7
let x: keyof typeof y.z = 7; r = x === 7
let x: typeof import("m").a | import("m").B<C> | typeof a::<T>.b = 7; r = x === 7
let x: readonly string[] | unique symbol | infer = 7; r = x === 7
let x: keyof = 1, y: not[] = 2; r = x + y === 3
let x: T["a"]["b"] = 7; r = x === 7
let x: Foo.Bar.default<A> = 7; r = x === 7
let x: () =>\\nvoid = 7; r = x === 7
let x: Foo<T extends () => void>=7; r = x === 7
let x: Foo<<T>(x: T) => T> = 7; r = x === 7
for (let i: number = 0; i < 3; i++) r = i === 2
for (const x of [1 as number]) r = x === 1
try { throw 1 } catch (e: unknown) { r = e === 1 }
try { throw {a: 1} } catch ({a}: any) { r = a === 1 }
function f(a: number, b?: string, {c}: {c: 1} = {c: 3}, ...d: any[]): number { return a + c + d.length } r = f(1, 2, undefined, 4) === 5 && f.length === 2
function f(this: Foo, a: number) { return this.v + a } r = f.call({v: 1}, 2) === 3 && f.length === 1
function f(this: Foo) { return arguments.length } r = f(1, 2) === 2 && f.length === 0
function f(this) { return 1 } r = f() === 1
function f(this, a) { return a } r = f(1) === 1
function f<T, U extends Foo<T> = Bar>(a: T): a is string { return a } r = f(5) === 5
function f(a: typeof x, b: new () => void): void { return a } r = f(5) === 5
function f(a?: number, b?): asserts a is string { return a } r = f(5) === 5
function f(): asserts a { return 5 } r = f() === 5
function f(): asserts this is T { return 5 } r = f() === 5
function f(): this is T { return 5 } r = f() === 5
function f(): { a: 1 } { return 5 } r = f() === 5
function f(a: T extends U ? 1 : 2): import("x").Y { return a } r = f(5) === 5
function* g<T>(a: T): Generator<T> { yield a } r = [...g(1)][0] === 1
r = (function <T>(a: T): T { return a })(1) === 1
function f(a: number) { return a } r = f.toString() === 'function f(a: number) { return a }'
async function f<T>(a: T): Promise<T> { return a } r = f(1) instanceof Promise
const f = (a: number, b?: string): number => a; r = f(1) === 1
const f = (a: number = 5, b = 2): number => a + b; r = f() === 7
const f = (a?, b?: string) => a; r = f(1) === 1
const f = (a?) => a; r = f(1) === 1
const f = (): number => 5; r = f() === 5
const f = (a): a is string => a; r = f(5) === 5
const f = (a): A | (B) => a; r = f(5) === 5
const f = (a): (() => void) => { return a } ; r = f(5) === 5
const f = (a): (<T>(a: T) => T) => a; r = f(5) === 5
let x: ({a}: T, [b]: U) => void = 1, y: ([c]) => void = 2, z: (this: T) => void = 3; r = x + y + z === 6
let x: abstract new () => T = 1; r = x === 1
let x: T extends infer U extends string ? U : V = 1; r = x === 1
function* f() { "use strict"; const g = a => a\\n yield 5 } r = [...f()][0] === 5
async function f() { "use strict"; const g = a => a\\n await 5 } r = f() instanceof Promise
const f = (a,): number => a; r = f(5) === 5
const f = (a, ...b: number[]): number => b.length; r = f(5, 6) === 1
const f = (...b: number[]) => b.length; r = f(5, 6) === 2
const f = ({a, b = 2}: {a: 1}, [c]: [number]) => a + b + c; r = f({a: 1}, [3]) === 6
const f = <T>(a: T): T => a; r = f(5) === 5
const f = <T,>(a) => a; r = f(5) === 5
const f = (a: (b: number) => void = (c: number): number => c) => a(4); r = f() === 4
const f = async (a: number): Promise<number> => a; r = f(1) instanceof Promise
const f = async (a: number, b?): Promise<number> => a; r = f(1) instanceof Promise
const f = async (...a: any[]) => a; r = f(1) instanceof Promise
const f = async (): Promise<number> => 1; r = f(1) instanceof Promise
const f = async <T>(a: T): Promise<T> => a; r = f(1) instanceof Promise
const f = async <T extends U, V>(a: T) => a; r = f(1) instanceof Promise
const f = async <T, V>(a) => a; r = f(1) instanceof Promise
var async = 1, T = 2, x = 0; r = async < T > (x)
var async = 1, T = 2, x = 0; r = [async < T, T > (x)].length === 2
var async = 1, T = 2, x = 0; r = (1 ? async < T > (x) : 5) === true
var async = x => x; r = (1 ? async(3) : 5) === 3
r = [1].map((a: number): number => a + 1)[0] === 2
var a = 1, b = 2; r = (0 ? (a) : c => b)(1) === 2
var a = 1, b = 2; r = (0 ? (a, b) : (c) => b)(1) === 2
var a = 1; r = (1 ? (a) : 2) === 1
var a = 1; r = (1 ? 1 ? (a) : 2 : 3) === 1
var a = 1; r = (1 ? ((a): T => a) : 2)(7) === 7
r = (1 ? (a: T): T => a : 2)(7) === 7
r = (1 ? (a: T) => a : 2)(7) === 7
r = (0 ? 1 : (a): T => a)(7) === 7
r = (1 ? [(a): T => a] : 2)[0](7) === 7
r = (1 ? function() { return (a): T => a } : 2)()(7) === 7
var a = 1; switch (1) { case (a): r = true }
var a = 1; switch (1) { case (a): b => c; r = true }
var f = a => a; switch (1) { case f(1): r = true }
var x = 1 as number; r = x === 1
var x = 1 as any as number; r = x === 1
var x = [1, 2] as const; r = x[1] === 2
var x = 1 + 2 as number; r = x === 3
var x = 2; r = (x as any) < 3
var x = {a: 1}; (x as any).a = 5; r = x.a === 5
var x = 1; (x as any) = 5; r = x === 5
var x = 1; x! = 5; r = x === 5
var x = 1; x!++; r = x === 2
var x = {a: {b: 1}}; r = x!.a!.b! === 1 && x?.a!.b === 1
var x = {f() { return this.v }, v: 1}; r = x.f!() === 1 && x!.f() === 1
var a = 1\\n!a; r = a === 1
var a = 1, as = 2; a\\nas\\na; r = true
var as = 1; r = as as as === 1
var x = 1 as T ? 2 : 3; r = x === 2
var x = ("a" as string) + "b"; r = x === "ab"
function f(a) { return a } r = f::<number>(4) === 4 && [1].map::<number>(v => v)[0] === 1
class P { constructor(v) { this.v = v } } r = new P::<bigint>(4).v === 4 && new P!(1).v === 1
var o = {f(a) { return a }}; r = o?.f::<T>(4) === 4
var t = s => s[0]; r = t::<T>\`x\` === 'x'
type A = string; r = true
type A<T> = T[]\\nr = true
type A = { a: string } | (() => void)\\nr = true
type as = 1; type of = 2; r = true
type A = B extends (infer U)[] ? U : never; r = true
{ type A = 1; interface B {} r = true }
interface A<T> extends B<T>, C.D { a: string; b(): void } r = true
function f() { type A = 1; interface B {} return 1 } r = f() === 1
var type = 1; type\\nr = type === 1
var type = 1, A = 2; type\\nA = 3; r = A === 3
var type = {a: 1}; type.a = 2; type = 3; r = type === 3
var type = 1; r = (type as number) === 1; type as number; type as any as T
var type = 1; type: for (;;) break type; r = type === 1
var interface = 1, A; interface\\nA\\n{ r = interface === 1 }
var abstract = 1; abstract\\nclass A {} r = abstract === 1
abstract class A { abstract a: string; abstract b(x: number): void; abstract get c(): T; protected abstract readonly d; e() { return 1 } } class B extends A {} r = new B().e() === 1 && !('a' in new B())
var x = abstract class { a = 1 }; r = new x().a === 1
class A<T> { a: T = 1; b?: string; c!: number; d; readonly e: T = 2; private f: T; static g: T = 3; static readonly h = 4; public static i = 5 } var o = new A; r = o.a + o.e + A.g + A.h + A.i === 15 && 'b' in o && 'c' in o && 'f' in o && 'd' in o
class A { get: number = 1; set?: string; static: T = 2; async: T; readonly: T; public\\nprivate; declare; a: Foo\\nb() { return 1 } } var o = new A; r = o.get === 1 && 'set' in o && o.static === 2 && 'async' in o && 'readonly' in o && 'public' in o && 'private' in o && o.b() === 1
class A { get: T\\nfoo() { return 1 } } r = new A().foo() === 1
class A { m<T>(a: T): T { return a } n?(a?): void { return 5 } private async p<T>(): Promise<T> {} *g<T>(): T {} get v(): number { return 6 } set v(x: number) {} override o() {} static override q() { return 1 } static<T>() { return 2 } } var o = new A; r = o.m(1) + o.n() + o.v + A.q() + o.static() === 15
class A { #a: number = 1; get a(): number { return this.#a! } static #b?: T = 2; static b() { return A.#b } } r = new A().a + A.b() === 3
class A { [k: string]: any; readonly [k: number]: T; static [k: string]: T; ['x' + 1]: T = 5; [Symbol.iterator]<T>(): T { return 1 } } r = new A().x1 === 5 && Object.keys(A).length === 0
class A { constructor(public_: string, readonly?: T) { this.a = public_ } } r = new A(1).a === 1
class B<T> { } class A<T> extends B<T> implements C<T>, D.E { a = 1 } r = new A().a === 1 && A.name === 'A'
var x = class implements C { a = 1 }, y = class<T> extends (Object as any)<T> {}; r = new x().a === 1
class A { static { r = true } }
class A { override() { return 1 } abstract() { return 2 } private() { return 3 } readonly = 4 } var o = new A; r = o.override() + o.abstract() + o.private() + o.readonly === 10
var o = { a<T>(x: T): T { return x }, b?() { return 1 }, get c(): T { return 2 }, async d<T>() {}, *e(): T {}, async *f<T>(): T {}, x: 1 ? (2) : 3 }; r = o.a(1) + o.b() + o.c + o.x === 6
"use strict" as T; r = (function () { return this })() !== undefined
r = Function('a: number', 'b?: T', 'return a + b')(1, 2) === 3
r = eval('type A = 1; let x: number = 5; x as number') === 5
r = eval('5; type A = 1') === 5
function f(a) { return a! } r = f(3) === 3
function f(a: number) { a.x as T\\n return a } r = f(3) === 3
r = [((a: number) => a), ((((a: number): T => a))) ].map(f => f(1)).join() === '1,1'
var f = (a: T, b = (c: U): V => c, d: W): X => b(d); r = f(1, undefined, 3) === 3
var f = a => (b: T): U => a + b; r = f(1)(2) === 3
var x = 5, a = 1; r = (x < a as any) === false && (1 as T, 2) === 2
var x: any = 1, y = x as any\\n(2, 3); r = y === 1 || y === 3
r = ((x: number) => { return x as number })(3) === 3
"x" as T; 'use strict'; r = (function () { return this })() !== undefined
let x: a = 1 / 2 / 1; r = x === .5
using y: T = null; r = true
`
const bad = `
(a ?? (c): d => 1)
a || (c): d => 1
"a" as string + "b"
let x: = 1
let x: !!@@ hello @@ !! = "Hello"
let x: { = 1
let x: (] = 1
let x: Foo<a = 1
let x: number number = 1
let x: A || B = 1
const x: number
let {a}: T
let x: T extends U = 1
for (const x: T of []) ;
for (var x: T in {}) ;
let x: string (1)
function f(a?: number = 1) {}
function f(...a?) {}
function f(a, this: T) {}
function f(this: T = 1) {}
function f(this a) {}
({a}?: T) => 1
(this: T) => 1
(this) => 1
<T>x => x
<T>(x)
(a: number)
(a?)
(a: T, b)
(a, b?)
()
(a,)
f(a: number)
f(a?)
foo(a: T) => 1
(a): T
f(a): T
1 ? (a: T) : 2
1 ? (a,) : 2
(a: T)\\n=> 1
(a): T\\n=> 1
1 + (a: T) => 1
a ? : b
a ? , b
[a?]
[a: T]
[a, ...b?]
if (a,) ;
if (a?) ;
switch (1) { case a,: }
switch (1) { case ...a: }
switch (1) { case a, ...b: }
return_: a, ...b
x as T = 1
x as T += 1
x as T * 2
1 + x as T ** 2
x as
x as const = 1
x as T => 1
a !b
a ::b
a::<T
a: :<T>()
type A
type A = 
type = = 1
if (1) type A = 1
if (1) interface A {}
if (1) abstract class A {}
interface A
interface A extends { }
interface A extends B, { }
abstract foo
class { a: T (b) {} }
class A { a!() {} }
class A { a?: T() {} }
class A { public public a }
class A { readonly public a }
class A { static public a }
class A { override static a() {} }
class A { public static {} }
class A { abstract a = 1 }
class A { abstract a() {} }
class A { abstract static a }
class A { [k: string] }
class A { [k: string]: T = 1 }
class A { @d abstract a }
class A { @d [k: string]: T }
class A implements { }
class A { constructor(public a) {} }
class implements B {}
({ a?: 1 })
({ a? })
({ a!() {} })
({ a<T>: 1 })
({ get a<T>() {} })
let type A = 1
enum A { B }
namespace A {}
"use strict"; let x: number = 010
async (a: T)
async (a: T): U
new X(a: T)
`
const modGood = `
import type A from 'nope'; import type { B, type C } from 'nope'; import type * as D from 'nope'; import type from2, { E } from 'nope'; import type from from 'nope' with { type: 'json' }
export type { A }; export type { B as C } from 'nope'; export type * from 'nope'; export type * as D from 'nope'
export type A = string; export interface B<T> {} ; export abstract class C { abstract a } if (!C) throw 1
export { type A, type B as C, type as as as, type as }; type X = 1
let type = 1, as = 2; export { type }; export { type as x, type as as, as as y }
export default abstract class A { a: T = 1 }; if (new A().a !== 1) throw 1
export default (a: number): number => a
export const f = <T>(a: T): T => a, g: number = 1; export function h<T>(a: T): T { return a } if (h(g) !== 1) throw 1
let x = await (1 as any) as T; if (x !== 1) throw 1
`
const modBad = `
import type A
import type { A }
import type * from 'nope'
export type
export type;
export type * as from
export { type A as }
export { type A B }
import { type if } 'nope'
`

const cases = []
const lines = text => text.trim().split('\n').map(line => line.replaceAll('\\n', '\n'))
const check = code => 'var r\n' + code + '\n;if (r !== true) throw new RangeError(r)'
for (const code of lines(good)) {
  // A script cannot have a top-level using declaration.
  const body = code.startsWith('using ') ? '{' + code + '}' : code
  cases.push([check(body), 'run 0'], [check('(0, eval)(' + JSON.stringify(body) + ')'), 'run 0'])
}
for (const code of lines(bad)) cases.push([code, 'compile -1'])
for (const code of lines(modGood)) cases.push([code, 'run 0', 4])
for (const code of lines(modBad)) cases.push([code, 'compile -1', 4])

const name = join(import.meta.dirname, 'types.js')
const input = cases.map(([code, , flags = 0]) =>
  [flags, Buffer.byteLength(code), 0, Buffer.byteLength(name)].join(' ') + '\n' + code + name).join('')
const { stderr, status, signal } = spawnSync(engine, [import.meta.dirname, ''], { input, encoding: 'utf8' })
const replies = stderr.trim().split('\n')
let failed = 0
cases.forEach(([code, expected], i) => {
  if (replies[i] === expected || replies[i]?.startsWith(expected + ' ')) return
  failed++
  console.log(replies[i] ?? 'exit ' + (signal ?? status), JSON.stringify(code))
})
console.log('Passed ' + (cases.length - failed) + ' of ' + cases.length + ' type annotation cases')
process.exitCode = failed ? 1 : 0
