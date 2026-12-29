// Print src/intl_date_data.inc, the patterns and names of dates and times.
// With --english print only the locales of English for intl_english.inc.
import { readFileSync } from 'node:fs'
import { availableParallelism } from 'node:os'
import { isMainThread, parentPort, Worker } from 'node:worker_threads'

const data = readFileSync(new URL('../src/intl_format_list.inc', import.meta.url), 'utf8')
const locales = Array.from(data.split('Lintl_list_rules:')[0].matchAll(/\.asciz "([^"]+)"/g), m => m[1])
// Some regions share list separators but use different date patterns.
locales.push('en-001', 'en-HK', 'en-IE', 'en-SG', 'fa-AF', 'fr-BE', 'fr-CH', 'it-CH', 'lrc', 'mzn', 'ps',
  'zh-HK', 'zh-Hant-HK', 'zh-Hant-TW')
const english = process.argv.includes('--english')
if (english) locales.splice(0, Infinity, ...locales.filter(l => /^en\b/.test(l)))

// The order of Ltemporal_calendars.
const calendars = ['gregory', 'buddhist', 'roc', 'japanese', 'indian', 'coptic', 'ethiopic', 'ethioaa',
  'islamic-civil', 'islamic-tbla', 'islamic-umalqura', 'chinese', 'dangi', 'hebrew', 'persian', 'iso8601']
// These calendars have the same patterns and names.
const twins = { 'islamic-tbla': 'islamic-civil', 'islamic-umalqura': 'islamic-civil' }
const widths = [undefined, 'long', 'short', 'narrow', 'numeric', '2-digit']
const numbers = [undefined, 'numeric', '2-digit']
const styles = ['full', 'long', 'medium', 'short']
const TIME = 4 * 3600000 + 5 * 60000 + 6700
const time = (calendar, fields) => Temporal.PlainDate.from({ calendar, day: 5, ...fields }).toZonedDateTime('UTC').epochMilliseconds + TIME
const range = (n, f) => Array.from({ length: n }, (_, i) => f(i))
const code = n => 'M' + String(n).padStart(2, '0')

// Tokens of patterns. A number has a field and a mode, a name has a list in the
// next byte, and the other tokens are literals.
const FIELDS = ['year', 'month', 'day', 'hour', 'minute', 'second']
const FRACTION = 19, ZONE = 20, WEEKDAY = 21, ERA = 22, RELATED = 23, HEBREW_YEAR = 24, FIRST_YEAR = 25
const NAMES = { weekday: 26, month: 27, day: 28, era: 29, yearName: 30, dayPeriod: 31 }
const PERIOD = 32, LITERAL = 33, LONG_LITERAL = 254, BLOCK = 36
// Lists with a fixed place in a row.
const DAY_LISTS = 0, ERA_LISTS = 3, HALVES = 6, PERIODS = 7, FREE = 10

const cache = new Map()
function format(locale, options) {
  // The digits of Thai tell numbers from names.
  const key = locale + JSON.stringify(options)
  if (!cache.has(key)) cache.set(key, new Intl.DateTimeFormat(locale, { timeZone: 'UTC', numberingSystem: 'thai', ...options }))
  return cache.get(key)
}
// These patterns have fields that formatToParts of Node.js aborts for. Take similar ones.
function parts(locale, options, date) {
  if (locale === 'de-CH' && options.era && options.weekday && /\d|numeric/.test(options.month)) locale = 'de'
  // These have the year of the Gregorian calendar in all others.
  const { calendar, year, month, day, weekday, era } = options
  if (year && !era && !/gregory|iso8601/.test(calendar)) {
    if (locale === 'te' && month === 'long' && !day) options = { ...options, era: 'short' }
    if (locale === 'my' && /\d|numeric/.test(month) && day && !weekday) options = { calendar, dateStyle: 'short' }
  }
  if (locale === 'gl' && options.dateStyle === 'full' && !/gregory|iso8601/.test(options.calendar)) {
    const { timeStyle } = options
    options = { calendar, weekday: 'long', year: 'numeric', month: 'long', day: 'numeric', ...timeStyle && { hour: 'numeric', minute: 'numeric' } }
  }
  // ICU has no name for a fraction after hours.
  let open
  return format(locale, options).formatToParts(date).map(({ type, value }) => {
    if (type !== 'literal') return { type, value }
    if (open) value = value.replace('┤', '')
    open = value.includes('├F14: ')
    return { type, value: value.replace('├F14: ', '') }
  })
}
const part = (locale, options, date, type) => parts(locale, options, date).find(p => p.type === type)?.value
const digits = value => /^[๐-๙]+$/.test(value) ? value.length : 0

