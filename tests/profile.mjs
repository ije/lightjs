// Profile Octane tests or script files: node tests/profile.mjs OUT NAME|FILE...
import { execFileSync, spawnSync } from 'node:child_process'
import { existsSync, mkdirSync, openSync, closeSync, readdirSync, readFileSync, rmSync, writeFileSync } from 'node:fs'
import { basename, join } from 'node:path'

const [out, ...inputs] = process.argv.slice(2)
if (!inputs.length) throw new Error("Use make profile GROUPS='richards path/to/file.js'")
const top = Number(process.env.TOP ?? 15)
const src = join(import.meta.dirname, '../src')
const x64 = readFileSync(join(out, 'engine.o')).readUInt32LE(4) === 0x1000007
const target = ['-arch', x64 ? 'x86_64' : 'arm64']
const run = (command, args) => execFileSync(command, args, { encoding: 'utf8', maxBuffer: 1 << 30 })

const ops = [...readFileSync(join(src, 'ops.inc'), 'utf8').matchAll(/^  \\row OP_([\w+]+)/gm)].map(m => m[1])

function zoo(name) {
  let dir = process.env.BENCH_DIR
  if (!dir) {
    const root = join('build', 'javascript-zoo')
    const revision = existsSync(root) && readdirSync(root).find(entry => /^[0-9a-f]{40}$/.test(entry))
    dir = revision ? join(root, revision) : root
  }
  const file = join(dir, name + '.js')
  if (!existsSync(file)) {
    console.error(`No ${file}. Run make bench GROUPS=${name} first`)
    process.exit(1)
  }
  return file
}

// Return a lookup from an address to its source line and nearest label.
const sources = new Map()
function lineTable(object, anchor) {
  const symbol = run('nm', [object]).match(new RegExp(`^(\\w+) T _${anchor}$`, 'm'))
  const names = {}, rows = []
  let file
  for (const line of run('dwarfdump', ['--debug-line', object]).split('\n')) {
    let m
    if (m = line.match(/^file_names\[\s*(\d+)\]/)) file = +m[1]
    else if (m = line.match(/^\s+name: "(.*)"/)) names[file] = basename(m[1])
    else if (m = line.match(/^0x(\w+)\s+(\d+)\s+\d+\s+(\d+)(.*)/))
      rows.push([parseInt(m[1], 16), names[m[3]], +m[2], m[4].includes('end_sequence')])
  }
  rows.sort((a, b) => a[0] - b[0])
  return (pc, base) => {
    const address = pc - base + parseInt(symbol[1], 16)
    let low = 0, high = rows.length
    while (low < high) {
      const middle = (low + high) >> 1
      if (rows[middle][0] <= address) low = middle + 1
      else high = middle
    }
    const row = rows[low - 1]
    if (!row || low === rows.length || row[3]) return
    const [, name, line] = row
    if (!sources.has(name)) sources.set(name, readFileSync(join(src, name), 'utf8').split('\n'))
    const text = sources.get(name)
    let label = name
    for (let i = line - 1; i >= 0; i--) {
      const m = text[i].match(/^([A-Za-z_]\w*):/)
      if (m) {
        label = m[1]
        break
      }
    }
    return { file: name, line, label, text: text[line - 1].trim() }
  }
}
const engine = lineTable(join(out, 'engine.o'), 'js_compile')
const wasm = lineTable(join(out, 'wasm_engine.o'), 'js_wasm_parse')

function kindOf(file) {
  if (/^gc/.test(file)) return 'gc'
  if (/^interp/.test(file)) return 'interpreter'
  if (/^(jit|opt|ssa|num_)/.test(file)) return 'jit compiler'
  if (/^(parser|gen|compile|scanner|js_compile|scope)/.test(file)) return 'compiler'
  return 'runtime'
}

const add = (map, key, n = 1) => map.set(key, (map.get(key) ?? 0) + n)
const sorted = map => [...map].sort((a, b) => b[1] - a[1])

