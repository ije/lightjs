import assert from 'node:assert/strict'
import { run } from './run.mjs'

const regexp = String.raw`
// Random patterns, flags and subjects.
let groups = 0
function alt(d) { let s = seq(d); while (!rnd(4)) s += '|' + seq(d); return s }
function seq(d) { let s = ''; for (let n = rnd(4); n-- >= 0;) s += term(d); return s }
function term(d) { return atom(d) + (rnd(3) ? '' : pick(['*', '+', '?', '{2}', '{1,2}', '{0,}', '{2,3}', '{0}']) + pick(['', '', '?'])) }
function atom(d) {
  switch (rnd(d > 0 ? 18 : 11)) {
    case 0: case 1: case 2: return pick(['a', 'b', 'c', 'ab', 'A', 'B'])
    case 3: return '.'
    case 4: case 5: return pick(['[ab]', '[^a]', '[a-c]', '\\d', '\\w', '\\W', '\\s', '\\S', '[\\d_]', '[^]', '[]', '[^\\w]', '[A-b]', '[\\s\\S]', '[-a]', '[b-]'])
    case 6: return pick(['^', '$', '\\b', '\\B'])
    case 7: return groups ? '\\' + (1 + rnd(groups + 1)) : 'c'
    case 8: return pick(['\\n', '1', '_', ' ', 'x', '\\u017f', 'k', '\\u212a', 's', '\\u00df', '\\u03c3', '\\u03c2', '\\ud83d', '\\ude00', '\\u{1f600}', '\\p{Lu}', '\\P{L}', '\\cJ', '\\0', '\\x41', '\\-', '{', '}', ']'])
    case 9: return groups ? '\\k<n' + (1 + rnd(groups)) + '>' : 'b'
    case 10: return pick(['(?i:a)', '(?-i:B)', '(?s:.)', '(?m:^)', '(?m-i:$)'])
    case 11: case 12: case 13: groups++; return '(' + alt(d - 1) + ')'
    case 14: return '(?:' + alt(d - 1) + ')'
    case 15: return '(?' + pick(['=', '!', '<=', '<!']) + alt(d - 1) + ')'
    case 16: { const n = ++groups; return '(?<n' + n + '>' + alt(d - 1) + ')' }
    default: return '[' + pick(['', '^']) + pick(['a', 'b-c', '\\d', '\\w', 'A-Z', '\\s', '\\u017f', 'k', '\\b', '\\-', '\\S']) + pick(['a', 'x-z', '_', '\\D', '']) + ']'
  }
}
const letters = ['a', 'b', 'c', 'A', 'B', 'x', '1', '_', ' ', '\n', 'a', 'b', 'ab', '\u017f', 'K', '\u212a', 'S', '\u00df', '\u03a3', '\u03c2', '😀', '\ud83d', '\r']
for (let n = 0; n < 6000; n++) {
  groups = 0
  const source = alt(3), flags = ['g', 'i', 'm', 's', 'y', 'd'].filter(() => !rnd(4)).join('') + pick(['', '', 'u', 'v'])
  // V8 can reject the whole pattern for a ^ after other terms.
  if (!flags.includes('m') && /[^(|:=!>[\\]\^/.test(source)) continue
  let re
  try { re = new RegExp(source, flags) } catch (e) { add(source + ' ' + flags + ' ' + e.name); continue }
  add(re.source + ' ' + re.flags)
  for (let k = 0; k < 4; k++) {
    let s = ''
    for (let i = rnd(10); i--;) s += pick(letters)
    // In Unicode mode, V8 lets an empty match start inside a surrogate pair
    // and counts UTF-16 units back from the end for a pattern with $.
    if (/[uv]/.test(flags) && /\\B|\$|\(\?<?!/.test(source)) s = s.replace(/[\ud800-\udfff]/g, '')
    re.lastIndex = rnd(3)
    const m = re.exec(s)
    add(JSON.stringify(m) + (m && m.index + JSON.stringify(m.groups) + JSON.stringify(m.indices)) + re.lastIndex)
    re.lastIndex = rnd(3)
    add(JSON.stringify([re.test(s), re.lastIndex, s.search(re), s.match(re), s.split(re, 20), s.replace(re, '[$&|$1|$2|$<n1>|$\x60|$\'|$$|$0|$10]'),
      s.replace(re, (...a) => a.length + typeof a.at(-1)), re.global ? Array.from(s.matchAll(re), m => m.index + m[0]) : 0, re.lastIndex]))
  }
}
// Long subjects and patterns.
const text = Array.from({ length: 200000 }, (v, i) => 'abcdefghij \n'[i * 7 % 12]).join('')
add([text.match(/\w+/g).length, text.replace(/(\w)(\w)/g, '$2$1').length, text.split(/\s+/).length, /(a.*)+$/s.exec(text)[0].length,
  text.search(/j \n$/), /^(?:[a-j]+\s*)+$/.test(text.slice(0, 5000)), text.match(/(?<=\n)\w/g).length, text.matchAll(/\b/g).toArray().length,
  /(.)\1/.test(text), new RegExp(text.slice(0, 5000).replace(/\n/g, '.')).test(text), text.replace(/^/gm, '>').length,
  /(?:(a)|(b)|(c)|\w)+/.exec(text).join(), text.match(/\w$/gm).length, /x*$/.exec(text).index, /a(?!.*a)/s.exec(text.slice(0, 5000)).index].join())
done()
`

