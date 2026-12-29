// Patterns with repeats, groups, assertions and references on short texts.
const atoms = ['a', 'b', '[ab]', '[^b]', '\\s', '\\w', '.', '[^]', 'é', '[a-f]', '\\d', '[^a]', '\\S', 'A', '(?:a)', '[^\\w]', '\\u{1f600}']
const repeats = ['*', '+', '{2,}', '*?', '+?', '{0,3}', '{3,}?', '?', '??', '']
const pieces = ['a', 'b', 'ab', ' ', 'c', 'A', '1', 'é', '\n', '😀', '\ud83d', 'x', 'aaa', '  ']
const flags = ['', '', 'g', 'i', 'm', 's', 'u', 'y', 'gi', 'v', 'd', 'gy']
const alphabets = ['ab', 'abckst', 'abcdefghijklmnopqrstuvwxyz', 'щшаёя', 'abé中文']
const noise = ['K', 'S', '\u212a', 'ſ', 'Щ', 'É', '😀', ' ', '1', 'q']

// Words that often share prefixes or are prefixes of others
function dictionary(r, count) {
  const letters = [...r.pick(alphabets)], words = [], length = r.pick([2, 5, 9])
  while (words.length < count) {
    const old = words.length && r.chance(0.4) ? r.pick(words) : ''
    words.push(old && r.chance(0.3) ? old.slice(0, r.int(4)) : old + r.times(1 + r.int(length), () => r.pick(letters)).join(''))
  }
  return words
}

function sentence(r, words) {
  return r.times(1 + r.int(12), () => {
    const word = r.chance(0.7) ? r.pick(words) : r.pick(noise)
    return r.chance(0.2) ? word.toUpperCase() : word
  }).join(r.pick(['', '', ' ']))
}

// An alternation that selects its arm by the first unit
function alternation(r) {
  const words = dictionary(r, r.pick([2, 3, 6, 15, 60, 400]))
  const mixed = r.chance(0.4)
  const arms = words.map((word) => mixed && r.chance(0.2) ? r.pick([`(${word})`, `${word}(a)?`, `${word}$`, '\\d', `[ab]${word}`]) : word).join('|')
  const source = r.pick([arms, `(?:${arms})`, `(${arms})+`, `(${arms})\\1`, `(?:${arms})(?:${words.slice(0, 3).join('|')})`, `(?<=${arms})[^]`])
  return [source, r.pick(['', 'g', 'i', 'u', 'iu', 'y', 'v']), words]
}

// A few words that share a prefix, over words that often have only the prefix
function prefixed(r) {
  const letters = [...r.pick(alphabets)]
  const word = (n) => r.times(1 + r.int(n), () => r.pick(letters)).join('')
  const prefix = r.chance(0.7) ? word(3) : ''
  const words = r.times(2 + r.int(4), () => prefix + word(3))
  const source = r.pick([words.join('|'), `(${words.join('|')})`, `${r.pick(words)}[${r.pick(letters)}\\s]`, `${prefix || r.pick(words)}(?:\\d|${r.pick(letters)}|$)`, `\\s${prefix || '\\d'}`])
  const near = r.times(3, () => prefix + r.pick(noise)).concat(word(4), 'é', '\u2003')
  return [source, r.pick(['', 'g', 'i', 'u', 'iu', 'gu', 'v']), words.concat(near)]
}

// A class with the empty string, which is the last alternative
function empty(r, fold) {
  const words = () => `\\q{${r.pick(['', '|', 'ab|', fold ? '|1' : '|a', '|😀', '1|🇩🇪|', '😀1||ab'])}}`
  const one = () => r.pick(['', 'a', '[^a]', '\\d', '😀', '\\p{L}', '[^\\d]', '\\q{ab}'])
  const side = () => `[${r.pick([words() + one(), one() + words(), `[${words()}]${one()}`])}]`
  return r.any(side, () => `[${side()}--${r.pick([side(), '\\q{ab|ab}', '\\q{😀}', '\\q{}', '[^a]'])}]`,
    () => `[${side()}&&${side()}]`, () => `[${side()}\\p{RGI_Emoji}]`)
}

