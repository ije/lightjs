// Large blocks that only each other refer to stay live over many collections.
(function(){
let seed=7;const rnd=n=>(seed=(seed*1103515245+12345)&0x7fffffff)%n;
const sizes=[10,120,127,128,130,500,1015,1016,1017,4000,20000,130000,300000];
const make=(d,id)=>{const n=d?sizes[rnd(d>2?6:9)]:3;const a=new Array(n);for(let i=0;i<n;i++)a[i]=(d&&i%((n>>3)+1)===0)?make(d-1,id+i):{id:id+i,s:'v'+(id+i)};return {id,n,a}};
const sum=(o)=>{let c=0;const st=[o];while(st.length){const x=st.pop();if(x.a){if(x.a.length!==x.n)throw 'len';for(let i=0;i<x.n;i++){const y=x.a[i];if(y.a)st.push(y);else{if(y.id!==x.id+i||y.s!=='v'+y.id)throw 'bad '+x.id+' '+i;c++}}}}return c};
const roots=new Map(),weak=new WeakMap(),keys=[],counts=[];
for(let r=0;r<60;r++){
  const o=make(3,r*1000);const c=sum(o);const k={r};keys[r%12]=k;counts[r%12]=c;weak.set(k,{big:o,m:new Map([[k,o]]),s:new Set(Array.from({length:3000},(_,i)=>({i})))});
  if(r%7===0){const big=new Array(sizes[9+rnd(4)]).fill(0).map((_,i)=>({i}));roots.set(r%3,big)}
  for(let i=0;i<4e5;i++)({i,q:[i]});
  for(let j=0;j<keys.length;j++){const v=weak.get(keys[j]);if(!v)throw 'lost';if(j===r%12||r%10===0){if(sum(v.big)!==counts[j])throw 'count';let i=0;for(const e of v.s)if(e.i!==i++)throw 'set'}}
  for(const b of roots.values())for(let i=0;i<b.length;i+=17)if(b[i].i!==i)throw 'root';
}
return "ok";
})()