const mode = (type, padded, options) => 1 + FIELDS.indexOf(type) * 3 +
  (padded === (options[type] === '2-digit') ? 0 : padded ? 2 : 1)

// The sample dates of a calendar: its months, eras, days and cycle of years.
function samples(calendar) {
  const greg = !['chinese', 'dangi', 'hebrew'].includes(calendar)
  const year = Temporal.PlainDate.from('2026-06-01').withCalendar(calendar).year
  const count = ['coptic', 'ethiopic', 'ethioaa'].includes(calendar) ? 13 : 12
  const months = range(count, i => time(calendar, { year: calendar === 'hebrew' ? 5785 : year, monthCode: code(i + 1) }))
  // Adar I and II follow the months of a common year.
  if (calendar === 'hebrew') months.push(time(calendar, { year: 5784, monthCode: 'M05L' }), time(calendar, { year: 5784, monthCode: 'M06' }))
  const eras = {
    gregory: [-100, 2026], iso8601: [-100, 2026], roc: [1900, 2026], ethiopic: [-100, 2026],
    japanese: [0, 0, 1900, 1920, 1950, 2000, 2026]
  }[calendar] ?? [2026, 2026]
  return {
    months, eras: eras.map(y => new Date(0).setUTCFullYear(y, 5, 1) + TIME), greg,
    days: range(30, i => time(calendar, { year, monthCode: 'M01', day: i + 1 })),
    cycle: range(60, i => time(calendar === 'dangi' ? 'dangi' : 'chinese', { year: 1984 + i, monthCode: 'M02' }))
  }
}
const dates = Object.fromEntries(calendars.map(c => [c, samples(c)]))
// The first year of Reiwa has a character of its own in Japanese.
const firstYear = Date.UTC(2019, 5, 5)
const weekdays = range(7, i => Date.UTC(2026, 0, 4 + i) + TIME)
const leap = { chinese: time('chinese', { year: 2025, monthCode: 'M06L' }), dangi: time('dangi', { year: 2025, monthCode: 'M06L' }) }

// The names of the months in the width of OPTIONS. Leap months follow the others.
function monthNames(locale, calendar, options) {
  const { months } = dates[calendar], name = date => part(locale, options, date, 'month')
  const latin = text => text.replace(/[๐-๙]/g, d => d.charCodeAt() - 0xe50)
  const values = months.map(date => latin(name(date)))
  if (!leap[calendar]) return values
  const [before, after] = latin(name(leap[calendar])).split(values[5])
  return [...values, ...values.map(v => before + v + after)]
}
function eraNames(locale, calendar, era) {
  const values = dates[calendar].eras.map(date => part(locale, { calendar, era, year: 'numeric', month: 'long', day: 'numeric' }, date, 'era') ?? '')
  // The years before Meiji are those of the common era.
  if (calendar === 'japanese') values.splice(0, 2, ...eraNames(locale, 'gregory', era))
  return values
}
// Numbers in Hebrew letters: ones, tens and hundreds.
const hebrew = ['', ...'אבגדהוזחט', '', ...'יכלמנסעפצ', '', 'ק', 'ר', 'ש', 'ת', 'תק', 'תר', 'תש', 'תת', 'תתק']

// Test if the marks of a leap month are those of dates in digits.
function sameLeap(locale, calendar, options) {
  const marks = o => part(locale, { calendar, ...o }, leap[calendar], 'month').split(/[๐-๙]+/).join()
  return marks(options) === marks({ dateStyle: 'short' })
}

