// Typed arrays, numbers and calls in functions that the numeric tier compiles:
// spills, loops, divisions, reads outside of a view and operands of other types.
const numeric = String.raw`
const views = ['H8', 'H16', 'H32', 'U8', 'U16', 'U32', 'F32', 'F64', 'C8']
const literals = [0, 1, 2, 3, 7, 8, 15, 16, 24, 31, 32, 255, 256, 65535, 1000003, 2147483647, -1, -2, -128, 0.5, 1.5, -0.25, 4294967295, 1e10, -2147483648].map(n => n < 0 ? '(' + n + ')' : n)
let names, self, loops
const name = () => pick(names), wrap = s => '(' + s + ')'
const index = d => rnd(5) ? wrap(expr(d - 1)) + '&' + pick([15, 31, 63]) : rnd(3) ? '(' + name() + '+' + rnd(8) + ')>>' + rnd(3) : expr(d - 1)
const test = d => rnd(6) ? expr(d) + pick(['<', '>', '<=', '>=', '==', '!=', '===', '!==']) + expr(d) : rnd(2) ? '!' + expr(d) : expr(d)
function expr(d) {
  if (d <= 0) return rnd(3) ? name() : pick(literals)
  const x = expr(d - 1)
  switch (rnd(12)) {
    case 0: case 1: return wrap(x + pick(['+', '-']) + expr(d - 1) + pick(['', '|0']))
    case 2: return wrap(x + '*' + (rnd(2) ? expr(d - 1) : pick([2, 3, 4, 8, 12, 0.5, 1000])))
    case 3: return wrap(x + pick(['&', '|', '^', '<<', '>>', '>>>']) + expr(d - 1))
    case 4: return wrap(x + pick(['<<', '>>', '>>>']) + rnd(33))
    case 5: return wrap(x + pick(['/', '%']) + expr(d - 1))
    case 6: return '((' + x + '|0)' + pick(['/', '%']) + '(' + expr(d - 1) + '|1)|0)'
    case 7: case 8: return pick(views) + '[' + index(d) + ']'
    case 9: return wrap('-' + x)
    case 10: return wrap(test(d - 1) + '?' + x + ':' + expr(d - 1))
    default: return self && rnd(2) ? 'f' + rnd(self) + wrap([x, name(), 1]) : rnd(2) ? 'g' + rnd(3) : wrap(x + '>>>0')
  }
}
// The bits of a stored NaN are up to the engine.
const store = (i, x) => { const v = pick(views); return v[0] == 'F' ? 'n = +' + x + '; ' + v + '[' + i + '] = n == n ? n : 0;' : v + '[' + i + '] = ' + x + ';' }
const block = d => Array.from({ length: 1 + rnd(3) }, () => step(d)).join('\n')
function step(d) {
  const i = 'i' + loops
  switch (rnd(d > 0 ? 10 : 6)) {
    case 0: case 1: return name() + ' = ' + expr(2) + ';'
    case 2: return store(index(2), expr(2))
    case 3: return rnd(2) ? name() + pick(['++', '--']) + ';' : name() + pick(['+=', '-=', '^=', '|=', '>>=', '*=']) + expr(1) + ';'
    case 4: return store(index(1), pick(views) + '[' + index(1) + ']')
    case 5: return 'g' + rnd(3) + ' = ' + expr(2) + ';'
    case 6: case 7: return 'if (' + test(1) + ') {' + block(d - 1) + '}' + (rnd(2) ? 'else {' + block(d - 1) + '}' : '')
    case 8: if (loops == 3) return name() + ' = ' + expr(3) + ';'
      loops++
      return 'for (' + i + ' = 0; ' + i + ' < ' + (1 + rnd(9)) + '; ' + i + ' = ' + i + ' + 1 | 0) {' + block(d - 1) + (rnd(4) ? '' : 'if (' + test(1) + ') ' + pick(['break;', 'continue;'])) + '}'
    default: if (loops == 3) return rnd(4) ? '' : 'return ' + expr(1) + ';'
      loops++
      return i + ' = ' + (1 + rnd(12)) + '; do {' + block(d - 1) + '} while ((' + i + ' = ' + i + ' - 1 | 0) > 0' + (rnd(2) ? ' && ' + test(1) : '') + ');'
  }
}
const odd = [undefined, null, true, '3', 'x', NaN, -0, 1 / 0, 2147483647, -2147483648, 4294967295, 0.1, { valueOf: () => 5 }]
for (let n = 0; n < 24; n++) {
  let code = 'var B = new ArrayBuffer(256), H8 = new Int8Array(B), H16 = new Int16Array(B), H32 = new Int32Array(B), U8 = new Uint8Array(B), U16 = new Uint16Array(B), U32 = new Uint32Array(B), F32 = new Float32Array(B), F64 = new Float64Array(B), C8 = new Uint8ClampedArray(B), g0 = 1, g1 = 2.5, g2 = -3;\n'
  for (self = 0; self < 4; self++) {
    const extra = Array.from({ length: 2 + rnd(pick([4, 12, 40])) }, (_, i) => 'v' + i)
    names = ['a', 'b', 'c', ...extra], loops = 0
    code += 'function f' + self + '(a, b, c) { var i0 = 0, i1 = 0, i2 = 0, n = 0, ' + extra.map(x => x + ' = ' + (rnd(8) ? pick(literals) : 'a')) + ';' + block(3) + block(3) + 'H32[' + rnd(60) + '] = ' + name() + '; return ' + name() + (rnd(3) ? ' + ' + name() : '') + ' }\n'
  }
  const [bytes, reset, fs] = Function(code + 'return [U8, function () { F64.fill(1.25); g0 = 1; g1 = 2.5; g2 = 2 }, [f0, f1, f2, f3]]')()
  add(code)
  for (let r = 0; r < 1500; r++) {
    if (r % 100 == 0) add(bytes.join()), reset()
    for (let k = 0; k < 4; k++) add(attempt(() => String(fs[k](r > 1000 && r % 53 == k ? pick(odd) : r * 7 + k, r > 1100 && r % 31 == k ? pick(odd) : r & 15, r % 5 == 4 ? r / 3 : k - 2))))
  }
}
done()
`

