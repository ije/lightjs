// Fields, private names, accessors, super, new.target and parents that change.
const values = ['1', '"s"', 'undefined', 'this', 'new.target', '() => this', '[1]', 'count++', 'typeof this']

export default function (r) {
  const classes = []
  const keys = ['a', 'b', 'c', "['a' + 1]", '[S]', '0', "'x y'"]
  const read = ['a', 'b', 'c', 'a1', '[S]', '[0]', "['x y']"]
  const get = o => { const k = r.pick(read); return k[0] === '[' ? o + k : `${o}.${k}` }
  function define() {
    const parent = r.any(() => '', () => r.pick([...classes, '']), () => r.pick([...classes, 'Base', 'Array', 'Map', 'Error', 'null', 'Object', 'Odd']))
    const own = ['#p', '#q'].filter(() => r.chance(0.6))
    const kinds = own.map(() => r.pick(['field', 'method', 'accessor', 'getter', 'static']))
    const expression = () => r.any(
      () => r.pick(values),
      () => get('this'),
      () => get('super'),
      () => own.length ? `this.${r.pick(own)}` : 'this.a',
      () => own.length ? `${r.pick(own)} in this` : "'a' in this",
      () => own.length ? `other?.${r.pick(own)}` : 'other?.a',
      () => 'super.m?.()',
      () => '(() => super.a)()')
    const code = () => r.times(1 + r.int(3), () => r.any(
      () => `log(${expression()});`,
      () => `log(${expression()});`,
      () => `${get('this')} = ${expression()};`,
      () => `${r.times(2 + r.int(9), i => `this.${r.pick([...'abc'])}${r.int(12)}`).join(' = ')} = ${expression()}${r.pick([';', ', this.a = 1;'])}`,
      () => `${get('super')} = ${expression()};`,
      () => own.length ? `this.${r.pick(own)} ${r.pick(['=', '??=', '+=', '||='])} ${expression()};` : ';',
      () => own.length ? `this.${r.pick(own)}++;` : ';',
      () => own.length ? `[this.${r.pick(own)}, this.a] = [1, 2];` : ';',
      () => own.length ? `({a: this.${r.pick(own)}} = this);` : ';')).join(' ')
    const privates = own.map((p, i) => ({
      field: `${p} = ${expression()};`,
      method: `${p}() { ${code()} }`,
      accessor: `get ${p}() { log('get'); return this.a } set ${p}(v) { log('set'); this.b = v }`,
      getter: `get ${p}() { return 5 }`,
      static: `static ${p} = ${expression()};`
    })[kinds[i]])
    const members = r.times(2 + r.int(5), () => {
      const key = r.pick(keys), s = r.chance(0.25) ? 'static ' : ''
      return r.any(
        () => `${s}${key} = ${expression()};`,
        () => `${s}${key} = ${expression()};`,
        () => `${s}${key};`,
        () => `${s}${key}() { ${code()} }`,
        () => `${s}get ${key}() { ${code()} return ${expression()} }`,
        () => `${s}set ${key}(v) { ${code()} }`,
        () => `${s}*${key}() { yield ${expression()} }`,
        () => `static { ${code()} }`,
        () => `m(other) { ${code()} return ${expression()} }`,
        () => `static m(other) { ${code()} return ${expression()} }`)
    })
    const constructor = r.chance(0.5) ? `constructor(other) { ${parent ? r.pick(['super();', 'super(other);', 'const f = () => super(); f();', 'if (count++ % 3) super(); else return {a: 3};', 'log(1); super(); ']) : ''} ${code()} }` : ''
    const name = r.name('C')
    const body = [...privates, constructor, ...members]
    for (let i = body.length; i > 1;) { const j = r.int(i--); [body[i], body[j]] = [body[j], body[i]] }
    classes.push(name)
    return `var ${name}; tryIt(() => { ${name} = class ${r.pick([name, '', 'K'])} ${parent && 'extends ' + parent} {\n${body.filter(Boolean).join('\n')}\n} });`
  }
  const change = () => r.any(
    () => `tryIt(() => Object.setPrototypeOf(${r.pick(classes)}, ${r.pick([...classes, 'Base', 'Odd'])}));`,
    () => `tryIt(() => { ${r.pick(classes)}.prototype.${r.pick(['a', 'm'])} = ${r.pick(['1', 'function() { return 6 }'])} });`,
    () => `tryIt(() => Object.defineProperty(${r.pick(classes)}.prototype, 'b', {get() { return 'B' }, configurable: true}));`,
    () => `tryIt(() => Object.freeze(${r.pick(classes)}.prototype));`,
    () => `tryIt(() => Reflect.construct(${r.pick(classes)}, [], ${r.pick([...classes, 'Array'])}));`,
    () => `tryIt(() => ${r.pick(classes)}());`,
    () => `tryIt(() => ${r.pick(classes)}.prototype.m.call(${r.pick(['1', 'null', '{}', `new ${r.pick(classes)}`])}));`)
  const definitions = r.times(4, define)
  return `Error.stackTraceLimit = 0;
let count = 0, logged = 0;
const S = Symbol('s');
const kind = v => v === null || typeof v !== 'object' && typeof v !== 'function' ? v : typeof v === 'function' ? 'function' : Array.isArray(v) ? 'array' : 'object:' + Reflect.ownKeys(v).filter(k => k !== 'stack').map(String);
const log = v => { if (logged++ < 400) show(kind(v)) };
const tryIt = f => { try { const v = f(); log(v); return v } catch (e) { log(e instanceof Error ? e.constructor.name : 'thrown') } };
function Base(a) { this.a = a; this.t = new.target === Base }
Base.prototype.m = function () { return 'base' };
function Odd() { return count++ & 1 ? {odd: 1} : undefined }
${definitions.join('\n')}
for (let round = 0; round < 3; round++) {
for (const C of [${classes.join(', ')}]) {
let last;
for (let i = 0; i < 150; i++) {
if (i === 2) logged += 1e6;
if (i === 149) logged -= 1e6;
let o;
try { o = new C(last); o.m(last); last = o } catch (e) { log(e instanceof Error ? e.constructor.name : 'thrown') }
if (o) { log(o); tryIt(() => o.a); tryIt(() => o.b = i); tryIt(() => C.m(o)) }
}
}
${r.times(3, change).join('\n')}
}
`
}
