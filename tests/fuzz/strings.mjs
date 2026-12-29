// Joins, slices and searches of all kinds of text. Each result is also computed on
// an array of UTF-16 units.
const pieces = ['a', 'é', '€', '😀', '\ud83d', '\ude00', '\0', 'z', '😀', 'ß']

export default function (r) {
  const text = () => {
    const kind = r.int(4), n = r.pick([1, 3, 40, 200, 900])
    // A character of two units at the end of a block of 16 bytes
    if (kind === 3) return JSON.stringify(('q'.repeat(12 + r.int(6)) + r.pick(['😀', '😀', '€', 'é'])).repeat(1 + r.int(4)) + 'r'.repeat(r.int(40)))
    if (kind === 0) return `${JSON.stringify(r.pick(pieces))}.repeat(${n})`
    return JSON.stringify(r.times(Math.min(n, 60), () => kind === 1 ? r.pick(pieces) : String.fromCharCode(97 + r.int(5))).join(''))
  }
  const index = () => r.any(() => `${r.int(4)}`, () => `${r.int(4)}`, () => `-${r.int(6)}`, () => `n - ${r.int(4)}`, () => `n >> 1`, () => `${r.int(300)}`)
  const char = () => r.any(() => JSON.stringify(r.pick(pieces)), () => "'c'", () => 's[i & 1]', () => 't[i % 5]')
  const compare = () => `${r.pick(['c', 'c', 't', char()])} ${r.pick(['<', '>', '<=', '>=', '===', '!=='])} ${char()}`
  const lines = r.times(25, () => r.any(
    () => `join(${text()}, ${r.chance(0.5)});`,
    () => `join(old[${r.int(8)}] ?? '', ${r.chance(0.5)});`,
    () => `cut('slice', ${index()}, ${index()});`,
    () => `cut('slice', ${index()});`,
    () => `cut('substring', ${index()}, ${index()});`,
    () => `cut('substr', ${index()}, ${index()});`,
    () => `old.push(s);`,
    () => `n = s.length; show(n, s.charCodeAt(${index()}), s.codePointAt(${index()}), s.codePointAt(${r.pick(['NaN', '-0.5', '0.5', '15.9', '16.5'])}), s.at(${index()}));`,
    () => `n = s.length; find(s.slice(${index()}).slice(0, ${1 + r.int(5)}), ${index()});`,
    () => `s = s.${r.pick(['toUpperCase', 'toLowerCase', 'trim', 'toWellFormed'])}(); u = units(s);`,
    () => `s = s.split(${JSON.stringify(r.pick(pieces))}).join(${JSON.stringify(r.pick(pieces))}); u = units(s);`,
    () => `edges();`,
    () => `edges();`,
    () => `points();`,
    () => `seek(${text()}, ${1 + r.int(9999)});`,
    () => `walk(${text()}, ${JSON.stringify(r.pick(pieces))}, ${1 + r.int(5)});`,
    () => `parts(${text()}, ${r.pick([1, 2, 9, 17, 33])}, ${r.int(9999)});`,
    () => `needles(${JSON.stringify(r.pick(['ab', 'abc', 'ACGT', 'the ', 'aé', 'дом ', '😀a\ud83d']))}, ${r.pick([15, 16, 17, 31, 32, 33, 64, 600, 4100])}, ${r.pick([1, 2, 3, 4, 7, 8, 9, 16, 17, 30])}, ${1 + r.int(9999)});`,
    () => `grow(${text()}, ${r.pick([3, 9, 40])});`,
    () => `t = s.${r.pick(['padStart', 'padEnd'])}(u.length + ${r.int(40)}, ${text()}); show(t.length, t.slice(-20), t.slice(0, 20)); old.push(t);`,
    () => `t = s.split(${JSON.stringify(r.pick([...pieces, '', 'qq', 'q😀']))}, ${r.pick([0, 1, 2, 5, 60, -1])}); show(t.length, t.slice(0, 9), t.at(-1));`,
    () => `scan(${r.pick(['s', 's', 'units(s).map(String)', '[1, s, null, 2.5]'])});`,
    () => `check();`))
  return `const units = s => { const u = []; for (let i = 0; i < s.length; i++) u.push(s.charCodeAt(i)); return u };
let s = ${text()}, u = units(s), n = 0, t;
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
// Cut and compare at each place near the start.
function edges() {
let bad = 0;
const same = (t, a, b) => { b = Math.max(a, Math.min(b, u.length)); if (t.length !== b - a) return void bad++; for (let i = a; i < b; i++) if (t.charCodeAt(i - a) !== u[i]) return void bad++ };
for (let i = 0, n = Math.min(u.length, 70); i <= n; i++) {
same(s.slice(0, i), 0, i); same(s.slice(i), i, u.length); same(s.substring(i, i + 17), i, i + 17); same(s.substr(i, 33), i, i + 33);
if (i) same(s.slice(-i), u.length - i, u.length);
if (i < n) { same(s.at(i), i, i + 1); same(s.at(i - n), i, i + 1); if (!s.startsWith(s[i], i) || !s.endsWith(s[i], i + 1) || s.indexOf(s[i], i) !== i || s.lastIndexOf(s[i], i) !== i) bad++ }
}
show('edges', bad);
}
// Read units and code points at a hot site, from both ends.
function points() {
let h = 0, k = Math.min(u.length + 1, ${r.pick([3, 20, 60])});
for (let i = 0; i < 2000; i++) {
const j = i % k, c = s.codePointAt(j), a = s.at(${r.pick(['j', '-1', '-1 - j', 'i & 1 ? j : -j', 'j - 2'])});
h = h * 31 + (c ?? 7) + (a === undefined ? 5 : a.length * a.charCodeAt(0)) | 0;
}
show('points', h);
}
// Search from random places of a long text.
function seek(t, x) {
const text = t.repeat(Math.ceil(5000 / t.length)), n = text.length;
let sum = 0;
for (let i = 0; i < 40; i++) {
x = x * 48271 % 2147483647;
const at = x % (n + 9), key = text.slice(at, at + 1 + i % 3);
for (const v of [text.indexOf(key, at), text.lastIndexOf(key, at), +text.startsWith(key, at), +text.endsWith(key, at + key.length), +text.includes(key, at), text.codePointAt(at) ?? -1]) sum = (sum * 31 + v) % 1000003;
}
show('seek', n, sum);
}
// Search at places that follow each other, forward and backward.
function walk(t, key, step) {
const text = 'é' + t.repeat(Math.ceil(700 / t.length)), n = Math.min(text.length, 2000);
let sum = 0;
const add = v => { sum = (sum * 31 + v) % 1000003 };
for (let i = 0; i < n; i += step) { add(+text.startsWith(key, i)); add(+text.endsWith(key, i)) }
for (let i = n; i > n - 300; i -= step) { add(+text.startsWith(key, i)); add(text.lastIndexOf(key, i)) }
for (let i = 0, k = 0; k < 99 && (i = text.indexOf(key, i)) >= 0; k++, i += step) add(i);
for (let i = text.length, k = 0; k < 99 && i > 0 && (i = text.lastIndexOf(key, i - 1)) >= 0; k++) add(i);
show('walk', n, sum);
}
// Split at a piece of a long text that nearly matches in other places too.
function parts(t, size, x) {
const text = t.repeat(Math.ceil(400 / t.length)), at = x % text.length;
for (const key of [text.slice(at, at + size), text.slice(at, at + size - 1) + 'b']) for (const limit of [undefined, x % 7, 500]) {
const list = text.split(key, limit);
let sum = 0;
for (const part of list) { sum = (sum * 31 + part.length) % 1000003; for (let i = 0; i < part.length; i += 7) sum = (sum * 31 + part.charCodeAt(i)) % 1000003 }
show('parts', list.length, sum, list.at(-1)?.slice(-9));
}
}
// Search needles with many false candidates in flat text, a part of a text and a rope.
function needles(letters, size, length, x) {
const next = n => { x = x * 48271 % 2147483647; return x % n }, word = n => { let t = ''; while (t.length < n) t += letters[next(letters.length)]; return t };
const text = word(size), keys = [text.slice(-length), text.slice(0, length), word(length), text.slice(-length - 1, -1) + 'z', letters[0].repeat(length)];
for (const t of [text, ('--' + text + letters.repeat(9)).slice(2, 2 + size), text.slice(0, size >> 1) + text.slice(size >> 1)]) for (const key of keys) {
let h = 0;
const add = v => { h = h * 31 + v | 0 };
for (let i = 0, k = 0; k < 50 && (i = t.indexOf(key, i)) >= 0; k++, i++) add(i);
for (let i = 0; i < 40; i++) { const at = next(size + 3); add(+t.startsWith(key, at)); add(+t.endsWith(key, at)); add(t.codePointAt(at) ?? -1) }
add(t.lastIndexOf(key)); add(+t.includes(key)); add(+t.startsWith(key)); add(+t.endsWith(key)); add(t.split(key).length); add(t.replaceAll(key, 'é').length);
show('needles', h);
}
}
// Read a text that grows between the reads.
function grow(t, count) {
if (u.length > 5000) return;
const add = units(t);
for (let i = 0; i < count; i++) { s = i % 2 ? s.concat(t) : s + t; for (const v of add) u.push(v); if (i % 3) show(s.slice(0, 20), s.slice(-20), s.slice(3, -add.length).length) }
}
function scan(s) {
let h = 0;
for (let i = 0; i < 3000; i++) {
const c = s[i % (s.length + ${r.int(2)})], t = old[i & 3] ?? 'cd';
if (${compare()} && ${compare()}) h += i & 7;
else if (${compare()}) h++;
}
show(h);
}
function check() {
const v = units(s);
let bad = v.length !== u.length;
for (let i = 0; i < u.length; i++) if (v[i] !== u[i]) bad = true;
show(bad ? 'differs from the model' : 'ok', s.length, s.slice(0, 20), s === String.fromCharCode(...u));
}
${lines.join('\n')}
check();
for (const t of old) { s = t; show(t.length, t.slice(-9), s === t) }
`
}