const numericViews = String.raw`
{
var M = (function () {
  var buf = new ArrayBuffer(65536), H32 = new Int32Array(buf), H8 = new Uint8Array(buf), F = new Float64Array(buf), HU = new Uint32Array(buf);
  function fill(n) { n = n | 0; var i = 0; for (i = 0; (i | 0) < (n | 0); i = i + 1 | 0) { H32[i << 2 >> 2] = Math_imul(i, 2654435) ; } for (i = 0; (i | 0) < 10; i = i + 1 | 0) H8[i] = i; return i | 0; }
  function Math_imul(a, b) { a = a | 0; b = b | 0; var ah = a >>> 16, al = a & 65535, bh = b >>> 16, bl = b & 65535; return al * bl + (ah * bl + al * bh << 16) | 0; }
  function two(n) { n = n | 0; var i = 0, j = 0, s = 0, t = 0; do { j = 0; do { t = H32[i + j << 2 >> 2] | 0; s = s + t | 0; if ((t & 7 | 0) == 3) s = s ^ i; else s = s - (H8[j] | 0) | 0; j = j + 1 | 0; } while ((j | 0) < (n | 0)); i = i + 1 | 0; } while ((i | 0) < (n | 0)); return s | 0; }
  function mix(a, n) { a = +a; n = n | 0; var x = 0.0, i = 0, k = 0; while (1) { if ((i | 0) >= (n | 0)) break; x = x * 0.5 + a / +(i + 1 | 0); F[512 + (i & 63) << 3 >> 3] = x; i = i + 1 | 0; } for (k = 0; (k | 0) < 8; k = k + 1 | 0) x = x + +F[512 + k << 3 >> 3]; return +x; }
  function swap(a, b, n) { a = a | 0; b = b | 0; n = n | 0; var t = 0, c = 5, i = 0; while ((n | 0) > 0) { t = a; a = b; b = c; c = t; n = n - 1 | 0; } for (i = 0; (i | 0) < 3; i = i + 1 | 0) H32[i << 2 >> 2] = H32[i << 2 >> 2] | 0; return (a * 100 | 0) + (b * 10 | 0) + c | 0; }
  function un(a, n) { a = a | 0; n = n | 0; var i = 0, s = 0; for (; i >>> 0 < n >>> 0; i = i + 1 | 0) { s = s + ((a >>> 0) / 3 >>> 0) + ((a >>> 0) % 7 | 0) + ((a | 0) / 5 | 0) + ((a | 0) % 9 | 0) | 0; a = a + 0x12345678 | 0; } for (i = 0; i >>> 0 < 2; i = i + 1 | 0) s = s + (HU[i << 2 >> 2] >>> 1) | 0; return s | 0; }
  return { fill: fill, two: two, mix: mix, swap: swap, un: un };
})();
var r = [];
for (var i = 0; i < 1500; i++) { M.fill(100); r = [M.two(20), M.mix(1.5, 30), M.swap(1, 2, i % 7), M.un(i * 7919 | 0, 9)]; if (i % 100 == 0) console.log(r.join(' ')); }
console.log(r.join(' '));
}
(function () {
// Long loops that start in the baseline
var B=new ArrayBuffer(4096),I=new Int32Array(B),D=new Float64Array(B),U=new Uint8Array(B);
function a(n,k){var i=0,s=0,d=0.5,j=0;for(i=0;i<n;i=i+1|0){I[i&255]=s;s=s+(I[(i*7)&255]|0)+k|0;d=d*1.0001+j;for(j=0;j<3;j=j+1|0)d=d+U[(i+j)&1023]}return s+d}
function b(n,x){var i=0,u=x,t=0,q=-0;while(1){i=i+1|0;if((i|0)>(n|0))break;t=t+(I[i&63]>>>0);q=q*1;if((i&1023)==1000)u=u+1;I[i&127]=t&0xffff}return[t,u,1/q].join()}
function c(n){var i=0,z,y=null,w=true,s=0;do{s=s+D[i&31];if(i>n/2)z=i;D[i&31]=i*0.5;i=i+1|0}while((i|0)<(n|0));return[s,z,y,w].join()}
function e(n){var i=0,m=2147483000,s=0;for(;i<n;i=i+1|0){m=m+1;s=s^m;U[i&255]=s}return[m,s].join()}
console.log(a(200000,3),a(50,1),a(100000,-7));console.log(b(150000,1),b(150000,'x'),b(150000,undefined));console.log(c(120000),c(3),c(90000));console.log(e(100000),e(5),e(100000));
})();
(function () {
// Plain arrays next to typed ones: function tables, holes, short arrays, strings
var B=new ArrayBuffer(1024),H=new Int32Array(B),F=new Float64Array(B);
var T=[function(p){H[p&63]=H[p&63]+1|0;return p},function(p){return F[p&31]},function(p){return'x'+p},null];
var A=[1,2.5,-0,,'s',undefined,7];A[20]=3;
function call(p){var k=H[p&63]|0,r=0;H[1]=p;r=T[(p>>>2)&1](p);H[2]=k;return r}
function read(i,m){var s=0,j=0;for(j=0;j<m;j=j+1|0){var v=A[(i+j)%7];if(v===undefined)v=1;s=s+v*2;H[j&63]=s}return s}
function far(i){var x=A[i];H[3]=i;return x}
function bad(i){H[4]=i;try{return T[i&3](i)}catch(e){return e.name}}
function tab(i){H[5]=i;return T[i&3](i)}
var h=0;function mix(x){x=String(x);for(var i=0;i<x.length;i++)h=(h*31+x.charCodeAt(i))|0}
for(var r=0;r<9000;r++){mix(call(r));mix(read(r%7,3));mix(far(r%25));mix(far(r&1));mix(bad(r));if(r>6000)mix(far(-r));try{mix(tab(r<4000?r&1:r))}catch(e){mix(e.name)}
if(r==5000)T=[T[1],T[0],T[2],T[0]];if(r==7000)A={0:5,1:'q',3:9};if(r%1500==0)console.log(r,h)}console.log(h);
})();
(function () {
// Values that need a conversion when stored, in every kind of view
var out=[];
[Int8Array,Uint8Array,Uint8ClampedArray,Int16Array,Uint16Array,Int32Array,Uint32Array,Float32Array,Float64Array].forEach(function(T){
  var ta=new T(1),count=0;
  function str(){for(var i=0;i<2e4;i++)ta[0]="17.00000000000000000000000001"}
  str();out.push(T.name,ta[0]);ta[0]=0;
  function str2(){for(var i=0;i<2e4;i++)ta[0]='0x1f'}
  str2();out.push(ta[0]);
  function obj(){for(var i=0;i<1e4;i++)ta[0]={valueOf:function(){count++;return 17}}}
  obj();out.push(ta[0],count);
  var big=new T(1e4);
  function init(){for(var i=0;i<1e4;i++)big[i]=(i%2)?3:{valueOf:function(){return 3}}}
  init();var bad=0;for(var i=0;i<1e4;i++)if(big[i]!==3)bad++;out.push(bad);
  function mixed(v){for(var i=0;i<300;i++){ta[0]=i;ta[0]=v}return ta[0]}
  for(var k=0;k<60;k++){mixed(k);}
  out.push(mixed('5'),mixed(null),mixed(undefined),mixed(true),mixed('x'),mixed({valueOf(){return 9}}));
});
console.log(out.join(' '));
var I=new Int32Array(8),D=new Float64Array(8),o2=[];
function k1(i){I[0]=i;return I[0]+'3'}
function k2(i){I[0]=i;return I[0]*'3'}
function k3(i){I[0]=i;return (I[0]|'5')+(I[0]&'x')}
function k4(i){I[0]=i;return I[0]<'30'}
function k5(i){I[0]=i;return I[0]=='7'}
function k6(i){I[0]=i;return I[0]===''||''?1:'a'?2:3}
function k7(i){D[1]=i;D[2]='';D[3]=null;D[4]=undefined;D[5]=true;I[1]=null;I[2]=undefined;I[3]=true;I[4]=false;return D.join()+I.join()}
function k8(i){I[0]=i;return -'4'+I[0]}
for(var r=0;r<3000;r++)for(var f of [k1,k2,k3,k4,k5,k6,k7,k8]){var v=f(r%50);if(r%97==0)o2.push(v)}
console.log(o2.join(' '));
})();
`