const regexpHot = String.raw`
// Patterns run until they are machine code, then meet other kinds of text.
let groups = 0
const units = ['a', 'b', 'c', 'x', '1', '_', ' ', '-', '\\n', '\u00e9', '\u4e2d', '.', '\\w', '\\d', '\\s', '\\W', '[ab]', '[^a]', '[a-c1]', '[^\\s-]', '[\u00e0-\u00ff]', '[^\\w\u4e2d]', '[^]']
const pairs = ['\\u{1f600}', '[\\u{1f600}-\\u{1f64f}]', '[^\\u{1f600}]', '\\p{L}', '\\P{Lu}', '\\p{Script=Greek}', '[\\p{Lu}\\d]', '\\ud83d']
const sets = ['[\\w--[a-c]]', '[\\w&&\\d]', '[[a-z]--b]', '[\\q{ab|c|}]', '[\\p{L}--\\p{ASCII}]', '[^\\d&&[0-5]]']
const counts = ['*', '+', '?', '*?', '+?', '??', '{2}', '{1,3}', '{2,}?', '{0,2}?', '{0}', '{3,40}']
let mode = ''
// A loop around a loop can take exponential time.
const repeat = s => s + pick(/[*+}]|[^(][?]|\\\d/.test(s) ? ['', '', '?', '{2}', '{0,2}?'] : ['', ...counts])
function part(d) {
  const unit = () => pick(mode && !rnd(3) ? mode == 'v' && rnd(2) ? sets : pairs : units), kind = rnd(d ? 15 : 7)
  switch (kind) {
    case 0: case 1: case 2: return unit()
    case 3: case 4: return unit() + pick(counts)
    case 5: return pick(['^', '$', '\\b', '\\B', 'ab', 'abc'])
    case 6: return groups ? '\\' + (1 + rnd(groups)) : unit()
    case 7: case 8: groups++; return repeat('(' + body(d - 1) + ')')
    case 9: case 10: return repeat('(?:' + body(d - 1) + ')')
    case 11: return '(?' + pick(['=', '!', '<=', '<!']) + body(d - 1) + ')'
    case 12: return '(?' + pick(['i', '-i', 's', 'm-s']) + ':' + body(d - 1) + ')'
    case 13: { const n = ++groups; return '(?:(?<n' + n + '>' + body(d - 1) + ')|(?<n' + n + '>' + (groups++, unit()) + '))' }
    default: return '(?:' + unit() + '|' + unit() + '|' + body(d - 1) + ')' + pick(['', '', '?', '{2}'])
  }
}
function body(d) { let s = part(d); for (let n = rnd(4); n--;) s += rnd(5) ? part(d) : '|' + part(d); return s }
const chars = ['a', 'a', 'b', 'c', 'ab', 'x', '1', '_', ' ', '-', '\n', '\u00e9', '\u00c9', '\u4e2d', '\u03a3', 'A', 'B', '\u{1f600}', '\u{1f64f}', '\u2028']
const subject = n => { let s = ''; while (n--) s += pick(chars); return s }
for (let n = 0; n < 800; n++) {
  groups = 0, mode = pick(['', '', 'u', 'v'])
  // V8 lets a Unicode match without input start inside a surrogate pair.
  const pairless = mode && rnd(2)
  const text = body(3), source = mode && !pairless ? '[^](?:' + text + ')' : text, flags = pick(['', '', 'g', 'y', 'gy']) + pick(['', 'i']) + pick(['', 's']) + pick(['', 'm']) + pick(['', 'd']) + mode
  // V8 can reject the whole pattern for a ^ after other terms.
  if (!flags.includes('m') && /[^(|:=!>[\\]\^/.test(source)) continue
  let re
  try { re = new RegExp(source, flags) } catch (e) { add('/' + source + '/' + flags + ' ' + e.name); continue }
  add(String(re))
  // Each subject is flat, a slice, a rope or decoded text. Short ones keep backtracking small.
  const list = Array.from({ length: 6 }, (_, i) => [subject(rnd(12)), ('\u4e2d' + subject(8)).slice(1), subject(4) + subject(9), 'a'.repeat(rnd(12)), 'ab'.repeat(rnd(6)) + pick(chars), ''][i])
  if (pairless) for (const i in list) list[i] = list[i].replace(/[\ud800-\udfff]/g, '')
  const read = s => {
    const m = re.exec(s)
    return m && [m.index, m, m.indices, m.groups && { ...m.groups }]
  }
  for (let i = 0; i < 160; i++) { re.lastIndex = 0; re.test(list[i % 6]) }
  for (const s of list) for (const at of [0, 1, s.length, s.length + 1]) {
    re.lastIndex = at
    add(JSON.stringify([s, at, read(s), re.lastIndex]))
  }
  const s = subject(200).replace(/[\ud800-\udfff]/g, '')
  // Repeated groups can take exponential time.
  if (/\)[*+{]/.test(source) || (source.match(/[*+}]/g) || []).length > 3) continue
  re.lastIndex = 0
  add(JSON.stringify([s.replace(re, '<$&$1>'), s.split(re, 50), s.match(re), s.search(re), re.lastIndex]))
}
done()
`

