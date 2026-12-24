// Unicode 17.0 default boundaries (UAX #29). Optionally pass a local UCD
// directory with auxiliary/, emoji/, DerivedCoreProperties.txt, Scripts.txt and license.txt.
import assert from 'node:assert/strict'
import { readFileSync } from 'node:fs'
import { join } from 'node:path'

async function read(name) {
  if (process.argv[2]) return readFileSync(join(process.argv[2], name), 'utf8')
  const path = name === 'license.txt' ? name : 'Public/17.0.0/ucd/' + name
  const response = await fetch('https://www.unicode.org/' + path)
  if (!response.ok) throw Error(name + ' ' + response.status)
  return response.text()
}

const properties = await Promise.all([
  'auxiliary/GraphemeBreakProperty', 'auxiliary/WordBreakProperty', 'auxiliary/SentenceBreakProperty',
  'emoji/emoji-data', 'DerivedCoreProperties', 'Scripts'
].map(async name => {
  const values = new Array(0x110000).fill('Other')
  for (const line of (await read(name + '.txt')).split('\n')) {
    const [range, key, value] = line.split('#')[0].trim().split(/\s*;\s*/)
    if (!range || name === 'emoji/emoji-data' && key !== 'Extended_Pictographic' ||
        name === 'DerivedCoreProperties' && key !== 'InCB') continue
    const [first, last = first] = range.split('..').map(n => parseInt(n, 16))
    values.fill(value || key, first, last + 1)
  }
  return values
}))

const scripts = properties.pop()
// Combine the three boundary classes so every mode can use the same lookup.
const classes = new Map()
const points = new Uint8Array(0x110000)
properties[1][0x3005] = 'Iteration'
for (let i = 0; i < points.length; i++) {
  if (i >= 0xe01 && i <= 0xe46 && properties[2][i] === 'OLetter') properties[1][i] = 'Thai'
  const key = properties.map(values => values[i]).join(' ')
  if (!classes.has(key)) classes.set(key, classes.size)
  points[i] = classes.get(key)
}
const kanaWord = classes.size
classes.set('Other KatakanaWord OLetter Other Other', kanaWord)
assert(classes.size <= 64)

function grapheme(prev, [g, , , emoji, indic]) {
  if (prev === 'CR' && g === 'LF') return 'Control'
  const next = emoji === 'Extended_Pictographic' ? 'Emoji' : indic === 'Consonant' ? 'Consonant' :
    g === 'LF' ? 'Control' : g === 'LV' ? 'V' : g === 'LVT' ? 'T' : g
  if (prev === 'Start') return next
  if (prev === 'Control' || prev === 'CR' || next === 'Control' || next === 'CR') return
  if (prev === 'L' && ['L', 'V', 'LV', 'LVT'].includes(g)) return next
  if (prev === 'V' && (g === 'V' || g === 'T') || prev === 'T' && g === 'T') return next
  // GB9c and GB11 need the context before intervening marks.
  if (prev === 'Consonant' || prev === 'Linked') {
    if (indic === 'Linker') return 'Linked'
    if (indic === 'Extend') return prev
    if (prev === 'Linked' && indic === 'Consonant') return next
  }
  if (prev === 'Emoji' && g === 'Extend') return prev
  if (prev === 'Emoji' && g === 'ZWJ') return 'EmojiJoin'
  if (prev === 'EmojiJoin' && next === 'Emoji') return next
  if (g === 'Extend' || g === 'ZWJ' || g === 'SpacingMark' || prev === 'Prepend') return next
  if (prev === 'Regional_Indicator' && g === prev) return 'Other'
}