// Views over shared, moved, resized and detached memory, repeated indices and
// the exits after them.
const numericMemory = String.raw`
const log = [], note = (...x) => log.push(x.join()), run = (f, ...a) => { try { return f(...a) } catch (e) { return e.name } }
function make(buf, off, len, max) {
  let I = new Int32Array(buf, off, len), B = new Int8Array(buf, off, len === undefined ? len : len * 4), W = new Uint16Array(buf, off, len === undefined ? len : len * 2), D = new Float64Array(new ArrayBuffer(256)), g = 0
  function other(x) { x = x | 0; g = g + x | 0; if (max && g % 9973 == 0) buf.resize(g % 2 ? 128 : max); return g & 7 | 0 }
  function fill() { for (let i = 0; i < I.length; i = i + 1 | 0) I[i] = i * 65793 | 0 }
  function near(p, n) { p = p | 0; n = n | 0; var s = 0, i = 0, k = 0
    for (; (i | 0) < (n | 0); i = i + 1 | 0) {
      s = s + (I[p + 8 >> 2] | 0) | 0; I[p + 12 >> 2] = s; s = s ^ (I[p + 8 >> 2] | 0)
      k = B[p + 1 | 0] | 0; s = s + k + (B[p + 3 | 0] | 0) + (B[p + 2 | 0] | 0) | 0
      s = s + (I[p + (i << 2) >> 2] | 0) + (I[(i << 3) + p >> 2] | 0) + (W[p - 4 >> 1] | 0) | 0
    } return s | 0 }
  function calls(p) { p = p | 0; var s = 0, i = 0
    for (; (i | 0) < 4; i = i + 1 | 0) { s = s + (I[p >> 2] | 0) | 0; I[p >> 2] = s; s = s + (other(p) | 0) | 0; s = s + (I[p >> 2] | 0) + (B[p] | 0) | 0; D[i] = +(s | 0) }
    return s + +D[p & 3] }
  function wide(p, q) { p = p | 0; q = q | 0; var t = 0; t = p + q | 0; I[t + 4 >> 2] = q; return (I[t + 4 >> 2] | 0) + (t >> 1) + (B[t >> 2] | 0) | 0 }
  return { fill, near, calls, wide, swap(b) { I = new Int32Array(b); note('swap', I.length) } }
}
const plain = new ArrayBuffer(1024), moving = new ArrayBuffer(512, { maxByteLength: 2048 }), gone = new ArrayBuffer(1024)
const sets = [make(plain, 0, 256), make(plain, 16, 200), make(moving, 0, undefined, 2048), make(moving, 0, 32), make(gone, 0, 256)]
for (const m of sets) {
  m.fill()
  for (let r = 0; r < 4000; r++) {
    const p = 8 + r % 10 * 4 + (r % 11 == 0), a = m.near(p, 5), b = run(m.calls, r & 63), c = m.wide(p, r & 31)
    if (r % 400 == 0) note(a, b, c)
  }
  // Out of bounds, at both ends and after a wrap.
  for (const p of [-4, -12, 0, 1000, 1020, 1024, 2147483640, 2147483647, -2147483648, 0.5, NaN, undefined, '8'])
    note(p, run(m.near, p, 3), run(m.calls, p), run(m.wide, p, 8), run(m.wide, p, 2147483644), run(m.wide, p, -2147483648))
  note(m.near(16, 6))
}
moving.resize(48); for (const m of sets) note(m.near(16, 5), m.near(32, 5), m.wide(40, 0))
moving.resize(2048); for (const m of sets) note(m.near(16, 5), m.wide(40, 4))
gone.transfer(); for (const m of sets) note(m.near(16, 5), m.wide(40, 4), run(m.calls, 8))
const fresh = new ArrayBuffer(64); sets[0].swap(fresh)
for (let r = 0; r < 3000; r++) { const x = sets[0].near(r % 24 * 4, 4); if (r % 300 == 0) note(x) }
note(new Int32Array(fresh).join('.'))
console.log(log.join('\n'))
`

