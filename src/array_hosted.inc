// Hot calls of the common callback methods continue in JS. Each callback gets
// its own copy, so the compiler sees one target and can inline it.
// In:  R = frame of the method, before its first element
#define HOSTED_ROWS 32    // see HOSTED_ROW_KEY
#define HOSTED_ROW_KEY  0     // descriptor of the callback + method
#define HOSTED_ROW_COPY 8     // function or count
#define HOSTED_ROW_USED 16    // nonzero after a call since the last mark
#define HOSTED_ROW_SHIFT 5    // log2 of the bytes of a row
#define HOSTED_SORT 8     // index of sort in Lhosted_offsets
#define HOSTED_HELPERS 3  // functions inside sort
#define HOSTED_WORK 8192  // elements that one compilation costs
Larray_hosted:
  ld(C,R,ARRAY_METHOD_ID)
  minus(C,ARRAY_METHOD_map)
  cmp C,ARRAY_METHOD_findIndex-ARRAY_METHOD_map
  hi Larray_next
  cmp C,ARRAY_METHOD_reduceRight-ARRAY_METHOD_map
#ifdef __aarch64__
  eq Larray_next
#else
  // The compiler has no form of `in` yet.
  ls Larray_next
#endif
  ld(A,R,ARRAY_METHOD_VIEW)
  ld(B,R,ARRAY_METHOD_CUSTOM)
  bits(A,B)
  jnz(A,Larray_next)
  ld(A,R,ARRAY_METHOD_Y)
  imm(B,Tag)
  cmp A,B
  ne Larray_next
  ld(C,R,ARRAY_METHOD_OBJ)
  invoke(Larray_plain)
  ne Larray_next
  ld(A,R,ARRAY_METHOD_OUT)
  tagged B,ArrayHole
  cmp A,B
  ne 1f
  // The first element is the initial value of a reduction.
  ld(A,R,ARRAY_METHOD_LEN)
  jz(A,Larray_next)
  imm(A,0)
  invoke(Larray_read)
  tagged B,ArrayHole
  cmp A,B
  eq Larray_next
  st(A,R,ARRAY_METHOD_OUT)
  imm(A,1)
  st(A,R,ARRAY_METHOD_I)
1:
  ld(C,R,ARRAY_METHOD_ID)
  minus(C,ARRAY_METHOD_map)
  cmp C,ARRAY_METHOD_reduceRight-ARRAY_METHOD_map
  lo 1f
  minus(C,1)
1:
  ld(D,R,ARRAY_METHOD_LEN)
  invoke(Lhosted_function)
  ne Larray_next
  ld(A,R,ARRAY_METHOD_OBJ)
  keep(E,A)
  ld(A,R,ARRAY_METHOD_X)
  keep(A,A)
  ld(A,R,ARRAY_METHOD_OUT)
  keep(A,A)
  ld(A,R,ARRAY_METHOD_I)
  array_method_number A
  keep(A,A)
  mov B,SP
  imm(A,3)
  invoke(Ldispatch)
  jump Larray_done

// Find the copy of a method for the callback in ARRAY_METHOD_X.
// In: R = method frame, C = index in Lhosted_offsets, D = work of this call
// Out: flags = eq if there is a copy, E = the copy
// Clobbers: A, B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lhosted_function:
  entry
  // The debugger stops in the callbacks, not in here.
  ld32(b,S,DEBUG_ARMED)
  cmp B,0
  ne 9f
  ld(A,R,ARRAY_METHOD_X)
  imm(B,FnTag)
  cmp A,B
  lo 9f
  untag A
  ld(A,A,8)
  plus(A,C)
  keep(C,D)
  ld(B,S,HOSTED_METHODS)
  jnz(B,2f)
  keep(A,C)
  imm(C,HOSTED_ROWS<<HOSTED_ROW_SHIFT)
  invoke(Lallocate_cell)
  mov B,C
  st(B,S,HOSTED_METHODS)
  imm(D,0)
  imm(E,(HOSTED_ROWS<<HOSTED_ROW_SHIFT)/8)
1:
  st(D,C,0)
  plus(C,8)
  minus(E,1)
  jnz(E,1b)
  take(A,C)
2:
  mov D,A
  shrq(D,8)
  plus(D,A)
  mask(D,HOSTED_ROWS-1)
  shlq(D,HOSTED_ROW_SHIFT)
  plus(B,D)
  st(S,B,HOSTED_ROW_USED)
  ld(D,B,HOSTED_ROW_KEY)
  ld(E,B,HOSTED_ROW_COPY)
  cmp D,A
  eq 1f
  st(A,B,HOSTED_ROW_KEY)
  imm(E,0)
