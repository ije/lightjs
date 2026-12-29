// In: A = argument count, B = last argument, followed by the constructor pair
// Out: A = new object
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lconstruct:
  entry
  mov R,A
  shlq(R,4)
  plus(R,B)
  ld(C,R,0)
  imm(D,FnTag)
  cmp C,D
  lo Lconstruct_local
  mov D,C
  untag D
  minus(D,S)
  cmp D,SCRIPT_SIZE
  hs Lforeign_construct
  mov D,C
  untag D
  ld(E,D,8)
  // The size of the first object also depends on the code.
  if_lazy E,F,G,Lconstruct_lazy
Lconstruct_compiled:
  addr(F,Lrealm_descriptor)
  cmp E,F
#ifdef __aarch64__
  eq 8f
  // Ordinary constructors with a data prototype can initialize a
  // fixed number of own fields before falling back to descriptors.
  sub F,E,S
  cmp F,SCRIPT_SIZE
  hs Lconstruct_local
  ldr F,[E,FLAGS]
  mov G,LEXICAL+METHOD+BOUND+GENERATOR
  tst F,G
  ne Lconstruct_local
Lconstruct_prototype:
  ldr F,[D]
  adr T,Lproto_key
6:
  cbz F,Lconstruct_expand
  ldp G,H,[F,8]
  cmp G,T
  eq 6f
  ldr F,[F]
  b 6b
6:
  // The prototype property of a class is read-only.
  ldr G,[F,24]
  tst G,~WRITABLE
  ne Lconstruct_local
  mov T,ObjTag
  cmp H,T
  lo Lconstruct_local
  keep(A,B)
  mov x15,H
  ldr T,[E,FLAGS]
  tst T,DERIVED
  ne Lconstruct_derived
Lconstruct_dispatch:
  bl Lfresh_instance
  ldr C,[R]
  str C,[S,NEW_TARGET]
  take(A,B)
  bl Ldispatch_new
  mov D,R
  invoke(Lis_object)
  hs 7f
  ldr A,[R,8]
7:
  bl Llearn_layout
  leave

Lconstruct_derived:
  str C,[S,NEW_TARGET]
  bl Lfresh_instance
  ldp A,B,[sp]
  bl Linvoke_ctor
  bl Llearn_layout
  add sp,sp,16
  mov D,R
  leave

// Size later instances of a prototype by the fields of its first one. An
// object that outgrows its cell raises the capacity again.
// In: A = result of a constructor, [R,8] = tagged receiver
// Clobbers: E, F, G, x9-x15
// Preserves: A, B, C, D, H, T, P, K, J, S, R
Llearn_layout:
  ldr G,[R,8]
  cmp A,G
  ne 1f
  eor G,G,OBJECT_TAG
  ldp x9,x10,[G,OBJ_KIND]
  shape_hint E,x10,F
  ldr F,[E]
  cmp F,x10
  eq 1f
  mov F,0
  mov G,EMPTY_KIND
  cmp x9,G
  eq 2f
  lsr F,x9,48
  cmp F,SHAPE_KIND
  ne 1f
  and x9,x9,0xffffffffffff
  ldr F,[x9]
  // Five to eight fields fit the default.
  cmp F,SHAPE_FIELDS*4
  hi 1f
2:
  add G,S,SHAPE_ROOTS
  add G,G,24
  add x11,G,32
  cmp F,SHAPE_FIELDS*2
  csel G,G,x11,LS
  stp x10,G,[E]
  ldr x10,[R,8]
  eor x10,x10,OBJECT_TAG
  ldr x10,[x10,NONEXT]
  tbnz x10,0,1f
  // Give the first instance the layout of the later ones, so that code
  // which has only seen this object fits them too.
  mov x10,EMPTY_KIND
  cbz F,3f
  stp A,B,[sp,-48]!
  stp D,H,[sp,16]
  stp T,x30,[sp,32]
  bl Lfact_unstable
  mov D,x9
  mov x9,G
  bl Lshape_rebase
  cbz G,4f
  // The fields join the facts of the new layout.
  ldr B,[R,8]
  eor B,B,OBJECT_TAG
  add B,B,OBJ_HEADER
  mov E,0
5:
  ldr A,[B,E]
  mov x9,G
  mov x10,E
  bl Lfact_store
  add E,E,8
  ldr F,[G]
  cmp E,F
  lo 5b
4:
  ldp T,x30,[sp,32]
  ldp D,H,[sp,16]
  ldp A,B,[sp],48
  cbz G,1f
  mov x10,SHAPE_TAG
