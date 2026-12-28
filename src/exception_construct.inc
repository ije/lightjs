// In: A = argument count, B = last argument, followed by the constructor pair
// Out: A = new object
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lconstruct:
#ifdef __aarch64__
  // A cached field initializer is a leaf. Keep the result stack pointer
  // in D and build a call frame only for a miss or a regular constructor.
  add D,B,A,lsl 4
  ldr C,[D]
  constructor_plan x9,C,x10
  ldp E,F,[x9]
  ldr G,[S,MEMBER_EPOCH]
  cmp E,C
  ccmp F,G,0,EQ
  ne Lconstruct_cold
  ldp E,F,[x9,16]
  cmp E,A
  ne Lconstruct_cold
  ldp H,x17,[x9,32]
  ldr E,[F,16]
  eor F,H,OBJECT_TAG
  ldp x10,x11,[x9,48]
  ldr G,[F]
  ldr T,[S,OBJECT_PROTO]
  cmp E,H
  ccmp G,x10,0,EQ
  ccmp T,x11,0,EQ
  ne Lconstruct_cold
  // A forwarding constructor also depends on two writable methods.
  ldp E,F,[x9,64]
  cbz E,1f
  ldp x10,x11,[x9,80]
  ldr E,[E,16]
  and G,F,0xffffffffffff
  ldr G,[G]
  ldr T,[x10,16]
  add x12,JS_TAG,NativeApply
  cmp E,F
  ccmp G,x11,0,EQ
  ccmp T,x12,0,EQ
  ne Lconstruct_cold
1:
  cmp x17,1
  ls Lconstruct_frame
  // Reserve a small object in the current pool run. Only publish it
  // after the call-free initializer has checked all its arguments.
  ldp T,G,[x9,96]
  ldr C,[S,POOL_TOP]
  ldr E,[S,POOL_END]
  add F,C,G
  cmp F,E
  hi Lconstruct_cold
  mov E,x30
  blr x17
  mov x30,E
  cbz T,Lconstruct_cold
  str xzr,[C]
  stp H,xzr,[C,PROTO]
  str F,[S,POOL_TOP]
  ldr E,[S,POOL_TAG_BASE]
  add E,E,C,lsr 3
  lsr G,G,3
  strb wg,[E]
  orr A,C,OBJECT_TAG
  ret
Lconstruct_frame:
  entry
  mov R,D
  b Lconstruct_direct
Lconstruct_cold:
  entry
  mov R,D
  ldr C,[R]
#else
  entry
  mov R,A
  shlq(R,4)
  plus(R,B)
  ld(C,R,0)
#endif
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
  tst T,IS_CLASS
  eq 6f
  ldr T,[D,INSTANCE_LIST]
  cbnz T,Lconstruct_dispatch
6:
  // The initializers and plans have no new.target.
  ldr T,[E,FLAGS]
  tst T,NEED_TARGET
  ne Lconstruct_dispatch
  ldr T,[D,40]
  mov x13,F
  mov x16,0
  lsr F,T,48
  cmp F,FIELD_INIT
  eq Lconstruct_fields
  cmp F,4096
  ne Lconstruct_plain
  // Fresh instances share the initializer and apply lookups. Validate
  // both descriptors before entering the initializer with this frame.
  and x14,T,0xffffffffffff
  mov E,H
  member_bucket x16,T,x14,E,xzr
  sub x16,x16,0xc0000
  ldp F,G,[x16]
  ldp D,H,[x16,16]
  ldr T,[S,MEMBER_EPOCH]
  cmp F,x14
  ccmp G,E,0,EQ
  ccmp D,T,0,EQ
  ne Lconstruct_dispatch
  ldp C,x17,[x16,32]
  ldp E,F,[H,16]
  orr F,F,ENUMERABLE+CONFIG
  cmp E,C
  ccmp F,WRITABLE+ENUMERABLE+CONFIG,0,EQ
  ne Lconstruct_dispatch
  and B,C,0xffffffffffff
  ldp F,G,[x16,48]
  ldr T,[B,PROTO]
  ldr H,[B]
  cmp T,F
  ccmp H,G,0,EQ
  ne Lconstruct_dispatch
  ldp E,F,[x17,16]
  add T,JS_TAG,NativeApply
  orr F,F,ENUMERABLE+CONFIG
  cmp E,T
  ccmp F,WRITABLE+ENUMERABLE+CONFIG,0,EQ
  ne Lconstruct_dispatch
  ldr T,[B,40]
  lsr F,T,48
  cmp F,FIELD_INIT
  eq Lconstruct_fields
