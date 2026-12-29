// Operations on BigInts of at most two words, which fit in a register and a
// sign. The results take up to four words.

// What Lbigint_short did
#define SHORT_NONE  0 // nothing, the operands need the general code
#define SHORT_WORDS 1 // the result is in registers for Lbigint_cell
#define SHORT_VALUE 2 // the result is a tagged value

// Load the BigInt SRC as LOW and its sign, 0 or -1, or go to OTHER.
// Clobbers: G, T, x16, x17
.macro big_short low,sign,src,other
  mov G,\src
  cell_ptr G
  ld(T,G,0)
  cmp T,16
  hi \other
#ifdef __aarch64__
  ldrsw \sign,[G,8]
  ldp x16,x17,[G,16]
  orr \low,x16,x17,lsl 32
#else
  movsxd \sign,dword ptr [G+8]
  ld(\low,G,24)
  shlq(\low,32)
  bits(\low,[G+16])
#endif
.endm

// Make a BigInt from 128 bits and the sign that extends them.
// In: A = low bits, C = high bits, E = sign, 0 or -1
// Out: A = BigInt
// Clobbers: B, C, D, E, F, G, x9, x10, x16
// Preserves: H, T, P, K, J, S, R
Lbigint_cell:
  cmp C,E
  ne Lbigint_wide
  // F is the size of the words that differ from the sign.
#ifdef __aarch64__
  eor F,A,E
  clz F,F
  mov x9,95
  sub F,x9,F
  lsr F,F,5
  lsl F,F,3
#else
  mov F,A
  xor F,E
  mov D,F
  shr D,32
  cmp F,1
  sbb B,B
  cmp D,1
  sbb B,0
  lea F,[B*8+16]
#endif
  imm(B,BIG_CELL_MIN)
  reserve_cell 2f
1:
#ifdef __aarch64__
  mov w4,w4
  stp F,E,[C]
  mov w9,w0
  lsr x10,A,32
  stp x9,x10,[C,16]
  orr A,C,JS_TAG
  orr A,A,CellBase
#else
  st(F,C,0)
  mov r8d,r8d
  st(E,C,8)
  mov esi,eax
  st(B,C,16)
  shr A,32
  st(A,C,24)
  imm(A,Tag+CellBase)
  bits(A,C)
#endif
  ret
2:
  entry
  imm(C,BIG_CELL_MIN)
  invoke(Lvalue_cell)
#ifdef __aarch64__
  take(R,x30)
#else
  pop R
#endif
  jump 1b

// The high bits differ from the sign, so there are three or four words.
Lbigint_wide:
  mov G,C
  imm(B,BIG_CELL_MAX)
  reserve_cell 2f
3:
  mov D,G
  imm(F,24)
  mov B,D
  xorq(B,E)
  shrq(B,32)
  jz(B,1f)
  imm(F,32)
1:
  st(F,C,0)
  low32 E
  st(E,C,8)
  mov B,A
  low32 B
  st(B,C,16)
  shrq(A,32)
  st(A,C,24)
  mov B,D
  low32 B
  st(B,C,32)
  shrq(D,32)
  st(D,C,40)
  literal Tag+CellBase
  bits(A,C)
  ret
2:
  entry
  imm(C,BIG_CELL_MAX)
  invoke(Lvalue_cell)
#ifdef __aarch64__
  take(R,x30)
#else
  pop R
#endif
  jump 3b

// BigInt.asIntN and BigInt.asUintN of 1 to 64 bits
// In: A = BigInt, D = 64 - bits, E = BigIntN or BigUintN
// Out: A = BigInt
// Clobbers: B, C, D, E, F, G, T, x9, x10, x16
// Preserves: H, P, K, J, S, R
Lbigint_wrap:
  mov B,A
  cell_ptr B
  // Every cell has the two lowest words.
  ld(F,B,24)
  shlq(F,32)
  ld(G,B,16)
  bits(F,G)
  mov G,F
  shl_d F
  cmp E,BigIntN
  imm(E,0)
  eq 1f
  shr_d F
  jump 2f
1:
#ifdef __aarch64__
  asr F,F,D
#else
  sar F,cl
#endif
  mov E,F
  sarq(E,63)
2:
  // The value stays if it has the same sign and no more bits.
  cmp F,G
  ne 3f
#ifdef __aarch64__
  ldrsw G,[B,8]
#else
  movsxd G,dword ptr [B+8]
#endif
  cmp G,E
  ne 3f
  ld(G,B,0)
  cmp G,16
  hi 3f
  ret
3:
  mov A,F
  mov C,E
  jump Lbigint_cell

// In: A = right operand, B = left operand, both BigInts, R = operator, entry
// frame open
// Out: leaves with A = result, or goes on to the general code with A, B and R
// Clobbers: B-H, T, x9-x17
Lbigint_binary:
  invoke(Lbigint_short)
  cmp T,SHORT_WORDS
  lo 2f
  hi 1f
  invoke(Lbigint_cell)