3:
  orr x10,x10,G
  ldr F,[R,8]
  eor F,F,OBJECT_TAG
  str x10,[F,OBJ_KIND]
1:
  ret

// Allocate an empty object for prototype x15 and store it in [R,8].
Lfresh_instance:
  // Even the largest inline layout fits a small pool cell.
  fresh_layout
  mov x17,D
  reserve_cell 1f
2:
  stp xzr,x17,[C]
  stp x15,xzr,[C,PROTO]
  orr C,C,OBJECT_TAG
  str C,[R,8]
  ret
1:
  keep(x15,x30)
  keep(x17,x17)
  bl Lreserve
  take(x17,E)
  take(x15,x30)
  b 2b

// Create the prototype of a function that has only used other properties.
Lconstruct_expand:
  keep(C,E)
  keep(D,D)
  mov C,D
  bl Lclosure_expand
  take(D,E)
  take(C,E)
  b Lconstruct_prototype
8:
#else
  eq 8f
  mov F,E
  sub F,S
  cmp F,STRINGS
  jb Lconstruct_local
  cmp F,SCRIPT_SIZE
  jae Lconstruct_local
  test qword ptr [E+FLAGS],LEXICAL+METHOD+BOUND+GENERATOR
  jne Lconstruct_local
  mov E,D
Lconstruct_prototype:
  mov D,E
  lea T,[rip+Lproto_key]
6:
  mov D,[D]
  test D,D
  jz Lconstruct_expand
  cmp T,[D+8]
  jne 6b
  // The prototype property of a class is read-only.
  test qword ptr [D+24],~WRITABLE
  jnz Lconstruct_local
  mov H,[D+16]
  movabs G,ObjTag
  xor G,H
  sub G,S
  cmp G,SCRIPT_SIZE
  jae Lconstruct_local
  keep(A,B)
  fresh_layout H
  keep(D,D)
  invoke(Lreserve)
  take(D,D)
  mov qword ptr [C],0
  st(D,C,8)
  st(H,C,PROTO)
  mov qword ptr [C+NONEXT],0
  tag_object A,C
  st(A,R,8)
  ld(C,R,0)
  mov D,C
  untag D
  ld(E,D,8)
  mov E,[E+FLAGS]
  test E,DERIVED
  jnz 3f
2:
  ld(C,R,0)
  st(C,S,NEW_TARGET)
  take(A,B)
  invoke(Ldispatch_new)
  invoke(Lis_object)
  jae 1f
  ld(A,R,8)
1:
  mov D,R
  leave
3:
  keep(C,C)
  mov A,D
  invoke(Lfuse_warm)
  take(C,D)
  jnz(A,2b)
  st(C,S,NEW_TARGET)
  take(A,B)
  invoke(Linvoke_ctor)
  mov D,R
  leave
Lconstruct_expand:
  keep(C,E)
  mov C,E
  call Lclosure_expand
  take(C,E)
  jmp Lconstruct_prototype
8:
#endif
  ld(C,D,32)
  st(C,R,0)
Lconstruct_local:
  mov D,R
  invoke(Lflat_call)
  imm(D,Tag)
  xorq(D,C)
  cmp D,WasmModule
  lo 1f
  cmp D,WasmException
  ls Lwasm_construct
  cmp D,WasmRuntimeError
  ls 2f
1:
  cmp D,DomException
  eq Ldom_construct
  cmp D,NativeRef+FinalCtor
  eq Lcollection_new
  cmp D,NativeRef+ShadowCtor
  eq Lcollection_new
  cmp D,GenFnCtor
  lo 9f
  cmp D,AsyncGenFnCtor
  hi 9f
  mov C,D
  mov D,R
  invoke(Lspecial_function_constructor)
  mov D,R
  leave
Lconstruct_lazy:
  invoke(Lcompile_lazy)
  jump Lconstruct_compiled
9:
  cmp D,Object
  eq 8f
  cmp D,ArrayCtor
  eq 8f
  cmp D,NativeRef+ToNumber
  lo 9f
  cmp D,NativeRef+ToBool
  hi 9f
  cmp D,NativeRef+ToString
  ne 6f
  cmp A,0
  eq 6f
  ld(A,R,-16)
  imm(C,Template)
  invoke(Lunary)
  jump 7f
6:
  invoke(Ldispatch)
7:
  imm(C,Box)
  invoke(Lunary)
  mov D,R
  leave
8:
  invoke(Ldispatch)
  mov D,R
  leave
9:
  cmp D,Error
  eq 2f
  cmp D,TypeErr
  lo 1f
  cmp D,UriErr
  hi 1f
