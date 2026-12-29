// In: A = right operand, B = left operand, C = operator (engine.h)
// Out: A = result
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lbinary:
  cmp C,TOK_APPEND
  eq Lappend_string
  entry
  mov R,C
  cmp R,At
  eq Lget_keyed
  cmp R,37
  eq Lremainder
  cmp R,43
  ne Lcoerce_remainder
  imm(C,StrTag)
  mov D,A
  xorq(D,C)
  mov E,B
  xorq(E,C)
  imm(C,Tag)
  mov F,E
  cmp A,C
  lo 3f
  mov F,D
  cmp B,C
  hs 4f
3:
  // A number and a string
  shrq(F,48)
  jnz(F,Lcoerce_remainder)
#ifdef __aarch64__
  // A short prefix and an integer fit in one cell.
  cmp A,JS_TAG
  hs 5f
  and F,E,4095
  cmp F,4080
  hi 5f
  tbnz E,47,5f
  fmov d1,A
  fcvtzs wg,d1
  scvtf d2,wg
  fcmp d1,d2
  ne 5f
  ldr q0,[E]
  cmeq v1.16b,v0.16b,0
  shrn v1.8b,v1.8h,4
  fmov F,d1
  cbz F,5f
  mov T,B
  mov B,32
  reserve_cell 6f
  rbit F,F
  clz F,F
  mov R,J
  add J,C,F,lsr 2
  str q0,[C]
  mov F,C
  mov B,G
  bl Lwrite_int
  strb wzr,[J]
  mov J,R
  mov A,F
  b Lreturn_string
6:
  mov B,T
5:
#endif
  imm(C,JOIN_NEW)
Ljoin_pair:
  keep(A,B)
  mov A,SP
  plus(A,8)
  imm(B,2)
  invoke(Ljoin_values)
  plus(SP,16)
  leave
4:
#ifdef __aarch64__
  // A read seals the operand before it can reach ordinary addition.
  // Invalidate cached concatenations with the pool.
  bic F,D,0x800000000000
  bic G,E,0x800000000000
  sub F,F,S
  sub G,G,S
  cmp F,SCRIPT_SIZE
  ccmp G,SCRIPT_SIZE,2,LO
  hs 2f
  eor F,D,E,lsr 4
  and F,F,31
  mov G,CONCAT_CACHE
  add G,G,S
  add G,G,F,lsl 5
  ldp F,H,[G]
  cmp F,A
  ccmp H,B,0,EQ
  ne 1f
  ldp F,H,[G,16]
  ldr T,[S,MEMBER_EPOCH]
  cmp H,T
  ne 1f
  mov A,F
  leave
1:
  keep(A,B)
  keep(G,G)
  tst D,0x800000000000
  csel R,A,D,NE
  tst E,0x800000000000
  csel A,B,E,NE
  ldr E,[S,HEAP]
  bl Lconcat_pair
  take(G,H)
  take(B,C)
  ldr H,[S,MEMBER_EPOCH]
  stp B,C,[G]
  stp A,H,[G,16]
  leave
2:
  // Both strings can skip ToPrimitive, including ropes and literals
  // outside the script. Keep the tag only on rope operands.
  orr F,D,E
  tst F,0xffff000000000000
  ne Lcoerce_remainder
  tst D,0x800000000000
  csel R,A,D,NE
  tst E,0x800000000000
  csel A,B,E,NE
  ldr E,[S,HEAP]
  bl Lconcat_pair
  leave
#endif
Lcoerce_remainder:
#ifdef __aarch64__
  cmp R,InOp
  ne 1f
  own_key A,B,1f
  cbnz D,Lreturn_true
  // Go on with a plain prototype.
  ldr C,[C,PROTO]
  eor D,C,OBJECT_TAG
  sub E,D,S
  cmp E,SCRIPT_SIZE
  hs 1f
  ldr E,[D,OBJ_KIND]
  cbz E,Lhas_property_chain