1:
  leave
2:
  cmp R,60
  eq 3f
  cmp R,62
  eq 3f
  cmp R,Equal
  lo Lbigint_long
  cmp R,StrictNe
  ls Lbigint_compare
  cmp R,MoreEq
  hi Lbigint_long
3:
  imm(D,0)
  jump Lbigint_order

// In: A = BigInt, R = operator, entry frame open
// Out: leaves with A = result, or goes on to Lbigint_unary_long with A and R
// Clobbers: B-H, T, x9-x17
Lbigint_unary:
  cmp R,ToNumber
  eq Lbigint_number
  cmp R,43
  eq Lthrow_bigint_number
  invoke(Lbigint_short_unary)
  jz(T,Lbigint_unary_long)
  invoke(Lbigint_cell)
  leave

// In: A = BigInt, R = operator
// Out: T = SHORT_WORDS and A, C, E as for Lbigint_cell, or SHORT_NONE
// Clobbers: C-H, T, x16, x17
// Preserves: B, P, K, J, S, R, and A for SHORT_NONE
Lbigint_short_unary:
  big_short E,F,A,Lshort_none
  imm(C,1)
  imm(D,0)
  cmp R,Inc
  eq Lshort_add
  cmp R,Dec
  eq Lshort_subtract
  cmp R,45
  ne 1f
  mov C,E
  mov D,F
  imm(E,0)
  imm(F,0)
  jump Lshort_subtract
1:
  cmp R,126
  ne Lshort_none
  imm(C,-1)
  imm(D,-1)
  jump Lshort_xor

// Offsets of the operators from here on, up to RightShift
#define SHORT_FIRST 37
.macro short_op token,label
  .rept (\token)-Lshort_token
    .2byte Lshort_none-Lshort_ops
  .endr
  .2byte \label-Lshort_ops
  .set Lshort_token,(\token)+1
.endm
.p2align 2
Lshort_ops:
  .set Lshort_token,SHORT_FIRST
  short_op 37,Lshort_divide
  short_op 38,Lshort_and
  short_op 42,Lshort_multiply
  short_op 43,Lshort_add
  short_op 45,Lshort_subtract
  short_op 47,Lshort_divide
  short_op 60,Lshort_less
  short_op 62,Lshort_more
  short_op 94,Lshort_xor
  short_op 124,Lshort_or
  short_op Equal,Lshort_equal
  short_op Unequal,Lshort_unequal
  short_op StrictEq,Lshort_equal
  short_op StrictNe,Lshort_unequal
  short_op LessEq,Lshort_less_equal
  short_op MoreEq,Lshort_more_equal
  short_op LeftShift,Lshort_left
  short_op RightShift,Lshort_right
.p2align 2

// In: A = right operand, B = left operand, both BigInts, R = operator
// Out: T = SHORT_WORDS and A, C, E as for Lbigint_cell, SHORT_VALUE and A,
//   or SHORT_NONE
// Clobbers: C-H, T, x16, x17
// Preserves: P, K, J, S, R, and A and B for SHORT_NONE
Lbigint_short:
  big_short C,D,A,Lshort_none
  big_short E,F,B,2f
  mov T,R
  minus(T,SHORT_FIRST)
  cmp T,RightShift-SHORT_FIRST
  hi Lshort_none
#ifdef __aarch64__
  adr x16,Lshort_ops
  ldrh w17,[x16,T,lsl 1]
  add x16,x16,x17
  br x16
#else
  lea H,[rip+Lshort_ops]
  movzx edi,word ptr [H+T*2]
  add T,H
  jmp T
#endif
2:
  // These need no more than four words of a longer left operand.
  cmp R,38
  eq Lshort_mask
  cmp R,RightShift
  eq Lshort_right
Lshort_none:
  imm(T,SHORT_NONE)
  ret

// C and D are the right operand, E and F the left one.
Lshort_or:
  bits(C,E)
  bits(D,F)
  jump Lshort_logic
Lshort_and:
  mask(C,E)
  mask(D,F)
  jump Lshort_logic
Lshort_xor:
  xorq(C,E)
  xorq(D,F)
Lshort_logic:
  mov A,C
  mov C,D
  mov E,D
Lshort_words:
  imm(T,SHORT_WORDS)
  ret
Lshort_add:
#ifdef __aarch64__
  adds A,C,E
  adc C,D,F
#else
  mov A,E
  add A,C
  mov C,F
  adc C,D
#endif
  jump Lshort_signed
Lshort_subtract:
#ifdef __aarch64__
  subs A,E,C
  sbc C,F,D
