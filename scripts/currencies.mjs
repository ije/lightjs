// Write src/intl_currency_data.bin with the names of currencies, their index in
// src/intl_currency_blocks.inc and the constants of the decoder in
// src/intl_currency_data.inc. With --check compare the files instead. With
// --english print the index and names of English for intl_english.inc.
//
// A block holds the names of one language or region, one line per currency of
// Lintl_currency_codes: the plural forms from zero to many and other, joined
// with ~, or a single form. A name for DisplayNames that differs from the form
// for one precedes them with a tab. Without a name, a region has the line of
// its parent and a language has the code. The first line of a block declares
// characters outside ASCII that bytes from 128 on stand for, besides those of
// its parent. A block with too many of them starts with the byte 255 and has
// UTF-8 instead, like all of its descendants.
//
// model.mjs predicts each bit from the parents of a block and the text so far.
import assert from 'node:assert/strict'
import { readFileSync, writeFileSync } from 'node:fs'
import { Model, curve, encode, rates } from './model.mjs'

const english = process.argv.includes('--english')
const data = readFileSync(new URL('../src/intl_locale_data.inc', import.meta.url), 'utf8')
const between = (from, to, pattern) => Array.from(data.split(from)[1].split(to)[0].matchAll(pattern), m => m[1])
const languages = between('Lintl_supported:', 'Lintl_region:', /\.asciz "([^"]{2,3})"/g)
  .filter(l => Intl.getCanonicalLocales(l)[0] === l && (!english || l === 'en')).sort()
const regions = [...between('Lintl_region:', 'Lintl_language:', /\.asciz "([A-Z]{2})",/g), '001', '150', '419']
const scripts = ['', 'Arab', 'Cyrl', 'Deva', 'Hans', 'Hant', 'Latn']

// The data has 13 major currencies for every language and the one of its main
// region. These languages have the others too, except for some that are out of
// use, no money or of places with few people, unless the language is official
// there. English has all of them.
const complete = 'am ar bg bn ca cs da de el en es et fa fi fil fr gu he hi hr hu id it ja kn ko lt lv ml mr ms nb nl no pl pt ro ru sk sl sr sv sw ta te th tr uk vi zh'.split(' ')
const major = 'USD EUR JPY GBP CNY INR AUD CAD CHF KRW BRL MXN RUB'.split(' ')
const rare = ('ANG CUC HRK SLL SVC ZWL XDR XSU XXX SHP FKP GIP BMD KYD AWG BBD BZD BSD SBD VUV WST TOP XPF XCD XCG STN ' +
  'KMF DJF SCR LSL SZL BTN SRD GYD FJD CVE BND MVR MOP ERN GMD LRD MRU BIF').split(' ')
const codes = [...new Set([...major, ...Intl.supportedValuesOf('currency'), 'XXX'])]
const shared = { XOF: 'BF BJ CI GW ML NE SN TG', XAF: 'CF CG CM GA GQ TD', EUR: 'ME XK', XPF: 'NC PF' }
// Codes that start with a region but are not its money.
const old = ['BYR', 'BOV', 'CHE', 'CHW', 'COU', 'MXV', 'USN', 'UYI', 'UYW', 'VED']
const resolves = locale => new Intl.NumberFormat(locale).resolvedOptions().locale === locale
const places = currency => shared[currency]?.split(' ') ?? [currency.slice(0, 2)]
function local(language) {
  const { region } = new Intl.Locale(language).maximize()
  return Object.keys(shared).find(c => places(c).includes(region)) ??
    codes.find(c => c.startsWith(region) && !old.includes(c)) ?? 'EUR'
}
function covered(language) {
  if (language === 'en') return codes
  if (!complete.includes(language)) return [...major, local(language)]
  return codes.filter(c => !rare.includes(c) || places(c).some(region => resolves(language + '-' + region)))
}