1:
  take(C,D)
  imm(F,FnTag)
  cmp E,F
  hs 3f
  plus(E,D)
  st(E,B,HOSTED_ROW_COPY)
  cmp E,HOSTED_WORK
  ls 8f
  keep(B,C)
  addr(A,Lhosted_offsets)
  shlq(C,1)
  plus(C,A)
  ld16(c,C,0)
  plus(A,C)
  // A copy has to learn on its own.
  imm(C,0)
  st(C,S,APPEND_OPEN)
  st(C,S,EVAL_CACHE)
  // The method is no debug code.
  ld(B,S,DEBUG_STATE)
  keep(B,B)
  st(C,S,DEBUG_STATE)
  invoke(Lcompile_indirect_eval)
  take(B,C)
  st(B,S,DEBUG_STATE)
  imm(C,0)
  st(C,S,EVAL_CACHE)
  take(B,C)
  st(A,B,HOSTED_ROW_COPY)
  mov E,A
  untag A
  // Sort keeps its helpers in the first slots of its context.
  ld(F,A,32)
  imm(D,HOSTED_METHOD)
  imm(G,0)
  cmp C,HOSTED_SORT
  ne 1f
  imm(G,HOSTED_HELPERS)
1:
  ld(A,A,8)
  ld(B,A,FLAGS)
  bits(B,D)
  st(B,A,FLAGS)
  jz(G,3f)
  minus(G,1)
  plus(F,8)
  ld(A,F,0)
  untag A
  jump 1b
3:
  cmp A,A
  leave
8:
  cmp E,F
9:
  leave

// Drop the copies of array methods that no call used since the last mark. Their
// rows keep a callback, and the caches in their code keep what it saw.
// Clobbers: A, B, C, D
// Preserves: E, F, G, H, T, P, K, J, S, R
Lhosted_age:
  ld(B,S,HOSTED_METHODS)
  jz(B,3f)
  imm(C,HOSTED_ROWS)
  imm(D,0)
1:
  ld(A,B,HOSTED_ROW_USED)
  st(D,B,HOSTED_ROW_USED)
  jnz(A,2f)
  st(D,B,HOSTED_ROW_KEY)
  st(D,B,HOSTED_ROW_COPY)
2:
  plus(B,1<<HOSTED_ROW_SHIFT)
  minus(C,1)
  jnz(C,1b)
3:
  ret

.p2align 2
Lhosted_offsets:
  .irp name,map,filter,some,every,forEach,reduce,find,findIndex
    .short Lhosted_\name-Lhosted_offsets
  .endr
#ifdef __aarch64__
  .short Lhosted_sort-Lhosted_offsets
#endif

// HasProperty and Get keep holes and changes of the array exact.
.macro hosted_method name,params,body,result
Lhosted_\name:
  .ascii "(function \name(f\params){'use strict';const a=this,n=a.length;for(let i=0;i<n;i++)if(i in a)"
  .ascii "\body"
  .asciz "\result})"
.endm
  hosted_method map,",r","r[i]=f(a[i],i,a);","return r"
  hosted_method filter,",r","{const v=a[i];if(f(v,i,a))r[r.length]=v}","return r"
  hosted_method some,"","if(f(a[i],i,a))return true;","return false"
  hosted_method every,"","if(!f(a[i],i,a))return false;","return true"
  hosted_method forEach,"","f(a[i],i,a)",""
Lhosted_reduce:
  .asciz "(function reduce(f,r,i){'use strict';const a=this,n=a.length;for(;i<n;i++)if(i in a)r=f(r,a[i],i,a);return r})"
Lhosted_find:
  .asciz "(function find(f){'use strict';const a=this,n=a.length;for(let i=0;i<n;i++){const v=a[i];if(f(v,i,a))return v}})"
Lhosted_findIndex:
  .asciz "(function findIndex(f){'use strict';const a=this,n=a.length;for(let i=0;i<n;i++)if(f(a[i],i,a))return i;return -1})"
#ifdef __aarch64__
// Insertion sort on 16 elements, then merges between the array and its copy.
Lhosted_sort:
  .ascii "(function sort(){'use strict';function ins(f,a,i,e){for(let j=i+1;j<e;j++){const x=a[j];let k=j;for("
  .ascii ";k>i;k--){const y=a[k-1];if(!(+f(y,x)>0))break;a[k]=y}a[k]=x}};function run(f,a,b,k,r,m,c){for(;k<c;"
  .ascii "k++){let v=a[k-r];const y=a[m+r];if(+f(v,y)>0){v=y;r++}b[k]=v}return r};function mrg(f,a,b,i,m,e){le"
  .ascii "t r=0,k=i;for(;;){let c=m-k+r;const d=e-m-r;if(d<c)c=d;if(c<=0)break;c+=k;r=run(f,a,b,k,r,m,c);k=c}f"
  .ascii "or(;k-r<m;k++)b[k]=a[k-r];for(;k<e;k++)b[k]=a[k]};return function(f,a,b){const n=a.length;if(n>16){l"
  .ascii "et i=1;for(;i<n;i++)if(+f(a[i-1],a[i])>0)break;if(i>=n)return a}for(let i=0;i<n;i+=16)ins(f,a,i,i+16"
  .ascii "<n?i+16:n);for(let w=16;w<n;w*=2){for(let i=0;i<n;i+=2*w){const m=i+w<n?i+w:n;mrg(f,a,b,i,m,m+w<n?m+"
  .asciz "w:n)}const t=a;a=b;b=t}return a}})()"
#endif
.p2align 2
