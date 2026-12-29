// Print src/intl_zone_data.inc, the names of time zones in all languages. With --rules
// print src/intl_zone_rules.inc, which tells the names of each zone at each time.
//
// A zone has periods of a metazone, and a metazone has up to two offsets with
// their names and a generic name. As in ICU, a period tells if generic names are the
// standard ones, because the clocks do not change within 184 days. Else a generic name
// gets the place in brackets while the clocks differ from those of the zone that stands
// for the metazone in the region of the locale. Generic names fall back to the location
// of the zone, and the others to an offset from GMT. The zones have the numbers of
// zones.inc, so print these tables again after it changes.
//
// A locale has the text of offsets, a list of short names, a block with the long
// names and one with the locations. A dialect can refer to its language and only have
// the strings that differ, each after its number. model.mjs compresses the blocks except
// for these and those of English.
import assert from 'node:assert/strict'
import { readFileSync } from 'node:fs'
import { availableParallelism } from 'node:os'
import { isMainThread, parentPort, Worker } from 'node:worker_threads'
import { Model, encode } from './model.mjs'

const read = name => readFileSync(new URL('../src/' + name, import.meta.url), 'utf8')
const HOUR = 3600000, UNIT = HOUR / 4, DAY = 24 * HOUR, META_BITS = 10
// Samples show the rules until the end of the last changes that are known.
const NOW = Date.UTC(2026, 11, 1), END = Date.UTC(2037, 0, 1), BEFORE = -1e12
const LINES = 170
const SHORT = 0, LONG = 1, SHORT_GENERIC = 2, LONG_GENERIC = 3
const styles = ['short', 'long', 'shortGeneric', 'longGeneric']
// Two names are the same if they are in all of these languages. The first ones have short names.
const probes = [['en', 'de', 'fr-CA', 'en-AU', 'en-GB', 'en-IN', 'en-ZA', 'pt', 'id', 'ms', 'en-HK', 'ga', 'ja', 'en-IE', 'pt-PT', 'pl', 'cs', 'af', 'kk', 'tr', 'en-NZ'],
  ['en', 'de', 'ps', 'uk', 'br', 'id', 'sv']]

const formats = new Map()
function name(locale, timeZone, style, time) {
  const key = locale + style + timeZone
  if (!formats.has(key)) {
    formats.set(key, new Intl.DateTimeFormat(locale, { timeZone, timeZoneName: style, numberingSystem: 'latn', hour: 'numeric' }))
  }
  return formats.get(key).formatToParts(time).find(p => p.type === 'timeZoneName').value
}
// Every generic name was the location before 1970.
const location = (locale, zone) => name(locale, zone, 'shortGeneric', BEFORE)
const text = value => /\d/.test(value) ? '' : value
function named(locale, zone, style, time) {
  const value = name(locale, zone, styles[style], time)
  return style >= SHORT_GENERIC && value === location(locale, zone) ? '' : text(value)
}

