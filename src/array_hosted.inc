// Hot calls of the common callback methods continue in JS. Each callback gets
// its own copy, so the compiler sees one target and can inline it.
// In:  R = frame of the method, before its first element
#define HOSTED_ROWS 32    // {descriptor of the callback + method, function or count}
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
  // The debugger stops in the callbacks, not in here.
  ld32(b,S,DEBUG_ARMED)
  bits(A,B)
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
  ld(A,R,ARRAY_METHOD_X)
  imm(B,FnTag)
  cmp A,B
  lo Larray_next
  untag A
  ld(A,A,8)
  ld(C,R,ARRAY_METHOD_ID)
  minus(C,ARRAY_METHOD_map)
  cmp C,ARRAY_METHOD_reduceRight-ARRAY_METHOD_map
  lo 1f
  minus(C,1)
1:
  plus(A,C)
  ld(B,S,HOSTED_METHODS)
  jnz(B,2f)
  keep(A,C)
  imm(C,HOSTED_ROWS*16)
  invoke(Lallocate_cell)
  mov B,C
  st(B,S,HOSTED_METHODS)
  imm(D,0)
  imm(E,HOSTED_ROWS*2)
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
  shlq(D,4)
  plus(B,D)
  ld(D,B,0)
  ld(E,B,8)
  cmp D,A
  eq 1f
  st(A,B,0)
  imm(E,0)
1:
  ld(D,R,ARRAY_METHOD_LEN)
  imm(F,FnTag)
  cmp E,F
  hs 3f
  plus(E,D)
  st(E,B,8)
  cmp E,HOSTED_WORK
  ls Larray_next
  keep(B,B)
  addr(A,Lhosted_offsets)
  shlq(C,1)
  plus(C,A)
  ld16(c,C,0)
  plus(A,C)
  // A copy has to learn on its own.
  imm(C,0)
  st(C,S,APPEND_OPEN)
  st(C,S,INDIRECT_SOURCE)
  // The method is no debug code.
  ld(B,S,DEBUG_STATE)
  keep(B,B)
  st(C,S,DEBUG_STATE)
  invoke(Lcompile_indirect_eval)
  take(B,C)
  st(B,S,DEBUG_STATE)
  imm(C,0)
  st(C,S,INDIRECT_SOURCE)
  take(B,C)
  st(A,B,8)
  mov E,A
  untag A
  ld(A,A,8)
  ld(B,A,FLAGS)
  imm(C,HOSTED_METHOD)
  bits(B,C)
  st(B,A,FLAGS)
3:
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

.p2align 2
Lhosted_offsets:
  .irp name,map,filter,some,every,forEach,reduce,find,findIndex
    .short Lhosted_\name-Lhosted_offsets
  .endr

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
.p2align 2