const numericReuse = String.raw`
const V = new ArrayBuffer(4096), A = new Int32Array(V), C = new Uint8ClampedArray(V), H = new Int16Array(V), out = []
// One value for several uses, over branches and loops, also if it is not exact.
function same(a, b, c) { a = a | 0; b = b | 0; var x = 0, y = 0, z = 0
  x = Math.imul(a, 7) + b | 0; if (c) { y = Math.imul(a, 7) + b | 0; A[y & 63] = x } else { z = a * 3 - b | 0; y = (a * 3 - b) }
  for (var i = 0; i < 3; i = i + 1 | 0) { z = z + (a * 3 - b | 0) + (x / 3 | 0) | 0; A[i] = z; y = y + x / 3 }
  return y + z + (a - b) }
// 0 % 0 and -0 inside of a sum that wraps.
function rest(a, b) { a = a | 0; b = b | 0; var x = 1 - (a % b) | 0, y = (a % b) * -1, z = -a; A[1] = x; return x + ':' + 1 / y + ':' + 1 / z + ':' + (a / b | 0) + ':' + a / b }
function clamp(a, b) { a = a | 0; b = b | 0; C[0] = a + b; C[1] = a * b; C[2] = a + b | 0; C[3] = (a + b) * 0.5; return C[0] + C[1] * 256 + C[2] * 65536 + C[3] * 16777216 }
function twice(a, n) { a = a | 0; n = n | 0; var s = a; for (var i = 0; i < 6; i = i + 1 | 0) s = s + s; A[2] = s; s = s + n; return s + (A[2] | 0) }
function mixed(a, n) { a = a | 0; n = n | 0; var u = 0, i = 0; for (; (i | 0) < (n | 0); i = i + 1 | 0) { if (i & 1) u = a >>> 0; else u = a | 0; H[i] = u; if ((u | 0) < 0 && u > 0) a = a ^ i } return u + a }
function many(a, b) { a = a | 0; b = b | 0
  var c = a + 1 | 0, d = a + 2 | 0, e = a ^ 3, f = a - 4 | 0, g = b + 5 | 0, h = b + 6 | 0, i = b ^ 7, j = b - 8 | 0, k = a * 9 | 0, l = b * 10 | 0, m = a >> 1, n = b >> 2, o = a << 3, p = b << 4, q = a & 255, r = b | 1, s = 0, t = 0, u = a + b | 0, v = a - b | 0, w = 0, x = 0
  for (; (s | 0) < 5; s = s + 1 | 0) { w = w + (A[s] | 0) | 0; x = c; c = d + e | 0; d = e ^ f; e = f + g | 0; f = g - h | 0; g = h ^ i; h = i + j | 0; i = j + k | 0; j = k ^ l; k = l + m | 0; l = m + n | 0; m = n ^ o; n = o + p | 0; o = p + q | 0; p = q ^ r; q = r + u | 0; r = u ^ v; u = v + x | 0; v = x + w | 0; if ((v & 31) == 7) break; A[s + 8 | 0] = v; t = t + v }
  return t + c + d + e + f + g + h + i + j + k + l + m + n + o + p + q + r + u + v }
const cases = [[0, 0], [0, 5], [-7, 7], [2147483647, 2147483647], [-2147483648, -1], [-2147483648, 2], [65536, 65537], [123456789, 987654], [3, 0], [-1, 1]]
for (let r = 0; r < 4000; r++) {
  const hard = r > 2000 && r % 5 == 0, [a, b] = hard ? cases[r / 5 % cases.length] : [r, r % 50 + 1]
  const got = [same(a, b, r & 1), rest(a, b), clamp(a, b), twice(a, b), mixed(a, r % 40), many(a, b)]
  if (r % 250 == 0 || r > 2000 && r < 2200 && hard) out.push(got.join(' '))
}
console.log(out.join('\n'), A.slice(0, 70).join())
`

// A known value reaches a join and goes to a register before any instruction
// of the block. An exit after that has to write it.
const numericJoin = String.raw`
var B = new ArrayBuffer(256), H32 = new Int32Array(B), U8 = new Uint8Array(B), C8 = new Uint8ClampedArray(B)
function f(a) { var i = 0, u = 8, v = 1.5, w = 65535; v = 1 ? 1 : C8[a & 31]; U8[a & 15] = a
  for (i = 0; i < 3; i = i + 1 | 0) { H32[a & 31]; if (a < 2147483648) break } return w + v }
function run(f, a) { try { return f(a) } catch (e) { return e.name } }
for (let r = 0; r < 1500; r++) { const x = run(f, r == 1010 ? 2147483647 : r == 1063 ? 'x' : r * 7 + 3); if (x != 65536) console.log(r, x) }
console.log(f(1), f('y'), f(null))
`

// Joins of signed and unsigned numbers whose exact value matters: at exits,
// in comparisons, conditions and conversions, as an index and across calls.
const numericWide = String.raw`
var B = new ArrayBuffer(4096), H32 = new Int32Array(B), U32 = new Uint32Array(B), U8 = new Uint8Array(B), F64 = new Float64Array(B)
function id(x) { return x }
function bits(n, end) {
  var hold = 0, have = 0, p = 0, s = 0, i = 0
  for (i = 0; i < n; i = i + 1 | 0) {
    while (have < 24) { hold = hold | U8[p & 1023] << have; p = p + 1 | 0; have = have + 8 | 0 }
    if (hold == 0) s = s + 1 | 0
    if (hold > 2147483647) s = s + 3 | 0
    if (hold < -5) s = s + 7 | 0
    if (hold) s = s ^ hold; else s = s + 11 | 0
    if (i == end) end = id(hold)
    hold = hold >>> (hold & 7); have = have - 7 | 0
    s = s + (hold | 0) | 0; s = s ^ hold >>> 0
  }
  return [hold, have, s, end]
}
function rotate(n, a) {
  var x = a | 0, y = a >>> 0, t = 0, d = 0.5, i = 0
  for (i = 0; i < n; i = i + 1 | 0) {
    if (i & 1) x = a - i | 0; else x = y >>> 1
    t = i & 2 ? x : i & 4 ? i - 9 | 0 : a >>> 0
    d = d + x * 0.5 - t
    F64[i & 15] = t; H32[64 + (i & 15)] = t; U32[96 + (i & 15)] = x
    y = x; x = t; t = y
    d = d + (x - t) + -x + x / 3
    if (x === t) d = d + 1
    if (x <= y) d = d - 0.25
  }
  return [x, y, t, d]
}
function index(n, a) {
  var k = 0, s = 0, i = 0
  for (i = 0; i < n; i = i + 1 | 0) {
    if (i & 1) k = i - 2 | 0; else k = i >>> 1
    if (i == a) k = -1
    if (i == a + 2) k = 4294967295 >>> 0
    s = s + (H32[k] | 0) | 0
    U8[k] = i
    s = s + k
  }
  return s
}
for (let r = 0; r < 1024; r++) U8[r] = r * 7919 >>> 3
for (let r = 0; r < 400; r++) {
  const a = bits(60, r == 390 ? 40 : -1), b = rotate(40, r == 395 ? 'x' : r % 3 ? r * 97654321 : -r), c = index(50, r > 380 ? r - 360 : -9)
  if (r % 37 == 0 || r > 385) console.log(r, a.join(), b.join(), c)
}
id = x => { throw x }
for (const n of [3, 20, 59]) try { console.log(bits(60, n).join()) } catch (e) { console.log(e) }
let sum = 0
for (let i = 0; i < 1024; i++) sum += U8[i] * i
console.log(sum)
`