// Parents that make the data small. English has none and common languages have a
// single one, because reading a name takes longer with more of them.
const tree = {
  agq: 'jgo',
  ak: 'blo',
  am: 'ccp chr csw dz hy ka km lo my nqo sat shi shn si syr ti vai yi',
  ar: 'ars fa',
  az: 'tk uz',
  ba: 'ce cv kk ky tt',
  bas: 'agq ewo nmg sg',
  bg: 'mk os sr tg',
  bn: 'as mni',
  ceb: 'ak om xh zu',
  cs: 'dsb sk sl',
  dav: 'guz luy mer',
  de: 'gsw khq lb wae',
  dsb: 'eo hsb',
  dz: 'bo',
  ebu: 'dav kab kam luo saq',
  ee: 'smn',
  en: 'ceb cs de ee fi fil fo hu lt naq nl pcm ru sv tr wo',
  es: 'gl ia qu',
  et: 'se',
  ewo: 'ksf nnh yav',
  fa: 'he lrc mzn',
  fi: 'et kgp',
  fil: 'ga',
  fo: 'is',
  fr: 'mfe rm',
  ga: 'cy gd',
  gl: 'ast',
  gu: 'bn hi kn or',
  ha: 'ff',
  hi: 'mai mr ne sa xnr',
  ia: 'eu',
  id: 'el ha jv mi ms sw',
  it: 'ca ro sc scn sq vec',
  jv: 'br su',
  kab: 'tzm',
  kam: 'ki',
  khq: 'bm dje ses twq',
  kn: 'ta te',
  ko: 'am ja ur zh',
  ksb: 'asa',
  lb: 'ksh',
  lt: 'lv',
  lu: 'ln tok',
  luo: 'kln',
  mai: 'doi',
  mi: 'kxv',
  mn: 'sah',
  mr: 'brx kok',
  ms: 'ig th vi',
  nb: 'da nn no',
  nl: 'af fy',
  nmg: 'mua',
  nyn: 'cgg lu sn xog',
  pcm: 'yo',
  ps: 'ug',
  pt: 'ar bas es fr id it pl seh',
  qu: 'kea mg yrl',
  rm: 'fur',
  rof: 'sbp',
  ru: 'ba be bg mn uk',
  rwk: 'kde ksb',
  saq: 'mas teo',
  shi: 'zgh',
  sl: 'bs hr',
  smn: 'kl mt',
  sn: 'nd',
  sq: 'ku',
  sv: 'nb',
  sw: 'so to',
  te: 'ml',
  tr: 'az',
  ur: 'ks ps sd',
  vun: 'bez ebu jmc nyn rof rwk',
  wo: 'dyo kkj',
  xnr: 'pa',
  xog: 'lg rn',
  zh: 'yue'
}
const parents = new Map(Object.entries(tree).flatMap(([p, children]) => children.split(' ').map(c => [c, p])))

const categories = ['zero', 'one', 'two', 'few', 'many', 'other']
function samples(locale) {
  const found = new Map()
  for (const [digits, values] of [[0, [...Array(201).keys(), 1000, 1e6]], [1, [1.5, 0.5, 2.5, 1.1, 0.1, 1, 0, 10, 3.4]]]) {
    const rules = new Intl.PluralRules(locale, { minimumFractionDigits: digits, maximumFractionDigits: digits })
    for (const value of values) {
      const category = rules.select(value)
      if (!found.has(category)) found.set(category, { value, digits })
    }
  }
  return categories.filter(c => found.has(c)).map(category => ({ category, ...found.get(category) }))
}

