// BigInt arithmetic of all sizes, conversions, and hot functions that see BigInts.
const near = ['0', '1', '3', '31', '32', '63', '64', '65', '127', '128', '192', '1000', '4096']

// Loops that warm machine code with one kind of value and then break its guess.
const loops = `
const mix = (list, y, n) => { let h = list[0]; for (let i = 0; i < n; i++) { const x = list[i % list.length]; h = OP1; h = h OP2 y } return h };
const step = (v, m, n) => { let x = v; for (let i = 0; i < n; i++) { x++; x = -x; x--; x = ~x; x = x % m } return x };
const order = (list, y) => { let s = ''; for (let i = 0; i < 300; i++) { const x = list[i % list.length]; s = (x < y ? 'a' : 'b') + (x >= y ? 'c' : 'd') + (x == y ? 'e' : 'f') + (x === y ? 'g' : 'h') + (i > 290 ? s : '') } return s };
const width = (list, n) => { let h = 0n; for (let i = 0; i < n; i++) h ^= BigInt.WIDTH(h ^ list[i % list.length]) + BigInt(i & 255); return h };
const make = (list, n) => { let h = 0n; for (let i = 0; i < n; i++) h = (h * 31n + BigInt(list[i % list.length])) & 0xffffffffffffffffffn; return h };
const guarded = (list, y) => { let c = 0; for (let i = 0; i < list.length; i++) try { c += Number(list[i] * y % 1009n); let z = list[i]; z++; c += Number(z & 255n) } catch (e) { c += 1000 * i } return c };
`

