import assert from 'node:assert/strict'
import { run } from './run.mjs'

const numbers = String.raw`
const f = new Float64Array(1), u = new Uint32Array(f.buffer)
for (let i = 0; i < 20000; i++) {
  u[0] = rnd(2 ** 32), u[1] = rnd(2 ** 32)
  if (i % 4 == 1) f[0] = rnd(1e9) / 10 ** rnd(12)
  if (i % 4 == 2) f[0] = (rnd(2 ** 32) * 2 ** 21 + rnd(2 ** 21)) * 2 ** (rnd(80) - 40)
  if (i % 4 == 3) u[1] = rnd(2 ** 20)
  const x = f[0], s = String(x)
  add(s), add(Number(s) === x || x !== x)
  add(x.toFixed(rnd(101))), add(x.toExponential(rnd(101))), add(x.toPrecision(1 + rnd(100)))
  add(x.toString(2 + rnd(35))), add(int(s, 2 + rnd(35)))
  add(parseFloat(s.slice(0, 1 + rnd(s.length)) + 'e' + (rnd(700) - 350)))
  add([x | 0, x >>> 0, x >> 3, Math.round(x), Math.fround(x), Math.trunc(x), x % 7, x % 0.1, Math.sqrt(x), 1 / x].join())
}
const digits = n => { let s = ''; while (n--) s += rnd(10); return s }
for (let i = 0; i < 20000; i++) {
  const s = pick(['', '-', '+']) + digits(rnd(25)) + pick(['', '.', '.' + digits(1 + rnd(30))]) +
    pick(['', '', 'e' + (rnd(700) - 350), 'E+' + rnd(30), 'e-' + rnd(330)])
  add([s, Number(s), parseFloat(s), parseInt(s), parseInt(s, 16)].join())
}
// Decimal strings at and next to the midpoint of two doubles.
for (let i = 0; i < 3000; i++) {
  const m = 2n * (2n ** 52n + BigInt(rnd(2 ** 32)) * BigInt(rnd(2 ** 20))) + 1n, k = rnd(1100)
  const up = m << BigInt(rnd(900)), down = String(m * 5n ** BigInt(k))
  add([Number(String(up)), Number(up + '.' + '0'.repeat(rnd(40)) + '1'), Number(String(up - 1n)), Number(up), Number(-up)].join())
  add([Number(down + 'e-' + k), Number(down + '1e-' + (k + 1)), Number(down.slice(0, -1) + '4e-' + k)].join())
}
// The same over the whole range, also as literals and JSON, where a far digit may decide.
for (let i = 0; i < 3000; i++) {
  const low = rnd(3), e = low ? rnd(2046) - 1075 : -1075
  const m = low ? pick([2n ** 52n, 2n ** 53n - 1n, 2n ** 52n + BigInt(rnd(2 ** 32))]) : BigInt(pick([rnd(3), rnd(2 ** 32) * 2 ** rnd(21)]))
  const n = 2n * m + 1n, k = Math.max(-e, 0), tie = e < 0 ? n * 5n ** BigInt(k) : n << BigInt(e)
  const s = String(tie), far = '0'.repeat(rnd(9) ? rnd(30) : 900)
  for (const [t, p] of [[s, 0], [s + far + 1, far.length + 1], [String(tie - 1n) + '9' + far, far.length + 1], [s.slice(0, 17 + rnd(6)), 0]]) {
    const text = t[0] + '.' + t.slice(1) + '0e' + (s.length - 1 - k)
    add([Number(text), parseFloat('-' + text), JSON.parse(text), i % 8 ? '' : (0, eval)(text)].join())
    if (k && k < 400) add(Number('.' + '0'.repeat(Math.max(k + p - t.length, 0)) + t))
  }
}
for (const s of ['952394493952779967599258404033261809842473609316889096778722478089251954455880747273540919277176512305907538425596607881695113002983651591216542253056.00000000000001',
  '0.' + '0'.repeat(5000) + '1e5001', '1' + '0'.repeat(5000) + 'e-5000', '1e99999999999999999999', '1e-99999999999999999999', '0e99999999999999999999',
  '2.2250738585072011e-308', '9007199254740993', '1e23', '8.41e21', '4.9406564584124654e-324',
  '2.4703282292062327e-324', '2.4703282292062328e-324', '1.7976931348623158e308', '1.7976931348623159e308',
  '0x1fffffffffffff8', '0b12', '0o17', '0x', '1e', '1e+', ' 12 ', '\u00a012\ufeff', '\u180e1', '1_000', '+.5', '5.', '.e1',
  '.', '', ' ', 'Infinity', '-Infinity', '+Infinity', 'infinity', 'Infinityx', '-0', '-0x10', '00012', '1e1000', '-1e-1000',
  '0.' + '0'.repeat(400) + '1', '1' + '0'.repeat(400), '1e3.5', '12abc', '1 2', '１２', '0e0', '-.0e-0'])
  add([Number(s), parseFloat(s), parseInt(s), int(s, 36), +(s + '0'), Object.is(Number(s), -0)].join())
done()
`

