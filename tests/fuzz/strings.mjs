import assert from 'node:assert/strict'
import { run } from './run.mjs'

const strings = String.raw`
const alphabet = ['a', 'b', 'c', ' ', 'A', 'é', 'ß', 'ǆ', 'İ', 'Σ', 'ς', '\u0301', '中', '😀', '\ud83d', '\ude00', '\0', '\n', '\u2028', 'ﬁ',
  '\ufeff', '1', '.', '$', '\\', '%', 'ab', '\u1e9e', '\u00a0', '\uffff']
const str = n => { let s = ''; for (n = rnd(n); n--;) s += pick(alphabet); return s }
for (let i = 0; i < 8000; i++) {
  const s = str(40), t = str(4), p = rnd(45) - 3, q = rnd(45) - 3
  add([s.length, s.indexOf(t, p), s.lastIndexOf(t, p), s.includes(t), s.startsWith(t, p), s.endsWith(t, q), s.slice(p, q), s.substring(p, q),
    s.substr(p, q), s.at(p), s.charAt(p), s.charCodeAt(p), s.codePointAt(p & 31), s.split(t).length, s.split(t, 3).join('|'), s.split('').length,
    s.replace(t, '<$&$\x60$\'$$$1>'), s.replaceAll(t || 'a', (m, i) => i), s.padStart(q + 20, t), s.padEnd(q, t), s.repeat(p & 3), s.trim(),
    s.trimStart().length, s.trimEnd().length, s.toUpperCase(), s.toLowerCase(), s.normalize(), s.normalize('NFD').length, s.normalize('NFKC'),
    s.normalize('NFKD').length, s.isWellFormed(), s.toWellFormed(), s < t, s == t + s.slice(t.length), s.concat(t, s).length, [...s].length,
    attempt(() => encodeURIComponent(s)), attempt(() => decodeURI(encodeURI(s)) == s), escape(s), unescape(escape(s)) == s, JSON.stringify(s),
    JSON.parse(JSON.stringify(s)) == s, s.search(/[b-é]/u), (s.match(/./gsu) || []).length, s.localeCompare(s), String.raw({ raw: s }, t, p),
    Object.keys(s).length, s[p], s[q], s.split(/(?:)/u).length, String.fromCodePoint(...Array.from(s, c => c.codePointAt())) == s.toWellFormed()].join('\u0001'))
}
// Strings built in pieces must equal flat strings everywhere.
const parts = Array.from({ length: 2000 }, () => str(6)), flat = parts.join(''), keys = new Map
let left = '', right = '', tree = parts.slice()
for (const p of parts) left += p
for (let i = parts.length; i--;) right = parts[i] + right
while (tree.length > 1) tree = Array.from({ length: tree.length + 1 >> 1 }, (v, i) => tree[2 * i] + (tree[2 * i + 1] ?? ''))
keys.set(flat, 1)
const built = { [left]: 1 }
add([left == flat, right === flat, tree[0] == flat, keys.has(left), keys.has(tree[0]), right in built, built[tree[0]], left.length,
  left.indexOf(parts[1999]), tree[0].lastIndexOf(parts[0]), right.slice(1000, 1040) == flat.slice(1000, 1040), left < right, left <= tree[0],
  [left, right, tree[0]].sort()[0].length, new Set([left, right, tree[0], flat]).size, tree[0].charCodeAt(5000), left.at(-1), right.codePointAt(77),
  left.split(parts[7]).length, JSON.stringify(left) == JSON.stringify(flat), left.localeCompare(flat), Symbol.for(left) == Symbol.for(right)].join())
const big = 'ab'.repeat(1000000) + 'c'
add([big.indexOf('c'), big.lastIndexOf('ba'), big.indexOf('abc'), big.split('b').length, big.split('').length, big.replaceAll('ab', 'x').length,
  big.replace(/b/g, '').length, big.match(/ab/g).length, big.toUpperCase().slice(-3), big.slice(999999, 1000003), big.endsWith('bc'),
  big.padEnd(2000010, 'xy').slice(-4), [...big].length, big.substring(5, 1500000).lastIndexOf('a'), big.localeCompare(big + 'd'),
  Array.from({ length: 1000000 }, (v, i) => i % 10).join('').length, encodeURIComponent(big).length, big.concat(big).length, (big + 1).at(-1)].join())
const wide = '中😀'.repeat(300000)
add([wide.length, wide.indexOf('😀', 500000), wide.lastIndexOf('中'), wide.normalize('NFD') == wide, [...wide].length, wide.split('😀').length,
  encodeURI(wide).length, wide.replaceAll('中', 'a').length, wide.toWellFormed() == wide, wide.slice(1, 4).isWellFormed(), wide.at(-1).charCodeAt()].join())
let num = ''
for (let i = 0; i < 20000; i++) num += i % 3 ? i : i / 7
add(num.length), add(num.slice(-40))
done()
`

const unicode = String.raw`
// Case mapping, normalization, properties and identifiers for every code point.
const classes = ['L', 'Lu', 'Ll', 'Lt', 'Lm', 'Lo', 'M', 'Mn', 'N', 'Nd', 'P', 'S', 'Sc', 'Z', 'Zs', 'Cc', 'Cf', 'Cn', 'Script=Greek', 'Script=Han',
  'Script_Extensions=Latin', 'scx=Hira', 'Emoji', 'Emoji_Presentation', 'Extended_Pictographic', 'ID_Start', 'ID_Continue', 'White_Space',
  'Alphabetic', 'Uppercase', 'Lowercase', 'Cased', 'Case_Ignorable', 'Assigned', 'ASCII_Hex_Digit', 'Math', 'Dash', 'Ideographic', 'RGI_Emoji']
  .map(p => new RegExp('\\p{' + p + '}', p == 'RGI_Emoji' ? 'gv' : 'gu'))
const fold = [/[a-z]/giu, /\w/giu, /[\u0390\u03c3\u00df\u017f\u212a]/giu, /[a-z\u03c3\u00df]/gi, /\W/gi, /\s/g, /[^\p{L}\d]/giv, /\p{Lu}/giu, /\P{Ll}/giv]
for (let c = 0; c < 0x110000; c += 256) {
  let s = ''
  for (let i = 0; i < 256; i++) s += String.fromCodePoint(c + i) + ' '
  add(s.toUpperCase()), add(s.toLowerCase()), add(s.normalize('NFC')), add(s.normalize('NFD')), add(s.normalize('NFKC')), add(s.normalize('NFKD'))
  add(classes.concat(fold).map(r => (s.match(r) || []).length).join())
  add(s.split(' ').map(ch => (ch + 'x' + ch).trim().length).join(''))
  if (c >= 0x30000 && c < 0xe0000) continue
  let ids = ''
  for (let i = 0; i < 256; i++) {
    const ch = String.fromCodePoint(c + i)
    ids += attempt(() => Function('var ' + ch) && 1)[0] + attempt(() => Function('var a' + ch) && 1)[0]
  }
  add(ids)
}
done()
`