// One site reads every kind of array, strings and other objects.
const numericKinds = String.raw`
const bytes = new Uint8Array(64).map((_, i) => i * 37 ^ 255), buffer = bytes.buffer
new DataView(buffer).setBigUint64(16, 0xfffd000012345678n, true); new DataView(buffer).setUint32(32, 0xffc12345, true)
const room = new ArrayBuffer(16, { maxByteLength: 64 }), moving = new Uint8Array(room); moving.fill(9)
const gone = new Int16Array(8).fill(4)
const list = [Int8Array, Uint8Array, Uint8ClampedArray, Int16Array, Uint16Array, Int32Array, Uint32Array, Float32Array, Float64Array, BigInt64Array, BigUint64Array, globalThis.Float16Array].filter(Boolean).map(k => new k(buffer))
list.push(moving, gone, [1, , 'x', 2.5], 'a\u0123bcdefgh', { 1: 'one', 2.5: 'y' }, new DataView(buffer), new String('text'), Object.freeze([7, 8]), new Int32Array(buffer, 8, 3), function f(a) {}, arguments = [5])
function read(a, i) { let r = 0; for (let j = 0; j < 3; j++) r = a[i]; return r }
function sum(a, n) { let s = 0; for (let i = 0; i < n; i++) s = s + Number(a[i]); return s }
const show = v => typeof v + ':' + (Object.is(v, -0) ? '-0' : String(v))
const keys = [0, 1, 2, 3, 4, 5, 7, 8, 15, 16, 63, 64, -1, 2.5, -0, NaN, 4294967295, 2147483648, '1', '-0', 'length', undefined, null, true]
let hash = 0
for (let r = 0; r < 300; r++) {
  if (r == 200) room.resize(4)
  if (r == 230) room.resize(40)
  if (r == 250) structuredClone(gone.buffer, { transfer: [gone.buffer] })
  for (const a of list) {
    const line = [...keys.map(k => show(read(a, k))), show(sum(a, 9))].join()
    for (let i = 0; i < line.length; i++) hash = hash * 31 + line.charCodeAt(i) | 0
    if (r % 50 == 0) console.log(r, line)
  }
}
console.log(hash)
`

// Small functions become part of the loop that calls them.
const numericInline = String.raw`
const H = new Int32Array(64), D = new Float64Array(64), log = []
for (let i = 0; i < 64; i++) { H[i] = Math.imul(i + 1, 2654435761); D[i] = i % 7 ? i * 0.75 : -0 }
let uint = v => { if (v >= 0) return v; return 4294967296 + v }
let mix = (a, b) => a < b ? a * 2 | 0 : b + 1 | 0
let load = i => H[i >> 2]
let part = (a, b) => { if (a > 3) return a - b }
let write = (a, b) => { a = a + 1 | 0; b = a ^ b; return a + b }
class Point { constructor(a) { return a + 1 } }
function loop(n, p, q) {
  var s = 0, t = 0, u = 0, k = 0, w = 0
  for (var i = 0; i < n; i = i + 1 | 0) {
    var h = H[i & 63]
    if (uint(h) < uint(p)) s = s + 1 | 0
    if (uint(D[i & 63]) >= q) t = t + mix(h, i) | 0
    u = u + write(p, i) + mix(i, q)
    H[i + 5 & 63] = h ^ s
    k = k + (load(i << 2) | 0) | 0
    w = part(i, q)
  }
  return [s, t, u, k, w, p, q].map(v => Object.is(v, -0) ? '-0' : String(v)).join()
}
function few(n, a) { var r; for (var i = 0; i < n; i++) r = write(a); return r }
function many(n, a) { var r; for (var i = 0; i < n; i++) r = uint(a, i, i); return r }
function each(n, f, a) { var r = 0; for (var i = 0; i < n; i++) r = f(a); return r }
const guard = f => { try { return String(f()) } catch (e) { return 'throws ' + (e.name || e) } }
const twice = (name, ...a) => { let x; for (let r = 0; r < 60; r++) x = guard(() => loop(50, ...a)); console.log(name, x) }
for (let r = 0; r < 600; r++) loop(50, r - 300, 3)
twice('int', 5, 6)
twice('zero', -0, 1.5)
twice('nan', NaN, 2147483647)
twice('edge', -2147483648, 4294967295)
twice('none', undefined, null)
twice('text', '12', true)
let calls = 0
twice('object', { valueOf() { calls++; return 4 } }, 2)
console.log(calls)
for (let r = 0; r < 60; r++) for (const a of [1, -1, 0.5, undefined, 'x']) { const x = [few(40, a), many(40, a)].join(); if (r == 59) console.log(x) }
const load0 = load
load = i => H[i]
twice('past the end', 7, 8)
load = load0
twice('symbol', 1, Symbol())
const mix0 = mix
mix = (a, b) => { if (a > 1e9) throw new RangeError('big'); return a }
twice('throws', 1, 2)
mix = Math.max
twice('native', 1, 2)
mix = 5
twice('number', 1, 2)
mix = Point
twice('class', 1, 2)
mix = mix0
twice('back', 1, 2)
console.log(guard(() => each(300, Point, 1)), guard(() => each(300, x => x + 1, 1)), guard(() => each(300, x => -x, 0)))
for (let r = 0; r < 40; r++) {
  // A new function at each round, with a collection between.
  uint = (0, eval)('(v => { if (v >= ' + r + ') return v; return v + ' + r * 3 + ' })')
  let x = ''
  for (let i = 0; i < 40; i++) x = loop(50, i, r)
  if (r % 3 == 0) { log.push(new Array(20000).fill(r)); if (log.length > 3) log.length = 0 }
  console.log(r, x)
}
let sum = 0
for (const v of H) sum = sum * 31 + v | 0
console.log(sum)
`

const snapshots = `[
  (a, c) => { var k = 256; c = C[c]; return H[(k + 7) >> 2] },
  (a, c) => { var k = 64; C[c]; return [H[(a + k) >> 2], k].join() },
  (a, c) => { var k = 8, t = a + k | 0, v = H[t >> 2]; C[c]; return v + k + t },
  (a, c) => { var t = a << 2, v = H[t + 8 >> 2]; c = C[c]; return v + t },
  (a, c) => { var t = a >> 3, v = t & 15; c = C[c]; return v * 100 + t },
  (a, c) => { var t = a << 3, v = a + t | 0; c = C[c]; return v * 100 + t },
  (a, c) => { var k = 16, t = a - k | 0, v = H[t >> 2]; if (c > 200) v = [v, t, k].join(); return v },
  (a, c) => { var k = 128, r = 0; for (var i = 0; i < 9; i = i + 1 | 0) { r = r + H[(k + i * 4) >> 2] | 0; if (C[c + i] === undefined) return [r, k, i].join() } return r + k }
]`
// Values that only an exit can see keep what the program gave them.
const numericSnapshot = String.raw`
var B = new ArrayBuffer(256), H = new Int32Array(B), C = new Uint8ClampedArray(B)
for (let i = 0; i < 64; i++) H[i] = 1000 + i * 77
for (const [calls, functions] of [[1000, ${snapshots}], [0, ${snapshots}]]) for (const g of functions) {
  for (let i = 0; i < calls; i++) g(i & 127, i & 63)
  for (let i = 0; i < 90; i++) { const v = g(40 + i % 7 * 4, 2000 + i); console.log(v) }
}
`