const math = String.raw`
// Compare ten digits because the last bits of these functions may differ.
const one = ['sin', 'cos', 'tan', 'asin', 'acos', 'atan', 'sinh', 'cosh', 'tanh', 'asinh', 'acosh', 'atanh',
  'exp', 'expm1', 'log', 'log1p', 'log2', 'log10', 'cbrt']
const exact = ['sqrt', 'abs', 'floor', 'ceil', 'round', 'trunc', 'sign', 'fround', 'f16round', 'clz32']
const edge = [0, -0, 1, -1, 0.5, 2, Math.PI, Math.PI / 2, Math.E, 1e-10, 1e-320, 1e22, 1e300, 2 ** 53, 710, -745.2,
  0.49999999999999994, 2 ** 31, -(2 ** 31), 4503599627370497.5, NaN, Infinity, -Infinity]
const num = () => rnd(8) ? (rnd(2e6) - 1e6) / 10 ** rnd(9) * 10 ** rnd(5) : pick(edge) * pick([1, -1, 3, 0.1])
const short = v => typeof v == 'number' && v && isFinite(v) ? v.toPrecision(10) : Object.is(v, -0) ? '-0' : v
for (let i = 0; i < 4000; i++) {
  const x = num(), y = num(), z = rnd(2) ? rnd(40) - 20 : y
  add(one.map(f => short(Math[f](x))).join())
  add(exact.map(f => { const v = Math[f](x); return Object.is(v, -0) ? '-0' : v }).join())
  add([Math.atan2(x, y), Math.pow(x, z), x ** z, Math.hypot(x, y), Math.hypot(x, y, z)].map(short).join())
  add([Math.max(x, y, z), Math.min(x, y), Math.imul(x, y), x % y, Math.max(), Math.min(x)].map(v => Object.is(v, -0) ? '-0' : v).join())
}
done()
`

