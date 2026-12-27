// Dense, sparse and frozen arrays with holes, accessors and odd prototypes.
const values = ['1', '2.5', '-0', '0', 'NaN', 'undefined', 'null', '"s"', '"long".repeat(20)', '7n', 'true', '-1', '1e10', 'O']

export default function (r) {
  const value = () => r.pick(values)
  const index = () => r.pick([0, 1, 2, 3, 5, 8, 20, 100, 3000, 40000, -1, -3])
  const at = () => r.pick([0, 1, 2, 3, 5, 8, 20, 100, 3000, 40000])
  const search = () => `show(a.indexOf(${value()}), a.lastIndexOf(${value()}), a.includes(${value()}), a.indexOf(${value()}, ${index()}), a.lastIndexOf(${value()}, ${index()}), a.includes(${value()}, ${index()}));`
  const lines = r.times(30, () => r.any(
    () => `a[${at()}] = ${value()};`,
    () => `a[${at()}] = ${value()};`,
    () => `a.push(${r.times(r.int(4), value).join(', ')});`,
    () => `show(a.pop(), a.shift());`,
    () => `a.unshift(${value()});`,
    () => `delete a[${at()}];`,
    () => `a.length = ${r.pick([0, 2, 10, 200, 50000])};`,
    () => `show(a.splice(${index()}, ${r.int(5)}, ${value()}).length);`,
    () => `show(a.slice(${index()}, ${index()}).length);`,
    () => `a = a.concat([${r.times(r.int(4), () => r.chance(0.2) ? '' : value()).join(', ')}]);`,
    () => `a.reverse();`,
    () => `a.fill(${value()}, ${index()}, ${r.int(30)});`,
    () => `a.copyWithin(${r.int(9)}, ${r.int(9)}, ${r.int(30)});`,
    () => `if (a.length < 100) a.sort((x, y) => String(x) < String(y) ? -1 : String(x) > String(y) ? 1 : 0);`,
    () => `if (a.length < 300) show(a.map(x => typeof x), a.filter(x => x));`,
    () => `if (a.length < 300) show(a.flat(), Object.keys(a));`,
    () => `show(a.findLast(x => x === ${value()}), a.at(${index()}), a.length);`,
    () => `b = a; a = [${r.times(r.int(6), () => r.chance(0.2) ? '' : value()).join(', ')}];`,
    () => `if (b) show(b.length, b.indexOf(${value()}));`,
    () => `Object.defineProperty(a, ${at()}, {get() { return ${value()} }, configurable: true});`,
    () => r.chance(0.3) ? `Object.freeze(a);` : ';',
    () => r.chance(0.3) ? `Object.setPrototypeOf(a, {__proto__: Array.prototype, 4: ${value()}});` : ';',
    search, search, search))
  const type = r.pick(['Int8Array', 'Uint8ClampedArray', 'Uint16Array', 'Int32Array', 'Float32Array', 'Float64Array', 'BigInt64Array'])
  const number = () => type[0] === 'B' ? r.pick(['1n', '-5n', '2n ** 63n']) : r.pick(['1', '-5', '300.5', 'NaN', '1e10', '-0'])
  const typed = r.times(8, () => r.any(
    () => `t[${r.int(12)}] = ${number()};`,
    () => `t.set([${number()}, ${number()}], ${r.int(9)});`,
    () => `t = t.subarray(${r.int(3)});`,
    () => `t = t.${r.pick(['slice', 'toSorted', 'toReversed'])}();`,
    () => `t.fill(${number()}, ${r.int(8)});`,
    () => `t = new ${type}(t.buffer.${r.pick(['transfer', 'slice'])}());`,
    () => `show(t, t.indexOf(${number()}), t.includes(${number()}));`))
  const guard = text => `try {\n${text}\n} catch (e) { show(e.name) }`
  return `const O = {q: 1};
let a = [${r.times(r.int(6), () => r.chance(0.2) ? '' : value()).join(', ')}], b;
${lines.map(guard).join('\n')}
show(a.length, a.slice(0, 30), Object.keys(a).length);
let t = new ${type}(10);
${typed.map(guard).join('\n')}
show(t);
`
}
