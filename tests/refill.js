// Allocations that fail inside and behind a try. The handler reads locals written just before, and
// drops the data before it allocates.
(function () {
  let ballast = [], out = []
  const fill = () => { try { for (;;) ballast.push(new Array(100000).fill(0)) } catch {} }
  const nothing = () => 0
  function Pair(last, n) { this.last = last; this.n = n }
  const kinds = {
    object(limit) { let n = 0, m = 0, last = null; try { while (n < limit) { m = n * 3; last = {last, n}; n++ } } catch (e) { const x = last.n; last = null; return [e.name, n, m, x] } return [0, n, m, last.n] },
    array(limit) { let n = 0, m = 0, last = null; try { while (n < limit) { m = n * 3; last = [last, n]; n++ } } catch (e) { const x = last[1]; last = null; return [e.name, n, m, x] } return [0, n, m, last[1]] },
    clone(limit) { let n = 0, m = 0, last = null; try { while (n < limit) { m = n * 3; const a = last; last = [1, 2, 3]; last[0] = a; last[1] = n; n++ } } catch (e) { const x = last[1]; last = null; return [e.name, n, m, x] } return [0, n, m, last[1]] },
    closure(limit) { let n = 0, m = 0, last = null; try { while (n < limit) { m = n * 3; const p = last, q = n; last = k => k ? p : q; n++ } } catch (e) { const x = last(0); last = null; return [e.name, n, m, x] } return [0, n, m, last(0)] },
    context(limit) { let n = 0, m = 0, last = null; try { while (n < limit) { m = n * 3; { let p = last, q = n, r = m; last = {f() { return p }, g: () => q + r - r} } n++ } } catch (e) { const x = last.g(); last = null; return [e.name, n, m, x] } return [0, n, m, last.g()] },
    text(limit) { let n = 0, m = 0, last = null, t = 'a text that is long enough for a rope'; try { while (n < limit) { m = n * 3; last = {last, n, s: t + (n & 1 ? 'x' : 'y')}; n++ } } catch (e) { const x = last.n; last = null; return [e.name, n, m, x] } return [0, n, m, last.n] },
    made(limit) { let n = 0, m = 0, last = null; try { while (n < limit) { m = n * 3; last = new Pair(last, n); last.a = new Array(); n++ } } catch (e) { const x = last.n; if (last.last) last.last.last = null; last.last = last = null; return [e.name, n, m, x] } return [0, n, m, last.n] },
    // Not protected, but the last saved pc is in the range of the try.
    behind(limit) {
      const f = limit => { let n = 0, last = null; while (n < limit) { try { nothing() } catch { return ['wrong handler'] } last = {last, n, s: 'a text that is long enough for a rope' + (n & 1 ? 'x' : 'y'), a: [n]}; const g = () => last; last.g = g; n++ } return [0, n, (n - 1) * 3, last.n] }
      let r = 0
      try { r = f(limit) } catch (e) { return [e.name, 1, 0, 0] }
      return r
    },
    // A nested range: the inner handler ends before the allocation.
    nested(limit) {
      let n = 0, m = 0, last = null
      try { while (n < limit) { try { nothing() } catch { return ['wrong handler'] } m = n * 3; last = [last, n]; n++ } } catch (e) { const x = last[1]; last = null; return [e.name, n, m, x] } finally { m = -1 }
      return [0, n, (n - 1) * 3, last[1]]
    },
    pattern(limit) { let n = 0, m = 0, last = null; try { while (n < limit) { m = n * 3; const r = /a/; r.last = last; r.n = n; last = r; n++ } } catch (e) { const x = last.n; last = null; return [e.name, n, m, x] } return [0, n, m, last.n] },
    round(limit) { let n = 0, m = 0, last = null; try { for (let i = 0; i < limit; i++) { m = i * 3; const p = last; last = k => k ? p : i; n = i + 1 } } catch (e) { const x = last(0); last = null; return [e.name, n, m, x] } return [0, n, m, last(0)] },
    passed(limit) { function f() { return arguments } let n = 0, m = 0, last = null; try { while (n < limit) { m = n * 3; last = f(last, n); n++ } } catch (e) { const x = last[1]; last = null; return [e.name, n, m, x] } return [0, n, m, last[1]] }
  }
  // The array of the last pair can be the allocation that fails.
  const right = ([, n, m, last], name) => (last === n - 1 || name === 'made' && last === n) && (m === n * 3 || m === (n - 1) * 3)
  for (const name in kinds) {
    // On x64 a full pool can still enter a handler whose range has ended.
    if (name === 'behind' && globalThis.x64) continue
    const run = kinds[name]
    for (let i = 0; i < 60; i++) { const r = run(500); if (r[0] || !right(r, name)) return `${name}: ${r}` }
    for (let i = 0; i < 2; i++) {
      fill()
      let r = run(1e9)
      ballast = []
      if (r[0] !== 'RangeError' || !(name === 'behind' || right(r, name))) return `${name}: ${r}`
      out.push(r[1])
    }
  }
  return 'ok'
})()
