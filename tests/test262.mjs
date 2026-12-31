// Run Test262 variants with the checkout's own assertion and include files.
import { execFileSync, spawn } from 'node:child_process'
import { once } from 'node:events'
import { existsSync, readdirSync, readFileSync, realpathSync, statSync } from 'node:fs'
import { constants } from 'node:os'
import { basename, join, relative, resolve, sep } from 'node:path'
import { createInterface } from 'node:readline'

const build = join(import.meta.dirname, '..', 'build')
const cpu = ['x64', 'x86_64'].includes(process.env.ARCH || process.arch) ? 'x64' : 'arm64'
const output = join(build, cpu + (process.env.NO_INTL ? '-no-intl' : '') + (process.env.CHECK ? '-check' : ''))

const engine = join(output, 'test262')
const checkout = join(import.meta.dirname, 'TEST262')
const root = join(checkout, 'test')
const groups = process.argv.slice(2)

if (!existsSync(root)) {
  execFileSync('git', ['clone', '--depth', '1', '-c', 'core.autocrlf=false', 'https://github.com/tc39/test262.git', checkout], { stdio: 'inherit' })
}

const files = new Set()
for (const group of groups.length ? groups : ['.']) {
  const target = resolve(root, group)
  const stat = statSync(target, { throwIfNoEntry: false })
  if (stat?.isFile()) {
    files.add(target)
    continue
  }
  const selected = []
  const pending = stat?.isDirectory() ? [target] : []
  while (pending.length) {
    const dir = pending.pop()
    for (const entry of readdirSync(dir, { withFileTypes: true })) {
      if (entry.isDirectory()) pending.push(join(dir, entry.name))
      else if (entry.isFile()) {
        const file = join(dir, entry.name)
        // Some tests have front matter but no .js extension.
        if (entry.name.endsWith('.js') || entry.name.includes('_FIXTURE') ||
            readFileSync(file).includes('/*---')) selected.push(file)
      }
    }
  }
  if (!selected.length) {
    console.error('No tests in ' + target)
    process.exit(1)
  }
  for (const file of selected.sort()) if (!process.env.NO_INTL || !relative(root, file).includes('intl402')) files.add(file)
}

const host = `console.log = function log() {};
Object.defineProperty(globalThis, "print", {
  value: (function(write, string) {
    return function print(message) { write(string(message)) }
  })(globalThis.print, String),
  writable: true, configurable: true
});
Object.defineProperty(globalThis, "$262", {
  writable: true, configurable: true,
  value: (function(transfer, detached) {
    return {
      global: globalThis,
      agent: globalThis.agent,
      AbstractModuleSource: globalThis.AbstractModuleSource,
      IsHTMLDDA: globalThis.IsHTMLDDA,
      createRealm: globalThis.createRealm,
      evalScript: globalThis.evalScript,
      gc: globalThis.gc,
      detachArrayBuffer: function(buffer) { if (!detached(buffer)) transfer(buffer, 0) }
    }
  })(Function.prototype.call.bind(ArrayBuffer.prototype.transfer),
     Function.prototype.call.bind(Object.getOwnPropertyDescriptor(ArrayBuffer.prototype, "detached").get))
});
delete globalThis.AbstractModuleSource;
delete globalThis.gc;
globalThis.$262;
`

const harness = realpathSync.native(resolve(checkout, 'harness'))
// The host compares paths with slashes.
const native = path => realpathSync.native(path).replaceAll(sep, '/')
const directory = native(root)
const helpers = new Map()
const setup = Buffer.from(host)
const base = Buffer.concat([setup, helper('assert.js'), helper('sta.js')])
const prefixes = new Map()
const strict = Buffer.from('"use strict";\n')
const empty = Buffer.alloc(0)

function helper(name) {
  if (!helpers.has(name)) {
    const path = realpathSync.native(resolve(harness, name))
    if (!path.startsWith(harness + sep)) throw Error(name)
    helpers.set(name, Buffer.concat([readFileSync(path), Buffer.from('\n')]))
  }
  return helpers.get(name)
}

