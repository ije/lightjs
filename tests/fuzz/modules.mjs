// Module graphs that Test262 does not reach.
import assert from 'node:assert/strict'
import { mkdtempSync, realpathSync, rmSync, writeFileSync } from 'node:fs'
import { tmpdir } from 'node:os'
import { join } from 'node:path'
import { agents, exec } from './run.mjs'

function graph(files) {
  const dir = realpathSync(mkdtempSync(join(tmpdir(), 'lightjs-modules-')))
  try {
    for (const name in files) writeFileSync(join(dir, name), files[name])
    const path = join(dir, 'main'), size = Buffer.byteLength(files.main)
    return exec([dir], `4 ${size} 1 ${path.length}\n${files.main} ${path}`, { file: agents, timeout: 5000 }).trim()
  } finally {
    rmSync(dir, { recursive: true })
  }
}

export function checks() {
  // Every member of a failed cycle rejects, also one that joined it
  // through a member that had already finished.
  assert.equal(graph({
    main: `for (const m of ['a', 'b', 'c', 'd', 'e', 'f']) await import('./' + m).then(() => print(m), e => print(m, e))`,
    a: `import './b'; import './c'; throw 1`,
    b: `import './a'`,
    c: `import './b'`,
    d: `import './e'; import './f'`,
    e: `import './d'; await 0`,
    f: `import './e'; await 0; throw 2`
  }), 'a 1\nb 1\nc 1\nd 2\ne 2\nf 2')

  // Without "from", an export list only takes binding names.
  assert.equal(graph({
    main: `for (const m of ['a', 'b', 'c', 'd']) await import('./' + m).then(m => print(Object.keys(m)), e => print(e.name))`,
    a: `export default 1; export { default as y }`,
    b: `var x; export { if as y }`,
    c: `export default 1; export { 'default' as y }`,
    d: `export { default as y, default } from './e'`,
    e: `export default 1`
  }), 'SyntaxError\nSyntaxError\nSyntaxError\ndefault,y')

  // Star exports: shared targets, cycles, ambiguous and hidden names.
  const show = names => `for (const m of ${JSON.stringify(names)}) await import('./' + m).then(m => print(Object.keys(m).map(k => k + m[k]).join()), e => print(e.name))`
  assert.equal(graph({
    main: show(['a', 'b', 'd', 'e', 'f', 'g', 'h']),
    a: `export * from './b'; export * from './c'; export let z = 1; export let é = 2; export default 3`,
    b: `export * from './a'; export * from './d'; export let y = 4`,
    c: `export let x = 5, y = 6, z = 7`,
    d: `export * from './d'; export { x as w } from './b'; export { y } from './b'`,
    e: `export * from './a'; export { y } from './c'; export let q = 8; import * as n from './a'`,
    f: `export { y } from './a'`,
    g: `export { u } from './h'`,
    h: `export { u } from './g'`
  }), 'default3,w5,x5,z1,é2\nw5,x5,y4,z1,é2\nw5,y4\nq8,w5,x5,y6,z1,é2\nSyntaxError\nSyntaxError\nSyntaxError')

  // Hot calls between modules that import each other dynamically. A string
  // literal lies right before the first function of its module.
  for (const [end, keys] of [['', 'back'], ['export default "text"', 'back,default'], ['export let q = 1', 'back,q']]) {
    assert.equal(graph({
      main: `const a = await import('./a'), b = await a.load(); print(a.sum, await b.back(300), Object.keys(b))`,
      a: `globalThis.add = x => sum += x; export let sum = 0; export { add }; function add(x) { return globalThis.add(x) } export function load() { return import('./b') }`,
      b: `for (let i = 0; i < 3000; i++) add(i); export async function back(n) { const a = await import('./a'); for (let i = 0; i < n; i++) a.add(1); return a.sum } ${end}`
    }), `4498500 4498800 ${keys}`)
  }

  // These take too long without a table and shared results.
  const list = (n, f) => Array.from({ length: n }, (_, i) => f(i)).join('')
  const diamond = { main: `import { z } from './a0'; print(z)`, a30: 'export let z = 1', b30: 'export let y = 2' }
  for (let i = 0; i < 30; i++) diamond['a' + i] = diamond['b' + i] = `export * from './a${i + 1}'; export * from './b${i + 1}'`
  assert.equal(graph(diamond), '1')
  assert.equal(graph({
    main: `import * as b from './b'; import { w49999 } from './b'; print(b.v49999, w49999, Object.keys(b).length)`,
    a: list(50000, i => `export let v${i}=${i};`),
    b: `export * from './a'; ${list(50000, i => `let u${i}=${i};`)} export { ${list(50000, i => `u${i} as w${i},`)} }`
  }), '49999 49999 100000')
}
