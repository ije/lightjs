// Arithmetic on numbers and typed arrays in hot functions. Some later calls break
// what the optimizer has learned.
const arrays = ['Int8Array', 'Uint8Array', 'Uint8ClampedArray', 'Int16Array', 'Uint16Array', 'Int32Array',
  'Uint32Array', 'Float32Array', 'Float64Array']
const values = ['2000000000', '-2000000000', '2147483647', '-2147483648', '0', '1', '-1', '4294967295', '65537',
  '1000003', '0.5', '-0', '3', 'NaN', '1e10', 'Infinity']
const others = ['"5"', 'undefined', 'null', 'true', '{valueOf() { return 3.5 }}']
const constants = ['0', '1', '2', '3', '31', '-1', '255', '65535', '0x7fffffff', '0x80000000', '1000003', '0.5']

export default function (r) {
  let names = ['x', 'y', 'z'], assigned = [], loops = 0

  const constant = () => r.chance(0.8) ? r.pick(constants) : `((${r.pick(constants)} | 0) >>> 0)`
  const atom = () => r.chance(0.75) ? r.pick(names) : constant()
  const element = d => `${r.pick(['a', 'b'])}[(${number(d)}) & 7]`
  const relative = d => `${r.pick(['a', 'b'])}.at(${r.pick(['-1 - ', ''])}((${number(d)}) & 7))`
  function number(d) {
    if (d <= 0) return atom()
    const a = () => number(d - 1)
    return r.any(
      () => `(${a()} ${r.pick(['+', '-', '*'])} ${a()})`,
      () => `(${a()} ${r.pick(['+', '-', '*'])} ${a()})`,
      () => `(${a()} ${r.pick(['|', '&', '^', '>>', '<<', '>>>'])} ${a()})`,
      () => `(${a()} ${r.pick(['| 0', '>>> 0', '& 255', '>> 3', '<< 2', '>>> 1'])})`,
      () => `(${a()} ${r.pick(['/', '%'])} ${a()})`,
      () => `Math.${r.pick(['imul', 'max', 'min'])}(${a()}, ${a()})`,
      () => `Math.${r.pick(['abs', 'floor', 'sqrt', 'clz32', 'trunc', 'ceil', 'round', 'fround', 'sign'])}(${a()})`,
      () => `(${test(d - 1)} ? ${a()} : ${a()})`,
      () => `help(${a()}, ${a()})`,
      () => `(- ${a()})`,
      () => element(d - 1),
      () => r.chance(0.8) ? element(d - 1) : relative(d - 1))
  }
  function test(d) {
    return r.any(
      () => `${number(d)} ${r.pick(['<', '>', '<=', '>=', '===', '!=='])} ${number(d)}`,
      () => `(${number(d)} & 1) === 0`,
      () => `${r.pick(['isNaN', 'isFinite', 'Number.isInteger', 'Number.isNaN'])}(${number(d)})`,
      () => number(d))
  }
  function block(d) {
    const saved = [names.length, assigned.length]
    const lines = r.times(1 + r.int(3), () => statement(d)).join('\n')
    names.length = saved[0]
    assigned.length = saved[1]
    return `{\n${lines}\n}`
  }
  function statement(d) {
    return r.any(
      () => {
        const text = number(2), name = r.name('v')
        names.push(name)
        assigned.push(name)
        return `let ${name} = ${text};`
      },
      () => `${element(1)} = ${number(2)};`,
      () => assigned.length ? `${r.pick(assigned)} = ${number(r.int(3))}${r.pick(['', ' | 0', ' >>> 0'])};` : ';',
      () => assigned.length ? `${r.pick(assigned)} ${r.pick(['+=', '-=', '^=', '>>>='])} ${number(1)};` : ';',
      () => d ? `if (${test(1)}) ${block(d - 1)}` : ';',
      () => {
        if (!d || loops > 1) return ';'
        loops++
        const i = r.name('i')
        names.push(i)
        const text = `for (let ${i} = 0; ${i} < ${r.pick([2, 5, 9])}; ${i}++) ${block(d - 1)}`
        names.splice(names.indexOf(i), 1)
        return text
      })
  }

  names = ['p', 'q']
  const help = `function help(p, q) { return ${number(1).replaceAll('help(', 'Math.max(').replace(/\b[ab](?=\[|\.at)/g, '[p, q, 1, 2, 3, 4, 5, 6]')} }`
  names = ['x', 'y', 'z']
  const start = names.map(n => r.pick([`${n} |= 0;`, `${n} |= 0;`, `${n} >>>= 0;`, ''])).join(' ')
  const body = r.times(2 + r.int(4), () => statement(2)).join('\n')
  const result = r.any(() => names.slice(-4).join(' + '), () => number(2), () => `${number(1)} | 0`)
  const [first, second] = [r.pick(arrays), r.pick(arrays)]
  const three = list => r.times(3, () => r.pick(list)).join(', ')
  const odd = () => r.pick([`new ${r.pick(arrays)}(${r.pick([2, 16])}).fill(-3)`, 'Array(8).fill(0.5)', 'Array(3).fill(3e9)',
    '[]', '{0: 5, 1: 0.5}', 'Array(8).fill("7")', 'Array(8).fill(-0)'])
  // Compiled code goes on with another array of the same type.
  const small = ['0', '1', '2', '3', '7', '1.5', '-1', '-0']
  const fresh = (name, type) => `${name} = init(${r.pick([`new ${type}(8)`, `new ${type}(${r.pick([3, 16])})`, `new ${type}(20).subarray(3, 11)`,
    `new ${type}(new ArrayBuffer(64, {maxByteLength: 128}))`])});`
  const resize = name => `if (${name}.buffer.resizable) ${name}.buffer.resize(${r.pick([16, 128])});`
  const swap = () => `${r.pick([fresh('A', first), fresh('B', second), `${fresh('A', first)} ${fresh('B', second)}`, resize('A') + resize('B')])}
for (let k = 0; k < ${r.pick([5, 70])}; k++) last = go(A, B, ${three(small)});
show(last, A, B);`
  const phases = r.times(4, () => `A = new ${first}(8).map((_, i) => i * 1234567 - 5);
B = new ${second}(8).map((_, i) => i * 7 - 5);
for (let k = 0; k < ${r.pick([70, 300])}; k++) last = go(A, B, ${r.chance(0.5) ? three(values) : `k, ${r.pick(values)}, k * 100000003`});
show(last, A, B);
${r.times(r.int(3), swap).join('\n')}
show(go(${r.chance(0.5) ? 'A' : odd()}, ${r.chance(0.5) ? 'B' : odd()}, ${three(r.chance(0.7) ? values : [...values, ...others])}), A, B);`)
  const digits = () => r.int(r.pick([5, 18, 22, 101]))
  const decimal = () => r.any(
    () => `${1 + r.int(1000000)}5e${r.int(640) - 330}`, () => `${1 + r.int(9)}.${r.int(1000000)}e${r.int(60) - 30}`,
    () => `${r.int(100000)} / ${2 ** r.int(12)}`, () => `${1 + r.int(4095)} * ${2 ** r.int(40)} * 2 ** ${r.int(1500) - 1074}`)
  const texts = r.times(6, () => `show((${r.pick(['', '-'])}${decimal()}).${r.any(
    () => `toFixed(${digits()})`, () => `toPrecision(${digits() || 1})`, () => `toExponential(${digits()})`)});`)
  return `let A, B, last;
${help}
function hot(a, b, x, y, z) {
${start}
${body}
return ${result};
}
function init(v) { for (let i = 0; i < v.length; i++) v[i] = i * 7 - 5; return v }
function go(a, b, x, y, z) { try { return hot(a, b, x, y, z) } catch (e) { return e.name } }
${phases.join('\n')}
${texts.join('\n')}
`
}