const regexpFolding = String.raw`
// Case folding, classes and properties over the characters where the rules differ.
const points = [...'aAzZkKsS09_ -\n\r\t\v\f\0', '\u212a', '\u017f', '\u00df', '\u1e9e', '\u0130', '\u0131', '\u00b5', '\u03bc', '\u039c', '\u03c3', '\u03c2', '\u03a3', '\u01c4', '\u01c5', '\u01c6', '\u1e61', '\u1e9b', '\u2126', '\u03c9',
  '\u00e5', '\u212b', '\u0345', '\u03b9', '\u1fbe', '\ufb05', '\ufb06', '\u10d0', '\u1c90', '\u13a0', '\uab70', '\u{10400}', '\u{10428}', '\u{1e900}', '\u{1e922}', '\u00a0', '\ufeff', '\u2028', '\u180e', '\u0660', '\ud800', '\udc00', '\u{10ffff}']
const escape = c => '\\u' + (c.length > 1 ? '{' + c.codePointAt(0).toString(16) + '}' : c.charCodeAt(0).toString(16).padStart(4, '0'))
const classes = ['\\w', '\\W', '\\d', '\\D', '\\s', '\\S', '.', '\\b.', '[\\w-a]', '[^\\W]', '[\\s\\S]', '[^\\s\\S]', '[!-~]', '[^!-~]', '[@-[]', '[\u0100-\u017f]', '[^\u0100-\u017f]', '\\p{Ll}', '\\p{Lu}', '\\P{Ll}', '[^\\P{Lu}]', '\\p{Alphabetic}', '[\\p{Lu}\\p{Nd}]', '\\p{ASCII}', '\\p{Any}', '\\p{Script_Extensions=Greek}']
for (const flags of ['', 'i', 'u', 'iu', 'v', 'iv', 'is', 'ius']) {
  const unicode = /[uv]/.test(flags)
  const count = p => { let re; try { re = new RegExp('^(?:' + p + ')$', flags) } catch (e) { return e.name } return points.map(c => +re.test(c)).join('') }
  // V8 does not fold U+212A and U+017F into this class.
  for (const c of classes) if (unicode ? flags != 'iv' || c != '\\p{ASCII}' : !/\\p/i.test(c)) add([flags, c, count(c)].join())
  for (const c of points) if (unicode || c.length == 1) for (const p of [escape(c), '[' + escape(c) + ']', '[^' + escape(c) + ']']) add([flags, p, count(p)].join())
  for (let i = 0; i < 60; i++) {
    const [a, b] = [pick(points), pick(points)].sort((a, b) => a.codePointAt(0) - b.codePointAt(0))
    if (unicode || a.length + b.length == 2) for (const not of ['', '^']) { const p = '[' + not + escape(a) + '-' + escape(b) + ']'; add([flags, p, count(p)].join()) }
  }
  for (const a of points) for (const b of points) if (unicode || a.length + b.length == 2) add(+new RegExp('^(.)\\1$', flags + (flags.includes('s') ? '' : 's')).test(a + b))
}
done()
`

