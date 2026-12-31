// Warm up Math calls with numbers, then check edge cases and the order of conversions.
const exact = ['abs', 'ceil', 'clz32', 'floor', 'fround', 'imul', 'max', 'min', 'round', 'sign', 'sqrt', 'trunc']
if (Math.f16round) exact.push('f16round')
const approx = ['acos', 'acosh', 'asin', 'asinh', 'atan', 'atanh', 'atan2', 'cbrt', 'cos', 'cosh', 'exp', 'expm1',
  'hypot', 'log', 'log1p', 'log2', 'log10', 'pow', 'sin', 'sinh', 'tan', 'tanh']
const edges = ['0', '-0', '1', '-1', '0.5', '-0.5', '0.49999999999999994', '-0.5000000000000001',
  '5e-324', '-5e-324', '1e-45', '65504', '65520', '16777217', '2147483647', '-2147483648', '4294967295',
  '9007199254740991', 'Number.MAX_VALUE', 'NaN', 'Infinity', '-Infinity']

export default function (r) {
  const name = r.pick(r.chance(0.7) ? exact : approx)
  const arity = r.chance(0.2) ? r.int(6) : Math[name].length
  const args = r.times(arity, i => 'x' + i).join(', ')
  const number = () => r.chance(0.75) ? r.pick(edges) : (r.next() - 0.5) * 2 ** (r.int(100) - 50)
  const value = i => r.any(number, number,
    () => r.pick(['null', 'true', 'undefined', '"-0"', '"3.5"', '1n', 'Symbol()']),
    () => `{valueOf() { log += '${i}'; return ${number()} }}`,
    () => `{valueOf() { log += '${i}'; throw new RangeError() }}`)
  const calls = r.times(30, () => `test(${r.times(arity, r.chance(0.5) ? number : value).join(', ')});`)
  // Ignore low bits that vary between math libraries. Keep the sign of zero.
  const result = exact.includes(name) ? 'v' : 'v === 0 ? v : v.toPrecision(7)'
  return `let log = '', last;
function hot(${args}) { return Math.${name}(${args}) }
function report(v) { show(${result}, log) }
function test(${args}) {
  log = '';
  try { report(hot(${args})) } catch (e) { show(e.name, log) }
}
for (let i = 0; i < 300; i++) last = hot(${r.times(arity, () => r.pick(['i', '-i', 'i / 3', 'i - 150'])).join(', ')});
report(last);
${calls.join('\n')}
`
}
