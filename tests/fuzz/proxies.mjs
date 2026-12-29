// The order of traps in built-ins, and traps that break invariants. V8 can delete
// elements of sealed objects, so these have none.
const traps = ['get', 'set', 'has', 'deleteProperty', 'ownKeys', 'getOwnPropertyDescriptor', 'defineProperty',
  'getPrototypeOf', 'setPrototypeOf', 'isExtensible', 'preventExtensions', 'apply', 'construct']
const lies = ['undefined', 'null', 'true', 'false', '1', '{}', '[]', "['a']", "['a', 'a']", '{value: 1}', '{value: 1, configurable: true}', '[1]', '{get() {}, configurable: false}']

export default function (r) {
  const key = () => r.pick(["'a'", "'b'", "'0'", "'1'", "'length'", 'S', "'none'"])
  const value = () => r.pick(['1', '"s"', 'undefined', '[1]'])
  const target = () => r.pick(['{a: 1, b: 2, [S]: 3}', '[1, 2, 3]', '[3, , 1]', 'function (a, b) { return a }', 'Object.freeze({a: 1})', 'Object.seal({a: 1, b: 2})',
    "Object.defineProperty({}, 'a', {value: 1})", "Object.defineProperty({b: 1}, 'a', {get: undefined, set: undefined})", 'class { static a = 1 }', 'Object.create({a: 5})', 'Object.preventExtensions({b: 1})', "wrap([1, 2, 3], 'inner')", 'new Map([[1, 2]])'])
  const operation = () => r.any(
    () => `p[${key()}]`, () => `p[${key()}] = ${value()}`, () => `${key()} in p`, () => `delete p[${key()}]`,
    () => `Object.${r.pick(['keys', 'values', 'entries', 'getOwnPropertyNames', 'getOwnPropertySymbols', 'getOwnPropertyDescriptors', 'freeze', 'seal', 'isFrozen', 'isSealed', 'isExtensible', 'preventExtensions', 'getPrototypeOf'])}(p) === p`,
    () => `Object.keys(p)`,
    () => `Object.defineProperty(p, ${key()}, {${r.pick(['value: 1', 'get() { return 1 }', 'writable: false', 'value: 2, configurable: true', 'enumerable: false', ''])}}) === p`,
    () => `Reflect.${r.pick(['ownKeys', 'getPrototypeOf', 'isExtensible', 'preventExtensions'])}(p)`,
    () => `Reflect.set(p, ${key()}, ${value()}, ${r.pick(['p', '{}', 'q', 'Object.create(p)'])})`,
    () => `Reflect.get(Object.create(p), ${key()})`,
    () => `(Object.create(p)[${key()}] = 1)`,
    () => `Object.assign({}, p)`, () => `Object.assign(p, {a: 1, b: 2}) === p`, () => `({...p})`,
    () => `(({a, ...rest}) => rest)(p)`, () => `[...p]`,
    () => `JSON.stringify(p)`, () => `JSON.stringify({p}, ['p', 'a'])`,
    () => `Array.prototype.${r.pick(['push', 'unshift', 'indexOf', 'includes', 'concat', 'join', 'fill', 'at', 'lastIndexOf', 'with', 'toSpliced'])}.call(p, 1)`,
    () => `Array.prototype.${r.pick(['pop', 'shift', 'reverse', 'sort', 'slice', 'flat', 'toReversed', 'toSorted', 'splice', 'copyWithin'])}.call(p, 0) === p`.replace('sort.call(p, 0)', 'sort.call(p)').replace('toSorted.call(p, 0)', 'toSorted.call(p)'),
    () => `Array.prototype.${r.pick(['map', 'filter', 'forEach', 'some', 'every', 'find', 'findLast', 'flatMap'])}.call(p, x => x)`,
    () => `Array.from(p)`, () => `[].concat(p, [1])`, () => `Array.isArray(p)`,
    () => `Object.prototype.toString.call(p)`, () => `Object.hasOwn(p, ${key()})`, () => `p.propertyIsEnumerable(${key()})`,
    () => `Object.setPrototypeOf(p, ${r.pick(['null', 'Array.prototype', '{}'])}) === p`,
    () => `p instanceof Object`, () => `({}) instanceof p`, () => `Object.create(p) instanceof Object`,
    () => `p(1, 2)`, () => `new p(1)`, () => `Reflect.construct(Array, [], p)`, () => `p.bind(null, 1).length`,
    () => `typeof new (nest(${target()}, ${1 + r.int(4)}))(1)`,
    () => `(({proxy, revoke}) => (revoke(), Reflect.construct(Object, [], proxy)))(Proxy.revocable(${target()}, {}))`,
    () => `Object.groupBy(p, x => x)`, () => `Object.fromEntries(p)`, () => `\`\${p}\``, () => `p + 1`,
    () => `p == 1`, () => `new Set([1]).union(p)`, () => `Promise.resolve(p) && 1`, () => `Object.is(p, p)`, () => `typeof p`)
  const lie = () => {
    const t = r.pick(traps)
    return `${t}: (n => (...a) => n++ % ${1 + r.int(3)} ? Reflect.${t}(...a) : ${r.any(() => r.pick(lies), () => 'thrower()')})(${r.int(2)})`
  }
  const tests = r.times(14, () => `{ const q = {}, p = wrap(${target()}, 'p', {${r.times(r.pick([0, 0, 1, 1, 2]), lie).join(', ')}});
{ const k = []; try { for (const x in wrap(${target()}, 'p')) k.push(x) } catch (e) { k.push(e.name) } show(k) }
${r.times(4, () => `test(() => ${operation()});`).join('\n')} }`)
  return `const S = Symbol('S'), traps = ${JSON.stringify(traps)};
let log = [];
const thrower = () => { throw new RangeError };
const builtins = [Object, Array, Function, Map].map(C => C.prototype);
const plain = v => typeof v === 'symbol' ? String(v) : typeof v === 'string' || typeof v === 'number' ? v : typeof v;
function wrap(target, name, own = {}) {
const h = {};
for (const t of traps) h[t] = (...a) => { log.push(name + '.' + t + ':' + plain(a[1])); return (own[t] ?? Reflect[t])(...a) };
return new Proxy(target, h);
}
const nest = (target, n) => n ? nest(n % 2 ? new Proxy(target, {}) : wrap(target, 'nested'), n - 1) : target;
function safe(v, d = 0) {
if (typeof v === 'function') return 'function';
if (v === null || typeof v !== 'object') return typeof v === 'symbol' ? String(v) : v;
if (builtins.includes(v)) return 'builtin';
if (d > 2) return '...';
try { return Reflect.ownKeys(v).slice(0, 20).map(k => [String(k), safe(Reflect.getOwnPropertyDescriptor(v, k)?.value, d + 1)]) } catch (e) { return e.name }
}
function test(f) {
let v;
log = [];
try { v = f() } catch (e) { v = 'thrown ' + e?.name }
const seen = log;
log = [];
show(seen.slice(0, 40), seen.length);
show(safe(v));
}
${tests.join('\n')}
`
}