const regexpSyntax = String.raw`
// Both engines must accept the same patterns and report the same source, flags and groups.
const pieces = ['a', '(', ')', '(?:', '(?=', '(?!', '(?<=', '(?<!', '(?<n>', '(?<m>', '(?<$_\\u0061>', '(?<1>', '(?i:', '(?-i:', '(?i-i:', '(?ii:', '(?-:', '(?g:', '[', ']', '[^', '{', '}', '{1}', '{2,1}', '{,2}', '{1,', 'a{99999999999}', '*', '+', '?', '??', '|', '^', '$', '.', '/', '\n',
  '\\', '\\1', '\\2', '\\01', '\\8', '\\0', '\\k<n>', '\\k<m>', '\\k', '\\k<', '\\c', '\\cA', '\\c1', '\\x', '\\x4', '\\x41', '\\u', '\\u00', '\\u{', '\\u{61}', '\\u{110000}', '\\ud83d\\ude00', '\\p{L}', '\\p{X}', '\\p', '\\P{Lu}', '\\p{RGI_Emoji}', '\\-', '\\_', '\\w', '\\b', '\\B', '-', 'a-z', 'z-a', '\\w-a', '--', '&&', '&&&', '!!', '\\q{ab}', '\\q{', '[a]', '[^\\q{ab}]', '\u{1f600}', '\\/']
const flags = ['', '', 'u', 'v', 'i', 'g', 'uv', 'gg', 'x', 'dgimsuy', 'yv']
for (let i = 0; i < 40000; i++) {
  let source = ''
  for (let n = 1 + rnd(7); n--;) source += pick(pieces)
  // LightJS also has \z.
  if (source.includes('\\z')) continue
  const f = pick(flags)
  add(attempt(() => { const re = new RegExp(source, f); return [re.source, re.flags, new RegExp(re.source, f).source === re.source, (re.exec('a')?.length ?? -1)].join() }) + ' ' + f + ' ' + JSON.stringify(source))
}
done()
`

