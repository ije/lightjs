// Run random programs and compare their output with V8, which runs them in Node.js.
//   node tests/fuzz.mjs [generator[:seed]]...
// Each file in tests/fuzz exports a function that turns a Random into a program.
import { spawn } from 'node:child_process'
import { once } from 'node:events'
import { mkdirSync, readdirSync, writeFileSync } from 'node:fs'
import { join, relative } from 'node:path'
import { setFlagsFromString } from 'node:v8'
import vm from 'node:vm'
import { isMainThread, parentPort, Worker, workerData } from 'node:worker_threads'

const cpu = ['x64', 'x86_64'].includes(process.env.ARCH || process.arch) ? 'x64' : 'arm64'
const build = join(import.meta.dirname, '..', 'build')
const engine = join(build, cpu, 'fuzz')
const V8_TIMEOUT = 1000 // ms. Programs that take longer are skipped.
const TIMEOUT = 10 // seconds for LightJS
const REDUCE_TIME = 15000 // ms

// Print any value without text that depends on the engine.
const prelude = `const show = (print => {
  const text = (v, d) => {
    // The engine keeps 1 MiB of output.
    if (typeof v === 'string') return v.length < 20000 ? JSON.stringify(v) : JSON.stringify(v.slice(0, 2000) + v.slice(-2000)) + v.length
    if (typeof v === 'bigint') return v + 'n'
    if (typeof v === 'function') return 'function'
    if (v === null || typeof v !== 'object') return Object.is(v, -0) ? '-0' : String(v)
    if (v instanceof Error) return v.name
    if (v === globalThis) return 'global' // The order of its keys is free.
    if (d > 3) return '...'
    if (Array.isArray(v) || ArrayBuffer.isView(v)) {
      const items = []
      for (let i = 0; i < v.length && i < 40; i++) items.push(i in v ? text(v[i], d + 1) : 'hole')
      return v.length + '[' + items.join() + ']'
    }
    return '{' + Reflect.ownKeys(v).map(k => String(k) + ':' + text(v[k], d + 1)).join() + '}'
  }
  return (...values) => print(values.map(v => text(v, 0)).join(' '))
})(print);
`

class Random {
  constructor(seed) {
    this.state = seed >>> 0
    this.names = 0
  }
  next() {
    this.state = this.state + 0x6d2b79f5 | 0
    let t = Math.imul(this.state ^ this.state >>> 15, 1 | this.state)
    t = t + Math.imul(t ^ t >>> 7, 61 | t) ^ t
    return ((t ^ t >>> 14) >>> 0) / 4294967296
  }
  // An integer from 0 to n - 1
  int(n) { return Math.floor(this.next() * n) }
  chance(p) { return this.next() < p }
  pick(list) { return list[this.int(list.length)] }
  // Call one of the functions.
  any(...list) { return this.pick(list)() }
  times(n, f) { return Array.from({ length: n }, (_, i) => f(i)) }
  name(prefix) { return prefix + this.names++ }
}

function runV8(source) {
  let text = ''
  const print = (...values) => { text += values.join(' ') + '\n' }
  try {
    vm.runInNewContext(source, { print }, { timeout: V8_TIMEOUT, microtaskMode: 'afterEvaluate' })
  } catch (error) {
    if (error?.code === 'ERR_SCRIPT_EXECUTION_TIMEOUT') return null
    text += 'uncaught\n'
  }
  return text
}

class Engine {
  start() {
    this.child = spawn(engine, [String(TIMEOUT)], { stdio: ['pipe', 'pipe', 'ignore'] })
    // A crash closes stdin. The signal goes into the report.
    this.child.stdin.on('error', error => {
      if (!['EPIPE', 'ECONNRESET'].includes(error.code)) throw error
    })
    this.exit = once(this.child, 'close')
    this.chunks = this.child.stdout[Symbol.asyncIterator]()
  }
  async run(source) {
    if (!this.child) this.start()
    const body = Buffer.from(source)
    this.child.stdin.write(Buffer.concat([Buffer.from(body.length + '\n'), body]))
    let data = Buffer.alloc(0), end = -1, status = 0
    while (end < 0 || data.length < end) {
      const { value, done } = await this.chunks.next()
      if (done) {
        const [code, signal] = await this.exit
        this.child = null
        return signal === 'SIGALRM' || code === 142 ? 'timeout\n' : 'exit ' + (signal ?? code) + '\n'
      }
      data = Buffer.concat([data, value])
      const line = end < 0 ? data.indexOf(10) : -1
      if (line < 0) continue
      const [first, size] = data.toString('latin1', 0, line).split(' ').map(Number)
      status = first
      data = data.subarray(line + 1)
      end = size
    }
    return data.toString() + (status ? 'uncaught\n' : '')
  }
  async stop() {
    if (!this.child) return
    this.child.stdin.end()
    await this.exit
  }
}