// Index sums without an overflow check: a wrapped one stays out of bounds.
const numericWrap = String.raw`
var B = new ArrayBuffer(4096), B8 = new Uint8Array(B), S8 = new Int8Array(B), H16 = new Uint16Array(B), H32 = new Int32Array(B), D64 = new Float64Array(B)
for (var i = 0; i < 1024; i++) H32[i] = Math.imul(i + 1, 40503)
const functions = [
  (n, a) => { var s = 0; for (var i = 0; i < n; i = i + 1 | 0) { s = s + (B8[a - 6] | 0) | 0; a = a + 4 | 0 } return s + a },
  (n, a) => { var s = 0; for (var i = 0; i < n; i = i + 1 | 0) { s = s + (H16[a - 4 >> 1] | 0) + (H16[a + 6 >> 1] | 0) | 0; a = a + 2 | 0 } return s + a },
  (n, a) => { var s = 0; for (var i = 0; i < n; i = i + 1 | 0) { var p = a >> 2; s = s + (H32[p + 1] | 0) + (H32[p - 2] | 0) | 0; H32[p + 3] = s; a = a + 4 | 0 } return s + a },
  (n, a) => { var s = 0; for (var i = 0; i < n; i = i + 1 | 0) { var k = a + 4095; s = s + (S8[k] | 0) + (S8[a - 4095] | 0) + (S8[a + 4096] | 0) | 0; B8[a - 7] = i; a = a - 1 | 0 } return s + a },
  (n, a) => { var s = 0, k = 0; for (var i = 0; i < n; i = i + 1 | 0) { k = a - 9; var v = B8[k]; if (v === undefined) s = s + 1; a = a + 1 | 0 } return [s, k, a].join() },
  (n, a) => { var s = 0, k = 0; for (var i = 0; i < n; i = i + 1 | 0) { k = (a >> 1) + 2147483647; s = s + k; k = (a >>> 1) - (i & 255); s = s + k + (a & 2147483647) - 9; a = a + 77777777 | 0 } return s },
  (n, a) => { var s = 0; for (var i = 0; i < n; i = i + 1 | 0) { s = s + (D64[(a + (i << 3) | 0) + 8 >> 3] || 0) + (H16[a + (i << 4) - 32 >> 1] | 0) } return s }
]
const starts = [0, 3, 4, 5, 6, 7, 16, 4080, 4095, 4096, 4100, -1, -4096, 2147483647, 2147483641, 2147483640, 2147479552, -2147483648, -2147483643, -2147483640, -2147479553, 1073741824, -1073741824, 0.5, -0, NaN]
for (const calls of [400, 0]) for (const f of functions) {
  const out = []
  for (let r = 0; r < calls; r++) f(30, 64 + r)
  for (let r = 0; r < 4; r++) for (const a of starts) out.push(f(12, a))
  console.log(out.join(' '))
}
let hash = 0
for (const v of H32) hash = hash * 31 + v | 0
console.log(hash)
`

// Math.pow called straight from machine code. Its last digit can differ.
const numericPower = String.raw`
const v=[0,-0,1,-1,0.5,-0.5,2,-2,3,-3,1/3,1e300,1e-300,5e-324,Infinity,-Infinity,NaN,1/60,0.95]
function p(a,b){return Math.pow(a,b)} function q(a,b){var t=a*2,u=b+1;return Math.pow(a,b)+Math.pow(b,a)*t-u} function r(a,b){var s=0;for(var i=0;i<3;i++)s+=Math.pow(b,a)+i;return s}
function big(a,b,c,d){var x=a*b,y=b*c,z=c*d,w=a+d,e=a-b,f=c-d,g=a+b,h=c+d;var m=Math.pow(x,y),n=Math.pow(w,z);return m+n*x+y*z+w*e+f*g+h}
for(let k=0;k<3000;k++){p(k,2);q(k%7,.5);r(1.5,k%9);big(k%3,2,1.5,.5)}
let o=[];for(const a of v)for(const b of v){for(const f of [p,q,r])o.push(Object.is(f(a,b),-0)?'-0':f(a,b));o.push(big(a,b,1.5,2),big(1.1,a,b,-1))}
console.log(o.map(x=>typeof x=='number'?+x.toPrecision(12):x).join())
`

// A loop that leaves its code in every round and has no baseline to go back to. It must not compile forever.
const numericExits = String.raw`
;(function () {
var B = new ArrayBuffer(256), U8 = new Uint8Array(B), U16 = new Uint16Array(B), H16 = new Int16Array(B), F64 = new Float64Array(B), g = 0
function f0(a, b, c) { var i = 0, v = 1; do { g = (a - b | 0) > U8[(c + 4) >> 1] ? g : -b; if (v - 31 !== 0.25) v = (0.5 << b) + (v | c) | 0 } while ((i = i - 1 | 0) > 0); return v }
function f1(a, b, c) { var i = 0, j = 0, v0 = 1, v1 = 4294967295, v5 = -128
  do { c = 2 / (1 - v5) | 0 } while ((i = i - 1 | 0) > 0)
  for (i = 0; i < 2; i = i + 1 | 0) { U16[(v0 + 1) >> 1] = H16[0] !== F64[1] ? f0(32, c, 1) : 31; U16[v1] = U8[(b + 3) >> 2]; j = 12; do { v5-- } while ((j = j - 1 | 0) > 0) }
  return v5 }
function f2(a, b, c) { var i = 0, j = 0, v = -128; for (i = 0; i < 6; i = i + 1 | 0) { j = 7; do { if ((v >>> 0) !== f0(31, -2, 1)) g = v + f1(15, 65535, 1) | 0 } while ((j = j - 1 | 0) > 0) } return g }
function f3(a, b, c) { var i = 0, j = 0, v = 0; i = 5; do { j = 9; do { v = v + f2(a, b, 1) | 0 } while ((j = j - 1 | 0) > 0) } while ((i = i - 1 | 0) > 0); return v }
for (var r = 0; r < 20000; r++) { f0(r, r & 15, 1); f1(r, r & 15, 1); f2(r, r & 15, 1); f3(r, r & 15, 1) }
console.log(f3(1, 2, 3))
})()
`

