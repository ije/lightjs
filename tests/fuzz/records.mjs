// Named accesses in warm code whose records go stale: prototypes change between rounds, sites meet new layouts,
// and proxies and arrays teach a site nothing.
export default function (r) {
  const names = ['a', 'b', 'c', 'd', 'm']
  const name = () => r.pick(names)
  const value = () => r.any(() => 'i', () => String(r.int(9)), () => '"s"', () => 'i / 2', () => 'null', () => '[i]')
  const fields = () => names.slice(0, 2 + r.int(3)).map(n => `this.${n} = ${r.chance(0.2) ? `i & 1 ? ${value()} : ${value()}` : value()}`).join('; ')
  const proto = () => r.pick(['Base.prototype', 'Item.prototype', 'Other.prototype', 'Object.prototype', 'p0', 'p1', 'p2'])
  // What moves the epoch or makes the prototypes of a record others.
  const change = () => r.any(
    () => `Object.defineProperty(${proto()}, '${name()}', { get() { return 7 }, set(v) { count++ }, configurable: true })`,
    () => `Object.defineProperty(${proto()}, '${name()}', { value: ${r.int(9)}, writable: ${r.chance(0.5)}, configurable: true })`,
    () => `delete ${proto()}.${name()}`,
    () => `${proto()}.${name()} = round`,
    () => `${r.pick(['p1', 'p2', 'Other.prototype'])}.x${r.int(3)} = round`,
    () => `Object.setPrototypeOf(${r.pick(['p2', 'Other.prototype'])}, ${r.pick(['p0', 'Object.prototype', 'null'])})`,
    () => `Item.prototype.m = function () { return round }`)
  const read = () => r.any(() => `o.${name()}`, () => `o.${name()}`, () => `typeof o.m`, () => `o.x${r.int(3)}`)
  const write = () => r.any(() => `o.${name()} = ${value()}`, () => `o.x${r.int(3)} = i`, () => `o.${name()} = o.${name()}`)
  const undo = names.map(n => `delete Object.prototype.${n}`).join('; ')
  return `let count = 0, round = 0
const p0 = { a: 1 }, p1 = Object.create(p0), p2 = Object.create(p1)
class Base { constructor(i) { ${fields()} } }
class Item extends Base { constructor(i) { super(i); ${fields()}; this.e = i } }
class Other { constructor(i) { ${fields()} } }
const makers = [i => new Base(i), i => new Item(i), i => new Other(i), i => { const o = Object.create(p2); ${r.times(3, () => `o.${name()} = ${value()};`).join(' ')} return o }, i => ({ b: i }), () => new Proxy({}, {}), () => [1]]
const use = (o, i) => { ${r.times(2, write).join('; ')}; return [${r.times(4, read).join(', ')}] }
const changes = [${r.times(4, () => `() => { ${change()} }`).join(', ')}]
for (round = 0; round < ${r.pick([12, 40])}; round++) {
  for (let i = 0; i < 90; i++) {
    let o, v
    try { o = makers[${r.pick(['i % 5', 'i % 7', 'round % 7', 'i & 1', '(round >> 2) % 5'])}](i); v = use(o, i) } catch (e) { v = e.constructor.name }
    if (i === 3 || i > 88) show(v, count, o && Object.getOwnPropertyDescriptors(o))
  }
  try { changes[round & 3]() } catch (e) { show(e.constructor.name) }
}
${undo}
`
}