// ICU uses standard names if the clocks do not change within this time.
const RANGE = 184 * DAY
// A name without the location that tells it from others of the metazone.
const bare = (value, place) => value === place ? value : value.replace(/ ?[(（][^)）]*[)）]$/, '')
// The changes of the names of a zone since 1970: a time, the offset and the four names in the probes.
function changes(zone) {
  const locations = new Map(probes.flat().map(l => [l, location(l, zone)]))
  const key = time => styles.map((style, i) => {
    const values = probes[i % 2].map(l => i < SHORT_GENERIC ? name(l, zone, style, time) : bare(name(l, zone, style, time), locations.get(l)))
    const isLocation = values.map((v, k) => v === locations.get(probes[i % 2][k]))
    // Long generic names are often equal to the location, but short ones are missing.
    if (i === SHORT_GENERIC) return values.map((v, k) => isLocation[k] ? '' : text(v)).join('|')
    return i === LONG_GENERIC && isLocation.every(Boolean) ? '' : values.map(text).join('|')
  })
  const at = time => Temporal.Instant.fromEpochMilliseconds(time).toZonedDateTimeISO(zone)
  const clocks = [], points = new Set([0, END]), found = []
  for (let next = at(BEFORE); next && next.epochMilliseconds < END; next = next.getTimeZoneTransition('next')) {
    clocks.push([next.epochMilliseconds, next.offsetNanoseconds / 1e6])
    for (const days of [-RANGE, 0, RANGE]) points.add(next.epochMilliseconds + days)
  }
  const times = [...points].filter(t => t >= 0 && t <= END).sort((a, b) => a - b)
  const add = (time, names) => {
    if (found.at(-1)?.names.join() !== names.join() || found.at(-1).offset !== offset) found.push({ time, offset, names })
  }
  let offset
  for (let i = 0; i + 1 < times.length; i++) {
    offset = at(times[i]).offsetNanoseconds / 1e9
    const last = times[i + 1] - UNIT
    let time = times[i], names = key(time)
    add(time, names)
    while (time < last) {
      const next = Math.min(last, time + 60 * DAY), then = key(next)
      if (then.join() === names.join()) {
        time = next
        continue
      }
      let low = time, high = next
      while (high - low > UNIT) {
        const middle = Math.floor((low + high) / 2 / UNIT) * UNIT
        if (middle <= low) break
        if (key(middle).join() === names.join()) low = middle
        else high = middle
      }
      time = high
      names = key(time)
      add(time, names)
    }
  }
  return { found, clocks }
}