// A class with strings. V8 does not fold the case of a string of one character.
function strings(r) {
  const words = dictionary(r, r.pick([1, 2, 4, 8])).filter((word) => [...word].length > 1)
  const fold = r.chance(0.3)
  if (!fold && r.chance(0.4)) words.push(r.pick(['', 'a', 'é', '😀', '1']))
  const members = [`\\q{${words.join('|')}}`, r.pick(['', 'a', 'b-d', '\\d', '[^a]', '\\p{L}', '\\s'])]
  const emoji = ['\\p{RGI_Emoji}', '[\\p{RGI_Emoji}\\d]', '\\p{Emoji_Keycap_Sequence}']
  const all = `[${members.join('')}]`
  const one = r.any(() => all, () => all, () => all, () => fold ? all : r.pick(emoji),
    () => fold ? all : `[${all}${r.pick(['--', '&&'])}\\q{${r.times(2, () => r.pick(words) ?? 'ab').join('|')}}]`,
    () => fold ? all : `[\\p{RGI_Emoji}\\q{${words.join('|')}}]`,
    () => empty(r, fold))
  const source = r.pick([one, `${one}+`, `(${one})\\1`, `^${one}{2}`, `${one}*?${r.pick(['a', '\\d', '$'])}`, `(?<=${one})[^]`, `(?<!${one})[^]`, `(?:${one}a?|b)+`, `${one}?${one}`])
  const signs = ['😀', '1️⃣', '👨‍👩‍👧', '👨‍👩', '🇩🇪', '1', '©️', '©']
  return [source, fold ? r.pick(['iv', 'giv']) : r.pick(['v', 'gv', 'yv']), words.concat(signs)]
}

// A search for a literal behind a prefix of limited width
function search(r) {
  const words = dictionary(r, 3)
  return [r.pick(['', '', 'a?', '[^ ]?', '(?:b|cc)?']) + r.pick(words) + r.pick(['', '\\d?', '+']), r.pick(['', 'g', 'i', 'u', 'iu', 'gu', 'v']), words]
}

// Loops with many ways to match the same text. The engine remembers failed states unless a backreference
// can still follow. The texts stay short, because V8 and backreferences take exponential time.
function nested(r) {
  const one = () => r.pick(['a', 'aa', 'ab?', 'a+', 'a*?', 'b', 'a??b', '[ab]', '\\w', 'a{2,}', '(a)', '(?=(a+))a', '(?<=a)a', '(?<!b+)a', '(?!ab)[ab]', '(?:a|ba)*', 'a{0,2}'])
  const loop = (body) => r.pick(['(', '(?:']) + body + ')' + r.pick(['*', '+', '*?', '+?', '{2,}', '{1,4}', '{2,}?', '{0,3}?', '{3}'])
  const inner = () => loop(r.any(one, () => `${one()}|${one()}`, () => `${one()}|${one()}|${one()}`, () => one() + one()))
  const reference = r.chance(0.2)
  const body = reference ? loop(one()) : r.any(inner, inner, () => loop(inner() + r.pick(['', '', one(), '\\s?'])), () => inner() + inner())
  const tail = reference ? r.pick(['\\1', '\\1[cd]', '(?:\\1|b)+[cd]', '(?!\\1)[cd]']) : r.pick(['[cd]', '[cd]', '$', '(?=[cd])', '(?![ab])', 'a{2}[cd]', '[ab]{3}$', '(\\w)[cd]'])
  const source = r.any(() => body + tail, () => body + tail, () => `^${body}${tail}`, () => `(?<=${body})[cd]`, () => `(?<![cd]${body})!`, () => `(?!${body}${tail})[^]`)
  const length = reference ? 9 : 13
  const texts = r.times(3, () => {
    const piece = r.pick(['a', 'a', 'ab', 'aab', 'a ', 'b'])
    return r.pick(['', '', '!', 'c']) + piece.repeat(length / piece.length) + r.pick(['', '!', 'c', 'bc', '\n', 'é', 'é!', ' d'])
  })
  return [source, r.pick(['', '', 'g', 'i', 'u', 'y', 's']), texts]
}