const regexpProtocol = String.raw`
// RegExp methods read and write observable properties in a fixed order.
const log = [], results = [null, undefined, 1, {}, { index: 1 }, { length: 3, index: 1, 0: 'b', 1: 'q' }, { index: -5, 0: '' }, { index: 99, 0: 'zz', length: 1 }, { index: 1, 0: 'b', groups: { n: 'G' } }]
const templates = ['', '$', '$$', '$&', '$1$2', '$01$10$99', '$<n>', '$<', '$<x>$0', '$\x60|$\'']
const trace = (re, name) => new Proxy(re, {
  get(t, k) { log.push('get ' + name + String(k)); const v = Reflect.get(t, k, t); return typeof v == 'function' && k == 'exec' ? s => v.call(t, s) : v },
  set(t, k, v) { log.push('set ' + String(k) + ' ' + String(v)); return Reflect.set(t, k, v, t) }
})
const calls = [(re, s, x) => re.test(s), (re, s, x) => re.exec(s), (re, s, x) => s.replace(re, x), (re, s, x) => s.replace(re, (...a) => { log.push(a.length + typeof a.at(-1)); return x }), (re, s, x) => s.match(re),
  (re, s, x) => s.search(re), (re, s, x) => s.split(re, pick([undefined, 0, 1, 2, -1])), (re, s, x) => re.flags.includes('g') ? Array.from(s.matchAll(re), m => m[0]) : 0, (re, s, x) => re.toString(), (re, s, x) => re.compile(re.source, 'g').flags,
  (re, s, x) => re.flags.includes('g') ? s.replaceAll(re, x) : attempt(() => s.replaceAll(re, x))]
const last = [0, 1, 2, 3, 99, -1, 1.7, '1', NaN, Infinity, null, { valueOf() { log.push('valueOf'); return 1 } }, { valueOf() { throw new RangeError } }]
for (let i = 0; i < 12000; i++) {
  log.length = 0
  let re = new RegExp(pick(['b', '(b)(x)?', '', '(?<n>b)|c', '^a', 'b*', '(?:)', 'a|(?=b)']), pick(['', 'g', 'y', 'gy', 'gu', 'dg', 'i']))
  const kind = rnd(12), s = pick(['abcb', '', 'bbb', 'xaxb', '\u{1f600}b']), raw = re
  re.lastIndex = pick(last)
  if (kind == 0) { const r = pick(results); let n = 0; re.exec = () => { log.push('exec'); return n++ < 3 && !raw.flags.includes('g') || n < 3 ? r : null } }
  if (kind == 1) Object.defineProperty(re, 'lastIndex', { writable: false })
  if (kind == 2) Object.defineProperty(re, 'flags', { value: pick(['', 'y', 'i', 5]) })
  if (kind == 3) re.constructor = { [Symbol.species]: function (p, f) { log.push('species ' + f); return new RegExp(p, f) } }
  if (kind == 4) re = new (class extends RegExp { exec(s) { log.push('sub ' + this.lastIndex); return super.exec(s) } get flags() { log.push('flags'); return super.flags } })(re)
  if (kind == 5) re = trace(re, '')
  if (kind == 6) re.exec = pick([null, undefined, 5, () => { throw new SyntaxError }])
  attempt(() => /x/.test('x'))
  const x = pick(templates), call = pick(calls)
  // Subclasses follow the legacy RegExp features proposal, which V8 does not have.
  if (kind == 4 && /compile/.test(call)) continue
  const r = attempt(() => call(re, s, x))
  add([String(raw), kind, s, x, view(r), log.join(), attempt(() => String(Object(raw.lastIndex) === raw.lastIndex || raw.lastIndex)), kind == 4 ? '' : RegExp.lastMatch + RegExp.$1].join('|'))
}
done()
`

const regexpMatches = String.raw`
// Patterns with their own fast path, on text around the vector widths.
const patterns = [/a/g, /aBcD!@Zx/gi, /@a/gi, /a b/gi, /=/dg, /==/, /(=)/, /=+/y, /((ab)?(a+))?(b*)c/, /((\w+)(:(\d+))?)?(.*)/, /(a*)?aab/, /(a{2,5})(a?)(b*)/dg, /((.?)?)?b/, /a+b+c/,
  /^a*|b*$/g, /^a+|b+$/gi, /^a{2,}|a{3,}$/g, /^\s*|\s*$/g, /^a+|b+$/gm, /^a+|b+$/gy, /^a+|b+?$/g, /b{2,}$/g, /(.)/dgu, /([ab])/g, /./y, /([a-z]+)$/, /([a-z]+)(z)/, /[a-z]+(?:!|b)/, /\b\w+\b/g, /\s+/g, /[^ab]+/g, /\d+\b/g,
  /^(x*)(:)(x*)$/, /a*b/i, /[^x]{1,4}y/, /\s*;/, /.*a/, /(?:^|[^a])abc/, /(?:a|aa)?abcd/, /(?=a)abc/, /a(bc)/i, /abcd/gi, /(?:z|[a-c])+/gi, /(a?|b)c/y, /[\u00c0-\u00ff]/i, /[K-\u017f]/iu, /(?=a)|$/g, /((a*)?)?(b)?a/g, /((.*)(b+))?a/, /(\u96ea)(\S*)/]
const words = ['', 'a', 'aab', 'abc', 'ABcd!@zX @A a-z', 'aaXbb', 'xyz:12!', '  a  ;', '==\u03a9', '\u96eabb', 'aabb\naa', 'z;a', '\u{1f33a}abc', 'a\0b', '\ud800bc', 'K\u017f', ':x']
for (const re of patterns) for (const n of [0, 1, 7, 14, 15, 16, 17, 31, 32, 33, 4095]) for (let i = 0; i < 4; i++) {
  // These take quadratic time.
  if (n > 33 && re.source.includes('.*')) break
  const pad = pick(['a', 'x', 'b', ' ', '1', '\u00e9', 'az']).repeat(n), s = pick([pad + pick(words), pick(words) + pad, pick(words) + pad + pick(words)])
  const results = []
  re.lastIndex = rnd(3)
  for (let k = 0; k < 3; k++) { const m = re.exec(s); results.push(m && [m.index, ...m], m?.indices, re.lastIndex, re.test(s), re.lastIndex) }
  re.lastIndex = 1
  for (const to of ['', '!', '\u96ea', '[$1$&]', m => m.length]) { const r = s.replace(re, to); results.push(r.length, r.slice(0, 40), r.slice(-40), re.lastIndex) }
  re.lastIndex = 2
  results.push(s.split(re), s.split(re, 2), s.search(re), s.match(re), re.lastIndex, RegExp.lastMatch, RegExp.leftContext.length, RegExp.rightContext.length)
  add(re + ' ' + n + ' ' + JSON.stringify(results))
}
done()
`

