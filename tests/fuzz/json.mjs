// JSON texts with small damages, revivers that change the holder, and odd values.
export default function (r) {
  const string = () => r.times(r.int(r.pick([4, 40])), () => r.pick(['a', 'b', 'é', '€', '😀', '\ud83d', '\n', '"', '\\', '\u2028', '\0', '\x7f', '__proto__'])).join('')
  const key = () => r.pick(['a', 'b', '__proto__', '0', '1', 'toJSON', '', 'é', '4294967295'])
  const space = () => r.pick(['', '', '', ' ', '\n\t', '\r'])
  const number = () => r.pick(['0', '-0', '1', '-1', '1.5', '1e3', '1E+2', '12345678901234567890', '0.1e-7', '1e400', '-1e-400', '2147483648', '5e-324', '1.7976931348623157e308', '0.30000000000000004'])
  function text(d) {
    const s = space()
    return s + r.any(number, number, () => r.pick(['true', 'false', 'null']),
      () => r.chance(0.5) ? JSON.stringify(string()) : `"\\u${r.pick(['0041', 'd83d', 'de00', '00e9', '2028'])}\\${r.pick(['n', '/', 'b', '"', '\\'])}"`,
      () => d ? `[${r.times(r.int(5), () => text(d - 1)).join()}]` : '[]',
      () => d ? `{${r.times(r.int(5), () => `${space()}${JSON.stringify(key())}${space()}:${text(d - 1)}`).join()}}` : '{}') + s
  }
  function damage(t) {
    if (r.chance(0.5)) return t
    const i = r.int(t.length + 1)
    return t.slice(0, i) + r.pick(['', ',', '"', '0', '.', 'e', '-', '\\', '\n', ' ', ']', '}', '\u00a0', '+', 'x', '\0']) + t.slice(i + r.int(2))
  }
  const value = d => r.any(
    () => number(), () => JSON.stringify(string()), () => r.pick(['undefined', 'null', 'NaN', '() => 1', 'S', 'new Date(0)', 'Object("s")', 'Object(1)', 'new Map([[1, 2]])', 'Object(false)', '1n', 'new Date(NaN)', 'new Uint8Array(2)', 'shared']),
    () => d ? `[${r.times(r.int(5), () => value(d - 1)).join(', ')}]` : '[]',
    () => d ? `{${r.times(r.int(5), () => `[${JSON.stringify(key())}]: ${value(d - 1)}`).join(', ')}}` : '{}',
    () => d ? `{toJSON(k) { return [k, ${value(d - 1)}] }}` : 'shared',
    () => d ? `{get a() { return ${value(d - 1)} }, [S]: 1, b: 2}` : 'shared')
  const replacer = () => r.pick(['undefined', 'null', "['a', 'b', 0, 'a', Object('1')]", '(k, v) => typeof v === "number" ? v + 1 : v', '(k, v) => k === "a" ? undefined : v', 'function (k, v) { return Array.isArray(this) ? [k].length : v }', '[]', '(k, v) => typeof v === "bigint" ? String(v) : v'])
  const indent = () => r.pick(['undefined', '0', '2', '20', '"--"', '"abcdefghijklmn"', 'Object(3)', '1.9', '"\\n"'])
  const reviver = () => r.pick(['(k, v) => v', '(k, v) => typeof v === "number" ? undefined : v', 'function (k, v) { if (k === "a") delete this.b; return v }',
    'function (k, v) { if (k === "0") this[1] = {a: [7]}; return v }', '(k, v, c) => c.source ?? v', 'function (k, v) { if (k === "0" && Array.isArray(this)) this.length = 1; return v }', '(k, v) => Array.isArray(v) ? v.length : v'])
  const lines = r.times(25, () => r.any(
    () => { const t = JSON.stringify(damage(text(3))); return `test(() => JSON.parse(${t}));` },
    () => { const t = JSON.stringify(damage(text(3))); return `test(() => JSON.parse(${t}));` },
    () => `test(() => JSON.parse(${JSON.stringify(text(3))}, ${reviver()}));`,
    () => `test(() => JSON.stringify(${value(3)}));`,
    () => `test(() => JSON.stringify(${value(3)}, ${replacer()}, ${indent()}));`,
    () => `test(() => { const v = JSON.parse(${JSON.stringify(text(3))}); return JSON.stringify(v) === JSON.stringify(JSON.parse(JSON.stringify(v, null, 1))) });`,
    () => `test(() => { const c = {a: [1]}; c${r.pick(['.a[1]', '.b', '.a.x'])} = c; return JSON.stringify(c) });`))
  return `const S = Symbol('s'), shared = {x: [1, {y: 2}]};
function test(f) { let v; try { v = f() } catch (e) { v = e.name } show(v) }
${lines.join('\n')}
`
}