const arithmetic = String.raw`
// Random expressions run in loops and in hot calls while the operand types change.
const values = [0, -0, 1, -1, 2, 3, 7, 31, 32, 33, 255, 65535, 2 ** 31 - 1, -(2 ** 31), 2 ** 31, 2 ** 32 - 1, 2 ** 32,
  2 ** 53, -(2 ** 53), 0.5, -1.5, 1e-7, 1e21, 1e308, 5e-324, NaN, Infinity, -Infinity, '5', '', ' 12 ', 'x', '0x10',
  '-0', null, undefined, true, false, 10n, -3n, [], [4], { valueOf() { return 7 } }, { toString() { return '9' } }]
const binary = ['+', '-', '*', '/', '%', '&', '|', '^', '<<', '>>', '>>>', '<', '<=', '>', '>=', '==', '!=', '===', '!==', '&&', '||', '??']
const unary = ['-', '+', '~', '!', 'typeof ', 'void ']
function expr(d) {
  if (!d || !rnd(4)) return pick(['a', 'b', 'c', 'i', '(i & 7)', '0.5', '-1', '2147483647', "'s'", String(rnd(100))])
  const k = rnd(12)
  if (k == 0) return '(' + pick(unary) + ' ' + expr(d - 1) + ')'
  if (k == 1) return '(' + expr(d - 1) + ' ? ' + expr(d - 1) + ' : ' + expr(d - 1) + ')'
  if (k == 2) return 'Math.' + pick(['abs', 'floor', 'ceil', 'round', 'trunc', 'sign', 'fround', 'clz32', 'sqrt']) + '(' + expr(d - 1) + ')'
  if (k == 3) return 'Math.' + pick(['imul', 'max', 'min']) + '(' + expr(d - 1) + ', ' + expr(d - 1) + ')'
  return '(' + expr(d - 1) + ' ' + pick(binary) + ' ' + expr(d - 1) + ')'
}
const show = v => Object.is(v, -0) ? '-0' : typeof v + String(v)
for (let n = 0; n < 500; n++) {
  const e = expr(4)
  const loop = Function('a', 'b', 'c', 'n', 'let r = 0; for (let i = 0; i < n; i++) r = (r + (' + e + ')) | 0; return r')
  const call = Function('a', 'b', 'c', 'i', 'return ' + e)
  const numbers = [rnd(100), rnd(1000) - 500, rnd(100) / 8]
  for (let k = 0; k < 6; k++) {
    const [a, b, c] = k < 2 ? numbers : [pick(values), pick(values), pick(values)]
    add(attempt(() => loop(a, b, c, 300)))
    for (let i = 0; i < 40; i++) add(attempt(() => show(call(a, b, c, i * 37 - 500))))
    add(attempt(() => show(call(numbers[0], b, numbers[2], 2 ** 31 - 1))))
  }
}
done()
`

const bigint = String.raw`
const big = () => {
  if (!rnd(6)) return (1n << BigInt(rnd(300))) + BigInt(rnd(3) - 1)
  let v = 0n
  for (let n = rnd(rnd(2) ? 3 : 30); n-- >= 0;) v = v << 32n | BigInt(rnd(2 ** 32))
  return rnd(2) ? v : -v
}
for (let i = 0; i < 5000; i++) {
  const a = big(), b = big(), n = BigInt(rnd(200)), r = 2 + rnd(35), bits = rnd(130)
  add([a + b, a - b, a * b, a & b, a | b, a ^ b, ~a, -a, a << n, a >> n, b << -n, b >> -n].join())
  if (b) add([a / b, a % b, a / b * b + a % b == a].join())
  add([a < b, a == b, a > Number(b), a == Number(a), a < 1.5, a == String(a), a < 'x', a >= 2 ** 53].join())
  add([a.toString(r), BigInt.asIntN(bits, a), BigInt.asUintN(bits, a), Number(a), BigInt(Number(a)), int(a.toString(r), r)].join())
  add([BigInt(String(a)) == a, BigInt('0x' + (a < 0n ? -a : a).toString(16)) == (a < 0n ? -a : a), (a % 1000n) ** BigInt(rnd(40))].join())
  add([BigInt.asIntN(64, a) == new BigInt64Array([a])[0], BigInt.asUintN(64, a) == new BigUint64Array([a])[0], typeof (a * 0n), a ? 1 : 0].join())
}
for (const s of ['', ' ', '0x', '-0x1', '1e3', '1.0', '0b101', ' 12\n', '१', '1n', '+5', '-', '00', '0o8', '9'.repeat(500)])
  add(attempt(() => BigInt(s)))
for (const v of [0.5, 2 ** 53, 1e21, -1e300, NaN, Infinity, -0, true, null, undefined, '', [], [7], {}])
  add(attempt(() => BigInt(v)))
done()
`