function report(input) {
  const file = /[./]/.test(input) ? input : zoo(input)
  const name = basename(file, '.js')
  const dir = join(out, 'profiles', name)
  rmSync(dir, { recursive: true, force: true })
  mkdirSync(dir, { recursive: true })
  const log = join(dir, 'log'), fd = openSync(file, 'r')
  const child = spawnSync(join(out, 'runner'), ['profile', log], { stdio: [fd, 'pipe', 'inherit'], encoding: 'utf8', maxBuffer: 1 << 30 })
  closeSync(fd)
  writeFileSync(join(dir, 'stdout'), child.stdout ?? '')
  if (child.status !== 0) {
    console.error(`${name} failed: ${child.error ?? child.signal ?? 'status ' + child.status}`)
    process.exitCode = 1
    return
  }

  const source = readFileSync(file), blocks = [], samples = [], events = new Map(), evalText = new Map()
  const base = {}
  const data = readFileSync(log)
  for (let p = 0; p < data.length;) {
    const end = data.indexOf(10, p)
    const [kind, ...f] = data.toString('latin1', p, end).split(' ')
    p = end + 1
    if (kind === 'code') {
      const block = { id: blocks.length, at: +f[0], kind: f[1], fn: f[2], start: +f[3], size: +f[4], code: data.subarray(p, p += +f[4]), hits: new Map(), n: 0 }
      const text = data.toString('utf8', p, p += +f[5])
      if (f[2].length > 15) evalText.set(f[2], text)
      blocks.push(block)
    } else if (kind === 'pc') samples.push([+f[0], f[1], f.slice(2).join(' ')])
    else if (kind === 'engine' || kind === 'wasm') base[kind] = +f[0]
    else {
      if (!events.has(f[0])) events.set(f[0], new Map())
      add(events.get(f[0]), `${kind} ${ops[f[1]] ?? '?'}@${f[2]}`)
    }
  }

  const none = String(2n ** 64n - 1n)
  const describe = fn => {
    if (fn === none) return '(no JS frame)'
    let text = evalText.get(fn), place = 'eval'
    if (fn.length <= 15) {
      const at = +fn, lineStart = at && source.lastIndexOf(10, at - 1) + 1
      let line = 1
      for (let i = source.indexOf(10); i >= 0 && i < at; i = source.indexOf(10, i + 1)) line++
      place = `${line}:${at - lineStart + 1}`
      // Show what comes before an anonymous function on its line.
      text = source.subarray(Math.max(lineStart, at - 40), at + 60).toString()
    }
    return `${place} ${(text ?? '').replace(/\s+/g, ' ').trim().slice(0, 70)}`
  }

  const kinds = new Map(), functions = new Map(), labels = new Map(), lines = new Map()
  let published = 0
  samples.forEach(([pc, frame, symbol], i) => {
    while (published < blocks.length && blocks[published].at <= i) published++
    // Later code can reuse the address of freed code.
    let block
    for (let j = published - 1; j >= 0 && !block; j--)
      if (pc >= blocks[j].start && pc < blocks[j].start + blocks[j].size) block = blocks[j]
    let kind, fn = frame
    if (block) {
      kind = block.kind.replace('-loop', '')
      if (block.kind !== 'regexp' && block.kind !== 'wasm') fn = block.fn
      block.n++
      add(block.hits, pc - block.start)
    } else {
      const inWasm = wasm(pc, base.wasm), at = inWasm ?? engine(pc, base.engine)
      kind = at ? inWasm ? 'wasm runtime' : kindOf(at.file) : 'system'
      // An idle run still holds the last frame in K.
      if (!at && /^__(semwait|psynch|ulock_wait)/.test(symbol)) {
        kind = 'waiting'
        fn = none
      }
      const label = at ? `${at.label} (${at.file})` : symbol
      if (!labels.has(label)) labels.set(label, { n: 0, callers: new Map() })
      labels.get(label).n++
      add(labels.get(label).callers, fn)
      if (at) add(lines, `${at.file}:${at.line}  ${at.text}`)
    }
    add(kinds, kind)
    if (!functions.has(fn)) functions.set(fn, new Map())
    add(functions.get(fn), kind)
  })

  const total = samples.length
  const percent = n => (100 * n / total).toFixed(1).padStart(5) + '%'
  const seen = n => n >= total / 1000
  const parts = map => sorted(map).filter(([, n]) => seen(n)).map(([key, n]) => `${key} ${(100 * n / total).toFixed(1)}`).join(', ')
  const print = (title, rows) => rows.length && console.log(`\n${title}\n${rows.join('\n')}`)
  console.log(`== ${name} (${x64 ? 'x64' : 'arm64'}): ${total} samples, ${blocks.length} code blocks`)
  console.log(sorted(kinds).map(([kind, n]) => `${kind} ${(100 * n / total).toFixed(1)}%`).join(', '))

  print('JS functions, with the runtime work they cause', [...functions]
    .map(([fn, map]) => [fn, map, [...map.values()].reduce((a, b) => a + b)])
    .filter(row => seen(row[2])).sort((a, b) => b[2] - a[2]).slice(0, top)
    .map(([fn, map, n]) => {
      const notes = sorted(events.get(fn) ?? new Map()).slice(0, 4).map(([key, n]) => key + (n > 1 ? ` x${n}` : '')).join(', ')
      return `${percent(n)} ${describe(fn)}\n         ${parts(map)}${notes ? `\n         ${notes}` : ''}`
    }))
  print('Engine labels, with their top JS functions', [...labels].filter(([, { n }]) => seen(n)).sort((a, b) => b[1].n - a[1].n).slice(0, top)
    .map(([label, { n, callers }]) => `${percent(n)} ${label} <- ${sorted(callers).slice(0, 3)
      .map(([fn, n]) => `${fn === none ? 'native' : describe(fn).split(' ')[0]} ${(100 * n / total).toFixed(1)}`).join(', ')}`))
  print('Engine lines', sorted(lines).filter(([, n]) => seen(n)).slice(0, top).map(([line, n]) => `${percent(n)} src/${line}`))

  const hot = blocks.filter(block => block.n && seen(block.n)).sort((a, b) => b.n - a.n).slice(0, top)
  print('Machine code', hot.map(block => {
    const path = join(dir, `${block.id}.s`), object = join(dir, 'code.o')
    writeFileSync(path, `.text\n.byte ${[...block.code]}\n`)
    run('clang', [...target, '-c', path, '-o', object])
    // Give the samples in an instruction to its first byte.
    const listing = run('objdump', ['-d', '--no-show-raw-insn', ...x64 ? ['--x86-asm-syntax=intel'] : [], object])
      .split('\n').map(line => line.match(/^\s*([0-9a-f]+):\s*(.*)/)).filter(Boolean)
    const rows = listing.map(([, at, code], i) => {
      const from = parseInt(at, 16), to = i + 1 < listing.length ? parseInt(listing[i + 1][1], 16) : block.size
      let n = 0
      for (let pc = from; pc < to; pc++) n += block.hits.get(pc) ?? 0
      return `${n ? (100 * n / block.n).toFixed(1).padStart(5) : '     '} ${at.padStart(6)}  ${code.replace(/\s+/g, ' ')}`
    })
    const title = `${block.kind} ${/^[rw]/.test(block.kind) ? '' : describe(block.fn)}`.trim()
    writeFileSync(path, `${title}\n${rows.join('\n')}\n`)
    rmSync(object)
    return `${percent(block.n)} ${path}  ${title}, ${block.size} bytes`
  }))
}

inputs.forEach((input, i) => {
  if (i) console.log()
  report(input)
})