#else
  mov A,E
  sub A,C
  mov C,F
  sbb C,D
#endif
Lshort_signed:
  mov E,C
  sarq(E,63)
  jump Lshort_words

// With equal signs, the low bits have the order of the numbers.
Lshort_less:
  cmp F,D
  negv Lshort_true
  ne Lshort_false
  cmp E,C
  lo Lshort_true
  jump Lshort_false
Lshort_more:
  cmp F,D
  negv Lshort_false
  ne Lshort_true
  cmp E,C
  hi Lshort_true
  jump Lshort_false
Lshort_less_equal:
  cmp F,D
  negv Lshort_true
  ne Lshort_false
  cmp E,C
  ls Lshort_true
  jump Lshort_false
Lshort_more_equal:
  cmp F,D
  negv Lshort_false
  ne Lshort_true
  cmp E,C
  hs Lshort_true
  jump Lshort_false
Lshort_equal:
  xorq(C,E)
  xorq(D,F)
  bits(C,D)
  jz(C,Lshort_true)
Lshort_false:
  tagged A,2
  imm(T,SHORT_VALUE)
  ret
Lshort_unequal:
  xorq(C,E)
  xorq(D,F)
  bits(C,D)
  jz(C,Lshort_false)
Lshort_true:
  tagged A,3
  imm(T,SHORT_VALUE)
  ret

// The low bits of the left operand are enough for a mask without a sign.
Lshort_mask:
  jnz(D,Lshort_none)
  mov A,C
#ifdef __aarch64__
  ldp x16,x17,[G,16]
  orr E,x16,x17,lsl 32
#else
  ld(E,G,24)
  shlq(E,32)
  bits(E,[G+16])
#endif
  mask(A,E)
  imm(C,0)
  imm(E,0)
  jump Lshort_words

// The signs subtract the other operand from the high bits.
Lshort_multiply:
  mov T,A
  mov G,F
  mask(G,C)
  mov H,D
  mask(H,E)
  plus(G,H)
  mov H,C
  mov A,E
  wide_mul H
  minus(C,G)
  mov G,A
  bits(G,C)
  jz(G,1f)
  mov E,F
  xorq(E,D)
  jump Lshort_words
1:
  // The product is 0, or 2^128 for two factors of -2^64.
  mov E,G
  mask(F,D)
  jz(F,Lshort_words)
  mov A,T
  jump Lshort_none

Lshort_left:
  jnz(D,Lshort_none)
  cmp C,63
  hi Lshort_none
  mov D,C
  mov A,E
  shl_d A
  mov C,F
  shl_d C
  shrq(E,1)
  xorq(D,63)
  shr_d E
  bits(C,E)
  mov E,F
  jump Lshort_words

// G is the cell of the left operand and T its size. It can have four words.
Lshort_right:
  jnz(D,Lshort_none)
  ld(T,G,0)
  cmp T,32
  hi Lshort_none
#ifdef __aarch64__
  ldrsw H,[G,8]
#else
  movsxd H,dword ptr [G+8]
#endif
  cmp C,127
  hi 5f
  mov D,C
  // Load it to E and F.
  mov F,H
  cmp T,16
  ls 1f
  shlq(F,32)
  cmp T,24
  eq 11f
  ld(F,G,40)
  shlq(F,32)
11:
  ld(E,G,32)
  bits(F,E)
1:
  ld(E,G,24)
  shlq(E,32)
  ld(A,G,16)
  bits(E,A)
  cmp D,64
  lo 3f
  mov E,F
  mov F,H
  minus(D,64)
3:
  // The value is H:F:E. Four words use all bits of F.
  mov A,E
  shr_d A
  mov C,F
  shr_d C
  mov E,H
  shlq(F,1)
  shlq(H,1)
  xorq(D,63)
  shl_d F
  shl_d H
  bits(A,F)
  bits(C,H)
  jump Lshort_words
5:
  mov A,H
  mov C,H
  mov E,H
  jump Lshort_words

// Divide the magnitudes. The remainder has the sign of the dividend.
Lshort_divide:
  // A magnitude of zero is a divisor of 0 or -2^64.
  jz(C,Lshort_none)
  mov H,F
  cmp R,37
  eq 1f
  xorq(H,D)
1:
  xorq(E,F)
  minus(E,F)
  mov G,C
  xorq(G,D)
  minus(G,D)
  jnz(E,2f)
  jnz(F,Lshort_none)
2:
#ifdef __aarch64__
  udiv A,E,G
  msub C,A,G,E
#else
  mov A,E
  xor edx,edx
  div G
#endif
  cmp R,37
  ne 3f
  mov A,C
3:
  xorq(A,H)
  minus(A,H)
  mov C,H
  mov E,H
  jnz(A,Lshort_words)
  imm(C,0)
  imm(E,0)
  jump Lshort_words