2:
  mov C,D
  mov F,A
  mov D,R
  invoke(Lerror_new)
  mov D,R
  leave
1:
  tagged D,DisposableCtor
  cmp C,D
  lo 1f
  plus(D,SuppressedCtor-DisposableCtor)
  cmp C,D
  hi 1f
  imm(D,Tag)
  minus(C,D)
  mov D,R
  mov F,A
  invoke(Lresource_new)
  mov D,R
  leave
1:
  tagged D,IntlLocale
  cmp C,D
  lo 1f
  plus(D,IntlEnd-IntlLocale)
  cmp C,D
  hs 1f
  imm(D,Tag)
  minus(C,D)
  jump Lintl_ctor
1:
  tagged D,TmDate
  cmp C,D
  lo 1f
  plus(D,TmEnd-TmDate)
  cmp C,D
  hs 1f
  imm(D,Tag)
  minus(C,D)
  mov D,R
  invoke(Ltemporal_ctor)
  mov D,R
  leave
1:
  tagged D,NativeRef+Function
  cmp C,D
  ne 5f
  mov D,R
  invoke(Lfunction_constructor)
  mov D,R
  leave
5:
  tagged D,NativeRef+SetCtor
  cmp C,D
  lo 6f
  plus(D,WeakRefCtor-SetCtor)
  cmp C,D
  ls Lcollection_new
  plus(D,1)
  cmp C,D
  eq Lpromise_construct
  plus(D,1)
  cmp C,D
  ne 6f
  mov F,A
  mov D,R
  invoke(Laggregate_error)
  mov D,R
  leave
6:
  tagged D,NativeRef+RegExpCtor
  cmp C,D
  eq Lregexp_construct
  minus(D,RegExpCtor-DateCtor)
  cmp C,D
  eq Ldate_construct
  tagged D,NativeRef+ProxyCtor
  cmp C,D
  eq Lproxy_new
  plus(D,SharedMarker-ProxyCtor)
  cmp C,D
  eq Ltyped_construct
  plus(D,Float16View-SharedMarker)
  cmp C,D
  lo 1f
  plus(D,BufferMarker-Float16View)
  cmp C,D
  ls Ltyped_construct
1:
  imm(D,FnTag)
  cmp C,D
  lo Lthrow_not_constructor
  mov D,C
  untag D
  ld(H,D,8)
  ld(D,H,FLAGS)
  mov E,C
  mov F,D
  mask(F,BOUND)
  cmp F,0
  ne Lbound_construct
  imm(F,LEXICAL+METHOD)
  mask(D,F)
  cmp D,0
  ne Lthrow_not_constructor
  jump 1f
Lconstruct_target:
  entry
  mov R,A
  shlq(R,4)
  plus(R,B)
  ld(C,R,0)
  imm(D,FnTag)
  cmp C,D
  lo 1f
  mov H,C
  untag H
  ld(H,H,8)
  ld(D,H,FLAGS)
  mask(D,BOUND)
  cmp D,0
  ne Lbound_construct
1:
  keep(A,B)
  keep(E,R)
  invoke(Lnew_object)
  st(A,R,8)
  take(C,R)
  untag A
  st(C,A,8)
  ld(D,R,0)
  if_proxy D,E,H,4f
  jump 5f
4:
  untag D
  ld(D,D,48)
  imm(H,FnTag)
  cmp D,H
  hs 2f
5:
  string_key Lproto_key
  invoke(Llookup)
  imm(B,ArrTag)
  cmp A,B
  hs 3f
  invoke(Lcallable)
  eq 3f
  ld(B,R,8)
  untag B
  ld(B,B,8)
  if_proxy B,D,H,4f
  jump 5f
4:
  mov D,B
  untag D
  ld(D,D,56)
  cmp D,0
  eq Lthrow_revoked_target
5:
  imm(C,FnTag)
  cmp B,C
  lo 2f
  untag B
  mov C,B
  minus(C,S)
  cmp C,SCRIPT_SIZE
  lo 2f
  invoke(Lrealm_find)
  cmp E,0
  eq 2f
  imm(A,ObjTag)
  plus(A,E)
  plus(A,OBJECT_PROTO)
3:
  ld(C,R,8)
  untag C
  st(A,C,PROTO)
2:
  take(A,B)
  ld(C,R,0)
  imm(D,FnTag)
  cmp C,D
  hs 1f
  ld(A,R,8)
  mov D,R
  leave
1:
  invoke(Linvoke_ctor)
  mov D,R
  leave