// Zones by their number in zones.inc.
function zoneList() {
  const pool = source => {
    let offset = 0
    return new Map(Array.from(source.matchAll(/"([^"]+)"/g), ([, s]) => [(offset += s.length + 1) - s.length - 1, s]))
  }
  const index = read('zones.inc'), [rows, extra] = index.split('Ltemporal_zone_extra:')
  const lists = [pool(read('zone_list.inc')), pool(extra.split('Ltemporal_zone_links:')[0])], zones = []
  for (const [row] of rows.split('Ltemporal_zone_index:')[1].matchAll(/\d+/g)) {
    if (row === '0') continue
    const at = (row & 65535) - 1
    ;(zones[row >>> 16] ??= []).push(lists[at >> 15].get(at & 32767))
  }
  const resolve = zone => {
    try {
      return new Intl.DateTimeFormat('en', { timeZone: zone }).resolvedOptions().timeZone
    } catch {}
  }
  const supported = Intl.supportedValuesOf('timeZone')
  return zones.map(names => names.find(zone => supported.includes(zone)) ?? names.find(zone => resolve(zone) === zone) ?? names.find(resolve))
}

// The language whose names a dialect mostly has.
const base = locale => {
  if (/^zh-(TW|HK|Hant)/.test(locale)) return locale === 'zh-Hant' ? '' : 'zh-Hant'
  return locale.includes('-') ? locale.split('-')[0] : ''
}

// Read the strings of a locale. A name has samples of a zone, a style, a time and maybe the
// region of the locales that it is for. A place comes from a name that has it in brackets.
function strings(locale, zones, samples, places) {
  const offset = (zone, style = 'longOffset') => name(locale, zone, style, NOW)
  const plus = offset('Asia/Kolkata'), sign = plus.indexOf('05'), gap = plus.slice(sign + 2, plus.lastIndexOf('30'))
  const minus = offset('-03:30'), dash = minus.indexOf('03')
  const after = (value, digit) => value.slice(value.lastIndexOf(digit) + 1)
  // The text around the offset, which differs with only hours, and between hours and minutes.
  const gmt = [plus.slice(0, sign), after(offset('Asia/Tokyo', 'shortOffset'), '9'), after(plus, '0'),
    minus.slice(0, dash), after(offset('-03:00', 'shortOffset'), '3'), after(minus, '0'), gap]
  const region = new Intl.Locale(locale).maximize().region
  const mine = all => all.filter(s => s[3] === region).concat(all.filter(s => !s[3]))
  const names = samples.map(all => mine(all).map(s => named(locale, ...s)).find(Boolean) ?? '')
  // A name with a place: the text before, between and after both. A first \x01 puts the place first.
  let around = ['', ' (', ')']
  const cities = places.map(({ country, zone, points }) => {
    if (country) return new Intl.DisplayNames(locale, { type: 'region' }).of(country)
    for (const [time, id] of mine(points)) {
      const value = name(locale, zone, 'longGeneric', time), at = names[id] ? value.indexOf(names[id]) : -1
      if (at < 0 || value === names[id] || value === location(locale, zone)) continue
      const rest = value.slice(at + names[id].length), first = /^(.+?)( \()$/.exec(value.slice(0, at))
      if (first && rest === ')') {
        around = ['\x01', first[2], rest]
        return first[1]
      }
      const [, open, place, close] = /^(\s*[(（]?)(.*?)([)）]\]?)$/.exec(rest)
      around = [value.slice(0, at), open, close]
      return place
    }
    return ''
  })
  return { locale, gmt: [...gmt, ...around], names, locations: [...zones.map(zone => zone ? text(location(locale, zone)) : ''), ...cities] }
}

if (!isMainThread) {
  parentPort.on('message', ({ task, id }) => {
    formats.clear()
    parentPort.postMessage({ id, result: task.zone ? changes(task.zone) : strings(task.locale, task.zones, task.samples, task.places) })
  })
} else {
const run = tasks => new Promise((resolve, reject) => {
  const results = []
  let next = 0, left = tasks.length
  for (let i = Math.min(Number(process.env.JOBS) || availableParallelism(), tasks.length); i > 0; i--) {
    const worker = new Worker(new URL(import.meta.url))
    const send = () => next < tasks.length ? worker.postMessage({ task: tasks[next], id: next++ }) : worker.terminate()
    worker.on('message', ({ id, result }) => {
      results[id] = result
      if (!--left) resolve(results)
      send()
    }).on('error', reject)
    send()
  }
})

const zones = zoneList()
const English = names => names[LONG].split('|')[0], ownNames = names => names.slice(0, 2).join('\n')
const all = await run(zones.map(zone => ({ zone: zone ?? 'UTC' })))
// Tell the metazone of each time by its standard names, and the offset without summer time.
const standards = new Map()
for (const [i, { found }] of all.entries()) for (const [k, f] of found.entries()) {
  const title = English(f.names), other = g => g.offset !== f.offset || English(g.names) !== title
  f.end = found[k + 1]?.time ?? END
  f.summer = / (Summer|Daylight) Time$/.test(title) || zones[i] === 'Europe/Dublin' && title === 'Irish Standard Time'
  if (title) {
    if (!f.summer) standards.set(title, (standards.get(title) ?? new Set()).add(ownNames(f.names)))
    continue
  }
  // A summer time without a name belongs to the metazone around it.
  const before = found.slice(0, k).findLast(other), after = found.slice(k).find(other)
  if (before && after && English(before.names) && English(before.names) === English(after.names) &&
    before.offset === after.offset && before.offset === f.offset - 3600) f.standard = before
}
for (const { found } of all) for (const [k, f] of found.entries()) {
  const title = English(f.names)
  if (f.standard || !f.summer) {
    f.meta = ownNames((f.standard ?? f).names)
    f.base = (f.standard ?? f).offset
    f.summer ||= !!f.standard
    continue
  }
  const names = [...standards.get(/^(British|Irish)/.test(title) ? 'Greenwich Mean Time' : title.replace(/Summer|Daylight/, 'Standard'))]
  const near = [...found.slice(0, k).reverse(), ...found.slice(k)], nears = near.find(g => !g.summer && names.includes(ownNames(g.names)))
  f.meta = nears ? ownNames(nears.names) : names[0]
  f.base = near.find(g => !g.summer && ownNames(g.names) === f.meta && g.offset < f.offset && g.offset >= f.offset - 7200)?.offset ?? f.offset - 3600
}
// Generic names are the standard ones where the clocks do not change for a while.
for (const { found } of all) for (const f of found) {
  const generic = f.names[LONG_GENERIC].split('|')
  f.stays = !f.summer && !!English(f.names) && f.names[LONG].split('|').every((v, i) => !v || bare(v) === generic[i])
}

// The offset of a zone at an instant, and the one ICU finds for a time on the wall.
function offsetAt(zone, time) {
  const { clocks } = all[zone]
  let low = 0, high = clocks.length
  while (low < high) {
    const middle = low + high >> 1
    if (clocks[middle][0] <= time) low = middle + 1
    else high = middle
  }
  return clocks[Math.max(0, low - 1)][1]
}
function wallOffset(zone, wall) {
  const before = offsetAt(zone, wall - DAY), after = offsetAt(zone, wall + DAY)
  return before === after || offsetAt(zone, wall - after) === after ? after : before
}
// Every metazone has a zone for the world, and maybe another one for the region of the
// locale. A generic name gets a place in brackets while the clocks differ from that zone.
const placed = (zone, time, golden) => golden !== zone && wallOffset(golden, time + offsetAt(zone, time)) !== offsetAt(zone, time)
const groups = new Map()
for (const [zone, { found }] of all.entries()) for (const f of found) {
  f.group = f.meta.split('\n')[1]?.split('|')[0]
  if (!f.group) continue
  if (!groups.has(f.group)) groups.set(f.group, { id: groups.size, zones: new Map(), regions: new Map() })
  const { zones } = groups.get(f.group)
  zones.set(zone, [...zones.get(zone) ?? [], f])
}
// The times around all changes in a metazone while it has generic names.
for (const group of groups.values()) {
  const changes = [...new Set([...group.zones.keys()].flatMap(z => all[z].clocks.map(c => c[0])))].filter(t => t > 0).sort((a, b) => a - b)
  group.points = [...group.zones].flatMap(([zone, found]) => found.filter(f => !f.stays).flatMap(f => {
    const inside = changes.filter(t => t > f.time && t < f.end)
    const times = [f.time + UNIT, ...inside.flatMap(t => [t + HOUR / 2, t + 30 * HOUR]), ...inside.slice(1).map((t, i) => (t + inside[i]) / 2), f.end - UNIT]
    return [...new Set(times)].filter(t => t >= f.time && t < f.end).map(time => ({ zone, time, meta: f.meta }))
  }))
}
// Find the zone among CANDIDATES that explains the brackets in these locales. Out: undefined if none matters.
function golden({ points }, candidates, locales) {
  let left = Map.groupBy(candidates, c => points.map(p => +placed(p.zone, p.time, c)).join(''))
  for (let i = 0; i < points.length && left.size > 1; i++) {
    const { zone, time } = points[i], bits = [...left.keys()].map(k => k[i])
    if (bits.every(b => b === bits[0])) continue
    const value = locales.map(l => named(l, zones[zone], LONG_GENERIC, time)).find(Boolean)
    if (value) left = new Map([...left].filter(([k]) => k[i] === (/\)\]?$/.test(value) ? '1' : '0')))
  }
  const [[key, [first]]] = left
  return key.includes('1') || left.size > 1 ? first : undefined
}
for (const group of groups.values()) group.golden = golden(group, [...group.zones.keys()], ['en-001', 'en', 'de', 'uk', 'pt'])
const canonical = zone => new Intl.DateTimeFormat('en', { timeZone: zone ?? 'UTC' }).resolvedOptions().timeZone
const numbers = new Map(zones.map((zone, i) => [canonical(zone), i])), countries = new Map(), letters = [...'ABCDEFGHIJKLMNOPQRSTUVWXYZ']
for (const region of letters.flatMap(a => letters.map(b => a + b))) {
  const und = new Intl.Locale('und-' + region), own = (und.getTimeZones() ?? []).map(z => numbers.get(canonical(z))).filter(z => z !== undefined)
  for (const zone of own) countries.set(zone, region)
  const locales = ['en', 'de', 'fr', 'es', 'pt', 'ar', 'ru', 'it', 'nl', und.maximize().language].map(l => l + '-' + region)
    .filter(l => new Intl.DateTimeFormat(l).resolvedOptions().locale === l)
  if (locales.length) for (const group of groups.values()) {
    if (group.golden === undefined || !own.some(z => group.zones.has(z))) continue
    const zone = golden(group, [group.golden, ...own.filter(z => group.zones.has(z) && z !== group.golden)], locales)
    if (zone !== undefined && zone !== group.golden) group.regions.set(region, zone)
  }
}

