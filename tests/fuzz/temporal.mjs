import assert from 'node:assert/strict'
import { run } from './run.mjs'

const temporal = String.raw`
// Random Temporal arithmetic, differences, rounding, time zones and calendars.
const zonesT = ['UTC', 'America/New_York', 'Europe/London', 'Australia/Lord_Howe', 'Asia/Kathmandu', 'Pacific/Apia', 'America/Santiago', '+05:30', '-00:44', 'Asia/Tokyo', 'Africa/Casablanca']
const units = ['years', 'months', 'weeks', 'days', 'hours', 'minutes', 'seconds', 'milliseconds', 'microseconds', 'nanoseconds']
const modes = ['ceil', 'floor', 'expand', 'trunc', 'halfCeil', 'halfFloor', 'halfExpand', 'halfTrunc', 'halfEven']
const cals = ['gregory', 'hebrew', 'islamic-umalqura', 'chinese', 'japanese', 'persian', 'indian', 'buddhist', 'coptic', 'ethiopic', 'roc', 'dangi', 'islamic-civil', 'islamic-tbla', 'ethioaa']
let ins = []
const rec = v => (ins.push(typeof v == 'object' ? JSON.stringify(v) : String(v)), v)
const unit = (from = 0, to = 10) => units[from + rnd(to - from)].slice(0, -1)
// The lunisolar calendars agree only for ISO years -5988 to 3998, so calendar dates take short durations.
const dur = short => { const d = {}, sign = rnd(2) ? 1 : -1; for (let n = 1 + rnd(3); n--;) d[pick(units)] = sign * rnd(pick([3, 30, 400, short ? 1000 : 100000])); return rec(d) }
const pd = () => rec(Temporal.PlainDate.from({ year: rnd(8) ? 1900 + rnd(200) : rnd(9000) - 2000, month: 1 + rnd(12), day: 1 + rnd(31) }))
const pt = () => rec(new Temporal.PlainTime(rnd(24), rnd(60), rnd(60), rnd(1000), rnd(1000), rnd(1000)))
const pdt = () => pd().toPlainDateTime(rnd(3) ? pt() : undefined)
const zdt = () => pdt().toZonedDateTime(rec(pick(zonesT)), { disambiguation: rec(pick(['compatible', 'earlier', 'later', 'reject'])) })
const diff = (lo, hi) => rec({ largestUnit: rnd(3) ? unit(lo, hi) : 'auto', smallestUnit: unit(lo, hi), roundingMode: pick(modes), roundingIncrement: pick([1, 1, 1, 2, 5, 10, 15, 30]) })
const round = (lo, hi) => rec({ smallestUnit: unit(lo, hi), roundingMode: pick(modes), roundingIncrement: pick([1, 1, 2, 5, 10, 15, 30]) })
const cd = () => rec(Temporal.PlainDate.from({ year: 1900 + rnd(200), month: 1 + rnd(12), day: 1 + rnd(28) }).withCalendar(pick(cals)))
const ops = [
  () => pd().add(dur(), { overflow: rec(pick(['constrain', 'reject'])) }),
  () => pd().subtract(dur()),
  () => pd().until(pd(), diff(0, 4)),
  () => pd().since(pd(), diff(0, 4)),
  () => pdt().until(pdt(), diff(0, 10)),
  () => pdt().since(pdt(), diff(0, 10)),
  () => pt().until(pt(), diff(4, 10)),
  () => pt().add(dur()),
  () => pt().round(round(4, 10)),
  () => pdt().add(dur()),
  () => pdt().round(round(3, 10)),
  () => zdt().add(dur()),
  () => zdt().until(zdt(), diff(0, 10)),
  () => zdt().since(zdt(), diff(4, 10)),
  () => zdt().round(round(3, 10)),
  () => zdt().startOfDay(),
  () => { const z = zdt(); return [z.hoursInDay, z.offset, z.epochMilliseconds, z.toInstant()] },
  () => zdt().withTimeZone(rec(pick(zonesT))),
  () => zdt().getTimeZoneTransition(rec(pick(['next', 'previous']))),
  () => zdt().with(rec({ hour: rnd(24), day: 1 + rnd(28) }), rec({ offset: pick(['use', 'ignore', 'prefer', 'reject']), disambiguation: pick(['compatible', 'earlier', 'later', 'reject']) })),
  () => Temporal.Duration.from(dur()).round({ largestUnit: rec(unit()), smallestUnit: rec(unit()), relativeTo: rnd(2) ? pd() : zdt(), roundingMode: rec(pick(modes)) }),
  () => Temporal.Duration.from(dur()).total({ unit: rec(unit()), relativeTo: rnd(3) ? pd() : zdt() }),
  () => Temporal.Duration.from(dur()).add(dur()),
  () => Temporal.Duration.compare(dur(), dur(), { relativeTo: pd() }),
  () => Temporal.Duration.from(dur()).toString(rec({ fractionalSecondDigits: rnd(10), roundingMode: pick(modes) })),
  () => Temporal.Duration.from(dur()).round(rec({ largestUnit: unit(3, 10), smallestUnit: unit(3, 10), roundingIncrement: pick([1, 2, 5, 15]) })),
  () => pd().toPlainYearMonth().add(dur()),
  () => pd().toPlainYearMonth().until(pd().toPlainYearMonth(), rec({ largestUnit: unit(0, 2), roundingIncrement: pick([1, 2, 5]), roundingMode: pick(modes) })),
  () => pd().toPlainMonthDay().toPlainDate({ year: rec(1900 + rnd(200)) }),
  () => { const d = pd(); return [d.dayOfWeek, d.dayOfYear, d.weekOfYear, d.yearOfWeek, d.daysInMonth, d.daysInYear, d.inLeapYear] },
  () => { const i = Temporal.Instant.fromEpochNanoseconds(rec(BigInt(rnd(2 ** 32)) * BigInt(rnd(2 ** 31)) - 4n * 10n ** 18n)); return [i.round(round(4, 10)), i.toZonedDateTimeISO(rec(pick(zonesT)))] },
  () => { const s = pdt().toString() + rec(pick(['', 'Z', '[UTC]', '[u-ca=iso8601]', '+01:00', '[America/New_York]', '-03:30[America/St_Johns]', '+01:00[Europe/London]', '[!u-ca=hebrew]', 'junk']))
    return [Temporal.PlainDate, Temporal.PlainDateTime, Temporal.PlainTime, Temporal.ZonedDateTime, Temporal.Instant, Temporal.PlainYearMonth, Temporal.PlainMonthDay].map(C => attempt(() => C.from(s).toString())) },
  () => { const d = cd(); return [d.era, d.eraYear, d.year, d.month, d.monthCode, d.day, d.daysInMonth, d.daysInYear, d.monthsInYear, d.inLeapYear] },
  () => cd().add(dur(1), { overflow: rec(pick(['constrain', 'reject'])) }),
  () => { const d = cd(); return d.until(pd().withCalendar(d.calendarId), diff(0, 4)) },
  () => { const d = cd(); return Temporal.PlainDate.from(rec({ calendar: d.calendarId, year: d.year, monthCode: pick(['M01', 'M05L', 'M06', 'M12', 'M13', 'M02L']), day: 1 + rnd(30) }), { overflow: rec(pick(['constrain', 'reject'])) }) },
  () => { const d = cd(); return [d.toPlainYearMonth(), d.toPlainMonthDay(), d.with({ month: 1 + rnd(13) }), d.withCalendar('iso8601')] }
]
for (let i = 0; i < 60000; i++) {
  ins = []
  const f = rnd(ops.length), r = view(attempt(ops[f]))
  add(f + ' ' + ins.join(' ') + ' => ' + r)
}
// Rounding and totals relative to zoned and plain dates in every calendar.
const relative = [
  () => { const z = cd().toZonedDateTime({ timeZone: rec(pick(zonesT)), plainTime: pt() }), d = Temporal.Duration.from(dur(1)); return [z.until(z.add(d), diff(0, 10)), z.since(z.add(d), diff(0, 4))] },
  () => { const d = cd(), r = rnd(2) ? d : d.toZonedDateTime(rec(pick(zonesT))); return Temporal.Duration.from(dur(1)).total({ unit: rec(unit(0, 4)), relativeTo: r }) },
  () => { const d = cd(), r = rnd(2) ? d : d.toZonedDateTime(rec(pick(zonesT))); return Temporal.Duration.from(dur(1)).round({ largestUnit: rec(unit(0, 3)), smallestUnit: rec(unit(1, 10)), roundingMode: rec(pick(modes)), relativeTo: r }) }
]
for (let i = 0; i < 30000; i++) {
  ins = []
  const f = rnd(relative.length), r = view(attempt(relative[f]))
  add('relative ' + f + ' ' + ins.join(' ') + ' => ' + r)
}
done()
`