const letters = ['ALetter', 'Hebrew_Letter', 'Thai']
const wordLike = [...letters, 'Numeric', 'Katakana', 'KatakanaWord']
const words = [...wordLike, 'ExtendNumLet', 'Connector']
function word(prev, [, w, s, emoji]) {
  if (prev === 'CR' && w === 'LF') return 'Newline'
  if (prev === 'CR' || prev === 'Newline') return
  const zwj = prev.endsWith('+ZWJ')
  if (zwj) prev = prev.slice(0, -4)
  if (w === 'Extend' || w === 'Format' || w === 'ZWJ') {
    if (prev === 'Start' || prev === 'WSegSpace') prev = 'Other'
    if (prev === 'KatakanaWord') prev = 'Katakana'
    return w === 'ZWJ' ? prev + '+ZWJ' : prev
  }
  if (prev === 'Start' || zwj && emoji === 'Extended_Pictographic' && !prev.startsWith('?')) {
    if (w === 'LF') return 'Newline'
    if (w === 'Iteration') return 'Other'
    if (w === 'Other' && s === 'OLetter') return 'OtherLetter'
    if (w.startsWith('Mid') || w.endsWith('_Quote')) return 'Other'
    return w
  }
  if (prev === 'WSegSpace' && w === prev) return prev
  if ((prev === 'Thai' || prev === 'KatakanaWord') && w === prev) return
  if (prev === 'Regional_Indicator' && w === prev) return 'Other'
  // WB6–7 and WB11–12. Keep punctuation only with a matching right neighbor.
  if (prev === '?Letter' || prev === 'HebrewQuote') return letters.includes(w) ? w : undefined
  if (prev === '?Hebrew') return w === 'Hebrew_Letter' ? w : undefined
  if (prev === '?Number') return w === 'Numeric' ? w : undefined
  if (prev === 'Hebrew_Letter' && w === 'Single_Quote') return 'HebrewQuote'
  if (prev === 'Hebrew_Letter' && w === 'Double_Quote') return '?Hebrew'
  const both = w === 'MidNumLet' || w === 'Single_Quote'
  if (letters.includes(prev) && (both || w === 'MidLetter')) return '?Letter'
  if (prev === 'Numeric' && (both || w === 'MidNum')) return '?Number'
  if (!words.includes(prev) || !words.includes(w)) return
  if (w === 'ExtendNumLet') return 'Connector'
  if (prev === 'Connector' || prev === 'ExtendNumLet' || prev.startsWith('Katakana') === w.startsWith('Katakana')) return w
}

function sentence(prev, [, , s]) {
  if (prev === 'CR' && s === 'LF') return 'Sep'
  if (prev === 'CR' || prev === 'Sep') return
  if (s === 'Extend' || s === 'Format') return prev === 'Start' ? 'Other' : prev
  const letter = s === 'Upper' || s === 'Lower'
  const sep = s === 'Sep' || s === 'CR' || s === 'LF'
  const term = s === 'ATerm' || s === 'STerm'
  // SB8 permits a lowercase letter beyond punctuation after a full stop.
  if (prev === '?Lower') {
    if (s === 'Lower') return 'Letter'
    if (!letter && !sep && !term && s !== 'OLetter') return prev
    return
  }
  if (prev === 'LetterDot' && s === 'Upper') return 'Letter'
  if ((prev === 'LetterDot' || prev === 'Dot') && s === 'Numeric') return 'Other'
  const dot = prev === 'LetterDot' || prev.startsWith('Dot')
  if (dot || prev.startsWith('Term')) {
    if (s === 'Close' && !prev.endsWith('Space')) return dot ? 'DotClose' : 'Term'
    if (s === 'Sp') return dot ? 'DotSpace' : 'TermSpace'
    if (!sep && !term && s !== 'SContinue') {
      if (!dot || s === 'Upper' || s === 'OLetter') return
      return s === 'Lower' ? 'Letter' : '?Lower'
    }
  }
  if (s === 'ATerm') return prev === 'Letter' ? 'LetterDot' : 'Dot'
  if (s === 'STerm') return 'Term'
  if (sep) return s === 'CR' ? 'CR' : 'Sep'
  return letter ? 'Letter' : 'Other'
}

console.log('// Generated by scripts/segmenter.mjs from Unicode 17.0.')
console.log('/*\n' + (await read('license.txt')).trim() + '\n*/')

