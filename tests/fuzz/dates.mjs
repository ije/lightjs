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
  // V8 rounds up too often below a week, month or year. Only truncate there.
  const options = list => {
    const i = r.int(list.length), j = r.int(i + 1), mode = j < 3 && j < i ? 'trunc' : r.pick(modes)
    return `{largestUnit: '${list[j]}', smallestUnit: '${list[i]}', roundingMode: '${mode}', roundingIncrement: ${r.pick([1, 1, 1, 2, 5, 10])}}`
  }
  const zone = () => r.pick(['UTC', '+05:30', '-08:00', 'America/New_York', 'Europe/Berlin', 'Asia/Kolkata', 'Australia/Lord_Howe'])
  const plain = () => `Temporal.PlainDateTime.from('${date()}T${time()}')`, day = () => `Temporal.PlainDate.from('${date()}')`
  const zoned = () => `Temporal.ZonedDateTime.from('${pad(1975 + r.int(50), 4)}${date().slice(4)}T${time()}[${zone()}]')`
  const number = () => r.any(() => String(r.next() * 10 ** (r.int(40) - 20)), () => r.pick(['0.5', '1.5', '2.5', '1.005', '1e21', '123.456', '5e-324', '0.000001', '1e-7', '-1.45', '2 ** 53', '1 / 3', '25', '-0', 'NaN', '1.7976931348623157e308', '4.35', '1e20 + 5e4']),
    () => `${r.int(1e9)}${r.pick(['', '.5', '.25', 'e10', 'e-15', 'e200'])}`)
  const space = () => r.pick(['\\u00a0', '\\u2003', '\\u202f', '\\u3000', '\\t', ' '])
  const name = () => r.pick(['Jan', 'march', 'December', 'Sep'])
  const instant = () => `new Date(Date.UTC(${1975 + r.int(100)}, ${r.int(12)}, ${1 + r.int(28)}, ${r.int(24)}, ${r.int(60)}))`
  // Names of zones change with the rules, and generic ones up to 184 days before or after a change.
  // Zones with changed names, and the days of the changes or the first or last summer time.
  const [place, changes] = r.pick([
    ['Australia/Lord_Howe', ['1981-02-28', '1981-10-24', '1985-10-26']], ['Africa/Cairo', ['2010-09-30', '2014-05-15', '2014-09-25', '2023-04-27']],
    ['America/Dawson', ['1973-10-28', '1980-04-27', '2020-03-08', '2020-11-01']], ['Asia/Almaty', ['1991-03-30', '2004-10-30', '2024-02-29']],
    ['Europe/Volgograd', ['1992-03-28', '2010-03-27', '2018-10-27', '2020-12-26']], ['Africa/Casablanca', ['1984-03-16', '1985-12-31', '2008-06-01', '2018-10-28']],
    ['America/Sao_Paulo', ['1985-11-02', '2018-02-18', '2019-02-17']], ['Asia/Manila', ['1978-03-21', '1978-09-20']], ['America/Cancun', ['1981-12-23', '1997-10-26', '2015-02-01']],
    ['Africa/Windhoek', ['1990-03-20', '1994-03-20', '2017-10-24']], ['America/Edmonton', ['1974-01-06', '1975-02-23', '1987-04-05']], ['Asia/Amman', ['1973-06-05', '2022-02-24', '2022-10-28']],
    ['Europe/Istanbul', ['1978-06-28', '1985-04-20', '2016-09-06']], ['Pacific/Apia', ['2010-09-26', '2011-12-30', '2021-04-04']], ['Europe/London', ['1971-10-31', '1972-03-19']]])
  const near = () => `new Date(${Date.parse(r.pick(changes)) + r.pick([0, 0, 183, -183, 184, -184, 185, -185, 365]) * 864e5 + r.int(96) * 9e5 - 432e5})`
  const calendar = () => r.pick(['gregory', 'iso8601', 'islamic-civil', 'islamic-umalqura', 'hebrew', 'persian', 'buddhist', 'coptic'])
  const lines = r.times(35, () => r.any(
    () => `test(() => Temporal.ZonedDateTime.from('${date()}T${time()}Z[${zone()}]', {offset: '${r.pick(['ignore', 'use', 'prefer', 'reject'])}'}));`,
    () => `test(() => [Date.parse('${1 + r.int(28)}${space()}${name()}${space()}${1950 + r.int(99)}${space()}${pad(r.int(24), 2)}:${pad(r.int(60), 2)}'), Date.parse('${r.pick(['-000000', '-000001', '+000000'])}-01-01T00:00:00Z')]);`,
    () => `test(() => [${day()}.withCalendar('${date()}T${time()}[Bogus/Zone][u-ca=iso8601]'), ${plain()}.toZonedDateTime('${date()}T${time()}[${zone()}][u-ca=bogus]')]);`,
    () => `test(() => { const d = ${instant()}, list = []; for (let i = 0; i < 6; i++) { list.push(d.getFullYear(), d.getMonth(), d.getDate(), d.getDay(), d.getHours(), d.getMinutes(), d.getTimezoneOffset()); d.setTime(d.getTime() + ${r.pick([1, 36e5, 864e5, 26e8, -1e10])}) } return list });`,
    () => {
      // Warm the getters, then pass other dates and receivers.
      const get = () => `d.${r.pick(['get', 'getUTC'])}${r.pick(['FullYear', 'Month', 'Date', 'Hours', 'Minutes', 'Seconds', 'Milliseconds', 'Day'])}()`
      const other = r.pick(['new Date(NaN)', '{}', 'Object.create(d)', 'null', '5', 'new (class extends Date {})(5)', '{getTime: () => 7, getDay: () => 8}', 'new Date(-8.64e15)'])
      return `test(() => { const d = ${instant()}, get = (d, n) => { let s = 0; for (let i = 0; i < n; i++) { s = s * 3 % 1e9 + ${r.times(1 + r.int(3), get).join(' + ')} + ${r.pick(['d.getTime()', '+d.valueOf()', 'Math.trunc(d.getTimezoneOffset())'])}; d.setTime(d.getTime() + ${r.pick([0, 1, 36e5, 864e5, 26e8, -1e10, 0.5, 'i'])}) } return s };
  const list = []; for (let i = 0; i < 30; i++) list.push(get(d, 40)); list.push(get(d, 2000)); d.setTime(${r.pick(['NaN', '1e30', "'9'", '-0.5', '8.64e15', 'undefined'])}); list.push(d.getTime(), get(d, 9)); try { list.push(get(${other}, 3)) } catch (e) { list.push(e.name) } return [list, get(${instant()}, 50)] });`
    },
    () => `test(() => ${instant()}.toLocaleTimeString('en-US', {timeZone: '${zone()}', timeZoneName: 'short'}));`,
    () => `{ const f = new Intl.DateTimeFormat('${r.pick(['en', 'en-GB', 'de', 'fr', 'ja', 'ru', 'ar', 'pt-BR', 'zh-TW'])}', {timeZone: '${zone()}', hour: 'numeric', timeZoneName: '${r.pick(['short', 'long', 'shortGeneric', 'longGeneric', 'shortOffset', 'longOffset'])}'}); test(() => [f.format(${instant()}), f.format(${instant()}), f.formatToParts(${instant()})]); }`,
    () => `{ const f = new Intl.DateTimeFormat('${r.pick(['en', 'en-GB', 'en-CA', 'de', 'es-MX', 'pt-BR', 'pl', 'lv', 'el'])}', {timeZone: '${place}', hour: 'numeric', timeZoneName: '${r.pick(['short', 'long', 'shortGeneric', 'longGeneric', 'longGeneric'])}'}); ${r.times(4, () => `test(() => f.format(${near()}));`).join(' ')} }`,
    () => `{ const f = new Intl.DateTimeFormat('${r.pick(['en', 'en-GB', 'de', 'fr', 'ja', 'ko', 'es', 'pt-BR', 'vi', 'tr'])}', {timeZone: 'UTC', hour: 'numeric'${r.pick(['', ", minute: '2-digit'"])}${r.pick(['', ", weekday: 'short'", ", day: 'numeric'"])}${r.pick(['', ', hour12: true', ', hour12: false'])}}); test(() => f.formatRangeToParts(new Date(${r.int(43200)}e3), new Date(${43200 + r.int(43200)}e3))); }`,
    () => { const [locale, words] = r.pick([['ja', '亜一乙丁丂東京大阪字漢'], ['zh-TW', '亜一乙丁丂東京大阪字漢'], ['zh-u-co-stroke', '一丨乙安北广上']]); return `test(() => ${JSON.stringify(r.times(6, () => r.pick([...words]) + r.pick([...words])))}.sort(new Intl.Collator('${locale}').compare));` },
    () => `{ const f = new Intl.DateTimeFormat('en', {timeZone: 'UTC', hour: 'numeric', minute: 'numeric'}); test(() => f.formatRange(new Date(${r.int(43200)}e3), new Date(${43200 + r.int(43200)}e3))); }`,
    () => `test(() => ${instant()}.toLocaleDateString('en', {timeZone: 'UTC', calendar: '${calendar()}', dateStyle: '${r.pick(['full', 'long', 'medium', 'short'])}'}));`,
    () => `test(() => (${r.pick([1, 5, 1234.5])}).toLocaleString('en', {style: 'unit', unit: '${r.pick(['byte', 'meter', 'liter', 'gram', 'mile'])}-per-${r.pick(['second', 'day', 'acre', 'gallon', 'foot'])}', unitDisplay: '${r.pick(['short', 'long', 'narrow'])}'}));`,
    () => `test(() => (${r.pick([1, 5, 1234.5])}).toLocaleString('en', {style: 'currency', currency: '${r.pick(['PLN', 'CZK', 'CHF', 'EUR', 'INR'])}', currencyDisplay: '${r.pick(['symbol', 'narrowSymbol', 'code', 'name'])}'}));`,
    () => `test(() => ${instant()}.toLocaleTimeString('${r.pick(['ko', 'zh-TW', 'de', 'hi'])}', {timeZone: 'UTC', hour12: ${r.chance(0.5)}}));`,
    () => `test(() => ${instant()}.toLocaleDateString('${r.pick(['de', 'fr', 'ko', 'ja', 'fa', 'th'])}', {timeZone: 'UTC', calendar: '${r.pick(['gregory', 'buddhist', 'persian'])}', ${r.pick(["era: 'long'", "month: 'long', day: 'numeric'", "dateStyle: 'long'"])}}));`,
    () => `test(() => new Date(Date.UTC(2026, 1, 3, ${r.int(24)}, ${r.int(60)})).toLocaleTimeString('en', {timeZone: 'UTC', ${r.pick(["hour: 'numeric', ", ''])}dayPeriod: '${r.pick(['long', 'short'])}'}));`,
    () => `test(() => (${r.pick([0, 1, 999, 1000, 1234, -12345, 999999, 1e6, 2e6, 1234567, 5e9, 1.2e12])}).toLocaleString('${r.pick(['en', 'de', 'fr', 'es', 'ja', 'ru', 'pl', 'nl'])}', {notation: 'compact', compactDisplay: '${r.pick(['short', 'long'])}'${r.pick(['', ", style: 'currency', currency: 'EUR'"])}}));`,
    () => `test(() => (${r.pick([1, 5, -1234.5])}).toLocaleString('${r.pick(['fr-CA', 'de-CH', 'es-MX', 'en-AU', 'ja', 'ko'])}', {style: 'currency', currency: '${r.pick(['USD', 'EUR', 'JPY', 'CAD'])}'}));`,
    () => `test(() => (${r.pick([1, 5, 1234.5])}).toLocaleString('it', {style: 'unit', unit: '${r.pick(['day', 'meter', 'year', 'mile', 'kilogram'])}', unitDisplay: '${r.pick(['short', 'long'])}'}));`,
    () => { const [locale, words] = r.pick([['th', ['กา', 'ไก่', 'ขา', 'เก', 'กะ', 'แกะ', 'a']], ['ja', ['かあ', 'カア', 'きや', 'が', 'か', 'カー', 'あ']], ['zh', ['北京', '广州', '上海', '深圳', '安', 'a']], ['ru', ['б', 'a', 'Ж', 'ж', 'z', '1', 'й']]]); return `test(() => ${JSON.stringify(r.times(5, () => r.pick(words)))}.sort(new Intl.Collator('${locale}').compare));` },
    () => `test(() => ${zoned()}.withTimeZone('2020-01-01T00:00Z[u-ca=${'abcd-'.repeat(r.int(30))}abcd]'));`,
    () => `test(() => new Intl.PluralRules('en', {type: '${r.pick(['cardinal', 'ordinal'])}'}).selectRange(${r.int(5)}, ${5 + r.int(30)}));`,
    () => `test(() => ['\\u0439', '\\u0438', '\\u0438\\u0432\\u0430', '1', '\\ud83d\\ude00', '$', 'b', '\\u2192'].sort(new Intl.Collator('${r.pick(['en', 'de'])}').compare));`,
    () => `test(() => Intl.getCanonicalLocales('${r.pick(['en', 'und', 'sr'])}-${r.pick(['Qaai', 'qaai', 'Latn'])}'));`,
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