// Number the names. A name has samples, which leave out times with a place.
const names = [new Map(), new Map()]
function register(style, value, samples) {
  if (!value) return ''
  const key = (style > LONG ? 'generic\t' : '') + value
  if (!names[style % 2].has(key)) names[style % 2].set(key, { value, samples: samples() })
  return key
}
const latest = found => found.find(f => f.time <= NOW && f.end > NOW) ?? found.reduce((a, b) => b.end > a.end ? b : a)
const every = all.flatMap(({ found }, zone) => found.map(f => ({ ...f, zone })))
const metas = Map.groupBy(every, f => f.meta)
const ids = (vector, find, style) => {
  const f = latest(metas.get(find.meta).filter(f => ownNames(f.names) === vector && f.summer === find.summer))
  return vector.split('\n').map((v, i) => register(i, v.replaceAll('|', '') && v, () => [[zones[f.zone], i, Math.max(f.time, Math.min(NOW, f.end - UNIT))]]))
}
const generics = meta => {
  const { points, golden, regions } = groups.get(meta.split('\n')[1].split('|')[0])
  const own = points.filter(p => p.meta === meta)
  if (!own.length) return ['', '']
  return [SHORT_GENERIC, LONG_GENERIC].map(style => register(style, meta, () => [[undefined, golden], ...regions].flatMap(([region, zone]) => {
    // The name of the zone itself can be equal to its location, so take another one too.
    const free = own.filter(p => zone === undefined || !placed(p.zone, p.time, zone)).sort((a, b) => b.time - a.time)
    return [free.find(p => p.zone === zone), free.find(p => p.zone !== zone)].filter(Boolean).map(p => [zones[p.zone], style, p.time, region])
  })))
}
const starts = [], entries = [], rows = new Map(), STAYS = 512
for (const { found } of all) {
  starts.push(entries.length)
  for (const f of found) {
    const special = f.summer && !f.standard && /^(British|Irish)/.test(English(f.names)) ? ownNames(f.names) : ''
    const key = [f.meta, f.base, special].join('\t')
    // London and Dublin have summer names of their own.
    const next = found.find(g => g.meta === f.meta && g.base === f.base && g.summer && /^(British|Irish)/.test(English(g.names)))
    const id = next ? [f.meta, f.base, ownNames(next.names)].join('\t') : key
    if (!rows.has(id)) {
      const summer = next ?? every.find(g => g.meta === f.meta && g.summer && !g.standard && !/^(British|Irish)/.test(English(g.names)))
      const none = ['', ''], unnamed = !f.group
      const pairs = unnamed ? [none, none, none] : [ids(f.meta, { meta: f.meta, summer: false }), summer ? ids(ownNames(summer.names), { meta: f.meta, summer: true }) : none, generics(f.meta)]
      rows.set(id, { index: rows.size, row: [Math.floor(f.base / 900) & 255, ...pairs.map(p => p[SHORT]), ...pairs.map(p => p[LONG]), unnamed ? 255 : groups.get(f.group).id] })
    }
    const value = rows.get(id).index + f.stays * STAYS
    if (entries.length > starts.at(-1) && entries.at(-1) % 2 ** META_BITS === value) continue
    entries.push(Math.floor(f.time / UNIT) * 2 ** META_BITS + value)
  }
}
starts.push(entries.length)
// The names of a metazone follow each other.
const stems = Map.groupBy(names[LONG].values(), ({ value }) => (value.split('\n').at(-1)).split('|')[0].replace(/ (Standard|Summer|Daylight)(?= Time)/, ''))
const lines = [...stems.values()], samples = [], shorts = [...names[SHORT].values()].map((n, i) => (n.id = i + 1, n.samples))
for (const name of lines.flat()) name.id = samples.push(name.samples)
const table = [...rows.values()].map(({ row }) => row.map((v, i) => i === 0 || i === 7 ? v : v ? names[i > 3 ? LONG : SHORT].get(v).id : 0))