// FIELDS are the options whose widths the formatter has.
function tokenize(locale, calendar, options, date, lists, fields = options, found = parts(locale, options, date)) {
  const tokens = [], cyclic = leap[calendar]
  // A few samples tell the lists of names of a type apart.
  const add = (type, dates, names) => {
    const key = [type, dates.length, dates[1], dates[4], dates[8 % dates.length], type === 'month' && cyclic || dates[1]].map((d, i) => i > 1 ? part(locale, options, d, type) : d).join()
    if (!lists.known.has(key)) {
      const values = names ? names() : dates.map(d => part(locale, options, d, type)), text = values.join('\0')
      const i = lists.findIndex(l => l.join('\0') === text)
      lists.known.set(key, i < 0 ? lists.push(values) - 1 : i)
    }
    return lists.known.get(key)
  }
  for (const { type, value } of found) {
    const length = digits(value)
    if (type === 'literal') tokens.push(value)
    else if (type === 'relatedYear') tokens.push(RELATED)
    else if (type === 'timeZoneName') tokens.push(ZONE)
    else if (type === 'fractionalSecond') tokens.push(FRACTION)
    else if (type === 'weekday') {
      const i = add(type, weekdays)
      tokens.push(...i === widths.indexOf(fields.weekday) - 1 ? [WEEKDAY] : [NAMES.weekday, i])
    } else if (type === 'era') {
      // Eras can share their names only in one of the lists.
      const names = () => dates[calendar].eras.slice(-2).map(d => part(locale, options, d, type)).join()
      let same = [0, 1, 2].filter(i => lists.eras[i].includes(value))
      if (same.length > 1 && !same.includes(widths.indexOf(fields.era) - 1)) same = same.filter(i => lists.eras[i].slice(-2).join() === names())
      const i = same[0] ?? 1
      tokens.push(...same.includes(widths.indexOf(fields.era) - 1) || !same.length && fields.era ? [ERA] : [NAMES.era, ERA_LISTS + i])
    } else if (type === 'yearName') {
      tokens.push(NAMES.yearName, add(type, dates[calendar].cycle))
    } else if (calendar === 'japanese' && type === 'year' && part(locale, options, firstYear, type) === '元') {
      tokens.push(FIRST_YEAR)
    } else if (length || cyclic && type === 'month' && /[๐-๙]/.test(value) && sameLeap(locale, calendar, options)) {
      tokens.push(mode(type, length === 2 && !(cyclic && type === 'year'), fields))
    } else if (type === 'month') tokens.push(NAMES.month, add(type, dates[calendar].months, () => monthNames(locale, calendar, options)))
    else if (type === 'day') tokens.push(NAMES.day, add(type, dates[calendar].days))
    else if (type === 'year') {
      if (locale !== 'he') throw Error(locale + ' year ' + value)
      tokens.push(HEBREW_YEAR)
    } else throw Error(locale + ' ' + calendar + ' ' + type)
  }
  return tokens
}

// The options for the fields of a style.
function components(locale, calendar, dateStyle, date, era) {
  const options = {}
  for (const { type, value } of parts(locale, { calendar, dateStyle }, date)) {
    if (type === 'relatedYear' || type === 'yearName') options.year = 'numeric'
    if (type === 'era') options.era = era
    if (!['weekday', 'year', 'month', 'day'].includes(type)) continue
    const width = w => part(locale, { calendar, year: 'numeric', day: 'numeric', month: 'long', [type]: w }, date, type) === value
    options[type] = type === 'year' ? width('numeric') ? 'numeric' : '2-digit' : digits(value) ? digits(value) === 2 ? '2-digit' : 'numeric' :
      type === 'day' ? 'numeric' : ['long', 'short', 'narrow'].find(width) ?? 'long'
  }
  return options
}
// ICU chooses the pattern of a style again when the hours do not have the cycle of the
// locale. Find options with the same result.
function unusual(locale, calendar, dateStyle, date) {
  const text = options => format(locale, { calendar, ...options }).format(date)
  const usual = format(locale, { hour: 'numeric' }).resolvedOptions().hourCycle
  const found = text({ dateStyle, timeStyle: 'short', hourCycle: usual === 'h23' ? 'h12' : 'h23' })
  const choices = [{ dateStyle }, ...[undefined, 'short', 'narrow', 'long'].map(era => components(locale, calendar, dateStyle, date, era))]
  return choices.find(options => found.includes(text(options))) ?? choices[1]
}

