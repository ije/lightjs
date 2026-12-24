import assert from 'node:assert/strict'
import { exec, run } from './run.mjs'

const dates = String.raw`
// Local time against the host time zone data. Run once for each zone in the list below.
const strip = s => s.replace(/ \(.*/, '')
// The time zone data of hosts disagree about 31 March 1965 in Sao Paulo.
const paulo = Intl.DateTimeFormat().resolvedOptions().timeZone == 'America/Sao_Paulo'
let skip
const put = (d, s) => { if (!(skip ||= paulo && d >= Date.UTC(1965, 2, 31) && d < Date.UTC(1965, 3, 1, 4))) add(s) }
for (let i = 0; i < 6000; i++) {
  skip = false
  const t = rnd(4) ? (rnd(2 ** 31) - 2 ** 30) * 4000 + rnd(1000) : (rnd(2 ** 32) - 2 ** 31) * 2e6
  const d = new Date(t)
  // V8 drops the seconds of an offset and does not parse years outside 0 to 9999.
  const y = d.getFullYear(), parse = s => y >= 100 && y <= 9999 ? Date.parse(s) : 0
  put(d, [y, d.getMonth(), d.getDate(), d.getDay(), d.getHours(), d.getMinutes(), d.getSeconds(), Math.trunc(d.getTimezoneOffset()), strip(String(d)),
    d.toDateString(), strip(d.toTimeString()), attempt(() => d.toISOString()), d.toUTCString(), parse(strip(String(d))), parse(d.toUTCString())].join())
  const l = new Date(1880 + rnd(300), rnd(12), 1 + rnd(31), rnd(24), rnd(60), rnd(60), rnd(1000))
  put(l, l.getTime() + ' ' + Math.trunc(l.getTimezoneOffset()) + ' ' + l.getHours())
  d.setHours(rnd(48)), put(d, d.getTime()), d.setMonth(rnd(24) - 6, rnd(40)), put(d, d.getTime()), d.setDate(rnd(70) - 20), put(d, d.getTime())
  d.setFullYear(1900 + rnd(250)), put(d, d.getTime()), d.setMinutes(rnd(600) - 300, rnd(100)), put(d, d.getTime()), d.setMilliseconds(rnd(1e7)), put(d, d.getTime())
}
// Every hour around the clock changes of some years.
for (const year of [1918, 1945, 1970, 1987, 2007, 2011, 2024, 2026, 2038, 2100])
  for (let t = Date.UTC(year, 0, 1), end = Date.UTC(year + 1, 0, 1), last; t < end; t += 1800000) {
    const d = new Date(t), offset = d.getTimezoneOffset()
    if (offset === last) continue
    last = offset
    for (let h = -3; h <= 3; h++) {
      const e = new Date(t + h * 1800000), l = new Date(e.getFullYear(), e.getMonth(), e.getDate(), e.getHours() + h, e.getMinutes())
      add([strip(String(e)), l.getTime(), Math.trunc(l.getTimezoneOffset()), new Date(e.getFullYear(), e.getMonth(), e.getDate() + h).getTime()].join())
    }
  }
for (const a of [[2026], [99, 0], [100, 0], [0, 0, 1], [-1, 0], [2026, 11, 31, 23, 59, 59, 999], [2026, 0, 1, 0, 0, 0, 0.9], [275760, 8, 13], [275760, 8, 14], [2026, NaN],
  [1e81], ['2026'], [null], [undefined], [true], [8.64e15], [8.64e15 + 1], [-8.64e15], [2026, 1.9, 1.9], [1969, 11, 31, 23, 59, 59, 999.9], [-271821, 3, 20]])
  add(new Date(...a).getTime() + ' ' + Date.UTC(...a))
done()
`
export const zones = ['UTC', 'America/New_York', 'Europe/London', 'Europe/Dublin', 'Australia/Lord_Howe', 'Asia/Kathmandu', 'Pacific/Apia', 'America/Sao_Paulo',
  'Africa/Casablanca', 'Asia/Tehran', 'Pacific/Chatham', 'America/St_Johns', 'Asia/Kolkata', 'Antarctica/Troll', 'Pacific/Kiritimati']