// Code that is compiled before it has seen much: joins of signed, unsigned and other values, bindings
// without a value, callees and arms that have not run, and exits in the first iterations.
const numericFirst = String.raw`
const show = v => typeof v + (Object.is(v, -0) ? '-0' : String(v)), call = (f, a, b, c) => add(attempt(() => show(f(a, b, c))))
const B = new ArrayBuffer(256), H = new Int32Array(B), U = new Uint32Array(B), D = new Float64Array(B), none = new Uint32Array(0)
const starts = ['-2', '0', '3', '4294967295', '-2147483648', '1.5', '-0', 'undefined', 'true', 'a', 'H[1]', 'U[1]', 'D[1]', 'U[1] - 1', 'H[1] | 0', '(H[1] - 1) >>> 0']
const uses = ['v >>> 0', 'v | 0', 'v >> 0', '(v >>> 0) / 2', 'a > v >>> 0', 'a < (v | 0)', '(v >>> 0) + a', 'v ? v >>> 0 : 7', '~v', '-(v >>> 0)', '(v >>> 0) % 7', '(v | 0) / 3', 'v & 255', 'U[v & 15]', 'v == (v >>> 0)', 'v * 3 | 0', 'v >>> 1', '(v >>> 0) * 2 - v']
// A signed start that a loop joins with an unsigned element takes 64 bits. Its low word has to lose the sign.
for (const body of ['c = v ? v >>> 0 : 7;', 'c = (v >>> 0) + a; if (v) d = v;', 'if (v) d = v; if (a > v >>> 0) c = 5;', 'c = v ? (v >>> 0) / 2 : 1;', 'c = v ? (v | 0) / 2 : 1;', 'if (a > v >>> 0) c = a = v ? a : 5;'])
  for (const x of ['-2', 'U[1]', 'H[1] - 2 | 0']) for (const y of ['-2', 'U[1]']) {
    const f = Function('H', 'U', 'return function (a, n) { var v = ' + x + ', c = 0, d = 0, i = 0; do { ' + body + ' v = ' + y + '; i = i + 1 | 0 } while ((i | 0) < (n | 0)); return c }')(H, U)
    for (let r = 0; r < 200; r++) { H[1] = r & 1 ? -1 : 1; call(f, 1, r % 3) }
  }
for (const x of starts) for (const y of starts) {
  const z = pick(starts), f = Function('H', 'U', 'D', 'none', 'return function (a, n, s) { var v = ' + x + ', w = ' + z + ', c = 0, d = 0, i = 0; do { c = ' + pick(uses) + '; if (v) d = v; if (a & 1) { v = ' + y + '; } else w = v; ' +
    pick(['', 'v = none[i];', 'c = none[i];', 'H[2] = ' + pick(uses) + ';', 'if (i > 1) v = w;']) + ' i = i + 1 | 0 } while ((i | 0) < (n | 0)); H[4] = i; return s < 1 ? c : s < 2 ? d : s < 3 ? v : w }')(H, U, D, none)
  for (let r = 0; r < 240; r++) { H[1] = pick([0, 1, -1, 5, -2147483648, 2147483647]); H[3] = r; call(f, r < 70 ? r & 3 : pick([r, -r, 0.5, -0, NaN, undefined, '3', 4294967295]), r % 5, r >> 1 & 3) }
}
// Bindings that get their value, another kind of value or their first call late.
const codes = ['V[a & 7] = a; return V[a & 7]', 'x = V[a & 7]; V[1] = x; return x', 'V[0] = a; if (a > late) x = g(a); return x', 'V[0] = a; return g(a) + 1', 'V[a & 7] = k; return k / 2', 'k = a; V[2] = k; return k', 'V[0] = a; if (a > late) { x = V[a]; V[3] = 7; } return x',
  'V[0] = a; if (a > late) x = a % (b | 0); return x', 'V[1] = b; for (x = 0; x < 3; x = x + 1 | 0) { y = y + V[x + a * (a > late)]; } return y', 'V[0] = 1; if (a > late) k = V[0] >>> 0; return k', 'y = Math.floor(b); V[1] = y; return y', 'V[0] = a; y = a > late ? g(b) : b; return y']
for (const code of codes) for (const [early, value, callee] of [['', '3', 'x => x / 2'], ['V = make(1);', '1.5', 'undefined'], ['k = 2;', '4294967295', 'x => { if (x > 80) throw RangeError(); return x | 0 }'], ['g = x => x + 0.5;', '-0', 'x => (V = make(1), x)']]) {
  const m = Function('make', 'late', 'function f(a, b) { var x, y = 0; ' + code + ' } var V = make(), k, g; return function (run) { ' + early + 'run(f); k = ' + value + '; run(f); g = ' + callee + '; run(f); V = make(1); g = function (x) { return -x }; run(f); V = [1, , 2.5]; k = null; run(f) }')
  for (const [late, count] of [[1000, 61], [40, 80], [75, 600]]) {
    const kinds = [Int32Array, Uint32Array, Float64Array, Uint8ClampedArray, Float32Array], first = pick([undefined, 0.5, -0, 1, '2', null])
    let r = 0
    m(k => new kinds[k ? rnd(5) : 0](8), late)(f => { for (let i = 0; i < count; i++) call(f, i < 2 ? first : r++ % 90, pick([i, 0, 1.5, -1])) })
  }
}
done()
`

