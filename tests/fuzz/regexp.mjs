// Patterns with repeats, groups, assertions and references on short texts.
const atoms = ['a', 'b', '[ab]', '[^b]', '\\s', '\\w', '.', '[^]', 'é', '[a-f]', '\\d', '[^a]', '\\S', 'A', '(?:a)', '[^\\w]', '\\u{1f600}']
const repeats = ['*', '+', '{2,}', '*?', '+?', '{0,3}', '{3,}?', '?', '??', '']
const pieces = ['a', 'b', 'ab', ' ', 'c', 'A', '1', 'é', '\n', '😀', '\ud83d', 'x', 'aaa', '  ']
const flags = ['', '', 'g', 'i', 'm', 's', 'u', 'y', 'gi', 'v', 'd', 'gy']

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
  return `function check(source, flags, texts) {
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