const json = String.raw`
const texts = ['a', 'b', '', 'k' + 1, 'é', '😀', '\ud83d', '\ude00x', '"', '\\', '/', '\n', '\u2028', '\0', '\u001f', '\u007f', '10', '1', '-1', '__proto__', 'toJSON', 'length']
function value(d) {
  switch (rnd(d > 0 ? 16 : 10)) {
    case 0: return pick([0, -0, 1, -1, 1.5, 1e21, 1e-7, 123456789012345680000, 5e-324, NaN, Infinity, 2 ** 53, 0.1 + 0.2, rnd(1e9) / 1000])
    case 1: case 2: return pick(texts) + pick(texts)
    case 3: return pick([true, false, null, null])
    case 4: return pick([undefined, () => 1, Symbol('s')])
    case 5: return pick([new Date(1e12), new Number(3), new String('s'), new Boolean(false), Object(Symbol()), new Map([[1, 2]]), /re/g, new Uint8Array(3), new Error('e')])
    case 6: return { toJSON(k) { return typeof k + k } }
    case 7: case 8: case 9: return rnd(1e6)
    case 10: case 11: case 12: { const a = []; for (let n = rnd(5); n--;) a.push(value(d - 1)); if (!rnd(8)) a[a.length + 2] = 1; return a }
    default: { const o = rnd(9) ? {} : Object.create({ inherited: 1 }); for (let n = rnd(5); n--;) o[pick(texts)] = value(d - 1); return o }
  }
}
const indents = [undefined, undefined, 2, '\t', 'abcdefghijklmnop', 20, new Number(3), '', -1, 1.9, new String('--'), null, true]
const replacers = [undefined, undefined, undefined, ['a', 1, new String('b'), new Number(10), 'a', {}, 'k1'], (k, v) => typeof v == 'number' && v > 5e5 ? undefined : v,
  function (k, v) { return k === 'a' ? [this.length, v] : v }, (k, v) => typeof v == 'string' ? { s: v.length } : v, [], null, 5]
const revivers = [undefined, undefined, (k, v) => k === 'a' ? undefined : v, function (k, v) { return Array.isArray(this) && typeof v == 'number' ? v + 1 : v },
  function (k, v) { if (k === 'b') delete this.a; if (k === '0') this[1] = 'changed'; return v }, (k, v) => typeof v == 'object' && v ? Object.keys(v) : v]
const junk = ['{', '}', '[', ']', ',', ':', '"', '\\', ' ', '\n', '0', '1', '9', '.', 'e', 'E', '-', '+', 't', 'n', 'u', '\t', '\0', '\u2028', "'", '/', 'x', '\\u', '00', 'null', '\ufeff', '\u00a0']
for (let i = 0; i < 6000; i++) {
  const v = value(4), t = attempt(() => JSON.stringify(v, pick(replacers), pick(indents)))
  add(t)
  if (typeof t != 'string' || t.endsWith('Error')) continue
  add(attempt(() => JSON.stringify(JSON.parse(t, pick(revivers)))))
  for (let n = 0; n < 4; n++) {
    const p = rnd(t.length + 1), bad = t.slice(0, p) + pick(['', pick(junk)]) + t.slice(p + rnd(3))
    add(attempt(() => JSON.stringify(JSON.parse(bad))))
  }
}
for (const s of ['-0', '1E5', '1e-400', '-1e400', '123456789012345678901234567890', '0.1e1', '01', '1.', '.1', '-', '+1', '0x10', '1e', 'NaN', '-Infinity',
  '"\\u00e9\\ud83d\\ude00\\uD83D"', '"\\x41"', '"\\a"', '"\t"', '"\\\n"', ' \t\r\n1 ', '\u000b1', '{"a":1,"a":2}', '{"__proto__":1}', '{"__proto__":{"x":1}}',
  '[1,]', '{,}', '{"a"}', '[', '', ' ', 'nul', 'truex', '"', '[1 2]', '{"a":1 "b":2}', '1 1', '{"1":1,"0":0,"b":1,"a":2}'])
  add(attempt(() => { const v = JSON.parse(s); return JSON.stringify(v) + Object.is(v, -0) + (v && Object.getPrototypeOf(v) == Object.prototype) + (v && v.x) }))
const rows = Array.from({ length: 100000 }, (v, i) => ({ id: i, name: 'row' + i, tags: [i % 3, 'é'], ok: i % 2 == 0, score: i / 7, none: null }))
const text = JSON.stringify(rows), back = JSON.parse(text)
add(text.length), add(back.length), add(back[99999].score == rows[99999].score), add(JSON.stringify(back) == text), add(JSON.stringify(rows, null, 1).length)
const nest = '['.repeat(1000) + '{"a":'.repeat(1000) + '1' + '}'.repeat(1000) + ']'.repeat(1000)
add(JSON.stringify(JSON.parse(nest)) == nest), add(JSON.stringify(JSON.parse(nest), null, ' ').length)
const cycle = { a: [{}] }
cycle.a[0].c = cycle
add(attempt(() => JSON.stringify(cycle))), add(attempt(() => JSON.stringify(1n))), add(JSON.stringify({ [Symbol()]: 1, a: 1n < 2 }))
done()
`