// The patterns of dates without and with an era. The last ones are of styles,
// also for Temporal.PlainYearMonth and PlainMonthDay.
function dateTable(locale, calendar, lists) {
  const months = dates[calendar].months, found = []
  const push = (options, date = months[0], fields = options) => found.push(tokenize(locale, calendar, { calendar, ...options }, date, lists, fields))
  const fields = (i, era) => ({
    // Weekday, year, day and month have 4, 3, 3 and 6 choices respectively.
    weekday: widths[i & 3], year: numbers[(i >> 2) % 3], day: numbers[Math.floor(i / 12) % 3], month: widths[Math.floor(i / 36)], era
  })
  found.push([])
  for (let i = 1; i < 216; i++) push(fields(i))
  for (const dateStyle of styles) push({ dateStyle })
  const day = Temporal.Instant.fromEpochMilliseconds(months[0]).toZonedDateTimeISO('UTC').toPlainDate().withCalendar(calendar)
  for (const kind of ['toPlainYearMonth', 'toPlainMonthDay']) for (const dateStyle of styles) push({ dateStyle }, day[kind]())
  for (const dateStyle of styles) push(unusual(locale, calendar, dateStyle, months[8]), months[0], {})
  while (found.length % BLOCK) found.push([])
  // An era without another field has a time.
  found.push([ERA])
  for (let i = 1; i < 216; i++) push(fields(i, 'short'))
  // Next to a month or a day, long and narrow eras have patterns of their own.
  for (const era of ['long', 'narrow']) {
    found.push([ERA])
    for (const i of [...range(23, i => (i + 1 >> 2) * 36 + (i + 1 & 3)), ...range(8, i => (1 + (i >> 2)) * 12 + (i & 3))]) push(fields(i, era))
    while (found.length % BLOCK) found.push([])
  }
  return found
}

const clocks = [{}, { hour: 'numeric', hourCycle: 'h12' }, { hour: 'numeric', hourCycle: 'h23' },
  { hour: 'numeric', hourCycle: 'h12', dayPeriod: 'short' }, { dayPeriod: 'short' }]