1:
#endif
  // Two strings need no primitive conversion for equality or ordering.
  mov G,R
  minus(G,Equal)
  cmp G,MoreEq-Equal
  ls 1f
  cmp R,60
  eq 1f
  cmp R,62
  ne 4f
1:
  imm(C,StrTag)
  mov D,A
  mov E,B
  xorq(D,C)
  xorq(E,C)
  mov F,D
  bits(F,E)
  shrq(F,47)
  cmp F,1
  hi 4f
  cmp A,B
  eq 1f
  // Bit 47 marks a string node. Only raw strings can be read directly.
  jz(F,3f)
  cmp G,StrictNe-Equal
  ls Lstring_equality
  jump Lstring_order
3:
  // Find the first difference or terminator in blocks within a page.
  mov C,D
  mask(C,4095)
  cmp C,4080
  hi 5f
  mov C,E
  mask(C,4095)
  cmp C,4080
  hi 5f
#ifdef __aarch64__
  ldr q0,[D]
  ldr q1,[E]
  cmeq v2.16b,v0.16b,0
  cmeq v1.16b,v1.16b,v0.16b
  orn v1.16b,v2.16b,v1.16b
  shrn v1.8b,v1.8h,4
  fmov C,d1
  cbnz C,6f
#else
  movdqu xmm0,[D]
  movdqu xmm1,[E]
  pcmpeqb xmm1,xmm0
  pxor xmm2,xmm2
  pcmpeqb xmm2,xmm0
  pandn xmm2,xmm1
  pmovmskb edx,xmm2
  xor edx,65535
  jnz 6f
#endif
  plus(D,16)
  plus(E,16)
  jump 3b
5:
  byte(c,D,0)
  byte(f,E,0)
  cmp C,F
  ne 2f
  plus(D,1)
  plus(E,1)
  cmp C,0
  ne 3b
  jump 1f
6:
#ifdef __aarch64__
  rbit C,C
  clz C,C
  lsr C,C,2
#else
  bsf edx,edx
#endif
  plus(D,C)
  plus(E,C)
  byte(c,D,0)
  byte(f,E,0)
  cmp C,F
  ne 2f
1:
  cmp G,StrictNe-Equal
  ls Lcompare_equal
  jump Lequal_rel
2:
  cmp G,StrictNe-Equal
  ls Lcompare_unequal
  // Byte order differs from UTF-16 for encoded NUL and supplementary
  // characters compared with code units starting at U+D800.
  cmp C,192
  eq Lstring_order
  cmp F,192
  eq Lstring_order
  cmp C,237
  lo 3f
  cmp F,237
  hs Lstring_order
3:
  cmp F,C
  lo Lcompare_less
  jump Lcompare_greater
4:
  // BigInts need no conversion for the operators of the language. Every
  // BigInt has bit 47.
  cmp R,UnsignedShift
  hi 5f
  mov D,A
  bits(D,B)
#ifdef __aarch64__
  tbz D,47,5f
#else
  bt D,47
  jnc 5f
#endif
  big_test A,D
  ne 6f
  big_test B,D
  eq Lbigint_binary
  imm(C,Tag)
  cmp B,C
  lo Lbigint_number_pair
  jump 5f
6:
  big_test B,D
  ne 5f
  imm(C,Tag)
  cmp A,C
  lo Lbigint_number_pair
5:
  // Only concatenation keeps ropes.
  cmp R,43
  eq 1f
#ifdef __aarch64__
  orr x16,A,B
  tbz x16,47,1f
#endif
  invoke(Lflatten)
  invoke(Lflatten_b)
1:
  cmp R,ParseInt
  eq Lparse_int
  cmp R,OwnSpread
  ne 2f
  imm(D,0)
  invoke(Lcopy_own)
  leave