// The place in brackets is the country for the zone of a region and else the city. That can
// differ from the location in the generic name of a zone without a metazone.
const tests = ['en', 'de', 'fr', 'ru', 'ja', 'ar', 'pt', 'hu', 'fi', 'uk', 'pl', 'el'], places = [], brackets = []
for (const [zone, region] of countries) {
  const whole = tests.every(l => location(l, zones[zone]).includes(new Intl.DisplayNames(l, { type: 'region' }).of(region)))
  const found = [...groups.values()].filter(g => g.golden !== undefined && g.zones.has(zone)).flatMap(group => {
    const goldens = [[undefined, group.golden], ...group.regions], own = group.points.filter(p => p.zone === zone)
    const id = names[LONG].get('generic\t' + own.at(-1)?.meta)?.id
    const points = goldens.flatMap(([region, golden]) => own.filter(p => placed(zone, p.time, golden)).slice(-1).map(p => [p.time, shorts.length + id - 1, , region]))
    if (!points.length) return []
    const [time, , , area] = points[0], [, place] = / \((.*)\)$/.exec(name('en-' + (area ?? '001'), zones[zone], 'longGeneric', time)) ?? []
    return [{ country: place === new Intl.DisplayNames('en', { type: 'region' }).of(region), points }]
  })
  if (!found.length) continue
  assert(found.every(f => f.country === found[0].country), zones[zone])
  if (found[0].country === whole) continue
  const value = found[0].country ? { country: region } : { zone: zones[zone], points: found.flatMap(f => f.points) }
  let at = value.country ? places.findIndex(p => p.country === region) : -1
  if (at < 0) at = places.push(value) - 1
  brackets.push([zone, zones.length + at])
}
assert(rows.size <= STAYS && samples.length < 1024 && shorts.length < 256 && groups.size < 255)
const print = (label, directive, lines) => console.log([label + ':', ...lines.map(line => '  .' + directive + ' ' + line)].join('\n'))
const chunks = (values, size) => Array.from({ length: Math.ceil(values.length / size) }, (_, i) => values.slice(i * size, (i + 1) * size))
if (process.argv.includes('--rules')) {
  console.log('// The names of time zones at each time. Generated by scripts/zonenames.mjs --rules from ICU ' + process.versions.icu + '.')
  console.log('#define ZONE_NAME_COUNT ' + zones.length)
  for (const zone of ['Europe/London', 'Europe/Dublin', 'Africa/Abidjan']) console.log(`#define ZONE_${zone.split('/')[1].toUpperCase()} ${zones.indexOf(zone)}`)
  console.log('.p2align 2\n// The first quarter of an hour since 1970 and the metazone from then on, plus 512 while generic\n// names are the standard ones.')
  print('Lintl_zone_periods', 'long', chunks(entries, 12))
  console.log('// The first period of each zone.')
  print('Lintl_zone_starts', 'short', chunks(starts, 20))
  console.log('// A metazone: its first offset in quarters of an hour, short names for this offset, another one\n// and generic, then the long names and the number of the metazone.')
  print('Lintl_zone_metas', 'short', table.map(r => [r[0] | r[1] << 8, r[2] | r[3] << 8, ...r.slice(4)]))
  console.log('// The zone that a metazone follows or 65535.')
  print('Lintl_zone_goldens', 'short', chunks([...groups.values()].map(g => g.golden ?? 65535), 20))
  console.log('// Another one for a region: its letters, the metazone and the zone.')
  const regions = [...groups.values()].flatMap(g => [...g.regions].map(([region, zone]) => [region.charCodeAt(0) | region.charCodeAt(1) << 8, g.id, zone]))
  print('Lintl_zone_regions', 'short', [...chunks(regions.flat(), 18), [0]])
  console.log('// Zones with another place in brackets than their location.')
  print('Lintl_zone_brackets', 'short', [...chunks(brackets.flat(), 20), [65535]])
  console.log('.p2align 2')
  process.exit()
}