Lconstruct_plain:
  // A normal entry can use the original argument area. A forwarding
  // wrapper may discard the initializer's return value.
  and F,F,0x3fff
  sub F,F,1
  cmp A,16
  ccmp F,A,0,LS
  ne Lconstruct_dispatch
  eor F,x15,OBJECT_TAG
  sub F,F,S
  cmp F,SCRIPT_SIZE
  hs Lconstruct_dispatch
  mov x17,1
  cbz x16,1f
  ldr x17,[x14,16]
  cmp x17,0
  cset x17,NE
1:
  mov H,x15
  b Lconstruct_cache
Lconstruct_fields:
  add F,sp,CALL_BUDGET
  cmp F,BP
  lo Lconstruct_dispatch
  and x9,T,0xffffffffffff
  ldr x9,[x9]
  init_layout F,B
  keep(x13,x16)
  keep(x15,T)
  keep(B,B)
  bl Lreserve
  ldp H,T,[sp,16]
  // On a miss this remains a plain object. Only a full-size allocation
  // can take transitions that grow the set of inline fields.
  stp xzr,xzr,[C]
  stp H,xzr,[C,PROTO]
  orr F,C,OBJECT_TAG
  str F,[R,8]
  ldr A,[sp,48]
  mov D,R
  bl Linit_fresh
  ldr x11,[sp],16
  take(H,x17)
  take(x13,x16)
  cbz T,Lconstruct_call
  // The layout and its capacity stay valid if a later instance grows.
  add x17,x17,24
Lconstruct_cache:
  ldr C,[R]
  constructor_plan x9,C,x10
  ldr E,[S,MEMBER_EPOCH]
  stp C,E,[x9]
  stp A,x13,[x9,16]
  and x17,x17,0xffffffffffff
  stp H,x17,[x9,32]
  // Cache the positional arity and the mask of numeric defaults.
  mov x10,0
  cmp x17,1
  ls 2f
  stp T,x11,[x9,96]
  ldurh w10,[x17,-14]
2:
  str x10,[x9,112]
  and F,H,0xffffffffffff
  ldr G,[F]
  ldr T,[S,OBJECT_PROTO]
  stp G,T,[x9,48]
  str xzr,[x9,64]
  cbz x16,1f
  ldp F,G,[x16,24]
  ldr E,[x16,40]
  ldr T,[x16,56]
  stp F,G,[x9,64]
  stp E,T,[x9,80]
1:
  take(A,B)
  cmp x17,1
  ls Lconstruct_direct
  mov D,R
  ldr A,[R,8]
  leave
Lconstruct_direct:
  add T,sp,CALL_BUDGET
  cmp T,BP
  lo 1f
  ldp E,F,[x9,64]
  cmp E,0
  csel C,C,F,EQ
  keep(C,x17)
  mov x15,H
  bl Lfresh_instance
  mov H,C
  ldr C,[sp]
  and B,C,0xffffffffffff
  ldr E,[B,40]
  and E,E,0xffffffffffff
  mov D,R
  blr E
  take(B,T)
  cbnz T,Lconstruct_result
  ldr A,[R,8]
  mov D,R
  leave
1:
  keep(A,B)
  mov x15,H
Lconstruct_dispatch:
  bl Lfresh_instance
Lconstruct_call:
  ldr C,[R]
  str C,[S,NEW_TARGET]
  take(A,B)
  bl Ldispatch_new
Lconstruct_result:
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
  ldr B,[sp],16
  bl Lplan_template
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
#ifndef LJS_NO_INTL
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
#endif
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