// The patterns of times: a clock with minutes, seconds, a fraction and a zone. They follow
// for the styles, for minutes and seconds with two digits, and after a long, short and
// narrow weekday. ICU chooses the hour by the digits of the minutes and the name of the
// zone, so other names have the patterns with an hour and minutes again.
function timeTable(locale, calendar, lists) {
  const found = [], date = dates[calendar].months[0]
  const periods = [4, 15].map(h => part(locale, { calendar, dayPeriod: 'short' }, date - TIME + h * 3600000, 'dayPeriod'))
  const push = options => {
    const wide = { ...options, ...options.hour && { hour: '2-digit' } }
    const long = parts(locale, { calendar, ...wide }, date), tokens = []
    for (const [i, { type, value }] of parts(locale, { calendar, ...options }, date).entries()) {
      if (type === 'literal') tokens.push(value)
      else if (type === 'timeZoneName') tokens.push(ZONE)
      else if (type === 'fractionalSecond') tokens.push(FRACTION)
      else if (type === 'weekday') tokens.push(...tokenize(locale, calendar, options, date, lists, options, [{ type, value }]))
      else if (type === 'dayPeriod') {
        tokens.push(...options.dayPeriod && value === periods[0] || value !== lists[HALVES][0] ? [PERIOD] : [NAMES.dayPeriod, HALVES])
      } else {
        const padded = digits(value) === 2
        tokens.push(1 + FIELDS.indexOf(type) * 3 + (padded ? 2 : digits(long[i].value) === 2 && options[type] ? 0 : 1))
      }
    }
    found.push(tokens)
  }
  const combine = (digits, weekday) => {
    for (const clock of clocks) for (let i = 0; i < 16; i++) {
      // A zone alone gets a date, and the text around it is that between dates and times.
      if (clock === clocks[0] && !(i & 7)) found.push(i ? [ZONE] : [])
      else push({ weekday, ...clock, ...i & 1 && { minute: digits }, ...i & 2 && { second: digits },
        ...i & 4 && { fractionalSecondDigits: 1 }, ...i & 8 && { timeZoneName: 'short' } })
    }
  }
  combine('numeric')
  for (const timeStyle of styles) for (const hourCycle of ['h12', 'h23']) push({ timeStyle, hourCycle })
  combine('2-digit')
  for (const weekday of widths.slice(1, 4)) combine('2-digit', weekday)
  for (const timeZoneName of ['long', 'shortOffset', 'longOffset', 'shortGeneric', 'longGeneric']) {
    for (const digits of ['numeric', '2-digit']) for (const clock of clocks.slice(1, 3)) for (let i = 0; i < 4; i++) {
      push({ ...clock, minute: digits, ...i & 1 && { second: digits }, ...i & 2 && { fractionalSecondDigits: 1 }, timeZoneName })
    }
  }
  return found
}

// The patterns of two times of a day: hours, then hours and minutes, of 12 hours in the
// same half of the day, in both halves, and of 24 hours. The first pattern of a pair
// ends with the dash.
function intervals(locale, calendar, halves) {
  const at = hour => dates[calendar].months[0] - TIME + hour * 3600000
  const range = ({ end, ...options }) => format(locale, { calendar, ...options }).formatRangeToParts(at(9), at(end))
  const patterns = [{}, { minute: '2-digit' }].flatMap(minute => [['h12', 10.5], ['h12', 15], ['h23', 15]].flatMap(([hourCycle, end]) => {
    const found = range({ hour: 'numeric', hourCycle, ...minute, end }), first = found.findLastIndex(p => p.source === 'startRange')
    const tokens = found.map(({ type, value }) => type === 'literal' ? [value] : type === 'dayPeriod' ? halves.includes(value) ? [NAMES.dayPeriod, HALVES] : [PERIOD] :
      [1 + FIELDS.indexOf(type) * 3 + digits(value)])
    return [tokens.slice(0, first + 2).flat(), tokens.slice(first + 2).flat()]
  }))
  // The text between a date and the times, and that between times with seconds.
  const text = options => range(options).map(p => p.value).join('')
  const times = { hour: 'numeric', hourCycle: 'h23', end: 15 }, day = { weekday: 'short' }
  const all = text({ ...times, ...day }), date = format(locale, { calendar, ...day }).format(at(9)), clock = text(times)
  const joint = all.startsWith(date) ? all.slice(date.length, all.length - clock.length) : '\x01' + all.slice(clock.length, all.length - date.length)
  if (all.length !== joint.replace('\x01', '').length + date.length + clock.length) throw Error(`${locale} ${calendar} interval ${all}`)
  const long = range({ ...times, minute: '2-digit', second: '2-digit' })
  const dash = long.find((p, i) => p.source === 'shared' && long[i - 1]?.source === 'startRange').value
  // A unit at the end of a time is not a part of the dash.
  const unit = long.at(-1).type === 'literal' ? long.at(-1).value : ''
  return { patterns, joint: [joint, dash.startsWith(unit) ? dash.slice(unit.length) : dash] }
}