// Complements and functions of Math, called directly, through small callees and after a replacement.
const numericMath = String.raw`
const H = new Int32Array(64), D = new Float64Array(64), odds = [0, -0, 1, -1, 0.5, -0.5, 1.5, 2.5, -2.5, 0.49999999999999994, 1e10, -1e10, 4503599627370497, 2147483648, NaN, 1 / 0, -1 / 0, 1e300, 5e-324]
const strange = [undefined, null, true, '3', 'x', {}, [4], { valueOf: () => 6 }, 7n, Symbol()]
const round = v => typeof v == 'number' ? Object.is(v, -0) ? '-0' : Number(v.toPrecision(12)) : v, make = body => Function('H', 'D', 'var out = 0; ' + body)(H, D)
const show = (f, a, b) => add(attempt(() => round(f(a, b))))
const list = ['abs', 'floor', 'ceil', 'trunc', 'round', 'sqrt', 'sin', 'cos', 'exp', 'log', 'atan', 'pow', 'min', 'max']
const kinds = name => { const x = /pow|min|max/.test(name) ? '(a, b)' : '(a)'; return [
  'return function (a, b) { D[1] = a; return Math.' + name + x + ' }', 'return function (a, b) { D[1] = Math.' + name + x + ' * 2; H[3] = D[1]; return D[1] + H[3] }',
  'function leaf(a, b) { a = +a; b = +b; out = +Math.' + name + x + ' } return function (a, b) { var i = 0, s = 0; for (i = 0; i < 3; i = i + 1 | 0) { leaf(a, b); s = s + out; D[i] = s } return s }',
  'function same(x) { H[5] = 1; return x } return function (a, b) { D[2] = Math.' + name + x.replace('a', 'same(a)') + '; return D[2] }'] }
for (const name of list) {
  const real = Math[name], fs = kinds(name).map(make)
  for (const f of fs) {
    for (let r = 0; r < 1500; r++) show(f, pick(odds), pick(odds))
    for (const v of strange) show(f, v, 2), show(f, 2, v)
    for (let r = 0; r < 300; r++) show(f, r, 2)
  }
  // The old function must not run any more.
  Math[name] = x => x + 1000
  for (const f of fs) for (let r = 0; r < 200; r++) show(f, r, 2)
  let reads = 0
  Object.defineProperty(Math, name, { configurable: true, get() { reads++; return real } })
  for (const f of fs) for (let r = 0; r < 200; r++) show(f, r, 2)
  add(reads)
  Object.defineProperty(Math, name, { value: real, writable: true, enumerable: false, configurable: true })
}
{
  const f = make('function leave() { H[1] = 1; if (H[2]) { H[2] = 0; globalThis.Math = { sqrt: x => -x, imul: Math.imul } } return 4 } return function (a) { D[1] = Math.sqrt(a + leave()); return D[1] }'), real = Math
  for (let r = 0; r < 3000; r++) { H[2] = r == 2500; show(f, r) }
  globalThis.Math = real
  show(f, 5)
}
for (const body of ['~a', '~~a', '~(H[1] + a)', '-~a', '~a & b', '~a >>> 1', '(~a + b) / 2', '~(a > b)', '~H[a & 63]']) {
  const f = make('return function (a, b) { H[2] = a; var i = 0, s = 0; for (i = 0; i < 2; i = i + 1 | 0) { s = ' + body + '; H[1] = s } return s }')
  for (let r = 0; r < 1500; r++) show(f, r % 3 ? r - 700 : pick(odds), r)
  for (const v of strange) show(f, v, 1)
  for (let r = 0; r < 300; r++) show(f, r, r)
}
done()
`

// Branches on an element whose index is known to be in bounds, and constant shifts of 32 bits and more.
const numericBranch = String.raw`
const B = new ArrayBuffer(256), H8 = new Int8Array(B), H32 = new Int32Array(B), U32 = new Uint32Array(B), F32 = new Float32Array(B), F64 = new Float64Array(B), C8 = new Uint8ClampedArray(B)
const make = body => Function('H8', 'H32', 'U32', 'F32', 'F64', 'C8', 'return function (a, b) { var v = 16, w = 1e10, u = 2147483648, i = 0; ' + body + ' }')(H8, H32, U32, F32, F64, C8)
for (const body of ['H8[a & 15] = 1; if (C8[a & 15]) b--; return b', 'H8[a & 15] = b; if (!C8[a & 15]) b = 77; return b', 'if (U32[v & 31] < 1) if (F32[v & 31]) b = 5; return b', 'if (U32[v & 31] < 1) if (H32[v & 31]) b = 5; return b',
  'for (i = 0; i < 4; i = i + 1 | 0) { H8[a & 15] = F64[0]; if (C8[a & 15]) b--; } return b', 'H32[5] = a; return H32[5] ? b : 9',
  'H32[0] = u >>> w; return u >>> w < 1', 'H32[0] = -1 >>> w; return (-1 >>> w) / 2', 'H32[0] = -1 >>> 4294967297; return (-1 >>> 4294967297) / 2', 'H32[0] = a << w; return u >>> 32 < a']) {
  const f = make(body)
  for (let r = 0; r < 3000; r++) { H32.fill(0); F64.fill(r & 1, 0, 3); add(f(r & 7, r % 5)) }
}
done()
`

// A guard that fails on every call must not compile the function each time.
const numericRetry = String.raw`
const H = new Int32Array(8), start = Date.now()
const fs = Function('H', 'var g = 0; return [function (a, b) { H[1] = a; g = (a | 0) % (b | 0); return g }, function (a, b) { H[1] = a; g = ((a | 0) % (b | 0)) * 0.5; return g }, function (a, b) { H[1] = a; g = -(a | 0) * (b | 0); return g }]')(H)
for (const f of fs) {
  let zeros = 0
  for (let r = 0; r < 3e6; r++) if (f(r, 0) === 0) zeros++
  add(zeros), add(1 / f(-4, 2)), add(f(7, 4))
}
// Compiling on each call takes over half a minute.
add(Date.now() - start < 1e4)
done()
`

// Products above 2 ** 53 round before a bit operation or a store takes the low bits.
const numericProduct = String.raw`
const H = new Int32Array(8), big = [2147483647, -2147483648, -2147483647, 2147483645, 94906267, 4194305, 1048577, -3, 0]
for (const b of ['(x * y) | 0', '63 >> (x * y)', '63 >>> (x * 2147483647)', '(x * y) ^ 5', '(x * y + 1) | 0', '0 - x * y | 0', 'x * y', '(x * 1048576) | 0', '(x * 1048577) | 0', '(x * 1048575 + y) | 0',
  '(x * -2147483648) | 0', '((x >>> 0) * y) | 0', '((x & 65535) * (y >>> 16)) | 0', '(m * 2147483647) | 0', 'x * y * 3 | 0', '~(x * y)', '-(x * y) | 0']) {
  const f = Function('H', 'return function (a, b) { var x = 0, y = 0, m = 2147483647; H[1] = a; H[3] = b; x = H[1] | 0; y = H[3] | 0; H[2] = ' + b + '; return H[2] | 0 }')(H)
  for (let r = 0; r < 2000; r++) add(f(r, r & 15))
  for (const x of big) for (const y of big) add(b + f(x, y))
  for (let r = 0; r < 2000; r++) add(f(pick(big), pick(big)))
}
done()
`

export default { numericExits, numericFirst, numericMath, numericBranch, numericRetry, numericProduct, numericPower, numericWrap, numericSnapshot, numericInline, numericKinds, numeric, numericViews, numericMemory, numericReuse, numericJoin, numericWide }