2:
  cmp R,OwnData
  hs Lown_literal
  cmp R,Create
  hs Lobject_binary
  cmp R,InOp
  eq Lhas_property
  cmp R,Delete
  ne Lbinary_after_delete
  // Delete takes the receiver in B and the key in A.
  st(A,S,DELETE_KEY)
  st(B,S,DELETE_OBJECT)
  invoke(Lbinary_delete)
  // Only a failure needs its operands.
  tagged B,3
  cmp A,B
  ne Lreturn_value
  imm(B,0)
  st(B,S,DELETE_KEY)
  st(B,S,DELETE_OBJECT)
  leave

Lbinary_delete:
  entry
  if_proxy B,C,D,Lproxy_delete
  imm(C,ArrTag)
  cmp B,C
  hs Ldelete_array
  keep(A,B)
  mov A,B
  invoke(Lcallable)
  eq Ldelete_native
  imm(D,Tag)
  minus(D,A)
  cmp D,0
  eq Lthrow_to_object
  plus(D,1)
  cmp D,0
  eq Lthrow_to_object
  literal Tag+MathObject
  cmp A,B
  eq Ldelete_native
  mov A,B
  imm(C,Wrap)
  invoke(Lunary)
  mov C,A
  take(B,D)
  jump Ldelete_property

#include "runtime_delete.inc"

Lbinary_after_delete:
  cmp R,Define
  eq Ldefine_property
  cmp R,Throws
  eq Lassert_throws
  cmp R,InstanceOf
  eq Linstanceof
  cmp R,91
  eq Larray_append_body
  cmp R,StrictEq
  eq Lequality
  cmp R,StrictNe
  eq Lequality
  cmp R,Same
  lo 1f
  cmp R,Is
  ls Lequality
1:
  imm(C,Tag)
  cmp A,C
  hs 1f
  cmp B,C
  lo Lprimitive_pair
1:
  cmp R,Equal
  eq 2f
  cmp R,Unequal
  ne 3f
2:
  imm(C,Tag)
  mov D,A
  xorq(D,C)
  mov E,B
  xorq(E,C)
  cmp D,1
  ls Lequality
  cmp E,1
  ls Lequality
  imm(C,ArrTag)
  cmp A,C
  hs 7f
  invoke(Lcallable)
  ne 3f
7:
  // Two objects are equal only when they are the same.
  cmp B,C
  hs 8f
  keep(A,B)
  mov A,B
  invoke(Lcallable)
  take(A,B)
  ne 3f
8:
  cmp A,B
  eq Lcompare_equal
  jump Lcompare_unequal
3:
  imm(C,ArrTag)
  cmp B,C
  hs 6f
  imm(D,Tag)
  xorq(D,B)
  cmp D,Error
  lo 4f
  cmp D,HostLast
  hi 4f
6:
  keep(A,A)
  mov A,B
  imm(B,1)
  cmp R,43
  eq 7f
  cmp R,Equal
  lo 2f
  cmp R,Unequal
  hi 2f
7:
  imm(B,0)
2:
  invoke(Lto_primitive)
  mov B,A
  take(A,C)
4:
  imm(C,Tag)
  mov D,B
  minus(D,C)
  symbol_offset D,9f
  jump 5f
9:
  // Relational operators convert both operands to primitives before
  // attempting numeric conversion of a symbol on the left.
  cmp R,43
  eq 5f
  cmp R,Equal
  eq 5f
  cmp R,Unequal
  eq 5f
  cmp R,60
  eq 5f
  cmp R,62
  eq 5f
  cmp R,LessEq
  lo Lthrow_symbol_number
  cmp R,MoreEq
  hi Lthrow_symbol_number
5:
  imm(C,ArrTag)
  cmp A,C
  hs 6f
  imm(D,Tag)
  xorq(D,A)
  cmp D,Error
  lo 4f
  cmp D,HostLast
  hi 4f
6:
  keep(B,B)
  imm(B,1)
  cmp R,43
  eq 7f
  cmp R,Equal
  lo 2f
  cmp R,Unequal
  hi 2f
