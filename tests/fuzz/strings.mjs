// Joins, slices and searches of all kinds of text. Each result is also computed on
// an array of UTF-16 units.
const pieces = ['a', 'é', '€', '😀', '\ud83d', '\ude00', '\0', 'z', '😀', 'ß']

export default function (r) {
  const text = () => {
    const kind = r.int(4), n = r.pick([1, 3, 40, 200, 900])
    // Long runs of one width reach the block loops, and then other characters end them.
    if (kind === 3) return JSON.stringify(r.times(4, () => r.pick(['a', 'a', 'é', '😀']).repeat(r.int(40)) + r.pick(pieces)).join(''))
    if (kind === 0) return `${JSON.stringify(r.pick(pieces))}.repeat(${n})`
    return JSON.stringify(r.times(Math.min(n, 60), () => kind === 1 ? r.pick(pieces) : String.fromCharCode(97 + r.int(5))).join(''))
  }
  const index = () => r.any(() => `${r.int(4)}`, () => `${r.int(4)}`, () => `-${r.int(6)}`, () => `n - ${r.int(4)}`, () => `n >> 1`, () => `${r.int(300)}`)
  const lines = r.times(25, () => r.any(
    () => `join(${text()}, ${r.chance(0.5)});`,
    () => `join(old[${r.int(8)}] ?? '', ${r.chance(0.5)});`,
    () => `cut('slice', ${index()}, ${index()});`,
    () => `cut('slice', ${index()});`,
    () => `cut('substring', ${index()}, ${index()});`,
    () => `cut('substr', ${index()}, ${index()});`,
    () => `old.push(s);`,
    () => `n = s.length; show(n, s.charCodeAt(${index()}), s.codePointAt(${index()}), s.at(${index()}));`,
    () => `n = s.length; find(s.slice(${index()}).slice(0, ${1 + r.int(5)}), ${index()});`,
    () => `s = s.${r.pick(['toUpperCase', 'toLowerCase', 'trim', 'toWellFormed'])}(); u = units(s);`,
    () => `s = s.split(${JSON.stringify(r.pick(pieces))}).join(${JSON.stringify(r.pick(pieces))}); u = units(s);`,
    () => `check();`,
    () => `cuts(${1 + r.int(40)});`))
  return `const units = s => { const u = []; for (let i = 0; i < s.length; i++) u.push(s.charCodeAt(i)); return u };
let s = ${text()}, u = units(s), n = 0;
const old = [];
function join(t, before) {
if (u.length > 20000) { s = ''; u = [] }
if (before) { s = t + s; u = units(t).concat(u) } else { s += t; u = u.concat(units(t)) }
}
function cut(name, a, b) {
n = u.length;
const i = Math.min(a < 0 ? Math.max(0, name === 'substring' ? 0 : n + a) : a, n);
const end = b === undefined ? n : name === 'substr' ? Math.min(n, i + Math.max(b, 0)) : Math.min(b < 0 ? Math.max(0, name === 'substring' ? 0 : n + b) : b, n);
s = s[name](a, b);
u = name === 'substring' ? u.slice(Math.min(i, end), Math.max(i, end)) : u.slice(i, end);
}
function find(t, from) { show(s.indexOf(t, from), s.lastIndexOf(t, from), s.includes(t), s.startsWith(t, from), s.endsWith(t)) }
function check() {
const v = units(s);
let bad = v.length !== u.length;
for (let i = 0; i < u.length; i++) if (v[i] !== u[i]) bad = true;
show(bad ? 'differs from the model' : 'ok', s.length, s.slice(0, 20), s === String.fromCharCode(...u));
}
// Cut at every unit, and at an end that is STEP units behind it.
function cuts(step) {
n = Math.min(u.length, 300);
const c = String.fromCharCode, bad = [], same = (name, i, a, b) => { if (a !== b && bad.length < 5) bad.push(name, i, a.length) };
for (let i = 0; i < n; i++) {
const head = c(...u.slice(0, i)), tail = c(...u.slice(i, i + step)), one = c(u[i]);
same('slice', i, s.slice(0, i), head); same('part', i, s.slice(i, i + step), tail); same('nested', i, s.slice(i).slice(0, step), tail);
same('substring', i, s.substring(i + step, i), tail); same('substr', i, s.substr(i, step), tail);
same('charAt', i, s.charAt(i), one); same('at', i, s.at(i), one); same('index', i, s[i], one);
same('pad', i, ''.padEnd(i, s), head); same('join', i, s.slice(0, i) + s.slice(i), s); same('find', i, s.slice(s.indexOf(one, i), i + step), tail);
same('replace', i, s.slice(0, i + step).replace(head, () => ''), i ? tail : s.slice(0, i + step));
if (step < 9) same('match', i, s.slice(i).match(new RegExp('^[^]{0,' + step + '}'))[0], tail);
}
same('split', 0, s.split('').join(''), s); same('iterator', 0, [...s].join(''), s);
show(bad);
}
${lines.join('\n')}
check();
for (const t of old) { s = t; show(t.length, t.slice(-9), s === t) }
`
}