// The periods of a day: the name for each hour, for midnight and for noon.
function dayPeriods(locale) {
  const hours = [...range(24, h => [h, 30]), [0, 0], [12, 0]], ids = []
  const found = hours.map(([hour, minute]) => {
    const key = ['long', 'short', 'narrow'].map(dayPeriod => part(locale, { hour: 'numeric', minute: 'numeric', hourCycle: 'h12', dayPeriod },
      Date.UTC(2026, 0, 5, hour, minute), 'dayPeriod') ??
      part(locale, { dayPeriod }, Date.UTC(2026, 0, 5, hour, minute), 'dayPeriod')).join('\0')
    if (!ids.includes(key)) ids.push(key)
    return ids.indexOf(key)
  })
  return { rule: found.join(), names: [0, 1, 2].map(i => ids.map(key => key.split('\0')[i])) }
}

// The text before, between and after a date and a time. A 1 tells that the time comes first.
function joints(locale, calendar) {
  const date = dates[calendar].months[0], text = options => format(locale, { calendar, ...options }).format(date)
  return styles.map(dateStyle => {
    const all = text({ dateStyle, timeStyle: 'short' }), day = text({ dateStyle }), clock = text({ timeStyle: 'short' })
    const [first, second] = all.indexOf(day) < all.indexOf(clock) ? [day, clock] : [clock, day]
    const start = all.indexOf(first), end = start + first.length, at = all.indexOf(second, end)
    if (start < 0 || at < 0) {
      console.error('joint', locale, calendar, all, '|', day, '|', clock)
      return ['', ', ', '']
    }
    return [(first === clock ? '\x01' : '') + all.slice(0, start), all.slice(end, at), all.slice(at + second.length)]
  })
}

// The patterns and names of a locale in every calendar.
function collect(locale) {
  const periods = dayPeriods(locale)
  const rows = calendars.map(calendar => {
    if (twins[calendar]) return
    cache.clear()
    const lists = widths.slice(1, 4).map(weekday => weekdays.map(d => part(locale, { calendar, weekday }, d, 'weekday')))
    lists.known = new Map()
    lists.eras = widths.slice(1, 4).map(era => eraNames(locale, calendar, era))
    lists.push(...lists.eras, [4, 15].map(h => part(locale, { calendar, hour: 'numeric', hourCycle: 'h12' }, Date.UTC(2026, 0, 5, h), 'dayPeriod')),
      ...periods.names)
    let affixes = locale === 'he' && calendar === 'hebrew' ? hebrew : ['', '']
    if (leap[calendar]) {
      const value = part(locale, { calendar, dateStyle: 'short' }, leap[calendar], 'month')
      affixes = value.split(/[๐-๙]+/)
      if (affixes.length !== 2) throw Error(locale + ' leap ' + value)
    }
    const dates = dateTable(locale, calendar, lists)
    const times = timeTable(locale, calendar, lists)
    // ICU has no name for the era before this one. It gives negative years.
    if (/^islamic/.test(calendar)) for (const names of lists.eras) names.push('BH')
    return { dates, times, rule: periods.rule, joints: joints(locale, calendar), affixes, lists: [...lists],
      intervals: intervals(locale, calendar, lists[HALVES]) }
  })
  return { locale, rows: rows.map((row, i) => row ?? rows[calendars.indexOf(twins[calendars[i]])]) }
}

// Let threads collect the locales. They keep their order.
async function collectAll() {
  const results = [], queue = locales.map((locale, i) => [locale, i])
  await Promise.all(Array.from({ length: Math.min(Number(process.env.JOBS) || availableParallelism(), queue.length) }, () => new Promise((resolve, reject) => {
    const worker = new Worker(new URL(import.meta.url))
    const next = () => queue.length ? worker.postMessage(queue.shift()) : (worker.terminate(), resolve())
    worker.on('message', ([result, i]) => (results[i] = result, next())).on('error', reject)
    next()
  })))
  return results
}

