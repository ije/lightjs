// Integrity levels mixed with every kind of store, delete, definition and copy, in warm code.
export default function (r) {
  const names = ['a', 'b', 'c', 'd']
  const name = () => r.pick(names)
  const level = () => r.pick(['Object.freeze', 'Object.freeze', 'Object.seal', 'Object.preventExtensions'])
  const value = () => r.any(() => String(r.int(9)), () => 'i', () => '{ a: i }', () => '"s"', () => 'f', () => 'undefined', () => 'o')
  const flags = () => ['writable', 'enumerable', 'configurable'].filter(() => r.chance(0.5)).map(k => `${k}: ${r.chance(0.5)}`)
  // Sites see several layouts at once, so o is a parameter of each function.
  const statement = () => r.any(
    () => `o.${name()} = ${value()};`,
    () => `o.${name()} = ${value()};`,
    () => `o[k] = ${value()};`,
    () => `o.${name()}++;`,
    () => `o.${name()} ??= ${value()};`,
    () => `delete o.${name()};`,
    () => 'delete o[k];',
    () => `${level()}(o);`,
    () => `Object.assign(o, { ${name()}: ${value()} });`,
    () => `Object.defineProperty(o, '${name()}', { ${[`value: ${value()}`, ...flags()].join(', ')} });`,
    () => `Object.defineProperty(o, '${name()}', { get() { return 7 }, set(v) { count++ }, configurable: true });`,
    () => `Reflect.set(o, k, ${value()});`,
    () => `Reflect.set({ __proto__: o }, k, ${value()});`,
    () => `const child = Object.create(o); child.${name()} = ${value()}; show(child);`,
    () => `const copy = { ...o, ${name()}: ${value()} }; copy.${name()} = 1; copy.e = 2; show(copy, Object.isExtensible(copy));`,
    () => `const { ${name()}: x, ...rest } = o; rest.${name()} = 3; show(x, rest);`,
    () => 'o.set?.(i);',
    () => 'o.x = i;',
    () => 'show(o.get?.(), o.x);',
    () => 'if (Array.isArray(o)) { o[0] = i; o.push(i); }',
    () => 'if (Array.isArray(o)) o.length = i & 1;',
    () => `Object.setPrototypeOf(o, r${r.int(2)});`)
  const make = () => r.any(
    () => `{ ${names.slice(0, 1 + r.int(4)).map(n => `${n}: ${value()}`).join(', ')} }`,
    () => `{ ${names.slice(0, 1 + r.int(4)).map(n => `${n}: i`).join(', ')} }`,
    () => 'new Point(i, f)', () => 'new Point(i, f)', () => 'new Sub(i, f)', () => 'new Fixed(i, f)', () => 'new Late(i, f)',
    () => '[i, 2, 3]', () => "Object.create(null, { a: { value: 1, writable: true } })", () => '{}')
  const functions = r.times(3, i => `function step${i}(o, k, i) { ${r.chance(0.5) ? "'use strict'; " : ''}${r.times(1 + r.int(3), () => `{ ${statement()} }`).join(' ')} return o.${name()} }`)
  const field = r.pick(['this.c = i', `${level()}(this)`, 'this.d = this.a'])
  return `let count = 0
const f = () => 5, r0 = { a: 1, set c(v) { count++ } }, r1 = Object.freeze({ b: 1, d: 2 })
class Point { #p = 1; constructor(i) { this.a = i; this.b = 2; ${r.chance(0.5) ? field : ''} }
  set x(v) { this.#p = v } get x() { return this.#p } set(v) { this.#p = v; this.#p++ } get() { return this.#p } }
class Sub extends Point { c = 3; #q = 4; constructor(i) { super(i); this.#q += i; ${field} } get() { return super.get() + this.#q } }
class Fixed extends Point { constructor(i) { super(i); ${level()}(this); ${r.chance(0.3) ? 'this.e = 1' : ''} } }
// No private field here: V8 still adds one to an object that is not extensible.
class Late extends Fixed { ${r.chance(0.4) ? `${name()} = 5;` : ''} get() { return 7 } }
${functions.join('\n')}
// V8 calls an array without elements frozen when its length is writable, and freeze then keeps it so.
const state = o => Array.isArray(o) && !Object.isExtensible(o) && !Object.getOwnPropertyNames(o).some(k => k >= 0) ? show(o, Object.isSealed(o)) :
  show(o, Object.isFrozen(o), Object.isSealed(o), Object.isExtensible(o), Object.getOwnPropertyDescriptors(o))
const steps = [step0, step1, step2], keys = ['a', 'b', 'c', 'd', 'n' + count, '0']
const makers = [${r.times(4, () => `i => (${make()})`).join(', ')}]
for (let i = 0; i < 600; i++) {
  const loud = i < 12 || i % 97 === 0 || i > 594
  let o, t = 'ok'
  try {
    o = makers[${r.pick(['i & 3', 'i >> 7 & 3', 'i > 500 ? i & 3 : 0'])}](i)
    if (${r.pick(['true', 'i & 1', 'i > 300', 'i % 50 === 49'])}) ${level()}(o)
    for (const step of steps) { const v = step(o, keys[i % 6], i); if (loud) show(typeof v) }
  } catch (e) { t = e.constructor.name }
  if (loud) { show(t, count); if (o) state(o) }
}
`
}