// A zero transition ends the segment. Tentative states keep the previous
// end until the following input confirms the boundary.
const rows = []
const inputs = [...classes.keys()].map(key => key.split(' '))
for (const [name, rule] of Object.entries({ Grapheme: grapheme, Word: word, Sentence: sentence })) {
  const base = rows.length + 1
  console.log('#define SEGMENT_' + name.toUpperCase() + ' ' + base)
  const states = ['Start']
  for (const prev of states) {
    const row = new Uint8Array(64)
    for (const [id, input] of inputs.entries()) {
      const next = rule(prev, input)
      if (!next) continue
      if (!states.includes(next)) states.push(next)
      const state = next.replace(/\+ZWJ$/, '')
      const like = wordLike.includes(state) || state === 'OtherLetter' ||
        state === 'HebrewQuote' && input[1] === 'Single_Quote' || state === 'Connector' && input[1] === 'ExtendNumLet'
      row[id] = base + states.indexOf(next) | (next.startsWith('?') ? 64 : 0) | (rule === word && like ? 128 : 0)
    }
    rows.push(row)
  }
  assert(rows.length < 64)

  // Check every boundary against the Unicode test data before emitting the tables.
  const tests = await read('auxiliary/' + name + 'BreakTest.txt')
  for (const line of tests.split('\n')) {
    if (!line.startsWith('÷')) continue
    const input = [], ends = []
    for (const token of line.split('#')[0].trim().split(/\s+/).slice(1)) {
      if (token === '÷') ends.push(input.length)
      else if (token !== '×') input.push(points[parseInt(token, 16)])
    }
    let end = 0
    for (const expected of ends) {
      let state = base
      for (let i = end; i < input.length; i++) {
        const step = rows[state - 1][input[i]]
        if (!step) break
        if (!(step & 64)) end = i + 1
        state = step & 63
      }
      assert.equal(end, expected, line)
    }
  }
}

// Share equal blocks. In the two lower levels, offsets also let adjacent
// blocks share their overlapping suffix and prefix.
function blocks(data, size, pack = false) {
  const ids = new Map(), indices = []
  let values = ''
  for (let i = 0; i < data.length; i += size) {
    const block = String.fromCharCode(...data.slice(i, i + size))
    if (!ids.has(block)) {
      let at = pack ? values.indexOf(block) : -1
      if (at < 0) {
        let n = pack ? size - 1 : 0
        while (n && !values.endsWith(block.slice(0, n))) n--
        at = values.length - n
        values += block.slice(n)
      }
      ids.set(block, pack ? at : at / size)
    }
    indices.push(ids.get(block))
  }
  return [indices, values.split('').map(c => c.charCodeAt(0))]
}

function table(name, values, type = 'byte') {
  console.log('Lsegmenter_' + name + ':')
  for (let i = 0; i < values.length; i += 32) console.log('  .' + type + ' ' + values.slice(i, i + 32).join())
}

// Bit 6 selects word processing before the transition. Bit 7 identifies
// Han and kana neighbors of the ideographic iteration mark.
console.log('#define SEGMENT_ITERATION ' + points[0x3005])
console.log('#define SEGMENT_IDEOGRAPH ' + points[0x4e00])
console.log('#define SEGMENT_KATAKANA ' + points[0x30a1])
console.log('#define SEGMENT_KATAKANA_WORD ' + kanaWord)
for (let i = 0; i < points.length; i++) {
  if (scripts[i] === 'Han' || scripts[i] === 'Hiragana' || scripts[i] === 'Katakana') points[i] |= 128
}
for (const c of '〱〲〳〴〵゛゜゠ーｰ') points[c.charCodeAt(0)] |= 128
for (let i = 0xe01; i <= 0xe46; i++) if (properties[1][i] === 'Thai') points[i] |= 64
points[0x3005] |= 64
for (let i = 0x3041; i <= 0x3096; i++) points[i] |= 64
for (let i = 0x30a1; i <= 0x30fe; i++) if (i !== 0x30fb) points[i] |= 64
for (let i = 0xff66; i <= 0xff9d; i++) points[i] |= 64
for (let i = 0x4e00; i < 0xa000; i++) points[i] |= 64
const [blocks8, values] = blocks(points, 8, true)
const [blocks64, indices] = blocks(blocks8, 8, true)
const [pages, offsets] = blocks(blocks64, 16)
assert(Math.max(...pages) <= 255 && values.length <= 65535 && indices.length <= 65535)
table('ascii', points.slice(0, 128))
table('pages', pages)
table('offsets', offsets, 'short')
table('indices', indices, 'short')
table('classes', values)
table('transitions', rows.flatMap(row => [...row]))
console.log('.p2align 2')