// The writer reads objects of known layouts directly. Change the layout, the
// prototypes or the toJSON methods while it runs.
const json_layout = String.raw`
const make = (i, hook) => ({ id: i, name: 'n' + i, hook, tail: [i, { deep: i }], last: -i })
const undo = []
class Point { constructor(x) { this.x = x; this.y = -x } }
const actions = [
  o => { o.extra = 1 }, o => { delete o.last }, o => { delete o.name; o.name = 'again' }, o => { o.tail = undefined }, o => { o.tail.length = 0 },
  o => { o.tail.push({ toJSON: () => 'pushed' }) }, o => { Object.defineProperty(o, 'last', { get() { return 'got' }, enumerable: true }) },
  o => { Object.defineProperty(o, 'tail', { enumerable: false }) }, o => { Object.freeze(o) }, o => { o.toJSON = () => 'own' }, o => { o.tail[1].toJSON = k => 'deep' + k },
  o => { o.last = { toJSON(k) { return [k, this === o.last] } } }, o => { Object.setPrototypeOf(o.tail[1], { toJSON() { return 'proto' } }) },
  o => { Object.setPrototypeOf(o.tail, { toJSON() { return 'list' } }) }, o => { o.last = o }, o => { throw 'stop' }, o => { o.last = 1n },
  o => { Object.prototype.toJSON = function (k) { return typeof this + k }; undo.push(() => delete Object.prototype.toJSON) },
  o => { Array.prototype.toJSON = function (k) { return 'array' + k + this.length }; undo.push(() => delete Array.prototype.toJSON) },
  o => { Object.setPrototypeOf(Array.prototype, { toJSON() { return 'moved' } }); undo.push(() => Object.setPrototypeOf(Array.prototype, Object.prototype)) },
  o => { Number.prototype.toJSON = () => 'number'; undo.push(() => delete Number.prototype.toJSON) },
  o => { o.last = { a: JSON.stringify([o.id, 'x'.repeat(500)]).length } }, o => { for (let i = 0; i < 3000; i++) o.last = { i, s: 'g' + i } },
  o => { Point.prototype.toJSON = function () { return 'point' + this.x }; undo.push(() => delete Point.prototype.toJSON) },
  o => { Object.prototype.inherited = 1; undo.push(() => delete Object.prototype.inherited) }, o => { o[0] = 'index' }, o => { o.tail[5] = 'hole' }
]
for (const action of actions) for (const indent of [undefined, 2]) for (const how of [0, 1, 2]) {
  const list = [make(0), new Point(1)], hook = {}
  hook.toJSON = () => { action(list[2]); return how == 1 ? undefined : how == 2 ? [1, { a: 1 }] : 'h' }
  list.push(make(2, hook), new Point(3), make(4), [new Point(5), [6]])
  add(attempt(() => JSON.stringify(list, null, indent)))
  while (undo.length) undo.pop()()
  add(attempt(() => JSON.stringify(list[4], null, indent)))
}
// Objects that grow one key at a time, long layouts, and keys that need care.
const keys = ['a', 'to', 'toJ', 'toJSON', 'toJSONx', '1', '01', '9z', 'é', '"', '\\', '\n', '', 'k'.repeat(15), 'k'.repeat(16), 'k'.repeat(17), 'k'.repeat(300), '__proto', '\ud800']
for (let n = 1; n < 90; n++) {
  const o = {}, wide = {}
  for (let i = 0; i < n % 9 + 1; i++) o[keys[(n * 7 + i * 5) % keys.length]] = i
  for (let i = 0; i < n; i++) wide['w' + i] = i % 3 ? i : { i }
  const s = JSON.stringify([o, wide, { ...o }], null, n % 4)
  add(s), add(JSON.stringify(JSON.parse(s)))
}
for (const v of [0, -0, 9, 10, 99, 100, 2 ** 31 - 1, 2 ** 31, -(2 ** 31), 2 ** 53 - 1, 2 ** 53, 2 ** 53 + 2, 1e15, 1e16, 1e20, 1e21, 0.5, NaN, -Infinity, true, false, null, undefined])
  add(JSON.stringify([v])), add(JSON.stringify({ v, w: v })), add(JSON.stringify(v)), add(JSON.stringify([v, v], null, '->'))
for (const gap of ['日'.repeat(12), '\ud83d\ude00'.repeat(6), '"\n', ' '.repeat(10)]) add(JSON.stringify({ a: [{ b: [1, {}, []] }] }, null, gap))
for (let n = 0; n < 200; n++) add(JSON.stringify(['x'.repeat(n), { ['y'.repeat(n)]: '"'.repeat(n) + 'é'.repeat(n % 20) }], null, n % 3).length)
const odd = Object.create(new Proxy({}, { get: (t, k) => k === 'toJSON' ? () => 'trapped' : undefined }))
odd.x = 1
add(JSON.stringify([odd, new Proxy({ a: 1, b: [2] }, {}), new Proxy([1, [2]], {}), Object.create(null), Object.assign([1, 2], { x: 1 })]))
const named = Object.assign([1, 2], { toJSON: () => 'named' })
add(JSON.stringify({ named, f: Object.assign(() => 1, { toJSON: () => 'f' }), n: Object.assign(() => 1, { x: 1 }) }))
const sparse = [1, , 3]
add(JSON.stringify(sparse)), Array.prototype[1] = { toJSON: k => 'inherited' + k }, add(JSON.stringify(sparse)), delete Array.prototype[1]
let deep = {}
for (let i = 0; i < 2000; i++) deep = i % 2 ? [deep] : { deep }
add(JSON.stringify(deep).length)
// Errors in the middle of the output come from every kind of callback.
for (let n = 0; n < 40; n++) {
  const text = 'x'.repeat(n * 7), circular = { text, list: [1, { text }] }
  circular.list.push(circular)
  for (const v of [circular, [text, 1n], [text, { toJSON() { return null.x } }], [text, { get x() { return undefined.x } }], [text, Object(Symbol())], [text, new Proxy({}, { ownKeys() { throw new RangeError(text) } })],
    [text, { toJSON() { return JSON.stringify(circular) } }], [text, { toJSON() { return [1].map(() => new Error(text).message) } }]])
    add(attempt(() => JSON.stringify(v))), add(attempt(() => JSON.stringify(v, null, n % 3)))
}
done()
`