export default { temporal }

export function checks() {
  // Temporal: sub-minute offsets, options and annotations.
  assert.equal(run(String.raw`
  const attempt = f => { try { return String(f()) } catch (e) { return e.name } }
  const { ZonedDateTime, PlainDate, Duration, Instant } = Temporal
  const overlap = '1917-09-17T01:00:00-03:31[America/St_Johns]'
  print(attempt(() => ZonedDateTime.from(overlap)))
  print(ZonedDateTime.from('1874-12-20T00:00:00-08:58[America/Juneau]').toString({ smallestUnit: 'minute' }))
  print(Duration.compare({ days: -250725393 }, { minutes: 1 }, { relativeTo: '-158169-04-25' }))
  print(attempt(() => PlainDate.from('2020-01-01').until('2020-01-02', { largestUnit: 'autos' })))
  print(attempt(() => PlainDate.from('2020-01-01[foo=]')))
  print(attempt(() => Instant.fromEpochMilliseconds(0).toZonedDateTimeISO('2020-01[UTC]').timeZoneId))
  print(attempt(() => new Temporal.PlainYearMonth(2020, 1).toLocaleString('en', { timeStyle: 'short' })))
`), `1917-09-17T01:00:00-03:31[America/St_Johns]
1874-12-19T23:59-08:58[America/Juneau]
-1
RangeError
RangeError
UTC
TypeError`)

  // Temporal counts from the local start time in an overlap and checks the
  // limits of the dates that rounding compares.
  assert.equal(run(`
  const t = f => { try { print(String(f())) } catch (e) { print(e.name) } }
  const from = Temporal.ZonedDateTime.from('1980-09-28T02:21:00+01:00[Europe/Amsterdam]')
  const to = Temporal.ZonedDateTime.from('1980-09-27T05:21:00+02:00[Europe/Amsterdam]')
  t(() => from.until(to, { largestUnit: 'day' }))
  t(() => from.until(to))
  t(() => from.until(from.subtract({ hours: 1 }), { largestUnit: 'day' }))
  const late = Temporal.PlainDate.from('+275760-02-28')
  t(() => late.until('+275760-04-05', { largestUnit: 'week', smallestUnit: 'week', roundingIncrement: 100 }))
  t(() => late.until('+275760-09-13', { largestUnit: 'year', smallestUnit: 'month', roundingMode: 'ceil' }))
  t(() => late.until('+275760-09-13', { largestUnit: 'month' }))
  t(() => Temporal.PlainDate.from('+275760-09-13').until('+275760-09-13', { smallestUnit: 'week' }))
  t(() => Temporal.Duration.from({ months: -11 }).total({ unit: 'year', relativeTo: '-271820-04-19' }))
  t(() => Temporal.Duration.from({ days: 40 }).total({ unit: 'week', relativeTo: '+275760-08-03' }))
`), `-PT21H
-PT22H
-PT1H
RangeError
RangeError
P6M16D
PT0S
-0.9180327868852459
RangeError`)

  // Calendar years and zoned days vary in length. Differences, rounding and
  // totals use the same split in every calendar.
  assert.equal(run(`
  const t = f => { try { print(String(f())) } catch (e) { print(e.name) } }
  const date = (s, c) => Temporal.PlainDate.from(s).withCalendar(c), zoned = (s, c) => Temporal.ZonedDateTime.from(s).withCalendar(c)
  const total = (d, unit, relativeTo) => t(() => Temporal.Duration.from(d).total({ unit, relativeTo }))
  total('P4Y6M', 'month', date('2000-08-06', 'coptic'))
  total('P3Y17W', 'year', date('2016-08-07', 'ethioaa'))
  total('P2Y20M31D', 'month', zoned('2012-01-01T20:25-05:00[America/Toronto]', 'ethiopic'))
  total('-P726DT6H', 'year', zoned('1980-08-12T00:00[UTC]', 'hebrew'))
  total('-P1D', 'year', date('1983-02-11', 'dangi'))
  total('PT0S', 'year', '+275760-09-01')
  const from = '2017-02-25T00:00-05:00[America/New_York]', to = '2018-11-04T02:30-05:00[America/New_York]'
  for (const c of ['iso8601', 'persian', 'hebrew', 'chinese']) for (const largestUnit of ['year', 'month'])
    t(() => zoned(from, c).until(zoned(to, c), { largestUnit }))
  t(() => zoned('2024-01-10T02:30[America/New_York]', 'gregory').until(zoned('2024-03-10T23:59[America/New_York]', 'gregory'), { largestUnit: 'month', smallestUnit: 'hour', roundingMode: 'ceil' }))
  t(() => Temporal.Duration.from({ hours: 1308, weeks: 18 }).round({ largestUnit: 'year', relativeTo: zoned('2082-08-25T01:30[Europe/London]', 'coptic') }))
  t(() => date('2024-04-08', 'chinese').until(date('2025-08-22', 'chinese'), { largestUnit: 'month', smallestUnit: 'month' }))
  t(() => date('2033-12-26', 'dangi').since(date('2037-12-11', 'dangi'), { largestUnit: 'year' }))
  const day = Temporal.PlainDateTime.from('2024-01-01')
  t(() => day.until('2024-01-02T04:00', { largestUnit: 'day', smallestUnit: 'hour', roundingIncrement: 8, roundingMode: 'halfEven' }))
  t(() => day.until('2024-01-15T12:00', { largestUnit: 'week', smallestUnit: 'hour', roundingIncrement: 8, roundingMode: 'halfEven' }))
  t(() => Temporal.Duration.from('PT2.004S').round({ smallestUnit: 'millisecond', roundingIncrement: 8, roundingMode: 'halfEven' }))
  t(() => date('+275760-09-13', 'gregory').until(date('+275760-06-01', 'gregory'), { largestUnit: 'month', smallestUnit: 'week' }))
  t(() => zoned('2032-03-27T00:00+08:00[Asia/Manila]', 'islamic-civil').until(zoned('+275760-09-13T00:00+08:00[Asia/Manila]', 'islamic-civil'), { largestUnit: 'month', smallestUnit: 'second' }))
  t(() => date('-271821-04-28', 'islamic-tbla').toPlainYearMonth().until(date('-271816-05-31', 'islamic-tbla').toPlainYearMonth(), { largestUnit: 'month' }))
  t(() => date('-271821-04-24', 'coptic').toPlainYearMonth())
  let sum = 0
  for (let i = 0; i < 20000; i++) sum += date('2020-01-31', i & 1 ? 'hebrew' : 'coptic').until(date('2023-06-15', i & 1 ? 'hebrew' : 'coptic'), { largestUnit: 'year', smallestUnit: 'month', roundingMode: 'halfExpand' }).months
  print(sum)
`), `58
3.3251366120218577
47.07142857142857
-2.0423177083333335
-0.0026041666666666665
0
P1Y8M10DT3H30M
P20M10DT3H30M
P1Y8M6DT3H30M
P20M6DT3H30M
P1Y8M27DT3H30M
P20M27DT3H30M
P1Y7M27DT3H30M
P20M27DT3H30M
P2MT21H
P6M25DT12H
P17M
-P3Y12M
P1DT8H
P2WT16H
PT2S
-P3M1W
RangeError
P63M
RangeError
100000`)

  // A date taken from a date-time drops its time.
  assert.equal(run(`
  const { PlainDate, PlainDateTime, PlainYearMonth, PlainMonthDay } = Temporal, time = PlainDateTime.from('2019-12-15T15:23')
  for (const d of [PlainDate.from('2019-12-15T15:23'), PlainDate.from(time), time.toPlainDate(), PlainYearMonth.from('2019-12-15T15:23').toPlainDate({ day: 15 }), PlainMonthDay.from('2019-12-15T15:23').toPlainDate({ year: 2019 })])
    print(String(d.until('2019-12-16')), String(d.add({ hours: 12 })), String(d.until('2020-01-14', { largestUnit: 'month' })))
`), Array(5).fill('P1D 2019-12-15 P30D').join('\n'))

  // Month differences read the day overshoot from the fields of the end.
  assert.equal(run(`
  const day = (y, m, d) => new Temporal.PlainDate(y, m, d), largestUnit = 'months'
  const jan = day(2020, 1, 31), feb = day(2020, 2, 29), mar = day(2020, 3, 31), next = day(2021, 3, 30)
  const month = (y, m, d) => new Temporal.PlainYearMonth(y, m, 'iso8601', d)
  const zoned = d => d.toZonedDateTime({ timeZone: 'America/New_York', plainTime: '02:30' })
  let out
  for (let i = 0; i < 300; i++) {
    out = [jan.until(feb, { largestUnit }), feb.until(jan, { largestUnit }), feb.until(mar, { largestUnit }),
      mar.until(feb, { largestUnit }), next.until(jan, { largestUnit: 'years' }), jan.since(next, { largestUnit: 'years' }),
      zoned(jan).until(zoned(mar), { largestUnit }), month(2020, 1, 31).until(month(2021, 3, 1)),
      month(2021, 3, 9).since(month(2021, 3, 2)), month(2021, 3, 1).until(month(2020, 1, 31), { largestUnit })].join()
  }
  print(out)
  const total = (d, relativeTo) => Temporal.Duration.from(d).total({ unit: 'months', relativeTo })
  print(total({ days: 45 }, jan), total({ days: -45 }, mar), total({ days: 29, nanoseconds: 1 }, jan), total({ days: 0 }, jan))
  let first = 0
  for (const d of [1, 19, 30]) try { month(-271821, 4, d).until(month(2020, 1, 1)) } catch (e) { first += e instanceof RangeError }
  print(first, String(month(-271821, 5, 1).until(month(275760, 9, 13))))
`), `P29D,-P29D,P1M2D,-P1M,-P1Y1M29D,-P1Y1M30D,P2M,P1Y2M,PT0S,-P14M
1.5161290322580645 -1.4827586206896552 1.0000000000000004 0
3 P547581Y4M`)

  // Lunisolar months and years skip whole years, also far from the present.
  assert.equal(run(`
  const day = (y, m, d, c) => new Temporal.PlainDate(y, m, d, c), largestUnit = 'months', start = performance.now()
  for (const c of ['hebrew', 'chinese', 'dangi']) {
    const a = day(-50000, 3, 7, c), b = day(98000, 5, 9, c), near = day(2019, 3, 7, c)
    let out
    for (let i = 0; i < 200; i++) out = [a.until(b, { largestUnit }), b.until(a, { largestUnit }), a.until(b, { largestUnit: 'years' }),
      a.add({ months: 1800000 }).toString({ calendarName: 'never' }), near.add({ months: 40 }).toString({ calendarName: 'never' }), near.subtract({ months: 700 }).toString({ calendarName: 'never' })]
    try { near.add({ months: 4000000000 }) } catch (e) { out.push(e.name) }
    print(out.join())
  }
  print(performance.now() - start < 1000)
`), `P1830506M23D,-P1830506M23D,P147998Y5M23D,+095533-10-28,2022-05-30,1962-07-31,RangeError
P1830507M3D,-P1830507M3D,P148000Y2M3D,+095533-10-17,2022-05-30,1962-07-31,RangeError
P1830507M3D,-P1830507M3D,P148000Y2M3D,+095533-10-17,2022-05-30,1962-07-31,RangeError
true`)

  // Lunisolar years far from the present follow the mean sun and moon.
  assert.equal(run(`
  for (const calendar of ['chinese', 'dangi']) {
    const out = []
    for (const iso of ['-200000-06-01', '-003000-06-01', '1899-12-01', '2103-03-01', '4907-10-08', '5984-10-18', '+250000-06-01']) {
      const d = Temporal.PlainDate.from(iso).withCalendar(calendar)
      out.push(d.year + d.monthCode + '-' + d.day + '/' + d.daysInYear)
    }
    print(out.join(' '))
  }
`), `-200000M05-2/355 -3000M04-17/354 1899M10-29/355 2103M01-23/354 4907M08-27/355 5984M08L-27/384 250000M04-20/354
-200000M05-2/355 -3000M04-17/354 1899M10-29/355 2103M01-23/355 4907M08-27/355 5984M08L-27/384 250000M04-20/354`)

  // Zones and calendars come from any kind of ISO string. Annotations follow their grammar.
  assert.equal(run(`
  const zone = s => new Temporal.ZonedDateTime(0n, 'UTC').withTimeZone(s).timeZoneId
  const calendar = s => new Temporal.PlainDate(2020, 1, 1).withCalendar(s).calendarId
  const time = s => Temporal.PlainTime.from(s), date = s => Temporal.PlainDate.from(s)
  const limit = (z, unit) => new Temporal.ZonedDateTime(-8640000000000000000000n, z).round(unit)
  for (const [f, ...values] of [
    [zone, 'T12:00[Europe/London]', '12:00[UTC]', '12-25[UTC]', '--12-25[UTC]', '+275760-09-14[UTC]', 'T12:00+05:30', '2021-13', '2021-12', 'T12:00Z', '2020-01[UTC]', '02-30[UTC]'],
    [calendar, 'T12:00', '12:00[u-ca=hebrew]', '--12-25', '12-25', '1325', '+275760-09-14', '2020-01[u-ca=hebrew]', '2020-02-30'],
    [time, '+275760-09-14T12:34', '-271821-04-18T12:34', '+999999-01-01T12:34', '2020-00-01T12:34', '2020-02-30T12:34'],
    [date, '2020-01-01[foo=b--c]', '2020-01-01[foo=é]', '2020-01-01[1a=b]', '2020-01-01[a=b=c]', '2020-01-01[foo=bar][UTC]', '2020-01-01[u-ca=iso8601][UTC]',
      '2020-01-01[a=x_y]', '2020-01-01[-a=x]', '2020-01-01[a=x-]', '2020-01-01[_a-1=X-2]', '2020-01-01[UTC][foo=bar]'],
    [s => limit(s, 'millisecond'), 'Africa/Monrovia', 'UTC'],
  ]) print(values.map(s => attempt(() => String(f(s)))).join())
  function attempt(f) { try { return f() } catch (e) { return e.name } }
`), `Europe/London,UTC,UTC,UTC,UTC,+05:30,-13:00,RangeError,RangeError,UTC,RangeError
iso8601,hebrew,iso8601,iso8601,iso8601,iso8601,RangeError,RangeError
12:34:00,12:34:00,12:34:00,RangeError,RangeError
RangeError,RangeError,RangeError,RangeError,RangeError,RangeError,RangeError,RangeError,RangeError,2020-01-01,2020-01-01
RangeError,-271821-04-20T00:00:00+00:00[UTC]`)
}