// A lexer drops matched text from the front, and input grows between matches.
const slices = String.raw`
const words = ['ab ', '1234', 'é日', '😀x', '\ud83d', '\ude00', 'plain ascii text ']
const rules = [[/^\S/, ''], [/^\S/u, 'é'], [/^../, x => x + '\ud83d'], [/\d+/, '<$&>'], [/x/, "\ude00$'q"], [/b/g, 'B'], [/[\ud83d]/, ''], [/$/, 'end'], [/zzz/, 'q'], [/a/, () => '']]
for (let k = 0; k < 60; k++) {
  let s = ''
  for (let n = rnd(400) + 100; n--;) s += words[rnd(k % 7 + 1)]
  for (const [pattern, by] of rules) {
    let t = s
    for (let i = 0; i < 4; i++) t = t.replace(pattern, by), add([t.length, t.slice(0, 9), t.charCodeAt(t.length >> 1), t.at(-1), t.isWellFormed()])
    add(t), add([RegExp.lastMatch, RegExp.rightContext.length, RegExp.leftContext.length])
  }
  for (const token of [/^(?:\w+|\s+|[^])/, /^(?:\w+|\s+|[^])/u]) {
    let rest = s, m, more = 9
    const inner = /[a-z]/g
    while (m = token.exec(rest)) {
      rest = rest.slice(m[0].length), inner.lastIndex = 1, add([m[0], inner.test(m[0] + rest.slice(0, 5)), rest.charCodeAt(1)])
      if (rest.length % 64 == 0 && more-- > 0) rest += 'z'
    }
  }
  let grown = s
  const end = /z$/g
  for (let i = 0; i < 20; i++) grown += i % 3 ? 'a' : 'z', end.lastIndex = 1, add([end.test(grown), grown.length])
}
done()
`

export default { regexp, regexpHot, regexpFolding, regexpSyntax, regexpProtocol, regexpMatches, slices }