const parse = String.raw`
// Formats outside the specification that real programs use.
for (const s of ['Dec 25, 1995', 'Mon, 25 Dec 1995 13:30:00 GMT', '1995-12-25T13:30', '1995-12-25', '12/25/1995', '25 December 1995 13:30 UTC', '1995-12-25 13:30',
  'Thu Jan 01 1970 00:00:00 GMT+0100 (CET)', 'December 17, 1995 03:24:00', '1995-12-17T03:24:00.123456Z', '1995-12-17T03:24:00+05:30', '2026-03-08T02:30',
  '2026-11-01T01:30', 'Sun Mar 29 2026 01:30:00', '1/2/3', '1/2/99', '2026-1-5', '2026-13-01', '2026-02-30', '2026-02-30T00:00Z', 'Feb 30 2026', 'T10:00',
  '10:00', 'Jan 1 2000 10:00 PM', 'Jan 1 2000 12:00 am', '1 Jan 2000 10:00:00 +0530', 'Jan 1 2000 EST', 'Jan 1 2000 PDT', 'Sat, 01 Jan 2000 00:00:00 -0000',
  '2000-01-01T24:00:00Z', '2000-01-01T24:00:01Z', '+002000-01-01T00:00:00Z', '-000001-01-01T00:00:00Z', '-000000-01-01T00:00:00Z', '2000', '2000-06', '20000101',
  '2000-01-01T00:00:00.5', '2000-01-01T00:00:60Z', 'Jan 32 2000', 'January', '', ' ', 'x', '0', '1e3', 'Tue Feb 01 2000', 'tuesday, february 1, 2000',
  '2000-01-01t00:00:00z', '2000-01-01 00:00:00Z', '2000-01-01T00:00:00 Z', '1 January 2000 (comment) 10:00', '2000/01/01 10:00:00.5', 'Jan 1, 275760', '275760-09-13T00:00:00.001Z',
  '-002026-07-13 07:16:04Z', '+002026-07-13 07:16:04Z', '-002026 07:16Z', '-002026-7-3 10:00 GMT', '-000005-07-13 1:00Z', '0005-07-13 10:00Z', '-0020261-01-01 1:1Z',
  '2026-07-13-1:00Z', '-002026-07-13 foo', '2026-071 1:00Z'])
  add(s + ' ' + Date.parse(s))
done()
`

export default { dates, parse }

