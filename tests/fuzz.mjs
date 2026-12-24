// Compare programs outside the reach of Test262 with Node.js: random inputs,
// large sizes, hot code, stack overflow, host time zones and compiled loops.
// A failing case runs again to find the first value that differs.
// The runtime, C API and Wasm checks compare with fixed results instead.
// Pass case names to select them. Set SEED for other random inputs.
import { execFile } from 'node:child_process'
import { availableParallelism } from 'node:os'
import { runInNewContext } from 'node:vm'
import { names, runner } from './fuzz/run.mjs'
import numbers, { checks as numberChecks } from './fuzz/numbers.mjs'
import control from './fuzz/control.mjs'
import arrays, { checks as arrayChecks } from './fuzz/arrays.mjs'
import objects, { checks as objectChecks } from './fuzz/objects.mjs'
import functions from './fuzz/functions.mjs'
import compiler from './fuzz/compiler.mjs'
import strings, { checks as stringChecks } from './fuzz/strings.mjs'
import regexp, { checks as regexpChecks } from './fuzz/regexp.mjs'
import typedarray from './fuzz/typedarray.mjs'
import numeric from './fuzz/numeric.mjs'
import dates, { checks as dateChecks, zones } from './fuzz/dates.mjs'
import runtime, { checks as runtimeChecks } from './fuzz/runtime.mjs'
import language, { checks as languageChecks } from './fuzz/language.mjs'
import jit, { checks as jitChecks } from './fuzz/jit.mjs'
import { checks as moduleChecks } from './fuzz/modules.mjs'
import reflection from './fuzz/reflection.mjs'
import buffers, { checks as bufferChecks } from './fuzz/buffers.mjs'
import segmenter, { checks as segmenterChecks } from './fuzz/segmenter.mjs'
import temporal, { checks as temporalChecks } from './fuzz/temporal.mjs'
import dynamic from './fuzz/dynamic.mjs'
import loops, { nested, programs } from './fuzz/loops.mjs'
import { program, programs as layouts } from './fuzz/layouts.mjs'

// Older versions lack Temporal and use other locale data.
if (parseInt(process.versions.node) < 26)
  throw Error(`The fuzz checks need Node.js 26 or later, not ${process.version}. Use make testfuzz NODE=path`)

const seed = Number(process.env.SEED ?? 0x9e3779b9)
if (!Number.isInteger(seed) || !(seed >>> 0)) throw Error('SEED must be a nonzero 32-bit integer')

const prelude = trace => String.raw`
let seed = ${seed}, digest = 2166136261
const rnd = n => { seed ^= seed << 13; seed ^= seed >>> 17; seed ^= seed << 5; return (seed >>> 0) % n }
const pick = a => a[rnd(a.length)]
const add = v => {
  const s = String(v)
  ${trace ? 'console.log(JSON.stringify(s))' : ''}
  for (let i = 0; i < s.length; i++) digest = Math.imul(digest ^ s.charCodeAt(i), 16777619)
  digest = Math.imul(digest ^ 255, 16777619)
}
const attempt = f => { try { return f() } catch (e) { return e?.name } }
// Above 2 ** 53, parseInt may round for radixes other than these.
const int = (s, r) => { const n = parseInt(s, r); return [2, 4, 8, 10, 16, 32].includes(r) || Math.abs(n) < 2 ** 53 ? n : r }
const view = v => {
  const flat = (k, x) => x === undefined ? 'U' : typeof x == 'bigint' ? x + 'n' : typeof x == 'function' ? 'F' : typeof x == 'symbol' ? String(x) : x !== x ? 'NaN' : typeof x == 'number' ? Number(x.toPrecision(12)) : x
  if (typeof v != 'object' || !v) return String(flat(0, v))
  if (v instanceof Error) return v.name
  return String(attempt(() => Object.prototype.toString.call(v).slice(8, -1) + JSON.stringify(v instanceof Map || v instanceof Set ? [...v] : v, flat))).slice(0, 200)
}
const done = () => console.log(digest >>> 0)
`