// Attempts with many steps or failures in front of units that every match has. The text often lacks them.
function tried(r) {
  const look = () => r.pick(['(?!ab)', '(?!é|c)', '(?=(a|b)*!)', '(?=[^])', '(?!\\s[^]+?b)', '(?<!ab)', '(?<=(a|b))', '\\b', '(?!(a)b)'])
  const unit = () => r.pick(['a', 'b', '[ab]', '[^]', '\\w', '[^c]', 'é', '[^\\s]', '\\u{1f600}'])
  const body = r.any(() => look() + unit() + r.pick(['', unit()]), () => `${unit()}|${look()}${unit()}`, () => `${look()}${unit()}|${unit()}b`,
    () => `(${unit()}|b)\\1?`, () => `(?<n>a)|(?<n>[^a])`, () => `(a|b)|(\\w)\\1`, () => `(a|(b))[^]`, () => `${unit()}{2}`, unit)
  const loop = r.pick([`(?:${body})*`, `(?:${body})+?`, `(${body})+`, `(?:${body}){2,}?`])
  const between = r.pick(['', '', '\\1', '(\\w)\\1', '.{2}', '(?:b|a|)', 'a+?'])
  const [need, found] = r.pick([['[xy]', 'y'], ['(?:x|y)', 'x'], ['(?:x|\\d|éa)', 'éa'], ['k', '\u212a'], ['\\u{1f600}', '😀'], ['(?:xa|[yz]a)b', 'zab'],
    ['(?:x|)c', 'c'], ['(?:x+y){1,2}', 'xxyx'], ['(?:x){0}1', '1'], ['(?=x)', 'x'], ['\\s$', 'a '], ['(x)?y', 'y']])
  const texts = r.times(3, () => {
    const piece = r.pick(['a', 'ab', 'aab', 'abé', 'ba c', '😀b', 'é']).repeat(r.pick([3, 60, 150]))
    return piece + r.pick(['', '', '!', found, found + piece, found + piece + found, r.pick(noise)])
  })
  return [r.pick(['', '', '^', '(?<=b)']) + loop + between + need, r.pick(['', 'g', 'i', 'u', 'iu', 'y', 's', 'gv']), texts]
}

// Loops and searches over runs around the size of a block. The first units compile the pattern.
function scan(r) {
  const [set, units, others] = r.pick([['[а-яё]', 'мирё', ' aЖ'], ['[^а-я,]', 'ab Ж中', 'я,'], ['[^"\\\\]', 'a щ中', '"\\'], ['.', 'ab щ中😀', '\n\u2028'], ['[^]', 'aщ\n', 'xя'],
    ['\\w', 'aZ_9', ' -щ'], ['\\s', ' \n\u3000', 'aщ'], ['\\S', 'aщ中', ' \u2003'], ['[\\w.\\-]', 'a.-Z', ' щ'], ['[\\u4e00-\\u9fff]', '中文字', 'a，'], ['[^,]', 'aщ\ud83d', ','],
    ['[ёю]', 'ёю', 'еяaю'], ['[éa-c]', 'éabc', 'dè'], ['[^\\x00-\\x7f]', 'щ中é', 'a\0'], ['[0-9A-Fa-f_щ]', '09aF_щ', 'gш'], ['\\p{L}', 'aщ中', ' 1'], ['[^\ud83d]', 'a\ude00щ', '\ud83d'], ['[\\ud800-\\udfff]', '\ud83d\ude00', 'aщ']])
  const unit = r.pick([...others]), next = r.pick([...others, ...units])
  const quote = (text) => text.replace(/[\\^$.*+?()[\]{}|/]/g, '\\$&')
  const loop = set + r.pick(['*', '+', '*?', '+?', '{17,}', '{2,}?', '{0,20}', '{16,40}'])
  const source = r.any(() => set, () => loop, () => `(${loop})`, () => loop + quote(next), () => loop + quote(unit) + quote(next), () => quote(unit) + loop + quote(next),
    () => `(${quote(unit)}${loop})(${quote(next)}|${set})?`, () => loop + '$', () => `(?<=${quote(unit)})${loop}`, () => `${set}{1,2}?${loop}${quote(unit)}`)
  const run = (text) => {
    const letters = r.chance(0.3) ? [r.pick([...text])] : [...text]
    return r.times(r.pick([1, 2, 7, 8, 9, 14, 15, 16, 17, 31, 32, 33, 34, 48, 49, 64, 65, 100]), () => r.pick(letters)).join('')
  }
  const texts = r.times(4, () => r.times(1 + r.int(5), () => run(units) + r.pick([unit, next, unit + next, r.pick([...others]), '']) + (r.chance(0.2) ? run(others) : '')).join(''))
  texts.push((units.repeat(40) + others).repeat(50).slice(0, 2100) + r.pick(texts))
  texts.push(...r.times(2, () => (r.chance(0.5) ? units : others).repeat(400).slice(0, 400) + r.pick(texts)))
  return [source, r.pick(set.startsWith('\\p') ? ['u', 'gu', 'iu', 'yu'] : ['', '', 'g', 'g', 'i', 's', 'u', 'gu', 'y', 'v']), texts]
}