// Values on both sides of the 128-bit limits and the size of a split product.
const limbs = String.raw`
const big = n => {
  let s = '0x' + rnd(16).toString(16)
  while (n--) s += pick(['00000000', 'ffffffff', '80000000', rnd(2 ** 32).toString(16).padStart(8, '0'), rnd(2 ** 32).toString(16).padStart(8, '0')])
  return rnd(2) ? -BigInt(s) : BigInt(s)
}
for (const [count, size] of [[1200, 4], [800, 12], [200, 60], [30, 300], [4, 1500]]) {
  for (let i = 0; i < count; i++) {
    const a = big(rnd(size)), b = big(rnd(size)), m = a < 0n ? -a : a, text = a.toString(2 + rnd(35))
    add([a * b, a * a, b && a / b, b && a % b, b && (a * b + b / 2n) % b, text].join())
    add([BigInt(String(a)) === a, BigInt('0b' + m.toString(2)) === m, BigInt('0o' + m.toString(8)) === m, BigInt('0x' + m.toString(16)) === m].join())
  }
}
for (const e of [0, 1, 31, 32, 63, 64, 65, 128, 3000]) for (const b of [2n, -7n, 2n ** 32n - 1n, 2n ** 64n - 1n]) add(b ** BigInt(e))
for (let e = 0n; e < 40n; e++) add([0n ** e, 1n ** e, (-1n) ** e, (-1n) ** (e << 20n)].join())
for (const s of ['', '-0', '000', '0x', '0xg', '1_0', '0b2', '0o78', '1234567890123456789x', '9'.repeat(19), '1' + '0'.repeat(19), ' 5\n', '0xFfAb', '1n']) add(attempt(() => BigInt(s)))
add([1_000_000_000_000_000_000_000n, 0xffff_ffff_ffff_ffff_fn, 0o777_7n].join())
for (let i = 0; i < 20000; i++) {
  const x = pick([() => rnd(1e5) / 8, () => rnd(1e6) / 1000, () => -rnd(1e6) * rnd(1e6) / 997, () => 10 ** (rnd(40) - 20) * pick([1, 1 - 2 ** -53]),
    () => (rnd(2000) + .5) / 10 ** rnd(6), () => rnd(1e6) * 2 ** (rnd(60) - 20)])()
  add([x.toFixed(rnd(22)), x.toPrecision(1 + rnd(20)), x.toExponential(rnd(20))])
}
done()
`

const remainder = String.raw`
// Fractional operands, signed zeros, quotients that round up and huge ones.
const mod = Function('a', 'b', 'return a % b')
const edge = [0, 0.5, 1, 1.1, 2, 2.5, 3, 0.1, 0.3, 0.7, 5e-324, 1e-310, 2.2250738585072014e-308, 1.7976931348623157e308, 2 ** 53, 2 ** 53 + 2, 2 ** 52 + 0.5,
  2 ** 31, 2 ** 32, Math.PI * 2, 1e17, 1e300, Infinity, NaN, 123456789.123]
for (let i = 0; i < 3000; i++) mod(i + 0.5, 2)
const show = x => Object.is(x, -0) ? '-0' : String(x)
for (const a of edge) for (const b of edge) add([mod(a, b), mod(-a, b), mod(a, -b), mod(-a, -b)].map(show))
const real = n => (rnd(2 ** 30) / 2 ** 30 - 0.5) * 10 ** (rnd(2 * n) - n)
for (let i = 0; i < 40000; i++) {
  const y = real(10), x = [y * rnd(1000), y * rnd(1e6) * (1 + 2 ** -52), y * rnd(1e6) * (1 - 2 ** -53), real(15), rnd(1e6) / 8][i % 5]
  add(show(mod(x, y)))
}
done()
`

export default { remainder, numbers, math, arithmetic, bigint, limbs }

