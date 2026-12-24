Lvalue_key: .asciz "valueOf"
Lstring_key: .asciz "toString"
Ljoin_key: .asciz "join"
Lget_key: .asciz "get"
Ldata_key: .asciz "value"
Ldefault_hint: .asciz "default"
Lsymbol_type: .asciz "symbol"
Ltime_key: .asciz "getTime"
.p2align 2

.macro string_key label
  addr(B,\label)
  imm(D,StrTag)
  bits(B,D)
.endm

Lprimitive_get:
  imm(T,ArrTag)
  cmp C,T
  lo Llookup
  imm(T,ErrorTag)
  cmp C,T
  hs Llookup
  mov A,B
  mov B,C
  imm(C,At)
  jump Lbinary

#ifdef __aarch64__
// Fill a row of TEXT_LAYOUTS. Every prototype must be a dictionary that
// ends the epoch when it gets a new key.
// In: D = kind, E = prototype, F = row, x13 = epoch
// Out: x12 = descriptor of valueOf, or zero
// Clobbers: C, D, E, G, H, T, x9-x17
// Preserves: A, B, F, P, K, J, S, R
Llearn_default_text:
  entry
  keep(A,B)
  keep(P,K)
  mov P,F
  mov K,E
  stp D,E,[P]
  stp x13,xzr,[P,16]
  ldr C,[S,REALM_ROOT]
  cmp C,S
  ne 9f
  mov R,D
  .irp key,Lvalue_key,Lstring_key
    adr B,\key
    mov D,R
    lsr E,D,48
    cmp E,SHAPE_KIND+1
    eq 2f
    bl Lshape_find
    cbnz D,9f
2:
  .endr
  mov C,K
3:
  eor C,C,OBJECT_TAG
  add D,S,OBJECT_PROTO
  cmp C,D
  eq 4f
  sub D,C,S
  cmp D,SCRIPT_SIZE
  hs 9f
  cmp D,COMPACT_SIZE
  lo 9f
4:
  ldp D,E,[C]
  cmp E,0
  ccmp D,0,4,EQ
  eq 9f
  ldr E,[C,NONEXT]
  tbnz E,0,9f
  orr E,E,WATCHED_PROTO
  str E,[C,NONEXT]
  ldr E,[C,PROTO]
  add D,S,OBJECT_PROTO
  cmp C,D
  mov C,E
  ne 3b
  .irp key,Primitive,ToStringTagSymbol
    tagged B,\key
    mov C,K
    bl Lfind_property
    cbnz D,9f
  .endr
  .irp key,Lvalue_key,Lstring_key
    string_key \key
    mov C,K
    bl Lfind_property
    cbz D,9f
    ldr E,[D,PROP_FLAGS]
    tbnz E,0,9f
    mov G,R
    mov R,D
  .endr
  // A lookup can build an index, but it does not end the epoch.
  stp G,R,[P,24]
9:
  ldr x12,[P,24]
  mov F,P
  take(P,K)
  take(A,B)
  leave
#endif

// B selects the default, numeric or string hint. Try user methods in order.
// In: A = value, B = hint: 0 default, 1 number, 2 string
// Out: A = primitive; can call user code
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lto_primitive:
  imm(C,ArrTag)
  cmp A,C
  hs 1f
  entry
  invoke(Lcallable)
  ne 9f
  jump 2f
1:
  imm(C,ObjTag)
  cmp A,C
  hs 1f
  imm(C,ErrorTag)
  cmp A,C
  hs 8f
1:
#ifdef __aarch64__
  eor C,A,OBJECT_TAG
  sub x9,C,S
  cmp x9,SCRIPT_SIZE
  hs 1f
  ldp x9,D,[C]
  lsr x10,D,48
  sub x10,x10,SHAPE_KIND
  cmp x10,OUTLINE_KIND-SHAPE_KIND
  ccmp x9,0,0,LS
  ne 1f
  ldr E,[C,PROTO]
  eor F,D,E,lsr 4
  eor F,F,F,lsr 5
  and F,F,7
  mov G,TEXT_LAYOUT_ROW
  madd F,F,G,S
  add F,F,TEXT_LAYOUTS & 0xfff000
  add F,F,TEXT_LAYOUTS & 0xfff
  ldp x9,x10,[F]
  ldp x11,x12,[F,16]
  ldr x13,[S,MEMBER_EPOCH]
  cmp x9,D
  ccmp x10,E,0,EQ
  ccmp x11,x13,0,EQ
  eq 3f
  str x30,[sp,-16]!
  bl Llearn_default_text
  ldr x30,[sp],16
3:
  cbz x12,1f
  // The methods can change without a new epoch.
  ldr x13,[F,32]
  ldr x12,[x12,PROP_VALUE]
  ldr x13,[x13,PROP_VALUE]
  add x9,JS_TAG,NativeValue
  add x10,JS_TAG,NativeObjectText
  cmp x12,x9
  ccmp x13,x10,0,EQ
  ne 1f
  adr A,Lobject_text
  mov C,StrTag
  orr A,A,C
  ret
1:
#endif
  entry
2:
  check_stack
  mov R,A
  keep(B,R)
  mov C,R
  literal Tag+Primitive
  mov B,A
  invoke(Lprimitive_get)
  take(B,C)
  imm(C,Tag)
  cmp A,C
  eq 1f
  plus(C,1)
  cmp A,C
  eq 1f
  invoke(Lcallable)
  ne Lthrow_type_error
  keep(A,R)
  addr(A,Ldefault_hint)
  cmp B,0
  eq 2f
  addr(A,Lnumber_type)
  cmp B,1
  eq 2f
  addr(A,Lstring_type)
2:
  imm(C,StrTag)
  bits(A,C)
  keep(A,A)
  mov B,SP
  imm(A,1)
  invoke(Ldispatch)
  plus(SP,32)
  imm(C,ArrTag)
  cmp A,C
  hs Lthrow_type_error
  invoke(Lcallable)
  eq Lthrow_type_error
  leave
1:
Lordinary_primitive:
  imm(E,0)
  cmp B,2
  ne 2f
  imm(E,1)
2:
  imm(F,2)
3:
  keep(E,F)
  string_key Lvalue_key
  cmp E,0
  eq 4f
  string_key Lstring_key
4:
  mov C,R
  invoke(Lprimitive_get)
  take(E,F)
  invoke(Lcallable)
  ne 6f
  keep(E,F)
  keep(A,R)
  mov B,SP
  imm(A,0)
  invoke(Ldispatch)
  plus(SP,16)
  take(E,F)
  imm(C,ArrTag)
  cmp A,C
  hs 6f
  invoke(Lcallable)
  ne 7f
6:
  xorq(E,1)
  minus(F,1)
  cmp F,0
  ne 3b
  jump Lthrow_type_error
7:
  leave
8:
  entry
  jump Lbox_text
9:
  leave

#include "native_call.inc"
#include "global_call.inc"
#include "object_to_string.inc"