// Slices share units, trim and template literals keep nodes, and searches
// switch to a hash for repetitive text.
const reuse = String.raw`
const spaces = [' ', '\t', '\n', '\u00a0', '\u3000', '\u2028', '\ufeff', '\u1680', '\u200a', '\u202f']
const words = ['a', 'b', 'ab ', 'é日', '😀x', '\ud83d', '\ude00', '\0', 'plain text ', '\u200b', '\u0085', '\ue000']
const make = (n, list, k) => { let s = ''; while (n--) s += list[rnd(k)]; return s }
for (let i = 0; i < 6000; i++) {
  const k = 1 + rnd(12), text = make(rnd(i % 50 ? 40 : 3000), words, k), needle = make(rnd(i % 7 ? 5 : 40), words, k), p = rnd(70)
  const s = make(rnd(5), spaces, 10) + text + make(rnd(5), spaces, 10), t = s.trim(), part = text.slice(rnd(20), 20 + rnd(900)), tail = part.slice(rnd(30))
  add([t, s.trimStart(), s.trimEnd(), t.length, t.at(-1), t === s.trim(), ${'\x60<${t}>${s}\x60'}, t.isWellFormed(), ${'\x60${s}!\x60'}.length])
  add([text.indexOf(needle), text.indexOf(needle, p), text.lastIndexOf(needle, p), text.includes(needle, p), part.indexOf(tail), text < part, text === needle + text.slice(needle.length)])
}
for (const n of [1, 15, 16, 17, 63, 64, 65, 300, 5000]) {
  const s = 'xé'.repeat(n), map = new Map
  const list = ['a', 'b', 'ab', '\ud83d'].map(c => s + c), copies = list.map(x => JSON.parse(JSON.stringify(x)))
  for (let round = 0; round < 3; round++) for (const [i, x] of list.entries()) {
    map.set(x, i)
    add(copies.map(y => [x === y, x < y, map.get(y), y.slice(0, -1) === s]).join())
    list[i] = copies[i] + ''
  }
  let grown = s
  for (const c of 'pqr') grown += c, add([map.has(grown), grown === s + 'pqr'.slice(0, 'pqr'.indexOf(c) + 1), map.set(grown, c).get(grown), grown.trim().length])
  const a = 'a'.repeat(n * 9)
  add([(a + 'b').indexOf(a.slice(n) + 'b'), a.indexOf(a.slice(n) + 'b'), a.indexOf('b' + a.slice(n)), (a + 'ba').indexOf('ba')])
}
done()
`

const equality = String.raw`
// Equality of flat strings in optimized code: every length and position of
// the first difference, NULs, wide text and text at page ends.
const same = Function('a', 'b', 'return a === b'), loose = Function('a', 'b', 'return a != b')
const find = Function('list', 'key', 'for (let i = 0; i < list.length; i++) if (list[i] === key) return i; return -1')
const fresh = s => s.split('').join('')
const units = ['a', 'b', '\\0', '\\x7f', '\\x80', '\\xff', '\\u1e9c', '\\ud83d', '\\ude00', '\\uffff']
for (let i = 0; i < 3000; i++) { same('key' + i % 7, 'key3'); loose('key' + i % 7, 'key3') }
for (let length = 0; length < 36; length++) {
  let text = ''
  for (let i = 0; i < length; i++) text += pick(rnd(3) ? ['a', 'b', 'c'] : units)
  const copy = fresh(text)
  let bits = same(text, copy) + ',' + loose(text, copy)
  for (let i = 0; i <= length; i++) {
    const cut = fresh(text.slice(0, i)), other = fresh(text.slice(0, i) + pick(units) + text.slice(i + 1))
    bits += ',' + [same(cut, copy), same(copy, cut), loose(cut, copy), same(other, copy), loose(copy, other), other === copy].map(Number).join('')
  }
  add(bits)
}
// Many cells of one size reach every offset of a page.
const cells = []
for (let i = 0; i < 6000; i++) cells.push(fresh('prefix-' + (i % 97) + '-' + 'x'.repeat(i % 23)))
let hits = 0
for (let i = 1; i < cells.length; i++) hits += same(cells[i], cells[i - 1]) + 2 * same(cells[i], cells[(i + 2231) % cells.length])
add(hits)
const names = cells.slice(0, 400)
for (let i = 0; i < 400; i++) add(find(names, fresh(names[rnd(400)])))
add(find(names, 'prefix-'), find(names, ''), find([1, null, undefined, 'x', {}], fresh('x')))
done()
`

export default { equality, strings, unicode, json, json_layout, reuse }

