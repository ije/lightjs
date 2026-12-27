// The order of jobs: async generators, for await, combinators, thenables and await using.
export default function (r) {
  // V8 doesn't await the value of return() in yield*.
  const star = r.chance(0.5)
  const value = d => r.any(
    () => String(r.int(9)), () => String(r.int(9)),
    () => `Promise.resolve(${r.int(9)})`, () => `Promise.reject(${r.int(9)})`, () => `later(${r.int(5)}, ${r.int(9)})`,
    () => `{then(f, g) { log('then'); ${r.pick(['f', 'g'])}(${d ? value(d - 1) : 1}); ${r.pick(['', 'f(2);', 'throw 3;'])} }}`,
    () => `{get then() { log('get then'); ${r.pick(['throw 5', 'return undefined', 'return f => f(6)'])} }}`,
    () => d ? `Promise.${r.pick(['all', 'race', 'any', 'allSettled'])}([${r.times(r.int(4), () => value(d - 1)).join(', ')}])` : '0',
    () => d ? `run(async () => { ${statement(d - 1, 'async')} return ${value(d - 1)} })` : '1')
  const source = d => r.any(() => `gen(${r.int(4)})`, () => `[${r.times(r.int(4), () => value(d - 1)).join(', ')}]`, () => `sync(${r.int(4)})`)
  function statement(d, kind) {
    const next = () => d > 0 ? statement(d - 1, kind) : `log(${r.int(100)});`
    d = Math.max(d, 1)
    return r.any(
      () => `log(${r.int(100)});`,
      () => `log(await ${value(d - 1)});`,
      () => `log(await ${value(d - 1)});`,
      () => kind === 'generator' ? `log(yield ${value(d - 1)});` : `await 0; ${next()}`,
      () => kind === 'generator' && star ? `log(yield* ${source(d)});` : `${next()} ${next()}`,
      () => `try { ${next()} ${next()} } catch (e) { log('caught', e) } finally { ${next()} }`,
      () => `for await (const x of ${source(d)}) { log(x); ${next()} ${r.pick(['', 'break;', 'if (x) continue;'])} }`,
      () => `if (total % ${1 + r.int(4)}) throw ${r.int(50)};`,
      () => kind === 'generator' && r.chance(0.4) ? `if (total % ${1 + r.int(4)}) return ${value(d - 1)};` : next(),
      () => `{ await using u = {async [Symbol.asyncDispose]() { log('dispose'); ${r.pick(['', 'await 0;', 'throw 7;'])} }}; ${next()} }`,
      () => `{ using u = {[Symbol.dispose]() { log('dispose'); ${r.pick(['', 'throw 8;'])} }}; ${next()} }`,
      () => `${value(d - 1)}${r.pick(['', ''])};`.replace(/^\{(.*)\};$/s, '({$1});'))
  }
  const body = (n, kind) => r.times(n, () => statement(2, kind)).join('\n')
  const chain = () => `.${r.any(() => `then(v => { log('t', v); return ${value(1).replace(/^\{(.*)\}$/s, '({$1})')} })`, () => `catch(e => { log('c', e) })`, () => `finally(() => { log('f'); ${r.pick(['', 'throw 9', 'return later(1, 2)'])} })`)}`
  const tasks = r.times(4, () => r.any(
    () => `watch(run(async () => { ${body(3, 'async')} }));`,
    () => `watch(run(async () => { ${body(3, 'async')} }));`,
    () => `watch(Promise.resolve(${value(1)})${r.times(1 + r.int(4), chain).join('')});`,
    () => `{ const g = own(); ${r.times(5, () => `watch(g.${r.pick(['next', 'next', 'next', star ? 'next' : 'return', 'throw'])}(${value(1)}));`).join(' ')} }`,
    () => `{ const g = own(); watch(run(async () => { for await (const x of g) { log('x', x); ${star ? '' : `if (total % ${2 + r.int(5)} === 0) break`} } })); }`))
  return `let total = 0;
const plain = (v, d = 0) => v instanceof Error ? [v.name, v.errors && plain(v.errors), v.error && plain(v.error), v.suppressed && plain(v.suppressed)] : v && typeof v === 'object' ? d > 3 ? 0 : Array.isArray(v) ? v.map(x => plain(x, d + 1)) : Object.keys(v).map(k => k === 'then' ? k : [k, plain(v[k], d + 1)]) : v;
const log = (...v) => { if (total++ < 300) show(...v.map(x => plain(x))) };
const run = f => f();
const later = async (n, v) => { while (n--) await 0; return v };
const watch = p => p.then(v => log('done', v), e => log('failed', e));
async function* gen(n) { try { for (let i = 0; i < n; i++) yield i } finally { log('end') } }
function* sync(n) { try { for (let i = 0; i < n; i++) yield i & 1 ? i : Promise.resolve(i) } finally { log('sync end') } }
async function* own() { ${body(4, 'generator')} }
${tasks.join('\n')}
log('main');
`
}