// The place of the name in the text around the number.
const shapes = ['# $', '#$', '$ #', '$#', '#\u00a0$', '# $,$ #', '#\u202f$']
function read(locale, currencies) {
  const forms = samples(locale), names = new Map(), found = new Map()
  const display = new Intl.DisplayNames(locale, { type: 'currency', fallback: 'none' })
  const symbolOf = currency => new Intl.NumberFormat(locale, { style: 'currency', currency }).formatToParts(0)
    .find(p => p.type === 'currency').value
  // Some regions of ICU have the symbol next to the name. Leave it out.
  const doubled = new Intl.NumberFormat(locale, { style: 'currency', currency: 'EUR', currencyDisplay: 'name' }).format(1).includes('€')
  const formats = currency => forms.map(({ category, value, digits }) => {
    const parts = new Intl.NumberFormat(locale, { style: 'currency', currency, currencyDisplay: 'name',
      minimumFractionDigits: digits, maximumFractionDigits: digits, numberingSystem: 'latn' }).formatToParts(value)
    const money = parts.filter(p => p.type === 'currency').map(p => p.value)
    const symbol = symbolOf(currency)
    if (money.length > 1) return money.at(-1)
    if ((doubled || !/\p{L}/u.test(symbol)) && /^[\s\u200b]/.test(money[0].slice(symbol.length)) && money[0].startsWith(symbol)) {
      return money[0].slice(symbol.length).trim()
    }
    const text = parts.map(p => p.type === 'currency' ? '$' : p.type === 'literal' ? p.value : '#').join('').replace(/#+/, '#')
    if (!found.has(category)) found.set(category, text)
    return money[0]
  })
  for (const currency of currencies) {
    const all = formats(currency), one = all[Math.max(forms.findIndex(f => f.category === 'one'), 0)]
    const main = forms.some(f => f.category === 'one') ? one : all.at(-1)
    const name = display.of(currency) ?? currency
    let line = all.every(n => n === all[0]) ? all[0] : all.join('~')
    if (line === currency) continue
    if (name !== main) line = name + '\t' + line
    names.set(currency, line)
  }
  // The form for one can have a place of its own.
  const other = found.get('other') ?? '# $', one = found.get('one') ?? other
  const shape = shapes.indexOf(one === other ? other : one + ',' + other)
  assert(shape >= 0 && forms.every(f => f.category === 'one' || (found.get(f.category) ?? other) === other), locale)
  const present = forms.reduce((n, f) => n | (f.category === 'other' ? 0 : 1 << categories.indexOf(f.category)), 0)
  return { names, shape: shape << 5 | present }
}

const blocks = [], index = []
const lines = (names, inherited = new Map()) => {
  const list = codes.map(c => names.get(c) === inherited.get(c) ? '' : names.get(c) ?? c)
  while (list.length && !list.at(-1)) list.pop()
  return list
}
for (const language of languages) {
  const currencies = covered(language)
  const base = read(language, currencies)
  if (base.names.size) blocks.push({ name: language, parent: parents.get(language), names: base.names, lines: lines(base.names), shape: base.shape, currencies })
}
const count = blocks.length
for (let i = 0; i < count; i++) {
  const language = blocks[i], seen = new Map()
  for (const script of scripts) {
    const written = script && resolves(language.name + '-' + script) ? language.name + '-' + script : ''
    if (script && !written) continue
    let base = language
    for (const region of ['', ...regions]) {
      const locale = [written || language.name, region].filter(Boolean).join('-')
      if (region ? !resolves(locale) : !script) continue
      const { names, shape } = read(locale, language.currencies)
      const own = lines(names, base.names)
      if (!own.length && shape === base.shape) continue
      const key = JSON.stringify([base.name, shape, own])
      if (!seen.has(key)) {
        seen.set(key, { name: locale, parent: base.name, names, lines: own, shape, currencies: language.currencies, region: true })
        blocks.push(seen.get(key))
      }
      index.push({ language: i, script: scripts.indexOf(script), region, block: seen.get(key) })
      if (!region) base = seen.get(key)
    }
  }
}

const byName = new Map(blocks.map(b => [b.name, b]))
const depth = block => block ? depth(byName.get(block.parent)) + 1 : 0
// The decoder has MODEL_LEVELS for 9 blocks and no names without a character.
assert(blocks.every(b => depth(b) <= 9 && b.lines.every(l => !/^\t|\t$/.test(l))))
function compress(parent, model) {
  for (const block of blocks) {
    if (block.parent !== parent) continue
    const next = new Model(model)
    const { table, bytes } = encode(block.lines, next.alphabet)
    next.alphabet = table
    block.length = bytes.length + (byName.get(parent)?.length ?? 0)
    block.data = next.code(bytes)
    compress(block.name, next)
  }
}
compress()

const number = text => Array.from(text).reduce((n, c) => n * 27 + (c.charCodeAt() & 31), 0)
const wrap = (directive, values) => {
  const lines = []
  for (let i = 0; i < values.length; i += 12) lines.push('  ' + directive + ' ' + values.slice(i, i + 12).join(','))
  return lines
}
const entries = index.map(({ language, script, region, block }) => {
  const key = number(region.slice(0, 2))
  assert(key < 1024 && !regions.some(r => r !== region && region && number(r.slice(0, 2)) === key))
  return ((language << 3 | script) << 10 | key) << 9 | blocks.indexOf(block)
})
const records = blocks.map(b => {
  const parent = blocks.indexOf(byName.get(b.parent)) + 1
  assert(b.data.length < 1 << 13 && parent < 1 << 9 && b.length < 180000 && b.lines.length <= codes.length &&
    Buffer.byteLength(b.lines.join('\n')) < 40000)
  return b.shape << 22 | parent << 13 | b.data.length
})
assert(count < 256 && blocks.length < 512 && codes.length < 170)
const source = [
  '// Generated by scripts/currencies.mjs from ICU ' + process.versions.icu + '.',
  '// See intl_segmenter_data.inc for the Unicode license.',
  '#define CURRENCY_COUNT ' + codes.length,
  '#define BLOCK_SIZE_MASK 0x1fff',
  '#define BLOCK_PARENT_SHIFT 13  // number of the parent plus one or zero',
  '#define BLOCK_PARENT_MASK 0x1ff',
  '#define BLOCK_SHAPE_SHIFT 22   // a bit for each plural form from zero to many, then the shape',
  'Lmodel_curve:', ...wrap('.short', curve),
  'Lmodel_rates:', ...wrap('.short', rates),
  'Lcurrency_codes:', ...wrap('.ascii', codes.map(c => '"' + c + '"')),
  '.p2align 2', ''
].join('\n')
const table = [
  '// Generated by scripts/currencies.mjs from ICU ' + process.versions.icu + '.',
  '// See intl_segmenter_data.inc for the Unicode license.',
  '.p2align 2',
  '// The first blocks are of the languages, the others of regions.',
  'Lcurrency_blocks:', ...wrap('.long', records),
  '// Language, script and region, then the block.',
  'Lcurrency_places:', ...wrap('.long', [...entries, 0]),
  'Lcurrency_scripts:',
  '  .ascii ' + scripts.slice(1).map(s => '"' + s + '"').join(','), '  .long 0',
  '// The number of languages and their keys.',
  'Lcurrency_languages:', ...wrap('.short', [count, ...blocks.slice(0, count).map(b => number(b.name.padEnd(3, '@')))]),
  'Lcurrency_data:'
]
const bytes = Buffer.concat(blocks.map(b => b.data))
if (english) {
  console.log([...table.slice(2), ...wrap('.byte', [...bytes]), '.p2align 2'].join('\n'))
  process.exit()
}
table.push('  .incbin "src/intl_currency_data.bin"', '.p2align 2', '')
for (const [name, text] of [['intl_currency_data.bin', bytes], ['intl_currency_blocks.inc', Buffer.from(table.join('\n'))],
  ['intl_currency_data.inc', Buffer.from(source)]]) {
  const path = new URL('../src/' + name, import.meta.url)
  if (process.argv.includes('--check')) assert(readFileSync(path).equals(text), 'Outdated ' + name)
  else writeFileSync(path, text)
}
