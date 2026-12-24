// Hot object code: random programs and exact scenarios of past bugs. Each
// program prints its results.

// Classes, methods and functions that call each other while events change
// prototypes, attributes and layouts. The point of a stack overflow differs
// between engines, so such a program only prints that it had one.
// The memory limits differ too, so a program ends once it has a long text.
export function program(seed) {
  const rnd = n => { seed ^= seed << 13; seed ^= seed >>> 17; seed ^= seed << 5; return (seed >>> 0) % n }
  const pick = a => a[rnd(a.length)], chance = p => rnd(100) < p
  const out = [], F = ['a', 'b', 'c', 'd', 'e', 'x', 'y', 'n', 'long1', 'q']
  const classes = 2 + rnd(3), nm = 3 + rnd(5), nf = 2 + rnd(4)
  const lits = ['0', '1', '-1', '2.5', '-0', 'NaN', '1e9', '4294967296', '"s"', '"7"', '""', 'null', 'undefined', 'true', 'false', '100', '3', '-1n', '5n']
  let noargs = false, depth = 0, calls = 0, scope, level, inMethod, inCtor
  const num = () => pick(['0', '1', '2', '3', '-1', '2.5', '100', '7', 'tick', 'G0'])
  function obj() { const o = [...scope.objs, 'O' + rnd(3)]; if (inMethod) o.push('this', 'this', 'this'); return pick(o) }
  function expr(d = 0) {
    if (d > 2 || chance(25)) return pick([num(), num(), pick(scope.vars), pick(scope.vars), pick(lits), `${obj()}.${pick(F)}`])
    switch (rnd(17)) {
      case 0: case 1: case 2: return `${obj()}.${pick(F)}`
      case 3: case 4: return `(${expr(d + 1)} ${pick(['+', '-', '*', '+', '-'])} ${expr(d + 1)})`
      case 5: return `(${expr(d + 1)} ${pick(['|', '&', '^', '<<', '>>', '>>>'])} ${expr(d + 1)})`
      case 6: return `(${expr(d + 1)} ${pick(['<', '>', '<=', '>=', '==', '!=', '===', '!=='])} ${expr(d + 1)})`
      case 7: return `(${expr(d + 1)} ? ${expr(d + 1)} : ${expr(d + 1)})`
      case 8: return `(${expr(d + 1)} ${pick(['&&', '||', '??'])} ${expr(d + 1)})`
      case 9: case 10: case 11: return call(d)
      case 12: return `${pick(['-', '!', '~', '+', 'typeof '])}(${expr(d + 1)})`
      case 13: return `A${rnd(2)}[${pick(['1', '2', 'tick & 3', num(), pick(scope.vars)])}]`
      case 14: if (calls < 2 && level > 0) { calls++; return `new C${rnd(classes)}(${args(d)})` } return num()
      case 15: return pick([`(${expr(d + 1)} % ${num()})`, `(${expr(d + 1)} / ${num()})`, `(${obj()} instanceof C${rnd(classes)})`])
      default: return pick([`{${pick(F)}: ${expr(d + 1)}, ${pick(F)}: ${num()}}`, `[${expr(d + 1)}, ${num()}]`, `A${rnd(2)}.length`]).replace(/^\{.*$/, '($&)')
    }
  }
  const args = d => Array.from({ length: rnd(4) }, () => expr(d + 1)).join(', ')
  function call(d) {
    if (calls >= 3 || !level) return num()
    calls++
    if (inMethod || chance(50)) return `${obj()}.m${rnd(Math.min(level, nm))}(${args(d)})`
    if (level <= nm) return num(); return `f${rnd(Math.min(level - nm, nf))}(${args(d)})`
  }
  function stmt(d) {
    switch (rnd(12)) {
      case 0: case 1: { const v = 'v' + scope.n++, s = `var ${v} = ${expr()}`; scope.vars.push(v); return s }
      case 2: case 3: case 4: return `${obj()}.${pick(F)} = ${expr()}`
      case 5: return `${pick(scope.vars)} = ${expr()}`
      case 6: return `if (${expr()}) { ${block(d + 1)} }${chance(50) ? ` else { ${block(d + 1)} }` : ''}`
      case 7: if (d < 2) { const v = 'i' + scope.n++, c = calls; calls = Math.max(calls, 2); const b = block(d + 1); calls = c + 1; return `for (var ${v} = 0; ${v} < ${1 + rnd(4)}; ${v}++) { ${chance(15) ? `if (${expr(2)}) ${pick(['break', 'continue'])}; ` : ''}${b} }` }
      case 8: return chance(30) ? `if (${chance(50) ? 'tick % 37 == 5' : expr(2)}) throw ${pick(['"T1"', 'new Error("e")', 'tick'])}` : `return ${expr()}`
      case 9: return `${obj()}.${pick(F)}${pick(['++', '--', ' += ' + expr(1), ' -= ' + num()])}`
      case 10: return `A${rnd(2)}[${pick(['0', '1', '2', 'tick & 3'])}] = ${expr()}`
      default: return expr()
    }
  }
  const block = d => Array.from({ length: 1 + rnd(3) }, () => stmt(d)).join('; ')
  function body(lv, params, method, ctor) {
    level = lv; calls = 0; inMethod = method; inCtor = ctor
    scope = { vars: [...params], objs: params.slice(0, 1), n: 0 }
    if (!params.length) scope.vars.push('G0')
    const n = 1 + rnd(5), s = []
    for (let i = 0; i < n; i++) s.push(stmt(0))
    if (!noargs && chance(12)) s.push(`G1 = arguments.length + String(arguments[${rnd(3)}])`)
    if (!ctor && chance(85)) s.push('return ' + expr())
    return s.join('; ')
  }
  const params = () => ['p', 'q', 'r'].slice(0, rnd(4))
  out.push(`${chance(25) ? '"use strict"; ' : ''}var tick = 0, G0 = 1, G1 = 0, A0 = [1, 2.5, "x", null], A1 = [1, 2, 3, 4], digest = 0, deep = false, junk`)
  for (let c = 0; c < classes; c++) {
    const p = params(), fields = F.filter(() => chance(45)), s = fields.map(f => `this.${f} = ${pick([...p, ...p, num(), pick(lits)])}`)
    const b = chance(25) ? body(1, p, true, true) : ''
    if (chance(30)) out.push(`class C${c} { constructor(${p}) { ${s.join('; ')}; ${b} } }`)
    else if (chance(30)) out.push(`var C${c} = function (${chance(20) ? p : ''}) { ${pick(['', 'var z; '])}${chance(15) ? 'return ' : ''}this.init.apply(this, arguments) }; C${c}.prototype.init = function (${p}) { ${s.join('; ')}; ${b} }`)
    else out.push(`function C${c}(${p}) { ${s.join('; ')}; ${b}${chance(8) ? '; return ' + pick(['5', 'null', '{ a: 1, m0() { return 2 } }']) : ''} }`)
  }
  for (let c = 0; c < classes; c++) for (let m = 0; m < nm; m++) if (m < 2 || chance(60)) {
    const p = params()
    noargs = chance(12)
    out.push(`C${c}.prototype.m${m} = ${noargs ? `(${p}) => { ${body(m, p, false)} }` : `function (${p}) { ${body(m, p, true)} }`}`)
  }
  if (chance(40)) out.push(`Object.setPrototypeOf(C1.prototype, C0.prototype)`)
  noargs = false
  for (let f = 0; f < nf; f++) { const p = ['p', 'q', 'r'].slice(0, 1 + rnd(3)); out.push(`function f${f}(${p}) { ${body(nm + f, p, false)} }`) }
  for (let o = 0; o < 3; o++) out.push(`var O${o} = { a: ${o}, b: 1 }; try { O${o} = new C${rnd(classes)}(${pick(['O0', '{}', pick(lits)])}, ${num()}, ${pick(lits)}) } catch (e) {}`)
  const value = () => pick([`O${rnd(3)}`, `O${rnd(3)}`, `O${rnd(3)}`, `new C${rnd(classes)}(tick, ${num()})`, `{ a: 1, m0: C0.prototype.m0 }`, pick(lits), 'tick'])
  const event = () => { if (chance(10)) return pick([`C${rnd(classes)}.prototype.init = function (p) { this.a = p; this.b = arguments.length }`, `C${rnd(classes)}.prototype.init.apply = function (t, a) { t.x = a.length }`, `C${rnd(classes)}.prototype = { m0() { return 1 }, init(p) { this.q = p } }`]); const c = rnd(classes), f = pick(F), m = rnd(nm); return pick([
    `C${c}.prototype.m${m} = function (p) { return tick }`, `C${c}.prototype.${f} = ${pick(lits)}`, `delete O${rnd(3)}.${f}`,
    `Object.defineProperty(O${rnd(3)}, '${f}', { get() { return tick & 7 }, set(v) { G1 = 1 }, configurable: true })`,
    `Object.defineProperty(C${c}.prototype, '${f}', { get() { return this === undefined ? 1 : 5 }, configurable: true })`,
    `Object.setPrototypeOf(O${rnd(3)}, C${rnd(classes)}.prototype)`, `Object.freeze(O${rnd(3)})`, `O${rnd(3)} = new C${c}(1, 2, 3)`,
    `Object.prototype.${f} = 3; delete Object.prototype.${f}`, `Object.prototype.zz = 1`, `f0 = function (p) { return p }`, `G0 = ${pick(lits)}`, `A1.length = 2`, `A0 = [1.5, , 3]`,
    `Object.defineProperty(C${c}.prototype, '${f}', { value: 9, writable: false, configurable: true })`, `O${rnd(3)}.m${m} = f0`, `delete C${c}.prototype.m${m}`, `O${rnd(3)}.w${rnd(9)} = 1; O${rnd(3)}.v${rnd(9)} = 2`]) }
  out.push(`function show(v, d) { if (typeof v == 'function') return 'F'; if (typeof v == 'bigint') return v + 'n'; if (typeof v != 'object' || !v) return typeof v == 'string' ? JSON.stringify(v.slice(0, 60)) + v.length : Object.is(v, -0) ? '-0' : String(v); if (d > 1) return 'O'; var s = ''; for (var k of Object.keys(v).slice(0, 12)) { var w; try { w = v[k] } catch (e) { w = e.name } s += k + ':' + show(w, d + 1) + ',' } return (Array.isArray(v) ? '[' : '{') + s + '}' }`)
  out.push(`function add(s) { for (var i = 0; i < s.length; i++) digest = Math.imul(digest ^ s.charCodeAt(i), 16777619) }`)
  out.push(`function run(f, g) { var r; try { var a = g(); r = a.length > 2 ? f(a[0], a[1], a[2]) : f(a[0], a[1]) } catch (e) { if (e instanceof RangeError) deep = true; r = e && e.name ? e.name : e } add(tick + ' ' + show(r, 0)) }`)
  const N = 260 + rnd(300)
  out.push(`for (tick = 0; tick < ${N}; tick++) {`)
  for (let i = 0; i < 4; i++) out.push(`  switch (${pick(['0', '0', 'tick % 3', 'tick > 200 ? tick & 1 : 0'])}) { case 0: run(f${rnd(nf)}, () => [${value()}, ${value()}, ${value()}]); break; default: run(f${rnd(nf)}, () => [${value()}, ${value()}]) }`)
  for (let i = 0; i < rnd(6); i++) out.push(`  if (tick == ${60 + rnd(N)}) try { ${event()} } catch (e) { add(String(e.name)) }`)
  out.push(`  if (tick % 50 == 0) add(show([O0, O1, O2, A0, A1, G0, G1], 0)), A0 = [1, 2.5, "x", null], A1 = [1, 2, 3, 4]${chance(30) ? '; if (tick % 100 == 0) for (var i = 0; i < 60000; i++) junk = [i, { a: junk && i }]' : ''}`)
  out.push(`  if ([O0, O1, O2].some(o => ${JSON.stringify(F)}.some(k => typeof o[k] == 'string' && o[k].length > 1e5))) break`)
  out.push(`}`, `console.log(deep ? 'deep' : digest)`)
  return out.join('\n')
}

export const programs = [
  // Equality of every pair of kinds in optimized code.
  String.raw`
    var vals=[undefined,null,true,false,0,-0,NaN,1,'','a','ab',String.fromCharCode(97),'é','a'+'b',{},[],Math.abs,Math,1n,10n,2n**70n,2n**70n,'0'];
    var nm=['undef','null','true','false','0','-0','NaN','1','""','a','ab','a2','é','ab2','{}','[]','abs','Math','1n','10n','big','big2','"0"']
    function c(a,b){return a===b?1:0} function s(a,b){return a===b}
    function br(a,b){if(a==b)return 1;if(a!=b)return 2;return 3} function e(a,b){return a==b}
    var seen={}
    for(var k=0;k<30;k++)for(var i=0;i<vals.length;i++)for(var j=0;j<vals.length;j++){
     var x=c(vals[i],vals[j]),y=Object.is(vals[i],vals[j])||(vals[i]===0&&vals[j]===0);if(i==6||j==6)y=false;if(x!=+y)seen['c '+nm[i]+' '+nm[j]]=x
     if(i!=j){x=br(vals[i],vals[j]);y=(vals[i]==vals[j])?1:2;if(x!=y)seen['br '+nm[i]+' '+nm[j]]=x}}
    console.log(JSON.stringify(seen))
  `,
  // Constants of both numeric types at one site.
  String.raw`
    var out=[];var L=1;var seedy=0;
    var pick=a=>a[(seedy++)%a.length];
    var g=t=>t===L?pick([0n,1n,-1n,100n,2n**63n-1n,0x80000000n]):pick([0,1,-1,7,2.5,100,65535,-2147483648]);
    var bad=[];
    for(var i=0;i<6000;i++){seedy=i;var t=i%3?1:2;var r=g(t);var a=t==1?[0n,1n,-1n,100n,2n**63n-1n,0x80000000n]:[0,1,-1,7,2.5,100,65535,-2147483648];var w=a[i%a.length];if(r!==w&&bad.length<9)bad.push(i+':'+String(r)+(typeof r)+'/'+String(w))}
    console.log(bad.join(' ')||'ok')
  `,
  // Forwarding constructors whose initializer, apply and prototype change.
  String.raw`
    var Class={create:function(){return function(){this.initialize.apply(this,arguments)}}};
    var V=Class.create();V.prototype={initialize:function(x,y,z){this.x=(x?x:0);this.y=(y?y:0);this.z=z},len:function(){return this.x*this.x+this.y*this.y}};
    var W=Class.create();W.prototype={initialize:function(a){this.a=new V(a,2);if(a%97==5)throw 'T'+a;this.n=arguments.length},g:function(){return this.a.len()+this.n}};
    var U=Class.create();U.prototype={initialize:function(a){this.a=a;return {q:1}}};
    var s=0,t='';
    function f(i){var v=new V(i,1,2),w=new W(i,i,i);var u=new U(i);return v.len()+w.g()+u.a+v.z}
    for(var i=0;i<6000;i++){try{s+=f(i)}catch(e){t+=e}
     if(i==3000){var o=V.prototype.initialize;V.prototype.initialize=function(x,y,z){this.x=7;this.y=8;this.z=9}}
     if(i==4000)V.prototype.initialize=o; if(i==4500)U.prototype={initialize:function(){this.a=5}};
     if(i==5000)V.prototype.initialize.apply=function(t,a){t.x=1;t.y=2;t.z=a.length}; if(i==5200)delete V.prototype.initialize.apply;if(i==5500){var ap=Function.prototype.apply;Function.prototype.apply=function(t){t.x=t.y=t.z=t.a=1;t.n=t.a={len(){return 3}}}}if(i==5600)Function.prototype.apply=ap}
    var h=0;s=s+t;for(var i=0;i<s.length;i++)h=Math.imul(h,31)+s.charCodeAt(i)|0;console.log(h + ' ' + s.length)
  `,
  // Constructors with more fields than the default layout.
  String.raw`
    var keys='abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ'.split('');
    function mk(n){return Function(keys.concat(keys.map(k=>k+'1')).slice(0,n).map((k,i)=>'this.'+k+'='+i).join(';'))}
    var out=[];
    for(var n of [0,1,7,8,9,10,23,24,25,40,63,64,65,90]){var F=mk(n),G=Function('F','return function K(e){if(e)return;F.call(this)}')(F);
     for(var i=0;i<40;i++){var o=new G(i&1);var c=0;for(var k in o)c+=o[k];
      out.push(Object.keys(o).length,c,JSON.stringify(o).length,'a' in o,o.hasOwnProperty('b'),Object.keys({...o}).length,Object.keys(Object.assign({},o)).length,o['\xff'],Object.getOwnPropertyNames(o).join('').length);
      if(i%7==0){o.zz=1;o.yy=2;delete o.a;out.push(Object.keys(o).join(''))}
      if(i%11==0){var p={...o};for(var j=0;j<30;j++)p['q'+j]=j;for(var j=0;j<12;j++){p['r'+j]=1}out.push(JSON.stringify(p))}
      if(i%13==0){Object.freeze(o);o.t=1;out.push(o.t,Object.isFrozen(o))}
      if(i%5==0){try{Object.defineProperty(o,'gg',{get(){return 5}})}catch(e){out.push(e.name)}}
     }}
    var h=0,s=out.join();for(var i=0;i<s.length;i++)h=Math.imul(h,31)+s.charCodeAt(i)|0;console.log(h + ' ' + s.length)
  `,
  // Class instances: fields, inheritance, new.target and built-in parents.
  String.raw`
    var out=[];var T=(n,f)=>{try{out.push(n+':'+f())}catch(e){out.push(n+'!'+e.name+' '+e.message.slice(0,0))}};
    class A{constructor(x){this.x=x;this.nt=new.target&&new.target.name}}
    class A2{constructor(x){this.x=x}}
    class F1{a=1;#p=2;['c'+1]=3;get p(){return this.#p}static has(o){return #p in o}}
    class B extends A{constructor(x){super(x);this.y=1}}
    class B2 extends A2{z=5;constructor(x,...r){super(x,...r);this.y=1}}
    class B3 extends B2{}
    class B4 extends F1{q=this.a+1}
    class Arr extends Array{sum(){return this.length}}
    class Er extends Error{constructor(m){super(m);this.k=1}}
    class M extends Map{} class Pr extends Promise{} class Fn extends Function{} class O extends Object{w=1} class U8 extends Uint8Array{}
    class Ret{constructor(){return {r:1}}} class RetP{constructor(){return 1}} class DRet extends A2{constructor(){super();return 1}}
    class NoSuper extends A2{constructor(){}} class Twice extends A2{constructor(){super();super()}}
    class Esc extends A2{constructor(){var f=()=>super(4);f();this.t=1}}
    class Ev extends A2{constructor(){eval('super(9)')}}
    function Old(x){this.x=x} class FromOld extends Old{constructor(){super(3);this.o=1}}
    var Bd=A2.bind(null,7);Bd.prototype=A2.prototype; class FromBd extends Bd{} class FromProxy extends new Proxy(A,{}){}
    class Many{constructor(){for(var i=0;i<30;i++)this['k'+i]=i;this.a1=1;this.a2=2;this.a3=3;this.a4=4;this.a5=5;this.a6=6;this.a7=7;this.a8=8;this.a9=9;this.a10=10}}
    for(var it=0;it<200;it++){out=[];
    T('A',()=>JSON.stringify(new A(1)));T('A2',()=>JSON.stringify(new A2(1)));T('F1',()=>{var o=new F1;return JSON.stringify(o)+o.p+F1.has(o)+F1.has({})});
    T('B',()=>JSON.stringify(new B(1)));T('B2',()=>JSON.stringify(new B2(1)));T('B3',()=>JSON.stringify(new B3(1))+(new B3 instanceof A2));T('B4',()=>JSON.stringify(new B4)+new B4().p);
    T('Arr',()=>{var a=new Arr(1,2,3);return a.sum()+a.map(x=>x*2).constructor.name});T('Er',()=>{var e=new Er('m');return e+e.k+(e instanceof Er)+Object.prototype.toString.call(e)});
    T('M',()=>new M([[1,2]]).get(1));T('Pr',()=>new Pr(()=>{}) instanceof Pr);T('Fn',()=>new Fn('return 5')());T('O',()=>JSON.stringify(new O(1)));T('U8',()=>new U8(4).length);
    T('Ret',()=>JSON.stringify(new Ret));T('RetP',()=>JSON.stringify(new RetP));T('DRet',()=>new DRet);T('NoSuper',()=>new NoSuper);T('Twice',()=>new Twice);T('Esc',()=>JSON.stringify(new Esc));T('Ev',()=>JSON.stringify(new Ev));
    T('FromOld',()=>JSON.stringify(new FromOld)+(new FromOld instanceof Old));T('FromBd',()=>JSON.stringify(new FromBd));T('FromProxy',()=>JSON.stringify(new FromProxy(2)));
    T('RC',()=>Object.getPrototypeOf(Reflect.construct(A2,[1],Array))===Array.prototype);T('RC2',()=>JSON.stringify(Reflect.construct(A,[1],Map)));T('RC3',()=>JSON.stringify(Reflect.construct(B,[1],Map)));
    T('call',()=>A2(1));T('Many',()=>JSON.stringify(new Many));T('del',()=>{var o=new B2(1);delete o.x;o.x=2;return JSON.stringify(o)});
    T('fr',()=>{'use strict';var o=Object.freeze(new B2(1));o.q=1;return 1});T('ts',()=>String(new A2)+Object.prototype.toString.call(new B3)+(new A2).constructor.name);
    T('df',()=>{class X{constructor(){Object.defineProperty(this,'d',{get(){return 7}});this.e=this.d}}return new X().e});
    T('proto',()=>{class X{} X.prototype.v=1;var o=new X;o.v=2;return o.v+X.prototype.v});
    T('setter',()=>{var l=0;class X{set v(q){l=q}constructor(){this.v=5}}var o=new X;return l+JSON.stringify(o)});
    T('fielddef',()=>{var l=0;class X{set v(q){l=q}}class Y extends X{v=3}var o=new Y;return l+JSON.stringify(o)});
    T('sym',()=>{var s=Symbol('u');class X{[s]=1;constructor(){this[s]++}}return new X()[s]});}
    console.log(out.join('\n'));
  `,
  // instanceof with changing prototypes and @@hasInstance, and truth tests.
  String.raw`
    var log=[];
    function A(){} function B(){} B.prototype=Object.create(A.prototype); class C extends B{} 
    var P=new Proxy(new B,{getPrototypeOf(){log.push('gp');return A.prototype}});
    function t(v,F){return v instanceof F}
    function run(tag){var vs=[new A,new B,new C,{},[],null,undefined,1,NaN,-0,'s','s'+Math.random(),true,false,function(){},Array,Symbol(),1n,P,Object.create(P),Object.create(null),Object.create(function(){}),A.prototype,B.prototype];
     var Fs=[A,B,C,Object,Array,Function];
     var r='';for(var F of Fs){for(var k=0;k<3;k++){r+=';';for(var v of vs)r+=t(v,F)?1:0}}
     console.log([tag, r, log.length].join(' '));log=[]}
    for(var i=0;i<30;i++)run(0);
    A.prototype=B.prototype;run(1);
    A.prototype={};run(2);
    A.prototype=3;try{t({},A)}catch(e){console.log(e.name)}
    console.log(t(1,A));A.prototype=B.prototype;run(3);
    Object.defineProperty(A,Symbol.hasInstance,{value:function(v){log.push(1);return v===1},configurable:true});run(4);
    delete A[Symbol.hasInstance];run(5);
    Object.setPrototypeOf(B,{[Symbol.hasInstance](v){return v===undefined}});run(6);
    Object.setPrototypeOf(B,A);run(7);
    var ar=()=>1;Object.setPrototypeOf(ar,A);for(var i=0;i<300;i++)t(new B,ar);console.log(t(new B,ar));ar.prototype=Array.prototype;console.log(t(new B, ar) + ' ' + t([], ar));
    for(var f of [null,1,{},'x']){try{t({},f);console.log('no')}catch(e){console.log(e.name)}}
    function tr(v){return v?1:0} function eq(v){return typeof v=='number'} var o='';
    for(var i=0;i<4000;i++){o='';for(var v of [0,-0,NaN,1,-1,1e-320,Infinity,'','a',null,undefined,true,false,{},[],Symbol(),0n,1n,Array,tr])o+=tr(v)+''+(eq(v)?'n':'')+(!v?'!':'')}console.log(o);
  `,
  // Prototype chains, stores through them and f.call.
  String.raw`
    var out=[],P=(...a)=>out.push(a.join());
    function big(e){if(e)return;for(var i=0;i<12;i++)this['f'+i]=i;this.a0=1;this.a1=1;this.a2=1;this.a3=1;this.a4=1;this.a5=1;this.a6=1;this.a7=1;this.a8=1}
    for(var i=0;i<20;i++)new big;
    var o=new big(1);Object.defineProperty(o,'q',{get(){return 4},configurable:true});P(Object.getOwnPropertyNames(o),o.q);
    var acc={get g(){return this.v},set g(x){this.v=x}};var c=Object.create(acc);c.g=3;P(c.g,Object.getOwnPropertyNames(acc));
    function A(){this.a=1}function B(){this.b=2}function C(){this.c=3}
    A.prototype={am(){return 'am'},x:1};B.prototype=new A;B.prototype.bm=()=>'bm';C.prototype=new B;C.prototype.cm=()=>'cm';
    function get(o){return [o.am&&o.am(),o.bm&&o.bm(),o.cm&&o.cm(),o.x,o.a,o.b,o.zz].join()}
    function add(o){o.zz=5;return o.zz}
    var cs=[new A,new B,new C,Object.create(new C),{},Object.create(null)];
    function all(t){for(var i=0;i<400;i++)for(var o of cs)get(o);P(t,cs.map(get).join('|'))}
    all('init');
    B.prototype.am=()=>'shadow';all('shadow');delete B.prototype.am;all('deleted');
    A.prototype.x=9;all('value');B.prototype.x=8;all('mid');C.prototype.a=7;all('field');
    Object.defineProperty(A.prototype,'x',{get(){return 'got'+this.b}});all('getter');delete B.prototype.x;all('getter2');
    Object.setPrototypeOf(B.prototype,{am:()=>'new',zz:'z'});all('relink');
    Object.setPrototypeOf(C.prototype,null);all('null');Object.setPrototypeOf(C.prototype,B.prototype);all('back');
    for(var i=0;i<400;i++){var n=[new A,new B,new C];n.forEach(add)}P(n.map(o=>JSON.stringify(o)));
    Object.defineProperty(B.prototype,'zz',{set(v){this._z=v},get(){return this._z},configurable:true});
    for(var i=0;i<400;i++){var n=[new A,new B,new C];n.forEach(add)}P(n.map(o=>JSON.stringify(o)));
    Object.defineProperty(B.prototype,'zz',{value:1,writable:false,configurable:true});n=[new A,new B,new C];n.forEach(add);P(n.map(o=>JSON.stringify(o)));
    Object.prototype.zz='root';delete B.prototype.zz;all('root');delete Object.prototype.zz;all('end');
    // f.call
    function S(a,b){this.p=a;this.q=b;return a}function T(a,b){'use strict';return typeof this+a+b}
    function U(){var r=[];for(var i=0;i<300;i++){var o={};r=[S.call(o,1,2),o.p,o.q,S.call(o),o.p,T.call(1,2,3),T.call(null,2),T.call(),T.call(undefined,1,2,3)]}return r}
    P(U());P(S.call.call(T,5,6,7));var h=S.call.bind(T);P(h(1,2,3));S.call=()=>'own';P(U());delete S.call;P(U());
    var fc=Function.prototype.call;Function.prototype.call=function(){return 'patched'};P(U());Function.prototype.call=fc;P(U());
    function th(){throw new Error('x')}function tc(){try{th.call(this,1)}catch(e){return e.message}}for(var i=0;i<300;i++)tc();P(tc());
    for(var f of [()=>1,function(){},class{}]){var g=f=>[typeof f.call,f.name,f.length,f.toString===Function.prototype.toString];for(var i=0;i<50;i++)g(f);P(g(f))}
    console.log(out.join('\n'));
  `,
  // Missing and inherited keys below prototypes that are no plain objects.
  String.raw`
    var out = [], protos = [[1, 2], [[3]], [], function () {}, class { static q = 1 }, new Map, new Uint8Array(3), new Proxy({}, {}), new Proxy({ zz: 1 }, {}), new String('s'), /r/, new Date(0), Object.create([5]), Object.create(Object.create([]))]
    function get(o) { try { return [typeof o.zz, typeof o.q, typeof o.toJSON, typeof o.map, typeof o.length].join() } catch (e) { return e.name } }
    for (var p of protos) {
      var a = { x: 1 }, b = Object.create(p), c = Object.create(b), d = {}
      a.__proto__ = p; d['__proto__'] = a
      for (var i = 0; i < 300; i++) for (var o of [a, b, c, d]) get(o)
      out.push([a, b, c, d].map(get).join(' '))
      Object.defineProperty(b, 'zz', { value: 1, configurable: true }); a.q = 2
      out.push([a, b, c, d].map(get).join(' '), Object.keys(a).join(), Object.keys(d).join())
    }
    console.log(out.join('\n'))
  `
]
