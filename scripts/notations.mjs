// Print src/intl_notation_data.inc: the symbols of currencies and the patterns of
// compact numbers. With --english print those of English for intl_english.inc.
import assert from 'node:assert/strict'
import { readFileSync } from 'node:fs'

const english = process.argv.includes('--english')
const data = readFileSync(new URL('../src/intl_locale_data.inc', import.meta.url), 'utf8')
const between = (from, to, pattern) => Array.from(data.split(from)[1].split(to)[0].matchAll(pattern), m => m[1]).sort()
const languages = between('Lintl_supported:', 'Lintl_region:', /\.asciz "([^"]{2,3})"/g)
  .filter(l => Intl.getCanonicalLocales(l)[0] === l && (!english || l === 'en'))
// Unknown languages have the row of English.
languages.unshift(...languages.splice(languages.indexOf('en'), 1))
const regions = between('Lintl_region:', 'Lintl_language:', /\.asciz "([A-Z]{2}|\d{3})",/g)
const scripts = ['', 'Arab', 'Cyrl', 'Deva', 'Hans', 'Hant', 'Latn']
const resolves = locale => new Intl.NumberFormat(locale).resolvedOptions().locale === locale
const currencies = [...new Set([...Intl.supportedValuesOf('currency'), 'XXX'])]
const categories = ['zero', 'one', 'two', 'few', 'many', 'other', 'exact']

// Texts with NUL at the end share the space of their ends.
let size = 1
const texts = new Map([['', 0]])
function place(bytes) {
  const key = bytes.toString('latin1')
  if (!texts.has(key)) {
    texts.set(key, size)
    size += bytes.length + 1
  }
  return texts.get(key)
}

// Marks for the direction after a symbol can be a part of their own.
function money(locale, currency, currencyDisplay) {
  const parts = new Intl.NumberFormat(locale, { style: 'currency', currency, currencyDisplay }).formatToParts(1)
  const at = parts.findIndex(p => p.type === 'currency'), next = parts[at + 1]?.value
  return parts[at].value + (currency !== 'EUR' && /^[\u200e\u200f]+$/.test(next) && parts.length === at + 2 ? next : '')
}
// The symbols that differ from those of the parent. The code stands for itself.
function symbols(locale, currencyDisplay, parent) {
  const own = new Map(currencies.map(c => [c, money(locale, c, currencyDisplay)]))
  const changed = [...own].filter(([c, text]) => text !== (parent?.get(c) ?? c))
  return [own, changed.map(([c, text]) => c + text + '\0').join('')]
}

