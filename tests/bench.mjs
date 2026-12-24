// JavaScript Zoo runs each Octane benchmark as a standalone script.
import { execFileSync, spawnSync } from 'node:child_process'
import { closeSync, existsSync, mkdirSync, openSync, readFileSync, writeFileSync } from 'node:fs'
import { join } from 'node:path'

const revision = 'a17d4e0aabe52719fab1074f4b566d16d08a563c'
const dir = process.env.BENCH_DIR || join('build', 'javascript-zoo', revision)
const v8v7 = ['richards', 'deltablue', 'crypto', 'raytrace', 'earley-boyer', 'regexp', 'splay', 'navier-stokes']
const octane = [...v8v7, 'pdfjs', 'mandreel', 'gbemu', 'code-load', 'box2d', 'zlib', 'typescript']
const groups = process.argv.slice(3).map(name => name.replace(/\.js$/, ''))
const isV8 = groups.length === 1 && groups[0] === 'v8-v7'
const tests = isV8 ? v8v7 : groups.length ? [...new Set(groups)] : octane
for (const test of tests) {
  if (!octane.includes(test)) throw new Error(`Unknown benchmark: ${test}`)
}

if (!process.env.BENCH_DIR) {
  mkdirSync(dir, { recursive: true })
  await Promise.all(tests.map(async test => {
    const file = join(dir, test + '.js')
    if (existsSync(file)) return
    console.log('Downloading', test + '.js')
    const url = `https://raw.githubusercontent.com/ivankra/javascript-zoo/${revision}/bench/${test}.js`
    const response = await fetch(url, { signal: AbortSignal.timeout(180000) })
    if (!response.ok) throw new Error(`${url}: HTTP ${response.status}`)
    writeFileSync(file, new Uint8Array(await response.arrayBuffer()))
  }))
}

const repeats = Number(process.env.BENCH_RUNS ?? 1)
if (!Number.isSafeInteger(repeats) || repeats < 1 || repeats % 2 === 0) throw new Error('BENCH_RUNS must be a positive odd integer')
const engines = { lightjs: process.argv[2] }
if (process.env.BENCH_COMPARE) {
  engines.old = process.env.BENCH_OLD || process.argv[2] + '-old'
  if (!existsSync(engines.old)) throw new Error('Set BENCH_OLD to a saved benchmark executable')
}
if (process.env.BENCH_X64) engines.x64 = process.env.BENCH_X64
const native = Object.keys(engines).length
engines.node = process.execPath
if (spawnSync('bun', ['-v']).status === 0) engines.bun = 'bun'
const names = Object.keys(engines)
const options = { encoding: 'utf8', timeout: 180000 }
// Run in global scope on both Node and Bun. Some tests use top-level this.
const args = ['-e', 'require("node:vm").runInThisContext(require("node:fs").readFileSync(0, "utf8"))']

function row(label, values) {
  if (process.env.BENCH_COMPARE) {
    const ratio = values[0] / values[native]
    values = [...values, label === 'Benchmark' ? 'lightjs/node' : Number.isFinite(ratio) ? ratio.toFixed(3) : '']
  }
  console.log(label.padEnd(22), ...values.map(value => String(value).padStart(14)))
}

for (const name of names.slice(native)) console.log(name, execFileSync(engines[name], ['-v'], options).trim())
if (repeats > 1) console.log('Median of', repeats, 'runs')
console.log(isV8 ? 'V8 v7' : 'Octane', 'scores (higher is better)')
row('Benchmark', names)
const sums = names.map(() => 0)
const counts = names.map(() => 0)
let common = 0, total = 0
for (const test of tests) {
  const file = join(dir, test + '.js')
  const input = readFileSync(file, 'utf8')
  const name = input.match(/new BenchmarkSuite\(['"]([a-zA-Z0-9]+)['"]/)?.[1]
  if (!name) throw new Error(`No BenchmarkSuite in ${file}`)
  const scores = [name]
  if (!isV8 && (name === 'Splay' || name === 'Mandreel')) scores.push(name + 'Latency')
  const runs = Array.from({ length: repeats }, () => names.map((engine, i) => {
    const fd = openSync(file, 'r')
    try {
      return spawnSync(engines[engine], i < native ? [] : args, {
        ...options, stdio: [fd, 'pipe', 'pipe']
      })
    } finally {
      closeSync(fd)
    }
  }))
  for (const score of scores) {
    const values = names.map((_, i) => {
      const samples = []
      for (const round of runs) {
        const run = round[i]
        if (run.error) return run.error.code
        if (run.status !== 0) return run.signal || run.stderr.trim().split('\n')[0].slice(0, 14) || 'failed'
        const line = run.stdout.split('\n').find(line => line.startsWith(score + ': '))
        if (!line) return 'missing'
        const value = line.slice(score.length + 2)
        if (!Number.isFinite(+value) || +value <= 0) return value.match(/^\w*Error/)?.[0] || 'invalid'
        samples.push(+value)
      }
      counts[i]++
      return samples.sort((a, b) => a - b)[Math.floor(repeats / 2)]
    })
    row(score, values)
    total++
    if (values.every(Number.isFinite)) {
      common++
      values.forEach((value, i) => sums[i] += Math.log(value))
    }
  }
}

// Compare the same set of scores even when an engine fails a test.
row('Scores', counts.map(count => `${count}/${total}`))
if (common > 1) row(`Geomean (${common} shared)`, sums.map(sum => Math.exp(sum / common).toFixed(1)))
if (common !== total) process.exitCode = 1