function items(meta, key) {
  const field = new RegExp('^' + key + String.raw`:[ \t]*(?:\[([^\]]*)\]|((?:\n[ \t]+-[ \t]+[^\n]+)+))`, 'm').exec(meta)
  if (!field) return []
  const values = field[1] !== undefined ? field[1].split(',') :
    Array.from(field[2].matchAll(/-\s+(\S+)/g), match => match[1])
  return values.filter(v => v.trim()).map(v => v.replace(/^[\s'"]+|[\s'"]+$/g, ''))
}

const counts = { fixtures: 0, modules: 0, async: 0, positive: 0, parse: 0, runtime: 0,
  resolution: 0, modulePassed: 0, asyncPassed: 0 }

// Workers pull files as they finish. Preserve file order for diagnostics.
const queue = [...files].entries()
const errors = []
const rejections = []
async function run() {
  let worker
  try {
    for (const [index, file] of queue) {
      if (basename(file).includes('_FIXTURE')) {
        counts.fixtures++
        continue
      }
      const report = (...details) => errors.push([index, relative(root, file), ...details])
      let source = readFileSync(file)
      const start = source.indexOf('/*---') + 5
      const end = source.indexOf('---*/', start)
      if (start < 5 || end <= start) {
        report('harness error missing metadata')
        continue
      }
      const meta = source.toString('utf8', start, end).replace(/\r\n?/g, '\n')
      const flags = items(meta, 'flags')
      let phase = 'positive', expected
      if (/^negative:/m.test(meta)) {
        phase = /^\s+phase:\s*(\w+)/m.exec(meta)?.[1]
        expected = /^\s+type:\s*(\w+)/m.exec(meta)?.[1]
        if (!['parse', 'resolution', 'runtime'].includes(phase) || !expected) {
          report('harness error invalid negative metadata')
          continue
        }
      }
      const module = flags.includes('module') || phase === 'resolution'
      const asyncTest = flags.includes('async') && phase !== 'parse'
      if (module) counts.modules++
      if (asyncTest) counts.async++
      let prefix = phase === 'parse' ? empty : setup
      if (!flags.includes('raw') && phase !== 'parse') {
        const names = items(meta, 'includes')
        if (asyncTest) names.unshift('doneprintHandle.js')
        const key = names.join('\n')
        try {
          if (!prefixes.has(key)) {
            prefixes.set(key, names.length ? Buffer.concat([base, ...names.map(helper)]) : base)
          }
          prefix = prefixes.get(key)
        } catch (error) {
          report('harness error', error.message)
          continue
        }
      }
      // Preserve the original source bytes, escaping only NUL for the C API.
      if (source.includes(0)) source = Buffer.from(source.toString('latin1').replaceAll('\0', '\xc0\x80'), 'latin1')
      let hashbang = 0
      if (source[0] === 35 && source[1] === 33) {
        hashbang = source.indexOf(10) + 1
        if (!hashbang) {
          source = Buffer.concat([source, Buffer.from('\n')])
          hashbang = source.length
        }
      }
      const modes = module ? ['module'] : flags.includes('onlyStrict') ? ['strict'] :
        flags.includes('raw') || flags.includes('noStrict') ? ['default'] : ['default', 'strict']
      const name = Buffer.from(native(file))
      let check = phase === 'parse' || phase === 'resolution' ? 1 : asyncTest ? 2 : 0
      if (module) check |= 4
      if (flags.includes('CanBlockIsFalse')) check |= 8
      for (const mode of modes) {
        const body = mode === 'strict' ?
          Buffer.concat([source.subarray(0, hashbang), strict, source.subarray(hashbang)]) : source
        if (Math.max(body.length, prefix.length) > 32 * 1024 * 1024) {
          report(mode, phase, 'unsupported input')
          continue
        }
        if (!worker) {
          const child = spawn(engine, [directory, host], { stdio: ['pipe', 'ignore', 'pipe'] })
          // A crash or native timeout closes stdin. Use the exit signal for the report.
          child.stdin.on('error', error => {
            if (!['EPIPE', 'ECONNRESET'].includes(error.code)) throw error
          })
          const lines = createInterface({ input: child.stderr })
          worker = { child, replies: lines[Symbol.asyncIterator](), exit: once(child, 'close') }
        }
        const input = worker.child.stdin
        input.cork()
        input.write([check, body.length, prefix.length, name.length].join(' ') + '\n')
        input.write(body)
        input.write(prefix)
        input.write(name)
        input.uncork()
        let { value: reply, done } = await worker.replies.next()
        if (done) {
          const [code, signal] = await worker.exit
          worker = null
          report(mode, phase, signal === 'SIGALRM' || code === 142 ? 'timeout' : 'exit ' + (signal ? -constants.signals[signal] : code))
          continue
        }
        const unhandled = /^unhandled (\d+) /.exec(reply)
        if (unhandled) {
          rejections.push([index, relative(root, file), mode, Number(unhandled[1])])
          reply = reply.slice(unhandled[0].length)
        }
        let ok
        if (phase === 'parse') ok = expected === 'SyntaxError' && reply.startsWith('compile -1 ')
        else if (phase === 'resolution') ok = expected === 'SyntaxError' && reply.startsWith('compile -6 ')
        else if (phase === 'runtime') ok = reply === 'run -2 ' + expected ||
          (expected === 'ReferenceError' && reply === 'run -4') || (expected === 'TypeError' && reply === 'run -5')
        else ok = reply === (asyncTest ? 'async Test262:AsyncTestComplete' : 'run 0')
        if (!ok) report(mode, phase, reply)
        else {
          counts[phase]++
          if (module) counts.modulePassed++
          if (asyncTest) counts.asyncPassed++
        }
      }
    }
  } finally {
    if (worker) {
      worker.child.stdin.end()
      await worker.exit
    }
  }
}
const jobs = Number(process.env.TEST262_JOBS || 4)
if (!Number.isSafeInteger(jobs) || jobs < 1) throw Error('Invalid TEST262_JOBS')
await Promise.all(Array.from({ length: Math.min(jobs, files.size) }, run))
errors.sort((a, b) => a[0] - b[0])
for (const [, ...message] of errors) console.log(...message)
const failed = errors.length

console.log('Files ' + files.size + ' including ' + counts.fixtures + ' fixtures')
console.log('Passed variants ' + counts.positive + ' positive, ' + counts.parse + ' parse rejections, ' +
  counts.runtime + ' runtime errors. Failed ' + failed)
console.log('Async files ' + counts.async + ', passing async variants ' + counts.asyncPassed)
if (rejections.length) {
  console.log('Unhandled rejections in ' + rejections.length + ' variants (diagnostic only)')
  if (process.env.TEST262_REJECTIONS)
    for (const [, path, mode, count] of rejections.sort((a, b) => a[0] - b[0]))
      console.log('  unhandled', count, path, mode)
}
console.log('Module files ' + counts.modules + ', passing ' + counts.modulePassed +
  ' including ' + counts.resolution + ' resolution errors')
const passed = counts.positive + counts.parse + counts.runtime + counts.resolution
console.log('Passed ' + passed + ' of ' + (passed + failed) + ' variants')
process.exitCode = failed || !passed ? 1 : 0