const cases = {
  ...numbers,
  ...control,
  ...arrays,
  ...objects,
  ...functions,
  ...compiler,
  ...strings,
  ...regexp,
  ...typedarray,
  ...numeric,
  ...dates,
  ...runtime,
  ...language,
  ...jit,
  ...reflection,
  ...buffers,
  ...segmenter,
  ...temporal,
  ...dynamic,
  ...loops
}

const fixed = {
  arrays: arrayChecks,
  buffers: bufferChecks,
  dates: dateChecks,
  jit: jitChecks,
  language: languageChecks,
  modules: moduleChecks,
  numbers: numberChecks,
  objects: objectChecks,
  regexp: regexpChecks,
  runtime: runtimeChecks,
  segmenter: segmenterChecks,
  strings: stringChecks,
  temporal: temporalChecks
}

const run = (file, source, TZ, name) => new Promise((resolve, reject) => {
  // Node needs room for the 60,000-argument calls. Keep its default for the overflow tests.
  const args = file === runner ? [] : name === 'calls' ? ['--stack-size=4096', '-'] : ['-']
  const child = execFile(file, args, { env: { ...process.env, TZ }, timeout: 300000, maxBuffer: 1 << 30 },
    (error, stdout) => error ? reject(error) : resolve(stdout))
  child.stdin.on('error', () => {})
  child.stdin.end(source)
})
const local = source => {
  let out = ''
  runInNewContext(source, { console: { log: value => out += value + '\n' } })
  return out
}
const selected = ([name]) => !names.length || names.some(n => name.startsWith(n))
const tasks = Object.entries(cases).flatMap(([name, source]) => name === 'dates' ? zones.map(TZ => [name + ' ' + TZ, source, TZ]) : [[name, source]])
  .concat(programs.map((source, i) => ['loops ' + i, source]))
  .concat(Array.from({ length: 60 }, (_, i) => ['loops nested ' + i, nested(Math.imul(seed + i, 2654435761) >>> 0 || 1)]))
  .concat(layouts.map((source, i) => ['layouts ' + i, source]))
  .concat(Array.from({ length: 60 }, (_, i) => ['layouts random ' + i, program(Math.imul(seed + i, 2654435761) >>> 0 || 1)]))
  .filter(selected)
// These block, and some depend on timing. Run them alone.
const checks = Object.entries(fixed).map(([name, check]) => ['runtime ' + name, check])
  .concat([['c_api', () => import('./fuzz/c_api.mjs')], ['wasm', () => import('./fuzz/wasm.mjs')]])
  .filter(selected)
for (const prefix of names) {
  if (![...tasks, ...checks].some(([name]) => name.startsWith(prefix))) throw Error('No fuzz checks matching ' + prefix)
}
async function compare([name, source, TZ]) {
  const both = trace => /^(loops|layouts) /.test(name) ? Promise.all([local(source), run(runner, source)]) :
    Promise.all([process.execPath, runner].map(file => run(file, prelude(trace) + source, TZ, name)))
  const [expected, actual] = await both()
  if (expected === actual) return
  const [want, got] = (await both(true)).map(output => output.split('\n'))
  let at = 0
  while (at < want.length && want[at] === got[at]) at++
  throw `line ${at + 1}\n  node    ${String(want[at]).slice(0, 300)}\n  lightjs ${String(got[at]).slice(0, 300)}`
}

let failed = 0
async function attempt(name, check) {
  try {
    await check()
  } catch (error) {
    failed++
    console.error(name + ':', error)
  }
}
const total = tasks.length + checks.length
// Each comparison starts two processes.
await Promise.all(Array.from({ length: Math.max(1, availableParallelism() >> 1) }, async () => {
  for (let task; task = tasks.shift();) await attempt(task[0], () => compare(task))
}))
for (const [name, check] of checks) await attempt(name, check)
if (failed) {
  console.error(`Failed ${failed} of ${total} fuzz checks with SEED=${seed}`)
  process.exitCode = 1
} else console.log('Passed ' + total + ' fuzz checks')