// Return undefined if the engines agree or V8 takes too long.
async function difference(lightjs, source) {
  const expected = runV8(prelude + source)
  if (expected === null) return
  const actual = await lightjs.run(prelude + source)
  if (actual === expected) return
  const a = expected.split('\n'), b = actual.split('\n')
  let i = 0
  while (a[i] === b[i]) i++
  return { expected: a[i], actual: b[i] }
}

// Remove statements and blocks as long as the outputs differ.
async function reduce(lightjs, source) {
  const uncaught = source => runV8(prelude + source)?.endsWith('uncaught\n')
  const allowed = uncaught(source)
  const end = Date.now() + REDUCE_TIME
  let parts = source.split(/(?<=[\n{};])/)
  const keep = async rest => {
    const text = rest.join('')
    if (Date.now() > end || !await difference(lightjs, text) || !allowed && uncaught(text)) return false
    parts = rest
    return true
  }
  for (let last = 0; last !== parts.length && Date.now() < end;) {
    last = parts.length
    for (let size = last >> 1; size; size >>= 1) {
      for (let i = 0; i < parts.length && Date.now() < end;) if (!await keep(parts.toSpliced(i, size))) i += size
    }
    for (let i = 0; i < parts.length && Date.now() < end; i++) {
      if (!parts[i].endsWith('{')) continue
      let j = i, depth = 1
      while (depth && ++j < parts.length) depth += parts[j].endsWith('{') ? 1 : /}[;\n]?$/.test(parts[j]) ? -1 : 0
      if (!await keep(parts.toSpliced(i, j - i + 1))) await keep(parts.toSpliced(j, 1).toSpliced(i, 1))
    }
  }
  return parts.join('')
}

async function work({ tasks, first, step, end }) {
  process.on('unhandledRejection', () => {}) // of the programs
  const lightjs = new Engine()
  const generators = await Promise.all(tasks.map(t => import(`./fuzz/${t.name}.mjs`)))
  let programs = 0
  for (let i = first; Date.now() < end; i += step) {
    const { name, seed, once } = tasks[i % tasks.length]
    if (once && i >= tasks.length) break
    const at = once ? seed : (seed + i) >>> 0
    const source = generators[i % tasks.length].default(new Random(at))
    programs++
    if (!await difference(lightjs, source)) continue
    const reduced = await reduce(lightjs, source)
    parentPort.postMessage({ name, seed: at, source: prelude + reduced, ...await difference(lightjs, reduced) })
  }
  await lightjs.stop()
  parentPort.postMessage({ programs })
}

function setting(name, value) {
  const n = Number(process.env[name] ?? value)
  if (!Number.isSafeInteger(n) || n < 0) throw new Error('Invalid ' + name)
  return n
}

async function main() {
  const known = readdirSync(join(import.meta.dirname, 'fuzz')).filter(f => f.endsWith('.mjs')).map(f => f.slice(0, -4))
  const base = setting('FUZZ_SEED', Date.now() % 1e9)
  const args = process.argv.slice(2)
  const tasks = (args.length ? args : known).map(arg => {
    const [name, seed] = arg.split(':')
    if (!known.includes(name) || seed && !/^\d+$/.test(seed)) throw new Error('Unknown generator: ' + arg)
    return { name, seed: seed ? Number(seed) : base, once: !!seed }
  })
  const jobs = Math.max(1, setting('FUZZ_JOBS', 4))
  const end = Date.now() + setting('FUZZ_SECONDS', 30) * 1000
  const directory = join(build, 'fuzz')
  mkdirSync(directory, { recursive: true })
  let programs = 0, failed = 0
  await Promise.all(Array.from({ length: jobs }, async (_, first) => {
    const worker = new Worker(import.meta.filename, { workerData: { tasks, first, step: jobs, end } })
    worker.on('message', m => {
      if (m.programs !== undefined) {
        programs += m.programs
        return
      }
      failed++
      const file = join(directory, `${m.name}-${m.seed}.js`)
      writeFileSync(file, m.source)
      console.log(`${m.name}:${m.seed} ${relative(process.cwd(), file)}`)
      console.log('  V8       ' + String(m.expected).slice(0, 200))
      console.log('  LightJS  ' + String(m.actual).slice(0, 200))
    })
    await once(worker, 'exit')
  }))
  console.log(`Seed ${base}. ${programs} programs, ${failed} with other results than V8`)
  process.exitCode = failed || !programs ? 1 : 0
}

// Maglev in V8 14 gives a hot loop with codePointAt and at() another result in some runs.
setFlagsFromString('--no-maglev')
if (isMainThread) await main()
else await work(workerData)