// The text and the integer digits of a compact number in Latin digits
let numbers = new Map()
function compactParts(options, locale, value) {
  const key = JSON.stringify(options)
  if (!numbers.has(key)) numbers.set(key, new Intl.NumberFormat(locale, { numberingSystem: 'latn', notation: 'compact', ...options }))
  return numbers.get(key).formatToParts(value)
}
// Signs come first, except for those in the pattern.
function pattern(options, locale, value) {
  const parts = compactParts(options, locale, value)
  const place = { integer: '#', currency: '$', minusSign: '-', group: '', decimal: '', fraction: '' }
  return parts.map(p => place[p.type] ?? p.value).join('').replace(/#+/, '#')
}
// The integer digits of a value tell how many zeros a compact text stands for.
function removed(options, locale, value) {
  const parts = compactParts(options, locale, value)
  return String(Math.trunc(value)).length - parts.filter(p => p.type === 'integer').map(p => p.value).join('').length
}
// The rows of a list follow from the largest number down: the zeros of the first
// number, the zeros that it stands for, the text and those of plural categories.
function compact(locale, options) {
  numbers = new Map()
  // The category is that of the number before the text.
  const rules = new Intl.PluralRules(locale)
  const rows = [], standard = options.style ? pattern({ ...options, notation: 'standard', maximumFractionDigits: 0 }, locale, 1) : '#'
  for (let zeros = 0; zeros < 20; zeros++) {
    const found = new Map()
    const divisor = removed(options, locale, 2 * 10 ** zeros)
    // Compact numbers have two digits at least, and all before the text.
    for (const n of zeros > divisor ? [1, 1.01, 1.02, 1.03, 1.05, 1.1, 1.11, 1.2, 2, 2.1, 2.2, 2.3, 2.5] : [1, 2, 3, 5, 6, 8, 1.1, 1.2, 1.5, 2.1, 2.5, 5.5]) {
      const value = Math.round(n * 10 ** (zeros > divisor ? zeros - divisor : 1)) / (zeros > divisor ? 1 : 10) * 10 ** divisor
      const text = pattern(options, locale, Math.round(value))
      // A text without a number is for exactly one.
      const category = text.includes('#') ? rules.select(Number((value / 10 ** divisor).toFixed(1))) : 'exact'
      if (found.has(category)) assert(found.get(category) === text, [locale, value, category, text, found.get(category)].join(' '))
      else found.set(category, text)
    }
    const other = found.get('other') ?? found.values().next().value
    const text = other + [...found].filter(([, t]) => t !== other).map(([c, t]) => String.fromCharCode(17 + categories.indexOf(c)) + t).join('')
    const last = rows.at(-1)
    if (last ? last.divisor === divisor && last.text === text : divisor === 0 && text === standard) continue
    rows.push({ zeros, divisor, text })
  }
  return rows.reverse().map(r => String.fromCharCode(r.zeros + 1, r.divisor + 1) + r.text).join('')
}

const rows = new Map(), locales = []
function add(locale, parent) {
  const lists = ['symbol', 'narrowSymbol'].map((display, i) => symbols(locale, display, parent?.symbols[i] ?? root[i]))
  const record = [
    ...lists.map(([, text], i) => {
      if (parent && !text) return parent.record[i]
      // The list of the parent follows.
      const next = parent?.record[i] ?? base[i]
      return place(Buffer.concat([Buffer.from(text), Buffer.from([2, next & 255, next >> 8])]))
    }),
    ...[{ compactDisplay: 'short' }, { compactDisplay: 'long' }, { style: 'currency', currency: 'EUR', currencyDisplay: 'narrowSymbol' }]
      .map(options => place(Buffer.from(compact(locale, options))))
  ]
  const key = record.join()
  if (!rows.has(key)) rows.set(key, rows.size)
  const id = rows.get(key)
  if (!parent || parent.id !== id) locales.push([locale, id])
  return { id, record, symbols: lists.map(l => l[0]) }
}
// The symbols of all languages without their own.
const none = new Map(currencies.map(c => [c, c]))
const usual = ['symbol', 'narrowSymbol'].map(display => {
  const lists = languages.map(l => symbols(l, display, none)[0])
  return new Map(currencies.map(c => {
    const counts = new Map()
    for (const list of lists) counts.set(list.get(c), (counts.get(list.get(c)) ?? 0) + 1)
    return [c, [...counts].sort((a, b) => b[1] - a[1])[0][0]]
  }))
})
const root = usual
const base = root.map(list => place(Buffer.from([...list].filter(([c, t]) => c !== t).map(([c, t]) => c + t + '\0').join('') + '\x02\0\0', 'utf8')))
for (const language of languages) {
  const own = add(language)
  for (const script of scripts) {
    const written = script ? language + '-' + script : language
    if (script && !resolves(written)) continue
    const parent = script ? add(written, own) : own
    for (const region of regions) if (resolves(written + '-' + region)) add(written + '-' + region, parent)
  }
}
assert(size < 65536)

if (!english) console.log('// Symbols of currencies and compact patterns generated by scripts/notations.mjs.')
console.log('Lintl_notation_locales:')
for (const [locale, id] of locales) console.log(`  .asciz "${locale}"\n  .byte ${(id & 127) + 1},${(id >> 7) + 1},0`)
console.log('  .byte 0\n.p2align 1\nLintl_notation_rows:')
for (const key of rows.keys()) console.log('  .short ' + key)
console.log('Lintl_notation_text:\n  .byte 0')
for (const key of [...texts.keys()].slice(1)) {
  // Texts have bytes of their own, which .asciz takes in octal.
  console.log('  .asciz "' + Array.from(key, c => /[ !#-[\]-~]/.test(c) ? c : '\\' + c.charCodeAt().toString(8).padStart(3, '0')).join('') + '"')
}
console.log('.p2align 2')
console.error(locales.length, 'locales', rows.size, 'rows', texts.size, 'texts', size, 'bytes')
