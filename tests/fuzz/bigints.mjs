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
    kernel, kernel, kernel, alive,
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