export default function (r) {
  const one = () => r.pick(atoms) + r.pick(repeats)
  const part = () => r.any(one, one, one,
    () => `(${one()}${r.pick(atoms)})${r.pick(['', '?', '{1,2}'])}`,
    () => `(?<n${r.int(1e6)}>${one()})`,
    () => `(?:${one()}|${one()})`,
    () => r.pick(['$', '\\b', '\\B', '(?=b)', '(?!a)', '(?<=a)', '(?<!b)', '\\1']))
  const text = () => r.times(1 + r.int(12), () => r.pick(pieces).repeat(1 + r.int(5))).join('')
  const lines = r.times(12, () => {
    const lead = r.chance(0.5) ? r.pick(atoms) + r.pick(['*', '+', '{2,}', '*?', '{3,}?']) : ''
    // V8 misses matches of ^ behind other terms.
    const source = (r.chance(0.1) ? '^' : '') + lead + r.times(1 + r.int(3), part).join('')
    const texts = r.times(8, text)
    // Long enough for machine code, but not with three nested loops
    if (r.chance(0.3) && (source.match(/[*+]|,}/g) ?? []).length < 3) texts.push(r.pick(pieces).repeat(300) + text())
    return `check(${JSON.stringify(source)}, ${JSON.stringify(r.pick(flags))}, ${JSON.stringify(texts)});`
  })
  lines.push(...r.times(9, () => {
    const [source, flags, words] = r.any(() => alternation(r), () => search(r), () => prefixed(r), () => strings(r))
    const texts = r.times(4, () => sentence(r, words))
    if (r.chance(0.5)) texts.push(r.pick(noise).repeat(1200) + sentence(r, words))
    return `check(${JSON.stringify(source)}, ${JSON.stringify(flags)}, ${JSON.stringify(texts)});`
  }))
  lines.push(...r.times(4, (i) => `check(${(i < 2 ? nested : tried)(r).map((part) => JSON.stringify(part)).join(', ')});`))
  lines.push(...r.times(4, () => `forms(${scan(r).map((part) => JSON.stringify(part)).join(', ')});`))
  return `function forms(source, flags, texts) {
check(source, flags, texts.flatMap((s, i) => { const k = (s.length >> 1) + i; return [s, ('ab' + s + 'щd').slice(2, -2), s.slice(0, k) + s.slice(k)] }));
if (!/[uv]/.test(flags)) for (const s of texts) show(s.match(new RegExp(source, flags)), s.replace(new RegExp(source, 'g' + flags.replace('g', '')), '[$&$1]'));
const own = new RegExp(source, flags);
own.exec = function (s) { return RegExp.prototype.exec.call(this, s) };
if (!/[uv]/.test(flags)) for (const s of texts) { own.lastIndex = 0; show(s.replace(own, '[$&$1]'), s.replace(own, (m) => m.length)); }
}
function check(source, flags, texts) {
let e;
try { e = new RegExp(source, flags) } catch (error) { show(source, flags, error.name); return }
for (let s of texts) {
// V8 can match inside a surrogate pair in Unicode mode.
if ((e.unicode || e.unicodeSets) && /\\\\B|\\$/.test(source)) s = s.replace(/[\\ud800-\\udfff]/g, '');
e.lastIndex = 0;
const m = e.exec(s);
show(source, flags, m && [m.index, ...m], e.lastIndex);
e.lastIndex = 1;
show(e.test(s), e.lastIndex);
// V8 splits surrogate pairs in Unicode mode.
if (!e.unicode && !e.unicodeSets) show(s.search(e), s.replace(e, '<$&|$1>'), s.split(e, 9));
}
}
${lines.join('\n')}
`
}
