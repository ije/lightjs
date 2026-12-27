// Dates, Temporal and the conversion between numbers and text.
export default function (r) {
  const pad = (n, k) => String(n).padStart(k, '0')
  const year = () => r.pick([1970, 2000, 1900, 2024, 1, 0, 1582, 9999, 2023, 1 + r.int(9998)])
  const date = () => `${pad(year(), 4)}-${pad(1 + r.int(r.chance(0.05) ? 14 : 12), 2)}-${pad(1 + r.int(r.chance(0.2) ? 31 : 28), 2)}`
  const time = () => `${pad(r.int(24), 2)}:${pad(r.int(60), 2)}:${pad(r.int(60), 2)}${r.pick(['', '.5', '.123', '.123456789', '.000000001'])}`
  const part = () => r.pick([0, 1, -1, 11, 12, 13, 31, 59, 60, 400, -400, 1e5, 1.9, 'NaN', 1e9])
  const units = ['year', 'month', 'week', 'day', 'hour', 'minute', 'second', 'millisecond', 'microsecond', 'nanosecond']
  const modes = ['ceil', 'floor', 'expand', 'trunc', 'halfCeil', 'halfFloor', 'halfExpand', 'halfTrunc', 'halfEven']
  const overflow = () => r.pick(['', ", {overflow: 'reject'}", ", {overflow: 'constrain'}"])
  const fields = list => `{${list.filter(() => r.chance(0.35)).map(u => `${u}s: ${r.pick([0, 1, 2, 5, 13, 40, 100, 1000])}`).join(', ') || 'hours: 1'}}`
  const duration = () => `Temporal.Duration.from(${fields(units)})${r.pick(['', '', '.negated()'])}`
  const options = list => {
    const i = r.int(list.length), j = r.int(i + 1)
    return `{largestUnit: '${list[j]}', smallestUnit: '${list[i]}', roundingMode: '${r.pick(modes)}', roundingIncrement: ${r.pick([1, 1, 1, 2, 5, 10])}}`
  }
  const zone = () => r.pick(['UTC', '+05:30', '-08:00', 'America/New_York', 'Europe/Berlin', 'Asia/Kolkata', 'Australia/Lord_Howe'])
  const plain = () => `Temporal.PlainDateTime.from('${date()}T${time()}')`, day = () => `Temporal.PlainDate.from('${date()}')`
  const zoned = () => `Temporal.ZonedDateTime.from('${pad(1975 + r.int(50), 4)}${date().slice(4)}T${time()}[${zone()}]')`
  const number = () => r.any(() => String(r.next() * 10 ** (r.int(40) - 20)), () => r.pick(['0.5', '1.5', '2.5', '1.005', '1e21', '123.456', '5e-324', '0.000001', '1e-7', '-1.45', '2 ** 53', '1 / 3', '25', '-0', 'NaN', '1.7976931348623157e308', '4.35', '1e20 + 5e4']),
    () => `${r.int(1e9)}${r.pick(['', '.5', '.25', 'e10', 'e-15', 'e200'])}`)
  const lines = r.times(35, () => r.any(
    () => `test(() => new Date(${r.times(2 + r.int(6), i => i ? part() : year()).join(', ')}).getTime());`,
    () => `test(() => { const d = new Date(Date.UTC(${year()}, ${r.int(12)}, ${r.int(30)}, ${r.int(24)})); return [d.setUTC${r.pick(['Month', 'Date', 'Hours', 'Minutes', 'FullYear', 'Seconds', 'Milliseconds'])}(${part()}), d.toISOString(), d.getUTCDay(), d.toUTCString()] });`,
    () => `test(() => Date.parse('${date()}${r.pick(['', `T${time()}Z`, `T${time()}+05:30`, 'T24:00Z', 'T12:60Z'])}'));`,
    () => `test(() => [(${number()}).toFixed(${r.int(30)}), (${number()}).toFixed(${r.int(4)})]);`,
    () => `test(() => [(${number()}).toPrecision(${1 + r.int(r.pick([5, 100]))}), (${number()}).toExponential(${r.pick(['', r.int(20)])})]);`,
    () => `test(() => { const x = ${number()}; return [x, String(x), Number(String(x)) === x, Math.fround(x)] });`,
    () => `test(() => Math.trunc(${number()}).toString(${2 + r.int(35)}));`,
    () => `test(() => [parseFloat('${number()}${r.pick(['', 'x', '.', 'e', 'e+'])}'), Number('${r.pick(['', ' ', '0x', '-'])}${number()}'), parseInt('${number()}', ${r.pick([0, 2, 10, 16, 36])})]);`,
    () => `test(() => ${r.pick([plain, day, zoned])()}.${r.pick(['add', 'subtract'])}(${duration()}${overflow()}));`,
    () => `test(() => ${plain()}.${r.pick(['until', 'since'])}(${plain()}, ${options(units)}));`,
    () => `test(() => ${day()}.${r.pick(['until', 'since'])}(${day()}, ${options(units.slice(0, 4))}));`,
    () => `test(() => ${zoned()}.${r.pick(['until', 'since'])}(${zoned().replace(/\[.*?\]/, '[UTC]')}.withTimeZone('UTC'), {largestUnit: '${r.pick(units.slice(4))}'}));`,
    () => `{ const z = '${zone()}'; test(() => ${zoned()}.withTimeZone(z).${r.pick(['until', 'since'])}(${zoned()}.withTimeZone(z), ${options(units)})); }`,
    () => `test(() => ${r.pick([plain, zoned])()}.round({smallestUnit: '${r.pick(units.slice(3))}', roundingMode: '${r.pick(modes)}', roundingIncrement: ${r.pick([1, 1, 2, 4, 5])}}));`,
    () => `test(() => ${duration()}.round({relativeTo: ${r.pick([day, plain, zoned])()}, ${options(units).slice(1)}));`,
    () => `test(() => ${duration()}.total({unit: '${r.pick(units)}', relativeTo: ${r.pick([day, zoned])()}}));`,
    () => `test(() => ${duration()}.${r.pick(['add', 'subtract'])}(${duration()}));`,
    () => `test(() => { const z = ${zoned()}; return [z.offset, z.hoursInDay, z.startOfDay(), z.epochNanoseconds, z.getTimeZoneTransition('${r.pick(['next', 'previous'])}')] });`,
    () => `test(() => { const d = ${day()}; return [d.dayOfWeek, d.weekOfYear, d.yearOfWeek, d.dayOfYear, d.daysInMonth, d.inLeapYear, d.toPlainMonthDay(), d.toPlainYearMonth()] });`,
    () => `test(() => ${plain()}.with({${r.pick(['month: 2', 'day: 31', 'year: 2023', 'hour: 25', 'month: 13, day: 1'])}}${overflow()}));`))
  return `const text = v => Array.isArray(v) ? v.map(text).join(' ') : typeof v === 'object' && v ? v.toString() : Object.is(v, -0) ? '-0' : String(v);
function test(f) { let v; try { v = text(f()) } catch (e) { v = e.name } show(v) }
${lines.join('\n')}
`
}