export function checks() {
  const dates = `
  for (const locale of ['fr-FR', 'de-DE', 'ru', 'en-SG', 'es', 'zh-CN', 'ja-JP', 'hi-IN']) {
    for (const options of [
      { dateStyle: 'full' }, { dateStyle: 'long' }, { dateStyle: 'short' },
      { weekday: 'short' }, { month: 'long' }, { weekday: 'short', month: 'short', day: 'numeric' },
      { year: '2-digit', month: '2-digit' }, { weekday: 'short', month: '2-digit' }
    ]) {
      const f = new Intl.DateTimeFormat(locale, { timeZone: 'UTC', ...options })
      for (const t of [Date.UTC(2026, 0, 3), Date.UTC(2026, 11, 16)]) {
        print(f.format(t), JSON.stringify(f.formatToParts(t).map(p => [p.type, p.value])))
      }
    }
  }
`
  const expected = []
  Function('print', dates)((...args) => expected.push(args.join(' ')))
  assert.equal(run(dates), expected.join('\n'))

  // Date uses the zone's POSIX rule after the last transition. An empty TZ means UTC.
  for (const [TZ, expected] of [['America/Nuuk', '60 120 1'], ['', '0 0 0']]) {
    const source = 'print(new Date("2050-07-01T00:00Z").getTimezoneOffset(), new Date("2050-01-01T00:00Z").getTimezoneOffset(), new Date(2050, 6, 1).getUTCHours())'
    const output = exec(['-e', source], '', { env: { TZ } })
    assert.equal(output.trim(), expected, TZ)
  }

  // The day of the month is compared before it is clamped.
  assert.equal(run(String.raw`
  for (const calendar of ['iso8601', 'gregory']) {
    const at = s => Temporal.PlainDateTime.from(s).withCalendar(calendar)
    const until = (a, b, largestUnit, smallestUnit, roundingMode, roundingIncrement = 1) =>
      String(at(a).until(at(b), { largestUnit, smallestUnit, roundingMode, roundingIncrement }))
    print(until('2020-01-31', '2020-02-29', 'month'), until('2020-02-29', '2021-02-28', 'year'),
      until('2020-01-31T12:00', '2020-03-01T06:00', 'month'),
      until('2020-01-31', '2020-02-29T12:00', 'month', 'month'),
      until('2020-01-31', '2020-02-29T12:00', 'month', 'month', 'ceil'),
      until('2020-01-31', '2020-02-29T12:00', 'month', 'day', 'ceil'),
      until('2020-01-31', '2020-02-29T23:59', 'month', 'hour', 'ceil'),
      until('2020-02-29', '2021-02-28', 'year', 'month', 'trunc', 5),
      until('2020-02-29', '2021-02-28T12:00', 'year', 'month', 'ceil'))
  }
  print(String(Temporal.PlainDate.from('2020-02-29').since('2020-01-31', { largestUnit: 'month' })),
    String(Temporal.Duration.from({ days: 29 }).round({ largestUnit: 'month', relativeTo: '2020-01-31' })))
  const date = s => Temporal.PlainDate.from(s).withCalendar('ethiopic')
  print(String(date('1901-08-30').until(date('1901-09-10'), { largestUnit: 'month', smallestUnit: 'month' })),
    String(Temporal.PlainDateTime.from('2029-06-30T12:59:00.000000001[u-ca=gregory]').until(
      '2030-08-30T12:59[u-ca=gregory]', { largestUnit: 'year', smallestUnit: 'week' })))
`), 'P29D P11M30D P29DT18H P1M P2M P1M P1M P10M P1Y\n'.repeat(2) + 'P29D P29D\nP1M P1Y1M4W')

  // A host zone that has no ID falls back to its current offset.
  for (const [TZ, id] of [[':UTC', 'UTC'], [':America/New_York', 'America/New_York'],
    ['/usr/share/zoneinfo/Asia/Tokyo', 'Asia/Tokyo'], ['No/Such', 'UTC'], ['<+0530>-5:30', '+05:30']])
    assert.equal(exec(['-e', `
    print(Temporal.Now.timeZoneId(), new Intl.DateTimeFormat().resolvedOptions().timeZone,
      new Date(0).toLocaleString('en') === new Date(0).toLocaleString('en', { timeZone: '${id}' }))
  `], '', { env: { TZ } }), `${id} ${id} true\n`)

  // A date range shows the fields that differ.
  assert.equal(run(String.raw`
  const range = (o, a, b) => new Intl.DateTimeFormat('en', { timeZone: 'UTC', ...o }).formatRange(a, b)
  const day = 864e5
  print(range({ timeStyle: 'short' }, 0, 2 * day))
  print(range({ hour: 'numeric' }, 0, day))
  print(range({ month: 'numeric', day: 'numeric' }, 0, 365 * day))
  print(range({ day: 'numeric' }, 0, 31 * day))
  print(range({ weekday: 'long' }, 0, 7 * day), range({ month: 'long' }, 0, day))
  const month = (calendar, d) => new Intl.DateTimeFormat('en', { calendar, timeZone: 'UTC', month: 'long' }).format(new Date(d))
  print(month('chinese', '2020-06-04'), month('coptic', '2024-03-01'), month('persian', '2024-09-08'))
`), `1/1/1970, 12:00 AM – 1/3/1970, 12:00 AM
1/1/1970, 12 AM – 1/2/1970, 12 AM
1/1/1970 – 1/1/1971
1/1 – 2/1
Thursday – Thursday January
Fourth Monthbis Amshir Shahrivar`)

  // A year of another calendar shows its era.
  assert.equal(run(String.raw`
  const date = (l, t, o) => new Intl.DateTimeFormat(l, { timeZone: 'UTC', ...o }).format(t)
  for (const c of ['islamic-civil', 'persian', 'japanese', 'hebrew', 'ethioaa', 'indian', 'roc'])
    print(c, [-8e13, 0].map(t => [{}, { dateStyle: 'short' }, { dateStyle: 'long' }, { month: 'long', day: 'numeric' }].map(o => date('en-u-ca-' + c, t, o)).join(' | ')).join(' | '))
`), `islamic-civil 11/27/1225 BH | 11/27/1225 BH | Dhuʻl-Qiʻdah 27, 1225 BH | Dhuʻl-Qiʻdah 27 | 10/22/1389 AH | 10/22/1389 AH | Shawwal 22, 1389 AH | Shawwal 22
persian 9/5/-1187 AP | 9/5/-1187 AP | Azar 5, -1187 AP | Azar 5 | 10/11/1348 AP | 10/11/1348 AP | Dey 11, 1348 AP | Dey 11
japanese 11/26/567 BC | 11/26/567 BC | November 26, 567 BC | November 26 | 1/1/45 Shōwa | 1/1/45 Shōwa | January 1, 45 Shōwa | January 1
hebrew 28 Kislev 3195 | 28 Kislev 3195 | 28 Kislev 3195 | 28 Kislev | 23 Tevet 5730 | 23 Tevet 5730 | 23 Tevet 5730 | 23 Tevet
ethioaa 4/6/4927 AA | 4/6/4927 AA | Tahsas 6, 4927 AA | Tahsas 6 | 4/23/7462 AA | 4/23/7462 AA | Tahsas 23, 7462 AA | Tahsas 23
indian 9/5/-644 Śaka | 9/5/-644 Śaka | Agrahayana 5, -644 Śaka | Agrahayana 5 | 10/11/1891 Śaka | 10/11/1891 Śaka | Pausa 11, 1891 Śaka | Pausa 11
roc 11/26/2478 Before R.O.C. | 11/26/2478 Before R.O.C. | November 26, 2478 Before R.O.C. | November 26 | 1/1/59 Minguo | 1/1/59 Minguo | January 1, 59 Minguo | January 1`)

  // The locale joins date and time. Minutes have two digits next to other fields.
  assert.equal(run(String.raw`
  const both = (l, o, t = 5e7) => new Intl.DateTimeFormat(l, { timeZone: 'UTC', ...o }).format(t)
  for (const l of ['en', 'de', 'fr', 'ja', 'cs', 'fi', 'pt', 'uk'])
    print(l, [{ dateStyle: 'long', timeStyle: 'short' }, { dateStyle: 'medium', timeStyle: 'medium' }, { month: 'long', day: 'numeric', hour: 'numeric', minute: 'numeric' }].map(o => both(l, o)).join(' | '), '|', both(l, { timeStyle: 'short' }, 0))
  for (const o of [{ minute: 'numeric' }, { second: 'numeric' }, { minute: 'numeric', second: 'numeric' }, { hour: 'numeric', minute: 'numeric' }]) {
    const { minute, second } = new Intl.DateTimeFormat('en', o).resolvedOptions()
    print(both('en', o, 65e3), minute, second)
  }
`), `en January 1, 1970 at 1:53 PM | Jan 1, 1970, 1:53:20 PM | January 1 at 1:53 PM | 12:00 AM
de 1. Januar 1970 um 13:53 | 01.01.1970, 13:53:20 | 1. Januar um 13:53 | 00:00
fr 1 janvier 1970 à 13:53 | 1 janv. 1970, 13:53:20 | 1 janvier à 13:53 | 00:00
ja 1970年1月1日 13:53 | 1970/01/01 13:53:20 | 1月1日 13:53 | 0:00
cs 1. ledna 1970 v 13:53 | 1. 1. 1970 13:53:20 | 1. ledna v 13:53 | 0:00
fi 1. tammikuuta 1970 klo 13.53 | 1.1.1970 klo 13.53.20 | 1. tammikuuta klo 13.53 | 0.00
pt 1 de janeiro de 1970 às 13:53 | 1 de jan. de 1970, 13:53:20 | 1 de janeiro às 13:53 | 00:00
uk 1 січня 1970 р. о 13:53 | 1 січ. 1970 р., 13:53:20 | 1 січня о 13:53 | 00:00
1 numeric undefined
5 undefined numeric
01:05 2-digit 2-digit
12:01 AM 2-digit undefined`)
}
