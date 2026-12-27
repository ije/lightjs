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
// A context-mixing model predicts each bit from its parents and the text so
// far, and an arithmetic coder stores what is left. intl_currency.inc has the
// same model.
import assert from 'node:assert/strict'
import { readFileSync, writeFileSync } from 'node:fs'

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

// Counts and probabilities of the model. A cell has a 22-bit probability above
// a 10-bit count. Mixing works on logistic values of 12 bits.
const INPUTS = 8, CELLS = 1 << 20, LIMIT = 12, RECENT = 4096
const curve = [1, 2, 3, 6, 10, 16, 27, 45, 73, 120, 194, 310, 488, 747, 1101, 1546, 2047, 2549, 2994, 3348, 3607, 3785, 3901, 3975, 4022, 4050, 4068, 4079, 4085, 4089, 4092, 4093, 4095]
const rates = Array.from({ length: LIMIT + 1 }, (_, n) => Math.floor(5 * 65536 / (5 * n + 6)))
function squash(x) {
  x = Math.max(-2048, Math.min(2047, x))
  const at = (x >> 7) + 16, part = x & 127
  return curve[at] * (128 - part) + curve[at + 1] * part + 64 >> 7
}
const stretch = new Int16Array(4096).fill(2047)
for (let x = -2047, p = 0; x <= 2047; x++) while (p <= squash(x)) stretch[p++] = x

class Model {
  constructor(from) {
    this.cells = from?.cells.slice() ?? new Uint32Array(CELLS).fill(0x80000000)
    this.weights = from?.weights.slice() ?? new Int32Array((256 + 4) * INPUTS).fill(20000)
    this.recent = from?.recent.slice() ?? new Uint32Array(RECENT)
    this.text = from?.text.slice() ?? Array(8).fill(0)
    this.starts = from?.last ?? []
    this.alphabet = from?.alphabet ?? Array(128).fill('')
    this.last = []
  }
  code(block) {
    const { cells, weights, recent, text, starts, last } = this
    const out = [], bases = new Uint32Array(INPUTS), x = new Int32Array(INPUTS), at = new Uint32Array(INPUTS)
    // ALIGNED is the same place in the last form or in the line of the parent,
    // MATCH what followed the last four bytes before.
    let aligned = 0, match = 0, length = 0, start = text.length, form = 0, word = 0, low = 0, high = 0xffffffff
    const separator = c => c === 10 || c === 126 || c === 9
    last.push(start)
    for (const byte of block) {
      const n = text.length, near = aligned && text[aligned], next = aligned && (text[aligned + 1] ?? 0)
      const guess = match && text[match], c1 = text[n - 1], c2 = text[n - 2], c3 = text[n - 3]
      const contexts = [c2 | c1 << 8, c3 | c2 << 8 | c1 << 16, near | next << 8 | c1 << 16, word,
        guess | (length > 3) << 8, near | c1 << 8 | form << 16, c1, near]
      contexts.forEach((c, i) => { bases[i] = Math.imul(c + Math.imul(i, 0x2F0B4C47), 0x9E3779B1) >>> 12 })
      const place = (256 + (form > 0) + 2 * (match > 0)) * INPUTS
      for (let k = 7, seen = 1; k >= 0; k--) {
        let sum = 0
        const row = seen * INPUTS
        for (let i = 0; i < INPUTS; i++) {
          at[i] = bases[i] + seen * 0x9E35 & CELLS - 1
          x[i] = stretch[cells[at[i]] >>> 20]
          sum += x[i] * (weights[place + i] + weights[row + i])
        }
        const p = squash(Math.floor(sum / 131072)), bit = byte >> k & 1
        // Without room for both bits, the decoder reads garbage and can hang.
        assert(p > 0 && p < 4096 && low < high)
        const middle = low + Math.floor((high - low) / 4096) * p
        if (bit) high = middle
        else low = middle + 1
        while (!((low ^ high) >>> 24)) {
          out.push(high >>> 24)
          low = low << 8 >>> 0
          high = (high << 8 | 255) >>> 0
        }
        const error = (bit << 12) - p
        for (let i = 0; i < INPUTS; i++) {
          const change = x[i] * error + 1024 >> 11, cell = cells[at[i]], count = cell & 1023, old = cell >>> 10
          weights[place + i] += change
          weights[row + i] += change
          const now = old + Math.floor(((bit ? 0x3fffff : 0) - old) * rates[count] / 65536)
          cells[at[i]] = (now * 1024 + Math.min(count + 1, LIMIT)) >>> 0
        }
        seen = seen * 2 + bit
      }
      text.push(byte)
      if (match && text[match] === byte) {
        match++
        length++
      } else match = length = 0
      const key = Math.imul(text[n - 3] | text[n - 2] << 8 | text[n - 1] << 16 | byte << 24, 0x9E3779B1) >>> 20
      if (!match && recent[key]) {
        match = recent[key]
        while (length < 15 && text[n - length] && text[match - 1 - length] === text[n - length]) length++
        if (length < 3) match = length = 0
      }
      recent[key] = n + 1
      if (byte === 10) {
        start = n + 1
        last.push(start)
        aligned = starts[last.length - 1] ?? 0
        form = word = 0
      } else if (separator(byte)) {
        aligned = start
        start = n + 1
        form++
        word = 0
      } else if (byte === 32) {
        word = 0
        while (text[aligned] > 32 && text[aligned] !== 126) aligned++
        if (text[aligned] === 32) aligned++
      } else {
        word = Math.imul(word + byte + 1, 0x2F0B4C47) >>> 0
        if (text[aligned] > 32 && text[aligned] !== 126) aligned++
      }
    }
    // Any bytes can follow the last ones.
    for (let bits = 24; ; bits -= 8) {
      const end = Math.floor(low / 2 ** bits) + 1
      if ((end + 1) * 2 ** bits - 1 > high) continue
      for (let n = 24; n >= bits; n -= 8) out.push(Math.floor(end / 2 ** (n - bits)) & 255)
      break
    }
    return Buffer.from(out)
  }
}

// A character outside ASCII takes the byte of its low 7 bits, or the next one
// that the block has not declared, so that related scripts look alike. The block
// declares those that its parent does not have or that lose their byte.
function encode(lines, alphabet) {
  const text = lines.join('\n') + '\n\0'
  const used = [...new Set(text)].filter(c => c > '\x7f').sort()
  if (alphabet.utf8 || used.length > 128) {
    return { table: Object.assign([], { utf8: true }), bytes: Buffer.concat([Buffer.from([255, 10]), Buffer.from(text)]) }
  }
  let declared = [], table
  for (let missing = used.filter(c => !alphabet.includes(c)); ; missing = used.filter(c => !table.includes(c))) {
    declared = [...declared, ...missing].sort()
    table = [...alphabet]
    const taken = new Set()
    for (const c of declared) {
      let at = c.charCodeAt() & 127
      while (taken.has(at)) at = at + 1 & 127
      taken.add(at)
      table[at] = c
    }
    if (used.every(c => table.includes(c))) break
  }
  return { table, bytes: Buffer.concat([Buffer.from(declared.join('') + '\n'),
    Buffer.from(Array.from(text, c => c > '\x7f' ? 128 + table.indexOf(c) : c.charCodeAt()))]) }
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