export function checks() {
  // Short matches and replacements copy their text without a conversion.
  assert.equal(run(String.raw`
  const pieces = ['a', 'abcd', 'abcdefgh', 'abcdefghi', 'é', 'aé', 'abcé', '日本語a', 'abcdefg日', 'a\0b',
    'x😀abcde', 'abc\ud83d', '\ude00abcdefgh', 'q'.repeat(30), 'r'.repeat(31), 's'.repeat(32), 't'.repeat(33)]
  let bad = 0
  for (let i = 0; i < 30; i++) for (const a of pieces) for (const b of pieces) {
    const s = a + '|' + b + '|'
    if (s.match(/[^|]+/g).join('|') + '|' !== s) bad++
    if (s.replace(/([^|]+)\|([^|]+)/, '$2|$1') !== b + '|' + a + '|') bad++
    if (s.replace(/\|/g, '') !== a + b) bad++
  }
  print(bad)
  const r = /b+/g
  r.lastIndex = 2
  print('abbab'.match(r), r.lastIndex, 'abbab'.match(/c/g), 'abbab'.search(/ba/), /^b/.test('ab'), /^a/.test('ab'))
  const { exec } = RegExp.prototype
  RegExp.prototype.exec = () => null
  print('ab'.match(/a/), 'ab'.search(/b/), 'ab'.replace(/a/, 'x'), /a/.test('a'))
  RegExp.prototype.exec = exec
  RegExp.prototype[Symbol.match] = () => 'own'
  print('ab'.match(/a/), 'ab'.search(/b/), 'ab'.replace(/a/, '$&$&'), /a/.test({ toString: () => 'a' }))
`), `0
bb,b 0 null 2 false true
null -1 ab false
own 1 aab true`)

  assert.equal(run(String.raw`
  const n = 65536
  const m = new RegExp('()'.repeat(n) + '(?<tail>a+)\\' + (n + 1), 'du').exec('xaa')
  print(m.length, m[0], m[n] === '', m.groups.tail, m.indices.groups.tail.join(','))
  print(new RegExp('^' + '(a)b'.repeat(n) + '$').test('ab'.repeat(n)))
  print(JSON.stringify(/(?<=(a)(b))(c)/d.exec('abc').indices))
  print(JSON.stringify(/(?:(a)b(c)d|(a)bc)/.exec('abc')))
  print(JSON.stringify(/(?:(a)(b)|c)+/.exec('abc')))
  print('a'.replace(new RegExp('()'.repeat(4097) + 'a'), function() { return arguments.length }))
`), `65538 aa true a 1,2
true
[[2,3],[0,1],[1,2],[2,3]]
["abc",null,null,"a"]
["abc",null,null]
4100`)

  // Strings in a class outlive the decoded pattern, and a lookbehind reads them
  // backward. Quadratic patterns finish. Large objects read and parse keys fast.
  assert.equal(run(String.raw`
  const r = new RegExp('[\\q{abc|xy|\\u{10400}}]', 'iv'), junk = []
  for (let i = 0; i < 50; i++) junk.push(new RegExp('[\\q{' + 'z'.repeat(i + 2) + '}]', 'v'))
  print(r.exec('--ABC')[0], r.exec('xXy')[0], r.test('\u{10428}'), junk.every((r, i) => r.test('z'.repeat(i + 2))))
  print([...'abcxy'.matchAll(/[\q{abc|xy}]/gv)].join('|'), '1abc2'.split(/[\q{abc}]/v).join())
  print(/(?<=[\q{a}])$/v.test('ba'), /(?<=[\q{a}])$/v.test('ab'), /(?<![\q{x|y}])z/v.exec('xz zz').index)
  print(/(?<=[\q{\u{1F600}}])$/v.test('\u{1F600}'), /(?<=[\q{ab|c}]{2})$/v.exec('zabc').index)
  print(('a' + ' '.repeat(3000) + 'b').replace(/\s+$/, '').length, /[^\/]+\.js$/.test('a'.repeat(5000)))
  print(/(\w+) (\w+)!$/.test('ab '.repeat(3000)), /.*foo/.test('x'.repeat(3000)))
  const o = JSON.parse('{' + Array.from({ length: 2000 }, (_, i) => '"k' + i + '":' + i).join() + '}')
  let sum = 0
  for (const k in o) sum += o[k]
  print(sum, Object.keys(o).length)
`), `ABC Xy true true
abc|xy 1,2
true false 3
true 4
3002 false
false false
1999000 2000`)

  // Regexp choices, their undo entries and the first-character tests of loops.
  assert.equal(run(String.raw`
  const show = (r, s) => print(JSON.stringify(r.exec(s)))
  show(/(z)((a+)?(b+)?(c))*/, 'zaacbbbcac')
  show(/(?:(a)|(b)|\1c)*?$/, 'abab')
  show(/(?:(a*)b?){2,3}?c/, 'aabaac')
  show(/(?=(a+))a*b\1/, 'baaabac')
  show(/(?:(?=(a))a)+b?(?!\1)/, 'aaab')
  show(/(?<=(\d+)(\d+))$/, '1053')
  show(/(?<!(?:ab)+)c/, 'ababcc')
  show(/(?:a?)*?b|(a??){3}$/, 'aa')
  show(/[a-c]{2,}?[b-d]+(?:.|\n)*é/, 'xaabd\né')
  show(/(?:foo|bar|foo)+(?:a|ab)(c)?$/, 'foobarfooabc')
  show(/[^b]*(.)\1/u, 'a😀😀c')
  show(/^[\q{ab|a|abc}]+?c$/v, 'aababc')
  show(/(?:[A-C]|k)+/iu, 'xaCK\u212a')
  const long = 'ab'.repeat(3e6)
  print(/^(?:(a)|b)*$/.test(long), /^(?:(a)|b)*c/.test(long))
  print(/(?:aa|aa)*[cd]/y.test('a'.repeat(80)))
`), `["zaacbbbcac","z","ac","a",null,"c"]
["abab",null,"b"]
["aabaac","aa"]
["aba","a"]
["aaab","a"]
["","1","053"]
["c"]
["aa","a"]
["aabd\\né"]
["foobarfooabc","c"]
["a😀😀","😀"]
["aababc"]
["aCK\u212a"]
true false
false`)

  // Regular expressions become machine code after some attempts.
  assert.equal(run(String.raw`
  const last = (r, ...inputs) => {
    let out
    for (let i = 0; i < 1500; i++) out = inputs.map(s => { r.lastIndex = 0; return r.exec(s) })
    print(JSON.stringify(out))
  }
  last(/(?:(a)|(b)|c)+/, 'abc', 'xb', '')
  last(/^(?:(\w+)-)?(\w+?)(\d*)$/, 'foo-bar12', '12', '-')
  last(/(a*)*b\1/, 'aabaa', 'b')
  last(/(?<=(\d+)(\d+))x|y(?!z)/, '1053x', 'yzy')
  last(/\b(?:foo|bar|function)\b/i, 'a FUNCTION b', 'functions')
  last(/[^\d]{2,3}?[é-ü]+/, '1aéüz', '12é')
  last(/[A-C]x|\S\u2028/, 'üx', 'é\u2028')
  last(/^[^b]+c$/u, 'é😀c', '😀b')
  last(/(?:(x)|(y)){2,}?z/y, 'xyz', 'xz')
`), `[["abc",null,null],["b",null,"b"],null]
[["foo-bar12","foo","bar","12"],["12",null,"1","2"],null]
[["aabaa","aa"],["b",null]]
[["x","1","053"],["y",null,null]]
[["FUNCTION"],null]
[["aéü"],null]
[null,["é\u2028"]]
[["é😀c"],null]
[["xyz",null,"y"],null]`)

  // Many short-lived patterns fill the code area more than once.
  assert.equal(run(String.raw`
  let bad = 0
  const keep = /(k)(\d+)|(z)/
  for (let i = 0; i < 6000; i++) {
    const r = new RegExp('(a|b' + i + ')+-(\\w+)' + i)
    const s = 'a'.repeat(2100) + '-x' + i
    if (r.exec(s)[2] !== 'x' || r.test('a-' + i)) bad++
    if (keep.exec('k' + i)[2] !== String(i)) bad++
  }
  print(bad)
`), '0')

  // The number of alternatives has no limit from the stack.
  assert.equal(run(String.raw`
  const list = Array.from({ length: 70000 }, (_, i) => 'k' + i)
  const r = new RegExp('^(?:' + list.join('|') + '|(x)|)$')
  print(r.test('k69999'), r.exec('x')[1], r.test(''), r.test('k70000'))
`), 'true x true false')

  // The large stack starts an attempt again, also inside a replacer.
  assert.equal(run(String.raw`
  const s = 'ab'.repeat(2e5)
  for (let i = 0; i < 3; i++) print(s.replace(/^(?:(a)|(b))*$/, (m, a, b) => {
    try { /^(?:(a)|(b))*$/.exec('ab'.repeat(3e7)) } catch (e) { return e.name + m.length + a + b + /(x)/.exec('x')[1] }
  }))
`), Array(3).fill('RangeError400000undefinedbx').join('\n'))
}