const locales = Array.from(read('intl_date_data.inc').split('Lintl_date_index:')[0].matchAll(/\.asciz "([^"]+)"/g), m => m[1])
// English is the first one, and a dialect follows its language.
const order = ['en', ...locales.filter(l => l !== 'en' && !base(l)), ...locales.filter(base)]
const found = await run(order.map(locale => ({ locale, zones, samples: [...shorts, ...samples], places })))
const texts = new Map(), pool = [], byLocale = new Map()
let size = 0
function place(bytes) {
  const key = bytes.toString('latin1')
  if (!texts.has(key)) {
    texts.set(key, size)
    pool.push(bytes)
    size += bytes.length
  }
  return texts.get(key)
}
const zeros = values => Buffer.from(values.map(v => v + '\0').join(''))
// The strings of a block and their lines.
const RAW = 0, COMPRESSED = 1, SPARSE = 2
function block(kind, values, sizes, record) {
  assert(values.every(v => !/[~\n\t=]/.test(v)) && sizes.length <= LINES)
  const parent = byLocale.get(base(record.locale))
  const full = () => {
    let at = 0
    return new Model().code(encode(sizes.map(n => values.slice(at, at += n).join('~')), Array(128).fill('')).bytes)
  }
  if (record.locale === 'en') return place(Buffer.concat([Buffer.from([RAW]), zeros(values)]))
  if (!parent) return place(Buffer.concat([Buffer.from([COMPRESSED]), full()]))
  const own = values.flatMap((v, i) => v === parent[kind][i] ? [] : [Buffer.from([i & 255, i >> 8]), zeros([v])])
  if (!own.length) return parent[kind + 'Block']
  const sparse = Buffer.concat([Buffer.from([SPARSE, order.indexOf(parent.locale)]), ...own, Buffer.from([255, 255])])
  if (sparse.length < 1000) return place(sparse)
  return place(Buffer.concat([Buffer.from([COMPRESSED]), full()]))
}
const records = found.map(record => {
  byLocale.set(record.locale, record)
  const { names, locations } = record, home = locations.slice(0, zones.length)
  // Locations stand in a text of the locale.
  const some = home.filter(Boolean), [first] = some
  let start = 0, end = 0
  while (some.every(v => v[start] === first[start])) start++
  while (some.every(v => v.at(-1 - end) === first.at(-1 - end))) end++
  record.places = [first.slice(0, start), first.slice(first.length - end), ...home.map(v => v && v.slice(start, v.length - end)), ...locations.slice(zones.length)]
  record.names = names.slice(shorts.length)
  const short = names.slice(0, shorts.length).flatMap((v, i) => v ? [Buffer.from([i + 1]), zeros([v])] : [])
  record.namesBlock = block('names', record.names, lines.map(l => l.length), record)
  record.placesBlock = block('places', record.places, chunks(record.places, 3).map(c => c.length), record)
  return [place(zeros(record.gmt)), place(Buffer.concat([...short, Buffer.from([0])])), record.namesBlock, record.placesBlock]
})
console.log('// The names of time zones. Generated by scripts/zonenames.mjs from ICU ' + process.versions.icu + '.\n// See intl_segmenter_data.inc for the Unicode license.')
print('Lintl_zone_locales', 'asciz', locales.map(l => `${JSON.stringify(l)}\n  .byte ${order.indexOf(l) + 1},0`))
console.log('  .byte 0\n.p2align 2')
console.log('// The texts of offsets, the short names, the block of names and that of locations.')
print('Lintl_zone_formats', 'long', records)
print('Lintl_zone_text', 'byte', chunks([...Buffer.concat(pool)], 40))
console.log('.p2align 2')
console.error(rows.size, 'metas', entries.length, 'periods', shorts.length, 'shorts', samples.length, 'names', lines.length, 'lines', size, 'bytes')
}