7:
  imm(B,0)
2:
  invoke(Lto_primitive)
  take(B,C)
4:
  imm(C,Tag)
  mov D,A
  minus(D,C)
  mov E,B
  minus(E,C)
  cmp R,Equal
  eq Lprimitive_pair
  cmp R,Unequal
  eq Lprimitive_pair
  symbol_offset D,Lthrow_symbol_operand
  symbol_offset E,Lthrow_symbol_operand
Lprimitive_pair:
  imm(C,StrTag)
  cmp R,43
  ne 1f
  cmp A,C
  hs Lconcat
  cmp B,C
  hs Lconcat
1:
  big_test A,D
  ne 3f
  big_test B,D
  ne 4f
  jump Lbigint_binary
3:
  big_test B,D
  ne 5f
4:
  jump Lbigint_mixed
5:
  cmp R,Equal
  lo 2f
  cmp R,Unequal
  ls Lequality
2:
  cmp R,60
  eq 4f
  cmp R,62
  eq 4f
  cmp R,LessEq
  eq 4f
  cmp R,MoreEq
  ne Lbinary_coerce
4:
  cmp A,C
  lo Lbinary_coerce
  cmp B,C
  lo Lbinary_coerce
Lstring_order:
  invoke(Lstring_compare)
  cmp A,0
  eq Lequal_rel
  negv Lcompare_less
  jump Lcompare_greater

Lequality:
  big_test A,D
  ne 2f
  big_test B,D
  eq Lbigint_compare
  jump Lcompare_unequal
2:
  imm(C,Tag)
  cmp A,C
  lo 1f
  cmp A,B
  eq Lcompare_equal
  imm(D,StrTag)
  cmp A,D
  lo 2f
  cmp B,D
  lo 2f
  imm(D,ArrTag)
  cmp A,D
  hs Lcompare_unequal
  cmp B,D
  hs Lcompare_unequal
Lstring_equality:
  // A node knows its length. Two nodes can compare theirs.
  mov C,A
  mov D,B
  if_rope C,6f
  mov C,B
  mov D,A
  if_rope C,6f
  jump 8f
6:
  rope_node C
  ld(C,C,16)
  if_rope D,7f
  // Flat text has no length word. Count it before flattening the node.
  cmp C,0
  negv 8f
  keep(A,B)
  mov A,D
  untag A
  mov B,C
  low32 B
  invoke(Lstring_has_length)
  take(A,B)
  ne Lcompare_unequal
  jump 8f
7:
  rope_node D
  ld(D,D,16)
  xorq(C,D)
  shlq(C,3)
  shrq(C,35)
  jnz(C,Lcompare_unequal)
8:
  invoke(Lstring_compare)
  cmp A,0
  eq Lcompare_equal
  jump Lcompare_unequal
1:
  cmp B,C
  lo Lbinary_compare
2:
  cmp R,Equal
  eq 3f
  cmp R,Unequal
  ne Lcompare_unequal
3:
  mov D,A
  mov E,B
  minus(D,C)
  minus(E,C)
  cmp D,1
  hi 4f
  cmp E,1
  ls Lcompare_equal
  mov D,B
  jump 5f
4:
  cmp E,1
  hi 6f
  mov D,A
5:
  mov E,D
  shrq(E,48)
  imm(C,0xfffd)
  cmp E,C
  ne Lcompare_unequal
  untag D
  ld(D,D,8)
  cmp D,HostDDA
  eq Lcompare_equal
  jump Lcompare_unequal
6:
  // Two booleans that differ.
  cmp D,3
  hi 7f
  cmp E,3
  ls Lcompare_unequal
7:
  invoke(Lis_symbol)
  eq Lcompare_unequal
  keep(A,B)
  mov A,B
  invoke(Lis_symbol)
  take(A,B)
  eq Lcompare_unequal

// Fall through to Lbinary_coerce.
#include "runtime_arithmetic.inc"