export function checks() {
  // Plural rules use the rounded digits.
  assert.equal(run(String.raw`
  const plural = (l, o, n) => new Intl.PluralRules(l, o).select(n)
  print(plural('en', { maximumFractionDigits: 0 }, 1.2), plural('en', {}, 1.0001), plural('ru', { minimumFractionDigits: 1 }, 1))
  for (const l of ['cs', 'lt', 'sl', 'cy', 'he', 'lv', 'ro', 'hi', 'ne', 'lo'])
    print(l, [0, 1, 2, 3, 5, 11, 21].map(n => plural(l, {}, n)).join(), plural(l, { type: 'ordinal' }, 1))
  print(new Intl.PluralRules('fr').selectRange(0, 1), new Intl.PluralRules('ru').selectRange(1, 2))
  print(new Intl.RelativeTimeFormat('en').format(1.0004, 'day'), new Intl.RelativeTimeFormat('fr').format(2, 'day'))
  const n = new Intl.NumberFormat('en')
  print((10n ** 1000n).toLocaleString().length, n.format('0.' + '0'.repeat(960) + '1'), n.format('9'.repeat(309)))
`), `one one other
cs other,one,few,few,other,other,other other
lt other,one,few,few,few,other,one other
sl other,one,two,few,other,other,other other
cy zero,one,two,few,other,other,other one
he other,one,two,other,other,other,other other
lv zero,one,other,other,other,zero,one other
ro few,one,few,few,few,few,other one
hi one,one,other,other,other,other,other one
ne other,one,other,other,other,other,other one
lo other,other,other,other,other,other,other one
one few
in 1 day dans 2 jours
1334 0 ∞`)

  // Cornish has dual categories for some thousands.
  assert.equal(run(`
  const rules = new Intl.PluralRules('kw')
  print([20000, 21000, 40000, 60000, 70000, 80000, 90000, 100000, 180000, 200000, 1100000].map(n => rules.select(n)))
`), 'two,other,two,two,other,two,other,two,two,other,two')

  // Strings keep all digits, but zero and infinity follow the number.
  assert.equal(run(String.raw`
  const f = new Intl.NumberFormat('en', { maximumFractionDigits: 20 }), up = new Intl.NumberFormat('en', { maximumFractionDigits: 0, roundingMode: 'ceil' })
  print(['+12345678901234567890', '1.2345678901234567890123e22', ' 1.23456789012345678901 ', '0xffffffffffffffffff', '-.5', '0012', '1E3', '1e400', '-0', 'x'].map(s => f.format(s)).join(' '))
  print(up.format('0.' + '0'.repeat(300) + '1'), up.format('1e-400'), f.format('0.' + '0'.repeat(500) + '123e505'))
`), `12,345,678,901,234,567,890 12,345,678,901,234,567,890,123 1.23456789012345678901 4,722,366,482,869,645,213,695 -0.5 12 1,000 ∞ -0 NaN
1 0 12,300`)

  // Symbols, grouping and patterns of the locale, and plurals of units.
  assert.equal(run(String.raw`
  const show = s => s.replace(/[^ -~]/g, c => '<' + c.charCodeAt().toString(16) + '>')
  for (const l of ['sk', 'vi', 'ca', 'pl', 'de-CH', 'de-AT', 'es-MX', 'es-419', 'pt-PT', 'sv', 'ee', 'hi', 'ar-EG', 'tr'])
    print(l, show([[1234567.5], [-1234], [0.5, { style: 'percent' }], [-5, { style: 'currency', currency: 'CHF' }], [5, { style: 'currency', currency: 'EUR', signDisplay: 'always' }]]
      .map(([v, o]) => new Intl.NumberFormat(l, o).format(v)).join(' | ')))
  const unit = (l, v, o) => show(new Intl.NumberFormat(l, { style: 'unit', unit: 'day', unitDisplay: 'long', ...o }).format(v))
  print(unit('en', 1e6, { notation: 'compact' }), unit('en', '1.0', { minimumFractionDigits: 1 }), unit('fr', 0), unit('fr', 1.5), unit('fr', 2), unit('de', 1))
  const duration = (l, style, v) => show(new Intl.DurationFormat(l, { style }).format(v))
  print(duration('en', 'long', { milliseconds: 1000, microseconds: 1 }), duration('de', 'long', { years: 1234567, minutes: 1000 }),
    duration('de', 'digital', { hours: 1, seconds: 1, milliseconds: 500 }), duration('en-IN', 'long', { years: 1234567 }), duration('sv', 'narrow', { days: -1 }))
  const relative = (l, v, u) => show(new Intl.RelativeTimeFormat(l).format(v, u))
  print(relative('pl', 1e20, 'day'), relative('ru', 21, 'day'), relative('ru', 3, 'day'), relative('fr', 1.5, 'day'), relative('en', -1, 'day'))
`), `sk 1<a0>234<a0>567,5 | -1<a0>234 | 50<a0>% | -5,00<a0>CHF | +5,00<a0><20ac>
vi 1.234.567,5 | -1.234 | 50% | -5,00<a0>CHF | +5,00<a0><20ac>
ca 1.234.567,5 | -1.234 | 50<a0>% | -5,00<a0>CHF | +5,00<a0><20ac>
pl 1<a0>234<a0>567,5 | -1234 | 50% | -5,00<a0>CHF | +5,00<a0><20ac>
de-CH 1'234'567.5 | -1'234 | 50% | CHF-5.00 | <20ac>+5.00
de-AT 1<a0>234<a0>567,5 | -1<a0>234 | 50<a0>% | -CHF<a0>5,00 | +<20ac><a0>5,00
es-MX 1,234,567.5 | -1,234 | 50% | -CHF<a0>5.00 | +<20ac>5.00
es-419 1,234,567.5 | -1,234 | 50% | -CHF<a0>5.00 | +<20ac>5.00
pt-PT 1<a0>234<a0>567,5 | -1234 | 50% | -5,00<a0>CHF | +5,00<a0><20ac>
sv 1<a0>234<a0>567,5 | <2212>1<a0>234 | 50<a0>% | <2212>5,00<a0>CHF | +5,00<a0><20ac>
ee 1,234,567.5 | -1234 | 50% | -CHF<a0>5.00 | +<20ac>5.00
hi 12,34,567.5 | -1,234 | 50% | -CHF<a0>5.00 | +<20ac>5.00
ar-EG <661><66c><662><663><664><66c><665><666><667><66b><665> | <61c>-<661><66c><662><663><664> | <665><660><66a><61c> | <61c>-<200f><665><66b><660><660><a0>CHF | <61c>+<200f><665><66b><660><660><a0><20ac>
tr 1.234.567,5 | -1.234 | %50 | -CHF<a0>5,00 | +<20ac>5,00
1M days 1.0 days 0<a0>jour 1,5<a0>jour 2<a0>jours 1 Tag
1,000 milliseconds, 1 microsecond 1.234.567 Jahre, 1.000 Minuten 1:00:01,5 12,34,567 years <2212>1d
za 100<a0>000<a0>000<a0>000<a0>000<a0>000<a0>000 dni <447><435><440><435><437> 21 <434><435><43d><44c> <447><435><440><435><437> 3 <434><43d><44f> dans 1,5 jour 1 day ago`)

  // A locale uses the short symbol of its own currency.
  assert.equal(run(String.raw`
  const money = (l, currency, currencyDisplay) => new Intl.NumberFormat(l, { style: 'currency', currency, currencyDisplay }).format(1.5).replace(/\s/g, '_')
  print(['en-CA CAD', 'en-CA USD', 'en CAD', 'de CAD', 'pl PLN', 'es-MX MXN', 'zh-HK HKD', 'en TWD', 'en CLF', 'en XXX'].map(s => money(...s.split(' '), 'symbol')).join(' '))
  print(['en CAD', 'en CNY', 'de RUB', 'en USD', 'en CHF'].map(s => money(...s.split(' '), 'narrowSymbol')).join(' '), money('en', 'CAD', 'code'))
`), `$1.50 US$1.50 CA$1.50 1,50_CA$ 1,50_zł $1.50 HK$1.50 NT$1.50 CLF_1.5000 ¤1.50
$1.50 ¥1.50 1,50_₽ $1.50 CHF_1.50 CAD_1.50`)
}
