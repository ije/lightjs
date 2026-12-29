// Each realm caches lookups in its own objects, and any realm can change them. Run
// hot code in one realm, change what it depends on, and compare its results.
// The value of the script is a list of the differences.
let failures = ''
// [name, script with hot() and the object o, change of o, result before, result after]
const tests = [
  ['proto value', 'class A{m(){return 1}} class B extends A{} var b=new B; var hot=()=>b.m(); var o=A.prototype', o => { o.m = () => 2 }, 1, 2],
  ['shadow', 'class A{m(){return 1}} class B extends A{} class C extends B{} var b=new C; var hot=()=>b.m(); var o=B.prototype', o => { o.m = () => 2 }, 1, 2],
  ['shadow define', 'class A{get x(){return 1}} class B extends A{} class C extends B{} var b=new C; var hot=()=>b.x; var o=B.prototype', o => { Object.defineProperty(o, 'x', { get: () => 2 }) }, 1, 2],
  ['absent then present', 'var p={q:1}; var b=Object.create(p); var hot=()=>b.zz; var o=p', o => { o.zz = 2 }, undefined, 2],
  ['absent on Object.prototype', 'var b={a:1}; var hot=()=>b.zy; var o=Object.prototype', o => { o.zy = 2 }, undefined, 2],
  ['delete', 'function F(){} F.prototype.k=1; F.prototype.l=3; var b=new F; var hot=()=>b.k; var o=F.prototype', o => { delete o.k }, 1, undefined],
  ['global', 'var hot=()=>gname; globalThis.gname=1; var o=globalThis', o => { o.gname = 2 }, 1, 2],
  ['global accessor', 'globalThis.gacc=1; var hot=()=>gacc; var o=globalThis', o => { Object.defineProperty(o, 'gacc', { get: () => 2 }) }, 1, 2],
  ['builtin global', 'var hot=()=>Math.abs(-1); var o=globalThis', o => { o.Math = { abs: () => 2 } }, 1, 2],
  ['builtin method', 'var hot=()=>"abc".indexOf("b"); var o=String.prototype', o => { o.indexOf = () => 2 }, 1, 2],
  ['builtin array method', 'var arr=[1,2]; var hot=()=>arr.indexOf(2); var o=Array.prototype', o => { o.indexOf = () => 2 }, 1, 2],
  ['number proto', 'var n=5; var hot=()=>n.nn; var o=Number.prototype', o => { o.nn = 2 }, undefined, 2],
  ['number proto from Object', 'var n=5; var hot=()=>n.nm; var o=Object.prototype', o => { o.nm = 2 }, undefined, 2],
  ['constructor prototype', 'function G(){this.a=1} G.prototype.v=1; var hot=()=>new G().v; var o=G', o => { o.prototype = { v: 2 } }, 1, 2],
  ['setter added', 'class A{} class B extends A{constructor(){super();this.w=1}} var hot=()=>new B().w; var o=B.prototype', o => { Object.defineProperty(o, 'w', { get: () => 2, set() {} }) }, 1, 2],
  ['assigned setter', 'class A{} class B extends A{constructor(){super();}} var hot=()=>{var t=new B();t.w=1;return t.w}; var o=A.prototype', o => { Object.defineProperty(o, 'w', { get: () => 2, set() {} }) }, 1, 2],
  ['setPrototypeOf', 'class A{m(){return 1}} class B extends A{} var b=new B; var hot=()=>b.m(); var o=B.prototype', o => { Object.setPrototypeOf(o, { m: () => 2 }) }, 1, 2],
  ['iterator', 'var arr=[1]; var hot=()=>{for(const x of arr)return x}; var o=Array.prototype', o => { o[Symbol.iterator] = function* () { yield 2 } }, 1, 2],
  ['spread', 'var arr=[1]; var hot=()=>[...arr][0]; var o=Array.prototype', o => { o[Symbol.iterator] = function* () { yield 2 } }, 1, 2],
  ['iterator next', 'var arr=[1]; var hot=()=>{var [x]=arr;return x}; var o=Object.getPrototypeOf([][Symbol.iterator]())', o => { o.next = () => ({ value: 2, done: false }) }, 1, 2],
  ['species', 'var arr=[1]; var hot=()=>arr.map(x=>x).length; var o=Array', o => { Object.defineProperty(o, Symbol.species, { value: function () { return { length: 2 } } }) }, 1, 2],
  ['array constructor', 'var arr=[1]; var hot=()=>arr.slice().length; var o=Array.prototype', o => { o.constructor = { [Symbol.species]: function () { this.q = 1 } } }, 1, 1],
  ['hole', 'var arr=[,1]; var hot=()=>arr[0]; var o=Array.prototype', o => { o[0] = 2 }, undefined, 2],
  ['hole on Object', 'var arr=[,1]; var hot=()=>arr[0]; var o=Object.prototype', o => { o[0] = 2 }, undefined, 2],
  ['past the end', 'var arr=[1]; var hot=()=>arr[3]; var o=Array.prototype', o => { o[3] = 2 }, undefined, 2],
  ['string index', 'var s="a"; var hot=()=>s[3]; var o=String.prototype', o => { o[3] = 2 }, undefined, 2],
  ['string index on Object', 'var s="a"; var hot=()=>s[4]; var o=Object.prototype', o => { o[4] = 2 }, undefined, 2],
  ['arguments', 'function f(){return arguments[2]} var hot=()=>f(1); var o=Object.prototype', o => { o[2] = 2 }, undefined, 2],
  ['store setter on index', 'var got=0; var hot=()=>{var a=[];a.length=1;a[0]=1;return a[0]}; var o=Array.prototype', o => { Object.defineProperty(o, 0, { get: () => 2, set() {} }) }, 1, 2],
  ['push setter', 'var hot=()=>{var a=[];a.push(1);return a[0]}; var o=Array.prototype', o => { Object.defineProperty(o, 0, { get: () => 2, set() {} }) }, 1, 2],
  ['proto of Array.prototype', 'var arr=[,1]; var hot=()=>arr[0]; var o=Array.prototype', o => { Object.setPrototypeOf(o, { 0: 2 }) }, undefined, 2],
  ['regexp exec', 'var hot=()=>"abc".replace(/b/,"1")[1]; var o=RegExp.prototype', o => { o.exec = () => null }, '1', 'b'],
  ['regexp flags', 'var hot=()=>"abcb".replace(/b/g,"1"); var o=RegExp.prototype', o => { Object.defineProperty(o, 'flags', { get: () => '' }) }, 'a1c1', 'a1cb'],
  ['regexp exec deleted', 'RegExp.prototype.exec=RegExp.prototype.exec; var hot=()=>{try{return "abc".search(/b/)}catch(e){return 2}}; var o=RegExp.prototype', o => { delete o.exec }, 1, 1],
  ['instanceof', 'class A{} var b=new A; var hot=()=>b instanceof A; var o=A', o => { Object.defineProperty(o, Symbol.hasInstance, { value: () => false }) }, true, false],
  ['in', 'var b=Object.create({}); var hot=()=>"yy" in b; var o=Object.getPrototypeOf(b)', o => { o.yy = 1 }, false, true],
  ['toString', 'class A{toString(){return "1"}} var b=new A; var hot=()=>`${b}`; var o=A.prototype', o => { o.toString = () => '2' }, '1', '2'],
  ['valueOf', 'class A{valueOf(){return 1}} var b=new A; var hot=()=>b+0; var o=A.prototype', o => { o.valueOf = () => 2 }, 1, 2],
  ['default text', 'var b={}; var hot=()=>""+b; var o=Object.prototype', o => { o.toString = () => '2' }, '[object Object]', '2'],
  ['toPrimitive', 'var b={}; var hot=()=>""+b; var o=Object.prototype', o => { o[Symbol.toPrimitive] = () => '2' }, '[object Object]', '2'],
  ['super', 'class A{m(){return 1}} class B extends A{m(){return super.m()}} var b=new B; var hot=()=>b.m(); var o=A.prototype', o => { o.m = () => 2 }, 1, 2],
  ['super setter', 'var z=0; class A{set v(x){z=1}} class B extends A{s(){super.v=1;return z}} var b=new B; var hot=()=>{z=0;return b.s()}; var o=A.prototype', o => { Object.defineProperty(o, 'v', { set(x) { } }) }, 1, 0],
  ['freeze', 'var b={a:0}; var hot=()=>{b.a=0;b.a=1;return b.a}; var o=b', o => { o.a = 0; Object.freeze(o) }, 1, 0],
  ['freeze wide', 'var b={}; for(var i=0;i<70;i++)b["f"+i]=i; var hot=()=>{b.f69=1;b.f69=2;return b.f69}; var o=b', o => { o.f69 = 0; Object.freeze(o) }, 2, 0],
  ['symbol key', 'var k=Symbol(); var b={k,[k]:1}; var hot=()=>b[k]; var o=b', o => { o[o.k] = 2 }, 1, 2],
  ['symbol key added', 'var k=Symbol(); var b={k}; var hot=()=>b[k]; var o=b', o => { o[o.k] = 2 }, undefined, 2],
  ['foreign symbol key', 'var b={a:1}; var hot=()=>Object.getOwnPropertySymbols(b).length; var o=b', o => { o[Symbol()] = 2 }, 0, 1],
  ['null prototype', 'var b=Object.create(null); b.a=1; var hot=()=>b.zx; var o=b', o => { o.zx = 2 }, undefined, 2],
  ['delete field', 'var b={a:0,x:1,c:3}; var hot=()=>b.x; var o=b', o => { delete o.x }, 1, undefined],
  ['delete other field', 'var b={a:0,x:1,c:3}; var hot=()=>b.c; var o=b', o => { delete o.a }, 3, 3],
  ['numeric keys', 'var b={}; for(let i=0;i<9;i++)b[i]=1; var hot=()=>b[3]; var o=b', o => { delete o[3] }, 1, undefined],
  ['array trim', 'var a=[]; a[4294967000]=1; a.x=1; var hot=()=>a[4294967000]; var o=a', o => { o.length = 0 }, 1, undefined],
  ['collection method', 'var m=new Map([[1,1]]); var hot=()=>m.get(1); var o=Map.prototype', o => { o.get = () => 2 }, 1, 2],
  ['private', 'class A{#p=1;g(){return this.#p}} var b=new A; var hot=()=>b.g(); var o=A.prototype', o => { o.g = () => 2 }, 1, 2],
  ['field initializer', 'class A{p=1} var hot=()=>new A().p; var o=Object.prototype', o => { Object.defineProperty(o, 'p', { get: () => 2, set() {}, configurable: true }) }, 1, 1],
]
for (const [name, source, change, before, after] of tests) {
  for (const from of ['self', 'main', 'sibling', 'child']) {
    // The main realm keeps its own prototypes.
    if (from === 'child' && /var o=(Array|String|Object|Number|RegExp|Map|globalThis)/.test(source)) continue
    const child = createRealm()
    const owner = from === 'child' ? eval : code => child.eval(code)
    const other = { self: owner, main: eval, sibling: code => createRealm().eval(code), child: code => child.eval(code) }[from]
    const { hot, o } = owner(`(function () { ${source}; return { hot, o } })()`)
    const repeat = owner('(function (hot, n) { let r; for (let i = 0; i < n; i++) r = hot(); return r })')
    const check = (when, n, want) => {
      const got = repeat(hot, n)
      if (!Object.is(got, want)) failures += `${name}, changed by ${from}, ${when}: ${String(got)}\n`
    }
    check('before', 20000, before)
    other(`(${change})`)(o)
    check('first', 1, after)
    check('after', 20000, after)
  }
}
failures