if (!isMainThread) {
  parentPort.on('message', ([locale, i]) => {
    parentPort.postMessage([collect(locale), i])
    cache.clear()
  })
} else {
const strings = new Map(), names = [], literals = new Map(), patterns = new Map(), rules = new Map()
let nameBytes = 0, patternBytes = 0

// Place a list of names. Its offset counts units of 4 bytes.
function list(values) {
  const key = values.join('\0') + '\0'
  if (!strings.has(key)) {
    strings.set(key, nameBytes / 4)
    names.push(values)
    nameBytes += Buffer.byteLength(key) + 3 & ~3
  }
  return strings.get(key)
}
// Patterns are zero-terminated. Their offsets count units of 2 bytes.
function pattern(tokens) {
  const bytes = tokens.length % 2 ? [...tokens, 0] : [...tokens, 0, 0], key = bytes.join()
  if (!patterns.has(key)) {
    patterns.set(key, patternBytes / 2)
    patternBytes += bytes.length
  }
  return patterns.get(key)
}
// Place a record of numbers in a table that has every record once.
const tables = { groups: new Map(), blocks: new Map(), pages: new Map(), tables: new Map(), rows: new Map() }
const sizes = Object.fromEntries(Object.keys(tables).map(name => [name, 0]))
function record(name, values) {
  const key = values.join(), map = tables[name]
  if (!map.has(key)) {
    map.set(key, sizes[name])
    sizes[name] += values.length
  }
  return map.get(key)
}
const chunks = (values, size) => range(Math.ceil(values.length / size), i => values.slice(i * size, (i + 1) * size))
// Many patterns only differ in the width of the weekday or the calendar. A table
// refers to pages of three blocks of three groups of four patterns.
function table(found) {
  const offsets = found.map(tokens => pattern(tokens.flatMap(t => typeof t === 'string' ? literal(t) : t)))
  while (offsets.length % BLOCK) offsets.push(0)
  const refer = (name, values, size) => chunks(values, size).map(part => record(name, part) / size)
  return record('tables', refer('pages', refer('blocks', refer('groups', offsets, 4), 3), 3))
}

function literal(value) {
  if (!literals.has(value)) literals.set(value, literals.size)
  const id = LITERAL + literals.get(value)
  if (id < LONG_LITERAL) return [id]
  // Two tokens each start a page of 255 literals.
  const rest = id - LONG_LITERAL
  return [LONG_LITERAL + Math.floor(rest / 255), rest % 255 + 1]
}
pattern([])
const index = []
for (const { rows } of await collectAll()) {
  index.push(rows.map(({ dates, times, rule, joints, affixes, lists, intervals }) => {
    if (!rules.has(rule)) rules.set(rule, rules.size)
    return record('rows', [table(dates), table(times), table(intervals.patterns), rules.get(rule), list(joints.flat()), list(intervals.joint),
      list(affixes), ...lists.map(list)])
  }))
}
const limits = [nameBytes / 4, patternBytes / 2, sizes.groups / 4, sizes.blocks / 3, sizes.pages / 3, sizes.tables, sizes.rows]
console.error(`${literals.size} literals, ${names.length} lists, ${rules.size} rules, sizes ${limits.join(' ')}`)
if (literals.size > LONG_LITERAL - LITERAL + 2 * 255 || limits.some(n => n > 65535)) throw Error('date data overflow')

const print = (label, directive, lines) => {
  console.log(label + ':')
  for (const line of lines) console.log('  .' + directive + ' ' + line)
}
if (!english) console.log('// Date patterns and names generated by scripts/dates.mjs.')
console.log('Lintl_date_locales:')
locales.forEach((locale, i) => console.log(`  .asciz ${JSON.stringify(locale)}\n  .byte ${i + 1},0`))
console.log('  .byte 0\n.p2align 1')
print('Lintl_date_index', 'short', index.map(slots => slots.join()))
for (const [name, records] of Object.entries(tables)) print('Lintl_date_' + name, 'short', records.keys())
print('Lintl_date_literals', 'short', [Array.from(literals.keys(), v => list([v])).join()])
print('Lintl_date_patterns', 'byte', patterns.keys())
print('Lintl_date_periods', 'byte', rules.keys())
console.log('.p2align 2\nLintl_date_names:')
for (const values of names) {
  console.log('  .asciz ' + values.map(s => JSON.stringify(s).replace('\\u0001', '\\001')).join() + '\n  .p2align 2')
}
}