export function checks() {
  // Print writes U+0000 as a NUL byte.
  assert.equal(run('print("a\\0b", "\\0")'), 'a\0b \0')

  const strings = `
  const s = ['a', 'z', '\\uffff', '\\ud83d', '\\ude00', '😀', '\\ud83d\\ude00x', 'ａ', '\\0', '']
  const r = []
  for (const prefix of ['', 'x'.repeat(47)]) {
    const values = s.concat(['é', 'ê', '😃', '\\0x', '\\ud83dA']).map(x => prefix + x)
    for (const a of values) for (const b of values) {
      r.push(+(a < b), +(a > b), +(a <= b), +(a >= b), +(a == b), +(a !== b))
    }
  }
  const long = 'x'.repeat(4095)
  print(long < long + '\\0', long + '😀' < long + '\\uffff', long + 'a' === long + 'a')
  print(r.join(''), s.slice().sort().map(x => x.length + ':' + x.charCodeAt(0)).join())
  print(['\\ud83d', '\\ude00'].join('') === '😀', ['a\\ud83d', '\\ude00b'].join(',').length, [1, 2].join('\\ud83d') + '\\ude00' === '1\\ud83d2\\ude00')
  let t = ''
  for (let i = 0; i < 200; i++) t += i
  let u = '', k = 0
  for (let i = 0; i < 300; i++) { u += i % 7 ? 'ab' : '😀'; k += u.length }
  print(t.length, t.slice(-9), u.length, k)
  for (const x of [255.5, 0.1, -1e21, 1 / 3, 2 ** 53 + 2, 5e-324, 1e300, -0.000123]) {
    print([2, 3, 7, 16, 36].map(r => x.toString(r)).join())
  }
  print(0x10000000000000801, parseInt('10000000000000801', 16), parseInt('1'.repeat(80), 2), Number('0b' + '1'.repeat(70) + '1'))
  print(parseInt('12345678901234567890123', 10), parseFloat('0.' + '9'.repeat(400)))
  for (const s of ['zq947y9ovm5gza', '7exwru9wzup83mhov2xknylkvel47udgru5g']) {
    print(parseInt(s, 36), parseInt('0' + s, 36), parseInt('-00' + s, 36))
  }
  const digits = ['-0x10', ' -000', '51px', '9007199254740993', '9007199254740995', '5764607523034234879', '5764607523034234880']
  for (let i = 0; i < 1000; i++) {
    const value = digits[i % digits.length]
    const auto = parseInt(value), decimal = parseInt(value, 10)
    if (i + digits.length >= 1000) print(auto, decimal, Object.is(decimal, -0))
  }
  let order = ''
  print(parseInt({ toString() { order += 's'; return '41' } }, { valueOf() { order += 'r'; return 10 } }), order)
  const big = 3n ** 2000n, d = 7n ** 300n
  print(String(big).length, big % d === big - big / d * d, (big / d).toString(16).slice(0, 20), (-big >> 1000n) % 1000n)
  print(BigInt.asIntN(64, -big), BigInt.asUintN(70, big), (1n << 3000n).toString(36).length, BigInt('0x' + 'f'.repeat(300)) % 1000003n)
  try { 1n << (2n ** 40n) } catch (e) { print(e.name) }
  print(0n << (2n ** 40n), (-1n) ** (2n ** 40n + 1n), -5n >> (2n ** 40n))
  print(/^(?:ab|c)*$/.test('ab'.repeat(50000) + 'c'), /^(a*)\\1$/.test('a'.repeat(2000) + 'b'), /(?:a|ab)*?c/.exec('ababc')[0])
  print(/^(?:a|ab)*$/.test('abab'), /(?:x|xy){2,}?z/.exec('xxyxz')[0], new RegExp('^' + 'a'.repeat(20000) + '$').test('a'.repeat(20000)))
  const h = 'héllo wörld 😀 hello'
  print(h.indexOf('o'), h.indexOf('wör'), h.indexOf('😀'), h.indexOf('\\ud83d'), h.lastIndexOf('o'), h.lastIndexOf('o', 5), h.lastIndexOf('h', -3), h.includes('ld 😀'), h.includes('x'), h.indexOf('l', 30))
  const w = 'Hello World 123'
  print(w.slice(-5, -1), w.substring(9, 2), w.substr(-3), w.toUpperCase(), w.toLowerCase(), 'İß'.toLowerCase().length, 'aß'.toUpperCase())
`
  const stringOut = []
  Function('print', strings)((...args) => stringOut.push(args.join(' ')))
  assert.equal(run(strings), stringOut.join('\n'))

  const stringProbes = String.raw`
  function count(a) {
    var n = 0
    for (var i = 0; i < a.length; i++) if (a[i].charAt) n++
    return n
  }
  var a = ['abc', 1, -3, 0.5, NaN, ''], reads = 0
  for (var i = 0; i < 2000; i++) if (count(a) !== 2) throw 1
  Object.defineProperty(Number.prototype, 'charAt', {
    configurable: true, get() { reads++; return true }
  })
  print(count(a), reads)
  delete Number.prototype.charAt
  for (var i = 0; i < 2000; i++) if (count(a) !== 2) throw 2
  Object.prototype.charAt = true
  print(count(a))
  delete Object.prototype.charAt
  print(count(a))

  function pairs(t, n) {
    var s = '', saved
    for (var i = 0; i < n; i++) {
      s += t[i & 3] + t[(i + 1) & 3]
      if (i === 99) saved = s
    }
    print(s.length, saved && saved.length, JSON.stringify(s.slice(-16)))
  }
  pairs(['a', '\0', 'é', 'ÿ'], 30000)
  pairs([1, 2, 3, 4], 1000)
  pairs(['ab', '\ud83d', '\ude00', 'x'], 1500)
  pairs([{ valueOf() { reads++; return 'q' } }, 3, 4, 5], 400)
  print(reads)

  for (var code = 0; code < 256; code++) {
    var word = ''
    word += String.fromCharCode(code)
    var first = word
    word += '!'
    if (first.length !== 1 || first.charCodeAt(0) !== code || word !== first + '!') throw 4
  }

  function readUnit(s, i) { return s[i] }
  for (var i = 0; i < 20000; i++) {
    var b = String.fromCharCode(i & 255)
    var short = 'é😀\0'
    short += b
    if (short.length !== 5 || readUnit(short, 4) !== b) throw 5
  }
  var bytes = ''
  for (var i = 0; i < 4096; i++) {
    var b = String.fromCharCode(i & 255)
    bytes += b
    if ((i & 63) <= 1) {
      var last = bytes.length - 1
      if (bytes.charCodeAt(last) !== (i & 255) || readUnit(bytes, last) !== b) throw 6
    }
  }
  print(bytes.length, readUnit(bytes, bytes.length) === undefined, readUnit(0, 0) === undefined)

  function makeFlat(n, seed) {
    var s = '😀\0€'
    for (var i = 4; i < n; i++) s += String.fromCharCode((i * 37 + seed) & 255)
    return s
  }
  var views = [24, 31, 96, 127, 128, 256, 400, 4096, 8192, 16384, 270000, 270001, 524287, 524288].map(makeFlat)
  var digest = 0
  for (var i = 0; i < 2168; i++) {
    var s = views[i % (i < 2048 ? 8 : views.length)]
    for (var j of [0, 1, 2, 3, 23, s.length >> 1, s.length - 1]) {
      digest = (digest * 31 + s.charCodeAt(j)) | 0
      if (readUnit(s, j) !== s.charAt(j)) throw 7
    }
  }
  print(digest)

  function checkPairs(n, end) {
    var s = ''
    for (var i = 0; i < n; i++) s += String.fromCharCode(i % 17 ? 128 + i % 1920 : 0)
    s += end
    for (var i = 0; i < n; i++) {
      if (s.charCodeAt(i) !== (i % 17 ? 128 + i % 1920 : 0)) throw 8
    }
    if (s.slice(n) !== end) throw 9
  }
  for (var i = 0; i < 64; i++) checkPairs(i, ['', 'A', '中', '😀'][i & 3])
  checkPairs(8192, 'é\0\ud800')

  function alternate(parts) {
    var a = '', b = '', snapshots = []
    for (var i = 0; i < 6000; i++) {
      a += parts[i & 7]
      b += parts[(i + 1) & 7]
      if (i % 997 === 0) snapshots.push(a, b)
    }
    snapshots.push(a, b)
    var n = 0
    for (var s of snapshots) {
      for (var j = 0; j < s.length; j++) n = (n * 31 + s.charCodeAt(j)) | 0
    }
    print(a.length, b.length, n)
  }
  alternate(['\0', 'é', '\ud83d', '\udc14', 'A', '€', '\udc00', '\ud800'])
  for (var n of [61, 124, 252, 508, 1020]) {
    var prefix = ''
    for (var i = 0; i < n; i++) prefix += 'x'
    prefix += '\ud83d'
    prefix += '\ude42'
    print(prefix.length, prefix.codePointAt(n), prefix.endsWith('🙂'))
  }

  var suffixes = [-2147483648, -1, -0, 0, 9, 10, 99, 100, 2147483647, 0.25]
  for (var prefix of ['', 'é', 'a\0b', '123456789012345', '1234567890123456']) {
    print(JSON.stringify(suffixes.map(n => prefix + n)))
  }

  function compare(s) {
    return (s === '') + (s === 'a') + (s == 'é') + (s === 'a\0') +
      (s === '😀') + (s !== 'abcde') + (s === 'abcdef') +
      (s == 'abcdefg') + (s !== 'abcdefgh')
  }
  var values = ['', 'a', 'aa', 'é', 'a\0', '😀', 'abcde', 'abcdef',
    'abcdefg', 'abcdefgh', 'abcdefghi', 'z'.repeat(200), 1, new String('é')]
  var sum = 0
  for (var j = 0; j < 10000; j++) sum += compare(values[j % values.length])
  print(sum)

  var hash = 0
  for (var gap = 0; gap < 32; gap++) {
    var text = ('é' + 'x'.repeat(gap) + '\0a\u0080\u07ffßxy').repeat(64) + '€😀'
    for (var i = 0; i < text.length; i++) hash = (hash * 31 + text.charCodeAt(i)) | 0
    var rope = text + text
    if (rope.indexOf(text, 1) !== text.length || 'xy'.replace('x', rope) !== rope + 'y') throw 3
  }
  print(hash)
`
  const probed = []
  Function('print', stringProbes)((...args) => probed.push(args.join(' ')))
  assert.equal(run(stringProbes), probed.join('\n'))

  for (const change of [
    'String.prototype[1408] = 7',
    'Object.defineProperty(String.prototype, 1408, { get: value })',
    'Object.defineProperty(Object.prototype, 1408, { get: value })',
    'Object.setPrototypeOf(String.prototype, { get 1408() { return this.length } })'
  ]) {
    assert.equal(run(`
    function value() { return this.length }
    function read(s, i) { return s[i] }
    var s = 'abc😀xy', count = 0
    for (var i = 0; i < 4000; i++) count += read(s, 1408) === undefined
    ${change}
    print(count, read(s, 1408), read(s, '1408'), read(s, 1409), read(s, 6))
  `), '4000 7 7 undefined y')
  }

  // Long strings keep every append form linear and read like flat strings.
  assert.equal(run(`
  const P = ['a', 'é', '\\ud83d', 'b', '\\u0000', '€', 'x'.repeat(300), '😀', '\\udc00', '\\ude00']
  const sum = s => { let h = 0; for (let i = 0; i < s.length; i++) h = (h * 31 + s.charCodeAt(i)) | 0; return h }
  const out = [], snaps = []
  let loc = ''; const o = { s: '' }, a = [''], c = { v: '' }
  let plus = '', tpl = '', cat = '', pre = ''
  const add = p => { c.v += p }
  for (let i = 0; i < 600; i++) {
    const p = P[(i * 7) % P.length]
    loc += p; o.s += p; a[0] += p; add(p); plus = plus + p; tpl = \`\${tpl}\${p}\`; cat = cat.concat(p)
    pre = P[(599 - i) * 7 % P.length] + pre
    if (i % 150 == 0) snaps.push([loc, loc.length, sum(loc)])
  }
  const all = [loc, o.s, a[0], c.v, plus, tpl, cat, pre, (function (s) { for (let i = 0; i < 600; i++) s += P[(i * 7) % P.length]; return s })('')]
  out.push(all.map(s => s.length + ':' + sum(s)).join(' '), all.every(s => s === loc), loc < loc + 'a', loc.codePointAt(1), JSON.stringify(loc.slice(-5)))
  out.push(snaps.every(([s, l, h]) => s.length === l && sum(s) === h))
  const key = { [loc]: 1 }, m = new Map([[o.s, 2]])
  out.push(key[a[0]], m.get(plus), loc in key, typeof tpl, JSON.stringify(cat).length, /😀b/u.test(pre), loc.indexOf('😀'), loc[3] === 'b', loc.indexOf('\\ud83d\\ude00'), loc.split('😀').length)
  let s = '', k = '', n = 0
  for (let i = 0; i < 25000; i++) { s = s + 'ab'; k += 'string'; n += k.charCodeAt(i) }
  out.push(s.length, k.length, n)
  const big = { s: '' }, q = 'y'.repeat(1 << 20)
  for (let i = 0; i < 64; i++) big.s += q
  out.push(big.s.length, big.s.charCodeAt(67108863), big.s.endsWith('yy'))
  print(out.join(' '))
`), '18600:-1029341976 18600:-1029341976 18600:-1029341976 18600:-1029341976 18600:-1029341976 18600:-1029341976 18600:-1029341976 18600:-1029341976 18600:-1029341976 true true 128512 "xxxxb" true 1 2 true string 19202 false 1 false 1 121 50000 150000 2762508 67108864 121 true')

  // Long slices are views of their text. Slicing a long string repeatedly stays linear.
  assert.equal(run(String.raw`
  const sum = s => { let h = 0; for (let i = 0; i < s.length; i++) h = (h * 31 + s.charCodeAt(i)) | 0; return h }
  const out = [], A = 'abcdefghij'.repeat(100000), U = 'aé€x😀b\ud83dc\ude00'.repeat(3000)
  let s = A, n = 0
  while (s.length) { n += s.substring(0, 10).charCodeAt(3) + s.charCodeAt(0); s = s.substring(10) }
  out.push(n)
  s = U; n = 0
  while (s.length > 7) { n = (n * 7 + sum(s.slice(0, 5)) + s.codePointAt(0)) | 0; s = s.substr(7) }
  out.push(n, JSON.stringify(s))
  const v = A.slice(3, 600003), w = v.slice(5).slice(7, -9), x = U.slice(1), y = x.substring(4, x.length - 2)
  out.push(v.length, w.length, sum(w), w.at(-1), w.charAt(5), w.charCodeAt(300000), sum(x), sum(y), y.at(-1).charCodeAt(0), x.codePointAt(3))
  const o = {}, m = new Map(), parts = [], loop = []
  for (let i = 0; i < 40; i++) {
    const t = (i & 1 ? U : A).slice(i * 13, (i & 1 ? U : A).length - i * 7)
    const r = t + '|' + t.slice(i)
    o[t.slice(0, 300)] = i; m.set(t, i); parts.push(t.slice(-260))
    loop.push(r.length, sum(r.slice(-700)), JSON.stringify(t.slice(250, 262)), t.startsWith(t.slice(0, 280)), t.startsWith('b', 1), t.indexOf('j', 400))
  }
  out.push(sum(loop.join()), Object.keys(o).length, m.get(A.slice(39 * 13 - 13, A.length - 38 * 7 + 7)), sum(parts.join('')), /c\ud83d/.test(U.slice(2)), JSON.stringify(U.slice(4, 6)), U.slice(5, 700).length)
  print(out.join(' '))
`), String.raw`19700000 -70294011 "\ude00b\ud83dc\ude00" 600000 599979 -1744060069 d a 102 -992475575 560550196 55357 128512 -477726546 10  -294939472 false "😀" 695`)

  // A raw low surrogate joins an escaped high one.
  assert.equal(run(String.raw`
  const low = '\ude00', pair = '\u{1F600}'
  print([unescape('%uD83D' + low), JSON.parse('"\\ud83d' + low + '"'), eval('"\\ud83d' + low + '"'),
    eval('\x60\\ud83d' + low + '\x60')].map(s => s === pair).join())
  print(BigInt('\u00a012\ufeff'), BigInt('\u2028'), 1n == '\u00a01', 1n < '\u30002')
  'xBx'.match(/B/)
  'abc'.split(/$/)
  print(RegExp.lastMatch)
  print(/^(\w+\s)*$/.test('ab '.repeat(30000)), /\/\*(.|\n)*?\*\//.test('/*' + 'x'.repeat(60000) + '*/'))
`), `true,true,true,true
12 0 true true
B
true true`)

  // Repeated searches in one long string remember a position.
  assert.equal(run(`
  const line = 'a\u{1F600}\u6f22x\\n', text = line.repeat(20000), size = line.length
  let bad = 0, count = 0
  for (let i = 0, at; (at = text.indexOf('\\n', i)) >= 0; i = at + 1) if (at !== size * ++count - 1) bad++
  for (let i = text.length, at; i >= 0 && (at = text.lastIndexOf('x', i)) >= 0; i = at - 1) if (at !== size * count-- - 2) bad++
  for (let i = 0; i < 20000; i++) if (!text.startsWith('\u6f22x', i * size + 3) || text.startsWith('x', i * size + 2)) bad++
  let grown = text
  for (const c of 'pqr') {
    grown += c
    if (grown.indexOf(c, 90000) !== grown.length - 1 || grown.lastIndexOf('a', 99990) !== 99990) bad++
  }
  print(bad, count, text.indexOf('\\ude00', 50000), text.indexOf('a', 50001), text.includes('zz', 70000))
`), '0 0 50000 50004 false')

  assert.equal(run(String.raw`
  const s = '.'.repeat(31) + 'abcdE  123\u00a0q'
  print(/(?:ab)?cde/i.exec(s).index, /[0-9]+/.exec(s)[0])
  print(s.replace(/\s+/g, '_').slice(30), s.replace(/[a-z]+/gi, '!').slice(30))
  const r = /^abc/
  r.lastIndex = { valueOf() { print('coerced'); return 0 } }
  print(r.exec('xabc'), /^abc/m.exec('x\nabc').index)
`), `31 123
.abcdE_123_q .!  123\u00a0!
coerced
null 2`)

  // Operand groups must stay live in compiled code.
  assert.equal(run(String.raw`
  const wrap = f => function(...a) { return f.apply(this, a) + 1 }
  let bad = 0
  for (let i = 0; i < 400; i++) {
    class A { @wrap @wrap m(a) { return a } @wrap static s() { return 1 } }
    const { a, ...rest } = { a: 1, b: 2, c: 3 }
    if (new A().m(1) + A.s() !== 5 || rest.b + rest.c !== 5) bad++
  }
  print(bad)
`), '0')

  assert.equal(run(`
  const sv = new Intl.Collator('sv-SE')
  print(Array.from('öaÅzäÄåAÖ').sort(sv.compare).join(''))
  print(sv.compare('a\\u0308', 'ä'), new Intl.Collator('sv', { sensitivity: 'base' }).compare('z', 'å'))
`), `aAzåÅäÄöÖ
0 -1`)

  // An error releases the unfinished output.
  assert.equal(run(String.raw`
  const big = 'x'.repeat(1e6), points = Array(2e5).fill(97).concat(-1), cyclic = [big]
  cyclic.push(cyclic)
  for (let i = 0; i < 200; i++) {
    try { JSON.stringify([big, { toJSON() { throw 1 } }]) } catch {}
    try { JSON.stringify(cyclic) } catch {}
  }
  for (let i = 0; i < 600; i++) try { String.fromCodePoint(...points) } catch {}
  const inner = { toJSON() { try { JSON.stringify([big, 1n]) } catch {} return 'in' } }
  print(JSON.stringify([big, inner, 'z']).length, JSON.stringify(['z'.repeat(5e6)]).length)
`), '1000013 5000004')

  // localeCompare without locales gives the order of a new collator.
  assert.equal(run(String.raw`
  const { compare } = new Intl.Collator
  const list = ['', 'a', 'A', 'ab', 'aB', 'Ab', 'AB', 'aC', 'á', 'ab\u0301', '_', '@', '\x60', '1', 'a\0']
  print(list.every(a => list.every(b => a.localeCompare(b) === compare(a, b))))
`), 'true')

  // Names of languages with a script or a region.
  assert.equal(run(String.raw`
  const name = (l, codes, o) => codes.map(c => new Intl.DisplayNames(l, { type: 'language', ...o }).of(c)).join(' | ')
  print(name('en', ['de', 'de-AT', 'de-DE', 'es-419', 'pt-PT', 'zh-Hans', 'zh-Hans-CN', 'sr-Latn-RS', 'xx-US', 'xx']))
  print(name('en', ['de-AT', 'zh-Hans'], { languageDisplay: 'standard' }), name('en', ['xx', 'xx-US', 'de-QX', 'de-AT'], { fallback: 'none' }))
  print(name('de', ['de-AT', 'zh-Hans-CN']), name('ja', ['zh-Hans-CN', 'en-GB']), name('zh', ['zh-Hans-CN']), name('ko', ['zh-Hans-CN']))
`), `German | Austrian German | German (Germany) | Latin American Spanish | European Portuguese | Simplified Chinese | Chinese (Simplified, China) | Serbian (Latin, Serbia) | xx (United States) | xx
German (Austria) | Chinese (Simplified)  |  |  | Austrian German
Österreichisches Deutsch | Chinesisch (Vereinfacht, China) 中国語 (簡体字、中国) | イギリス英語 中文（简体，中国） 중국어(간체, 중국)`)

  // DurationFormat stops reading at the first unit that does not fit.
  assert.equal(run(String.raw`
  const log = []
  const values = { hours: 'numeric', minutes: 'long' }
  try { new Intl.DurationFormat('en', new Proxy({}, { get: (_, key) => (log.push(key), values[key]) })) } catch (error) { print(error.name, log.join()) }
`), `RangeError localeMatcher,numberingSystem,style,years,yearsDisplay,months,monthsDisplay,weeks,weeksDisplay,days,daysDisplay,hours,hoursDisplay,minutes,minutesDisplay`)

  // Sort order of ASCII, Latin letters and languages.
  assert.equal(run(String.raw`
  const sort = (l, words, o) => words.split(' ').sort(new Intl.Collator(l, o).compare).join(' ')
  print(Array.from({ length: 95 }, (_, i) => String.fromCharCode(32 + i)).reverse().sort((a, b) => a.localeCompare(b)).join('').trim())
  print(sort('en', 'z ß ss st æ af ad ø o p ł l m đ d e ð þ t œ ı i j ŋ n'), sort('fr', 'cote côté coté côte'))
  print(sort('cs', 'cz h ch i č d c'), sort('es', 'o nz ñ n'), sort('pl', 'm lz ł l b az ą'), sort('da', 'å z ø æ aa a A'), sort('sv', 'ö z ä å o'))
  print(sort('de', 'az ä ae ad'), sort('de-u-co-phonebk', 'az ä ae ad'), sort('tr', 'i I ı İ j h'), sort('hu', 'cz cs d c'), sort('et', 'z t s š'))
  print(['a\u00adb', 'a\0b', 'a\u200bb'].map(s => s.localeCompare('ab')).join(), 'a\u0308'.localeCompare('ä'), 'Б'.localeCompare('а'), '٢'.localeCompare('1'))
  print(sort('en', 'a10 a9 a010 a01 a1 b2 a٢', { numeric: true }), new Intl.Collator('en', { numeric: true }).compare('0'.repeat(50) + '7', '7'))
  const by = (sensitivity, a, b) => new Intl.Collator('en', { sensitivity }).compare(a, b)
  print(['base', 'accent', 'case', 'variant'].map(s => [by(s, 'a', 'á'), by(s, 'a', 'A'), by(s, 'æ', 'ae'), by(s, 'a', 'b')].join()).join(' '))
  print(new Intl.Collator('en', { ignorePunctuation: true }).compare('a-b, c', 'abc'), new Intl.Collator('en', { caseFirst: 'upper' }).compare('A', 'a'), new Intl.Collator('da').resolvedOptions().caseFirst)
  const long = 'x'.repeat(5000)
  print((long + 'a').localeCompare(long + 'b'), (long + 'é').localeCompare(long + 'e'), (long + 'e\u0301').localeCompare(long + 'é'), long.localeCompare(long + '\0'))
`), `_-,;:!?.'"()[]{}@*/\\&#%\`^+<=>|~$0123456789aAbBcCdDeEfFgGhHiIjJkKlLmMnNoOpPqQrRsStTuUvVwWxXyYzZ
ad æ af d đ ð e i ı j l ł m n ŋ o ø œ p ss ß st t z þ cote coté côte côté
c cz č d h ch i n nz ñ o az ą b l lz ł m A a z æ ø å aa o z å ä ö
ä ad ae az ad ae ä az h ı I i İ j c cz cs d s š z t
0,0,0 0 1 1
a01 a1 a٢ a9 a10 a010 b2 0
0,0,0,-1 -1,0,1,-1 0,-1,0,-1 -1,-1,1,-1
0 -1 upper
-1 1 0 0`)

  // Methods with a locale reuse the last formatter.
  assert.equal(run(String.raw`
  const d = new Date(Date.UTC(2001, 8, 9)), z = Temporal.ZonedDateTime.from('2024-05-06T10:00[America/New_York]')
  const long = { timeZoneName: 'long' }, zone = new Intl.DateTimeFormat('en', { timeZone: 'America/New_York', timeZoneName: 'long', hour: 'numeric' })
  for (const l of ['de', 'de', 'en-US', 'sv', 'de']) {
    print(d.toLocaleDateString(l, { timeZone: 'UTC' }), d.toLocaleDateString(l) === new Intl.DateTimeFormat(l).format(d), (1234.5).toLocaleString(l),
      'ä'.localeCompare('z', l), 'ä'.localeCompare('a', l, { sensitivity: 'base' }), z.toLocaleString('en', long), z.withTimeZone('Europe/Paris').toLocaleString('en', long))
  }
  print(zone.format(0), zone.format(1.6e10), 'ä'.localeCompare('z', ['sv']))
  for (const l of [null, 5, 'x-']) {
    for (const f of [l => 'a'.localeCompare('b', l), l => (5).toLocaleString(l), l => d.toLocaleDateString(l)]) try { print(f(l)) } catch (e) { print(e.name) }
  }
`), `9.9.2001 true 1.234,5 -1 0 5/6/2024, 10:00:00 AM Eastern Daylight Time 5/6/2024, 4:00:00 PM Central European Summer Time
9.9.2001 true 1.234,5 -1 0 5/6/2024, 10:00:00 AM Eastern Daylight Time 5/6/2024, 4:00:00 PM Central European Summer Time
9/9/2001 true 1,234.5 -1 0 5/6/2024, 10:00:00 AM Eastern Daylight Time 5/6/2024, 4:00:00 PM Central European Summer Time
2001-09-09 true 1 234,5 1 1 5/6/2024, 10:00:00 AM Eastern Daylight Time 5/6/2024, 4:00:00 PM Central European Summer Time
9.9.2001 true 1.234,5 -1 0 5/6/2024, 10:00:00 AM Eastern Daylight Time 5/6/2024, 4:00:00 PM Central European Summer Time
7 PM Eastern Standard Time 12 AM Eastern Daylight Time 1
TypeError
TypeError
TypeError
-1
5
9/9/2001
RangeError
RangeError
RangeError`)
}
