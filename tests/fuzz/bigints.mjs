// BigInt arithmetic of all sizes, conversions, and hot functions that see BigInts.
const near = ['0', '1', '3', '31', '32', '63', '64', '65', '127', '128', '192', '1000', '4096']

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
    () => `test(() => [a < b, a > b, a <= b, a == b, a === b]);`,
    () => `test(() => [a < ${number()}, a > ${number()}, a == ${number()}, ${number()} >= b]);`,
    () => `test(() => BigInt(${number()}));`,
    () => `test(() => a ${r.pick(['+', '*', '>>>', '-', '**'])} ${r.pick([number(), '-1n', '1n'])});`,
    () => `test(() => { big[0] = a; signed[0] = a; return [big[0], signed[0], new Uint32Array(big.buffer)] });`,
    () => `test(() => { let t = 0n; for (let i = 0n; i < 200n; i++) t = hot(t, i ${r.pick(['+', '*', '-'])} a % 1000n); return t });`,
    () => `test(() => { let t = 0; for (let i = 0; i < 200; i++) t = hot(t, i); return t });`,
    () => `test(() => hot(a, 1));`, () => `test(() => hot(a, b));`))
  return `let a = 1n, b = 2n;
const big = new BigUint64Array(1), signed = new BigInt64Array(1);
const hot = (x, y) => ((x + y) * y ${r.pick(['-', '&', '^', '|'])} x) ${r.pick(['% (y || y + (typeof y === "bigint" ? 1n : 1))', '- y', '>> y % (typeof y === "bigint" ? 9n : 9)'])};
function test(f) { let v; try { v = f() } catch (e) { v = e.name } show(v) }
${lines.join('\n')}
`
}