export default function (r) {
  const value = d => r.any(
    () => `${r.pick(['', '-'])}(2n ** ${r.pick(near)}n ${r.pick(['+', '-'])} ${r.int(3)}n)`,
    () => `${r.int(100)}n`, () => r.pick(['0n', '1n', '-1n', '10n']),
    () => `BigInt('0x${r.times(1 + r.int(r.pick([4, 20, 200])), () => r.pick([...'0123456789abcdef', 'f', '0'])).join('')}')`,
    () => `BigInt('${1 + r.int(9)}${r.times(r.int(r.pick([4, 40, 300])), () => r.int(10)).join('')}')`,
    () => d ? `(${value(d - 1)} ${r.pick(['+', '-', '*', '/', '%', '&', '|', '^'])} ${value(d - 1)})` : r.pick(['a', 'b']),
    () => 'a', () => 'b')
  const shift = () => r.pick(['0n', '1n', '31n', '63n', '64n', '65n', '200n', '-1n', '-64n', '-300n'])
  const number = () => r.pick(['0', '-0', '1.5', '-1', '2 ** 53', '2 ** 64', '1e300', 'NaN', 'Infinity', '"12"', '"0x1f"', '" 5 "', '"1x"', 'true', 'null', 'undefined'])
  const small = () => r.pick(['0n', '1n', '-1n', '7n', '-7n', '0xffffffffn', '-0x100000000n', '0x7fffffffffffffffn', '-0x8000000000000000n', '0xffffffffffffffffn', '-0xffffffffffffffffn', '0x10000000000000000n', '-0x10000000000000000n', `${r.int(1e9)}n`, `-${r.int(1e9)}n`])
  // A kernel on 64-bit words with a state h, an operand x, a loop variable i and an outer constant
  const wrap = e => r.any(() => `BigInt.asUintN(64, ${e})`, () => `BigInt.asIntN(64, ${e})`, () => `(${e} & M)`, () => `(${e} & mask)`, () => `BigInt.as${r.pick(['Int', 'Uint'])}N(${r.pick([1, 7, 32, 53, 63, 64, 65])}, ${e})`)
  const word = d => d === 0
    ? r.any(() => 'h', () => 'h', () => 'x', () => 'g', () => 'K', small, () => `BigInt(i${r.pick(['', ' & 255', ' >>> 0', ' - 40', ' | 0', ' * 0.5 | 0', ' * 4294967296'])})`)
    : r.any(
      () => `(${word(d - 1)} ${r.pick(['+', '-', '*', '&', '|', '^'])} ${word(d - 1)})`,
      () => `(${word(d - 1)} ${r.pick(['+', '-', '*', '^'])} ${word(d - 1)})`,
      () => wrap(word(d - 1)), () => wrap(word(d - 1)),
      () => `(${word(d - 1)} ${r.pick(['<<', '>>', '>>'])} ${r.pick(['0n', '1n', '7n', '13n', '32n', '33n', '63n', '64n', '65n', '-3n', '(h & 63n)', '(64n - 5n)'])})`,
      () => `(${word(d - 1)} ${r.pick(['/', '%'])} ${r.pick(['3n', '1000n', '10n', '0xffffffffffffffffn', '-7n', '(h | 1n)', 'x'])})`,
      () => `(${word(d - 1)} * ${word(d - 1)} % ${r.any(() => word(d - 1), () => `(${word(0)} | 1n)`, small)})`,
      () => `${r.pick(['-', '~'])}${word(d - 1)}`)
  const truth = () => `${word(r.int(2))} ${r.pick(['<', '>', '<=', '>=', '==', '!=', '===', '!=='])} ${r.any(() => word(r.int(2)), small, () => r.pick(['5', '2 ** 63', '"7"']))}`
  const kernel = () => {
    const step = () => r.any(
      () => `h = ${wrap(word(2 + r.int(2)))};`, () => `h = ${wrap(word(2))};`, () => `h ${r.pick(['^', '+', '-', '*'])}= ${wrap(word(1))};`,
      () => `h = ${word(2)};`, () => `g = ${wrap(word(2))};`, () => `${r.pick(['g', 'h'])}${r.pick(['++', '--'])};`,
      () => `if (${truth()}) ${r.pick(['c++', `h = ${wrap(word(1))}`, `g = ${word(1)}`, 'c += Number(h & 1023n)'])};`,
      () => `${r.pick(['h', 'g'])} = ${truth()} ? ${wrap(word(1))} : ${wrap(word(1))};`,
      () => `c += Number(${word(1)}) % 1000;`, () => `if (${word(1)}) c++;`, () => `out[i & 3] = ${word(1)};`,
      () => `for (let k = 0; k < 3; k++) h = ${wrap(word(2))};`, () => `h = turn(${word(1)}, ${r.pick(['7n', '31n', 'g', '64n'])});`,
      () => `if (i === ${r.int(1200)}) h = ${r.any(small, () => word(1))};`, () => `try { c += text(${word(1)}) } catch { c-- }`)
    const mask = r.pick(['M', 'M', '0xffffffffn', '-1n', '2n ** 63n - 1n'])
    return `test(() => { const mask = ${mask}, turn = (v, n) => BigInt.asUintN(64, v << (n & 63n)) | (BigInt.asUintN(64, v) >> (64n - (n & 63n))), text = v => String(v).length, out = [];
  const run = (list, g, n) => { let h = list[0], c = 0; for (let i = 0; i < n; i++) { const x = list[i % list.length]; ${r.times(1 + r.int(4), step).join(' ')} ${r.pick(['', 'if (h > M * M || h < -M * M) h = 1n;'])} } return [h, g, c, out] };
  const all = [];
  for (const [list, g, n] of [[[${small()}, 3n], ${small()}, 60], [[${small()}, ${small()}], 7n, 1500], [[${r.times(3, () => r.any(small, () => 'a', number)).join(', ')}], ${r.any(small, () => 'b', number)}, 50], [[-1n, ${r.any(small, () => 'a')}], ${small()}, 900]])
    try { all.push(...run(list, g, n)) } catch (e) { all.push(e.name) }
  return all.map(v => typeof v === 'bigint' ? v % 0x10000000000000000000000000000n : v) });`
  }
  // Many words that stay alive over calls and guards that fail late
  const alive = () => {
    const variables = ['g', 'h', 'p', 'q', 's'], some = d => word(d).replace(/\bh\b/g, () => r.pick(['BigInt(o.n)', 'o.b', ...variables]))
    const step = () => r.any(
      () => `${r.pick(variables)} = ${wrap(some(2))};`, () => `${r.pick(variables)} = ${wrap(some(3))};`, () => `o.b = ${wrap(some(1))};`,
      () => `c += o.n * 0.5 + i;`, () => `c = (c | 0) + o.n;`, () => `c += Number(${some(1)} & 1023n);`, () => `if (${some(1)}) c++;`,
      () => `${r.pick(variables)} = BigInt.asIntN(64, BigInt(o.n) / (1n | ${some(1)}));`)
    return `test(() => { const mask = M, all = [];
  const run = (n, o, x, g) => { let h = 0xcbf29ce484222325n, p = -7n, q = 1n, s = 0n, c = 0; for (let i = 0; i < n; i++) try { ${r.times(3 + r.int(6), step).join(' ')} } catch (e) { c += e.name.length; ${r.pick(variables)} = 5n } return [g, h, p, q, s, c, o.b] };
  for (let i = 0; i < 9; i++) all.push(...run(400, { n: i, b: 5n }, BigInt(i), -3n));
  for (const [o, x] of [[{ n: 1.5, b: 5n }, 1n], [{ b: 5n, n: 2 }, a], [{ n: 3, b: ${r.pick(['5', '1n << 90n', 'b'])} }, ${small()}], [{ n: 3, b: 5n }, -1n]])
    try { all.push(...run(300, o, x, ${small()})) } catch (e) { all.push(e.name) }
  return all });`
  }
  // Products of two words modulo a third one, alone and in loops
  const modular = () => `test(() => { const all = [];
  const times = (a, b, m) => a * b % m, reduce = (a, b, m) => ${wrap('a * b % m')}, late = (a, b, m) => { const p = a * b; return ${r.pick(['p % m + p', '[p % m, p]', 'p % (m - 1n)', '(p > m ? p : 1n) % m'])} };
  const power = (b, e, m) => { let t = 1n; b %= m; while (e > 0n) { if (e & 1n) t = t * b % m; b = b * b % m; e >>= 1n } return t };
  for (const f of [times, reduce, late]) for (const [a, b, m] of [${r.times(4, () => `[${small()}, ${small()}, ${small()}]`).join(', ')}])
    try { let h = a; for (let i = 0; i < ${r.pick([9, 400])}; i++) { const t = f(h, b + BigInt(i), m); if (typeof t === 'bigint') h = BigInt.asIntN(64, t + a) } all.push(h, f(a, b, m)) } catch (e) { all.push(e.name) }
  for (const m of [${r.times(3, small).join(', ')}, ${r.any(small, () => 'b', number)}]) try { for (let i = 0; i < ${r.pick([5, 60])}; i++) all.push(power(${small()} + BigInt(i), ${r.pick(['65537n', '0xffffffffffffffn', '0n'])}, m)) } catch (e) { all.push(e.name) }
  return all });`

  // Elements of 64-bit typed arrays, then other receivers, values and lengths.
  // The bits of a NaN are free, so floats don't share the buffer.
  const elements = () => {
    const at = () => r.pick(['i & 3', 'i & 3', 'i + 1 & 3', 'k', 'i % 5'])
    const element = () => `${r.pick(['p', 'p', 'q'])}[${at()}]`
    const some = d => word(d).replace(/\b[xg]\b/g, element)
    const step = () => r.any(
      () => `${element()} = ${some(2)};`, () => `${element()} = ${wrap(some(1))};`,
      () => `${element()} ${r.pick(['+', '-', '*', '^', '|', '&'])}= ${some(1)};`, () => `${element()}${r.pick(['++', '--'])};`,
      () => { const e = element(); return `${e} = ${e} ${r.pick(['+', '*', '^'])} ${some(1)};` },
      () => { const e = element(); return `if (${e} ${r.pick(['<', '>=', '==='])} ${element()}) { const t = ${e}; ${e} = ${element()}; h ^= t }` },
      () => `h = ${wrap(some(2))};`, () => `c += Number(${element()} & 1023n);`, () => `words[i & 7] ${r.pick(['=', '^='])} i;`,
      () => `out[i & 3] = ${element()};`, () => `if (i & 1) ${element()} = h;`,
      () => `try { h ^= ${element()} } catch { c++; h = 1n }`, () => `for (let k = 0; k < 4; k++) h = ${wrap(some(1))};`)
    const event = r.pick(['b.resize(16)', 'b.resize(0)', 'b.transfer()', 'p = [1n, 2n, 3n, 4n]', 'p = [1n, 2, , 4n]', 'p = new Float64Array(4)', 'q = p', 'h = 1n << 90n', 'h = 5', 'k = 9', 'k = -1', 'k = "1"', 'c++'])
    return `test(() => { const mask = M, all = [];
  const run = (p, q, words, b, n, late) => { let h = 3n, c = 0, k = 1; const out = []; try { for (let i = 0; i < n; i++) { if (i === late) ${event}; ${r.times(1 + r.int(4), step).join(' ')} ${r.chance(0.7) ? 'h = BigInt.asIntN(64, h);' : ''} } } catch (e) { c += e.name } return [h, c, ...out, ...p, ...q] };
  for (const [P, Q, n, late] of [[BigInt64Array, BigUint64Array, 60, -1], [BigInt64Array, BigUint64Array, 900, ${r.pick([-1, 700, 850])}], [${r.pick(['BigUint64Array, BigInt64Array', 'BigInt64Array, BigInt64Array', 'BigInt64Array, Float64Array', 'Array, BigUint64Array'])}, 700, ${r.pick([-1, 5, 600])}]])
    { const b = new ArrayBuffer(32, { maxByteLength: 64 }); all.push(...run(P === Array ? [1n, 2n, 3n, ${small()}] : new P(b), ${r.pick(['new Q(4)', 'new Q(Q === Float64Array ? 4 : b)'])}, new Int32Array(b), b, n, late)) }
  return all.map(v => typeof v === 'bigint' ? v % 0x10000000000000000000000000000n : v) });`
  }
  const lines = r.times(40, () => r.any(
    () => `a = ${value(2)};`, () => `b = ${value(2)};`,
    () => `test(() => a ${r.pick(['+', '-', '*', '/', '%', '&', '|', '^'])} ${value(1)});`,
    () => `test(() => a ${r.pick(['+', '-', '*', '/', '%', '&', '|', '^'])} b);`,
    () => `test(() => { if (b) { const q = a / b, m = a % b; return q * b + m === a && (m < 0n ? -m : m) < (b < 0n ? -b : b) } });`,
    () => `test(() => a ${r.pick(['<<', '>>'])} ${shift()});`,
    () => `test(() => (a % 1000n) ** ${r.int(30)}n);`,
    () => `test(() => [-a, ~a, a++, b--, !a]);`,
    () => `test(() => BigInt.as${r.pick(['Int', 'Uint'])}N(${r.pick(near)}, a));`,
    () => `test(() => [a.toString(${2 + r.int(35)}), Number(a), Number(b), parseInt(a)]);`,
    () => `test(() => BigInt(a.toString()) === a);`,
    () => `test(() => [a & 0xffffffffffffffffn, a >> 64n, (a >> 64n) & 0xffffffffn, a << 63n]);`,
    () => { // Halfway between two doubles, or one off
      const e = 54 + r.int(r.pick([12, 80, 972])), m = `(2n ** 52n + ${r.pick(['0n', '1n', '2n ** 52n - 1n', '2n ** 52n - 2n'])})`
      return `test(() => Number(${r.pick(['', '-'])}((${m} << ${e - 52}n) + (1n << ${e - 53}n) + ${r.pick(['0n', '1n', '-1n'])})));`
    },
    () => `test(() => [a < b, a > b, a <= b, a == b, a === b]);`,
    () => `test(() => [a < ${number()}, a > ${number()}, a == ${number()}, ${number()} >= b]);`,
    () => `test(() => BigInt(${number()}));`,
    () => `test(() => a ${r.pick(['+', '*', '>>>', '-', '**'])} ${r.pick([number(), '-1n', '1n'])});`,
    () => `test(() => { big[0] = a; signed[0] = a; return [big[0], signed[0], new Uint32Array(big.buffer)] });`,
    () => `test(() => { let t = 0n; for (let i = 0n; i < 200n; i++) t = hot(t, i ${r.pick(['+', '*', '-'])} a % 1000n); return t });`,
    () => `test(() => { let t = 0; for (let i = 0; i < 200; i++) t = hot(t, i); return t });`,
    kernel, kernel, kernel, alive, elements, elements, modular,
    () => `test(() => hot(a, 1));`, () => `test(() => hot(a, b));`,
    () => `test(() => [${small()}, a, b, ${r.pick(['1', '"2"', '3n', '-0'])}].map(x => mix([x, ${small()}], ${small()}, ${r.pick([20, 900])})));`,
    () => `test(() => mix([${r.times(3, () => r.any(small, () => 'a', number)).join(', ')}], ${r.any(small, number)}, 700));`,
    () => `test(() => step(${r.any(small, () => 'a', number)}, ${r.any(small, () => '97', () => 'b')}, ${r.pick([5, 900])}));`,
    () => `test(() => order([${r.times(3, () => r.any(small, () => 'a', number)).join(', ')}], ${r.any(small, () => 'a', number)}));`,
    () => `test(() => width([${r.times(3, () => r.any(small, small, () => 'a', number)).join(', ')}], ${r.pick([9, 900])}));`,
    () => `test(() => make([${r.times(3, () => r.any(() => r.int(1e6), small, number)).join(', ')}], ${r.pick([9, 900])}));`,
    () => `test(() => guarded([${r.times(4, () => r.any(small, small, () => 'a', number)).join(', ')}], ${small()}));`,
    () => `test(() => { let t = 0; for (let k = 0; k < 200; k++) t += guarded([1n, 2n, a, 3n], 5n); return t });`))
  return `let a = 1n, b = 2n;
const M = 0xffffffffffffffffn, K = 0x100000001b3n;
const big = new BigUint64Array(1), signed = new BigInt64Array(1);
const hot = (x, y) => ((x + y) * y ${r.pick(['-', '&', '^', '|'])} x) ${r.pick(['% (y || y + (typeof y === "bigint" ? 1n : 1))', '- y', '>> y % (typeof y === "bigint" ? 9n : 9)'])};
${loops.replace('OP1', r.pick(['h ^ x', 'h + x', 'h - x', 'x * y', 'x & y', 'h | x', 'x / (y || x)', 'x % y', 'x << (y & 127n)', 'x >> (y & 127n)'])).replace('OP2', r.pick(['+', '-', '&', '^', '|', '%'])).replace('WIDTH(', `${r.pick(['asIntN', 'asUintN'])}(${r.pick(['1', '8', '31', '32', '33', '63', '64', '65', '0', 'list.length'])}, `)}
function test(f) { let v; try { v = f() } catch (e) { v = e.name } show(v) }
${lines.join('\n')}
`
}
