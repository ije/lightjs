// A BigInt is a cell with the size of its two's complement words in bytes, its
// sign word and the words from the lowest on. A word has 32 bits in eight bytes.
// Words that repeat the sign do not count for the size, but every cell has room
// for two words and holds them.
#define BIG_CELL_MIN 32
#define BIG_CELL_MAX 48 // of four words
// Scratch words use 32 data bits and 32 carry bits. The last of the BIG_N
// scratch bytes is the sign.
#define BIG_TMP 0x38000
#define BIG_SIZE 1024
#define BIG_SIGN_OFFSET 1016
// The byte size of each scratch buffer in the current operation.
#define BIG_N 0x2ff8
#define BIG_WORDS 0x400000
.macro low32 reg
  shlq(\reg,32)
  shrq(\reg,32)
.endm
.macro big_test value,tmp
  cell_test \value,\tmp,0
.endm
.macro big_sign dst,base
  ld(\dst,S,BIG_N)
  plus(\dst,\base)
  ld(\dst,\dst,-8)
.endm
.macro big_words dst,src
  mov \dst,\src
  cell_ptr \dst
  ld(\dst,\dst,0)
  shrq(\dst,3)
.endm
.macro shl_d reg
#ifdef __aarch64__
  lsl \reg,\reg,D
#else
  shl \reg,cl
#endif
.endm
.macro shr_d reg
#ifdef __aarch64__
  lsr \reg,\reg,D
#else
  shr \reg,cl
#endif
.endm
#include "bigint_limbs.inc"
#include "bigint_short.inc"

.p2align 2
// Keep the low N bits, then sign-extend or zero-extend the partial word.
Lbigint_bits:
  cmp F,0
  eq Lthrow_undefined_bigint
  cmp F,1
  eq 2f
  ld(A,D,-32)
  big_test A,G
  ne 2f
  // Other values than integers do not convert back to themselves.
  ld(G,D,-16)
  mov E,G
  to_int E
  mov H,E
  to_double E
  cmp E,G
  ne 2f
  minus(H,1)
  cmp H,63
  hi 2f
  mov E,C
  imm(D,63)
  minus(D,H)
  invoke(Lbigint_wrap)
  jump Ldispatch_done
2:
  ld(A,D,-16)
  keep(C,D)
  keep(F,F)
  invoke(Lbuffer_index)
  take(F,B)
  cmp F,2
  lo Lthrow_undefined_bigint
  ld(D,SP,8)
  st(A,SP,8)
  ld(A,D,-32)
  invoke(Ltyped_big_raw)
  mov A,H
  invoke(Lbigint_convert)
  // Values with fewer bits are unchanged unless asUintN extends a sign.
  ld(E,SP,8)
  big_words C,A
  mov D,C
  shlq(D,5)
  cmp E,D
  ls 1f
  ld(F,SP,0)
  cmp F,BigIntN
  eq 9f
  mov B,A
  cell_ptr B
  ld(B,B,8)
  cmp B,0
  eq 9f
  mov C,E
  shrq(C,5)
1:
  cmp E,64
  ls Lbigint_low_bits
  plus(C,2)
  keep(A,A)
  invoke(Lbigint_size)
  mov B,A
  take(A,C)
  keep(B,B)
  invoke(Lbigint_load_sized)
  take(A,B)
  take(C,E)
  imm(F,0)
  minus(E,1)
  mov D,E
  shrq(D,5)
  shlq(D,3)
  plus(B,D)
  mask(E,31)
  imm(D,63)
  minus(D,E)
  ld(G,B,0)
  cmp C,BigIntN
#ifdef __aarch64__
  lsl G,G,D
  ne 1f
  asr G,G,D
  b 2f
1:
  lsr G,G,D
#else
  jne 1f
  shl G,cl
  sar G,cl
  jmp 2f
1:
  shl G,cl
  shr G,cl
#endif
2:
  mov F,G
  shrq(F,32)
  low32 G
  st(G,B,0)
  plus(B,8)
  ld(C,S,BIG_N)
  plus(C,A)
4:
  st(F,B,0)
  plus(B,8)
  cmp B,C
  lo 4b
  invoke(Lbigint_pack_sized)
  jump Ldispatch_done
9:
  take(C,E)
  jump Ldispatch_done
// Up to 64 bits need only the low bits of the value.
Lbigint_low_bits:
  invoke(Lbig_low)
  take(F,D)
  imm(C,0)
  imm(E,0)
  mov B,A
  imm(A,0)
  jz(D,1f)
  mov A,B
  xorq(D,63)
  plus(D,1)
  mask(D,63)
  shl_d A
  cmp F,BigIntN
  ne 2f
  mov C,A
  sarq(C,63)
  mov E,C
#ifdef __aarch64__
  asr A,A,D
#else
  sar A,cl
#endif
  jump 1f
2:
  shr_d A
1:
  invoke(Lbigint_cell)
  jump Ldispatch_done

Lbigint_literal:
  // Parse from the token's spelling, independent of the rounded double.
  ld(B,S,START)
  imm(C,10)
  byte(a,B,0)
  cmp A,48
  ne 2f
  byte(a,B,1)
  bits(A,32)
  imm(C,16)
  cmp A,120
  eq 1f
  imm(C,2)
  cmp A,98
  eq 1f
  imm(C,8)
  cmp A,111
  eq 1f
  mov A,B
  plus(A,1)
  cmp A,P
  ne Lthrow_syntax_error
  imm(C,10)
  jump 2f
1:
  plus(B,2)
2:
  imm(H,1)
  invoke(Lbigint_literal_digits)
  cmp A,0
  eq Lthrow_syntax_error
  plus(P,1)
  invoke(Lbigint_pack_sized)
  invoke(Lgen_keep)
  jump Lnumber_token

// Convert the digits from B to P in radix 2, 8, 10 or 16.
// In: B, P = text, C = radix, H = 1 to skip numeric separators
// Out: A = scratch words, or 0 for malformed text
// Clobbers: B-H, T
Lbigint_digits:
  imm(H,0)
Lbigint_literal_digits:
  entry
  // Check the text and count the digits first.
  mov D,B
  imm(E,0)
1:
  cmp D,P
  hs 3f
  byte(a,D,0)
  plus(D,1)
  cmp A,95
  ne 2f
  jz(H,9f)
  jump 1b
2:
  minus(A,48)
  cmp A,9
  ls 21f
  plus(A,48)
  bits(A,32)
  minus(A,97)
  cmp A,5
  hi 9f
  plus(A,10)
21:
  cmp A,C
  hs 9f
  plus(E,1)
  jump 1b
3:
  // F is the number of bits in a digit, rounded up.
  mov F,C
  shrq(F,1)
  cmp F,4
  ls 31f
  imm(F,5)
31:
  cmp C,2
  eq 32f
  minus(F,1)
32:
  ld(R,S,HEAP)
  plus(R,7)
  mask(R,-8)
  product E,F
  shrq(E,5)
  plus(E,3)
  imm(D,BIG_WORDS)
  plus(D,3)
  cmp E,D
  hi Lthrow_limit
  shlq(E,3)
  plus(E,R)
  mov D,S
  plus(D,SCRIPT_SIZE)
  cmp E,D
  hi Lthrow_limit
  mov E,R
  imm(T,0)
  cmp C,10
  eq Lbigint_decimal
  // Other radixes store the bits from the last digit on.
  mov H,P
  imm(D,0)
4:
  cmp H,B
  ls 6f
  minus(H,1)
  byte(a,H,0)
  cmp A,95
  eq 4b
  cmp A,64
  lo 5f
  plus(A,9)
5:
  mask(A,15)
  shl_d A
  bits(T,A)
  plus(D,F)
  cmp D,32
  lo 4b
  mov A,T
  low32 A
  st(A,E,0)
  plus(E,8)
  shrq(T,32)
  minus(D,32)
  jump 4b
6:
  st(T,E,0)
  imm(A,0)
  st(A,E,8)
  plus(E,16)
  minus(E,R)
  st(E,S,BIG_N)
  jump 8f
Lbigint_decimal:
  // Fold 19 digits into a limb, from the last digit on.
  mov H,P
1:
  imm(T,0)
  imm(F,1)
  imm(G,19)
2:
  cmp H,B
  ls 3f
  minus(H,1)
  byte(a,H,0)
  cmp A,95
  eq 2b
  minus(A,48)
  product A,F
  plus(T,A)
  product F,C
  minus(G,1)
  jnz(G,2b)
3:
  st(T,E,0)
  plus(E,8)
  cmp H,B
  hi 1b
  keep(E,E)
  invoke(Llimbs_join)
  take(E,A)
  mov C,E
  minus(E,R)
  shlq(E,1)
  plus(E,8)
  st(E,S,BIG_N)
  mov A,R
  invoke(Llimbs_unpack)
8:
  mov A,R
  leave
9:
  imm(A,0)
  leave

// Store the byte count, sign word and non-redundant low words.
Lbigint_pack:
  imm(B,BIG_SIZE)
  st(B,S,BIG_N)
Lbigint_pack_sized:
  big_sign E,A
  cmp E,0
  eq 1f
  imm(D,-1)
  low32 D
  cmp E,D
  ne Lthrow_bigint_size
1:
  ld(B,S,BIG_N)
  plus(B,A)
  minus(B,8)
2:
  cmp B,A
  eq 3f
  ld(C,B,-8)
  cmp C,E
  ne 3f
  minus(B,8)
  jump 2b
3:
  entry
  mov E,B
  minus(E,A)
  mov C,E
  plus(C,16)
  cmp C,BIG_CELL_MIN
  hs 4f
  imm(C,BIG_CELL_MIN)
4:
  invoke(Lvalue_cell)
  mov D,C
  mov C,E
  big_sign E,A
  mov G,D
  plus(G,16)
  plus(G,C)
  // A cell in the linear heap overlaps the scratch, so copy from the end.
4:
  mov F,B
  minus(F,A)
  cmp F,32
  lo 41f
  minus(B,32)
  minus(G,32)
#ifdef __aarch64__
  ldp q0,q1,[B]
  stp q0,q1,[G]
#else
  movdqu xmm0,[B]
  movdqu xmm1,[B+16]
  movdqu [G],xmm0
  movdqu [G+16],xmm1
#endif
  jump 4b
41:
  cmp A,B
  eq 5f
  minus(B,8)
  minus(G,8)
  ld(F,B,0)
  st(F,G,0)
  jump 41b
5:
  st(C,D,0)
  st(E,D,8)
  // G is behind the header here.
  cmp C,16
  hs 6f
  st(E,G,8)
  jnz(C,6f)
  st(E,G,0)
6:
  literal Tag+CellBase
  plus(A,D)
  leave

// Allocate C bytes for a BigInt or symbol and return them in C. Compiled
// code can hold the only reference while the pool is closed.
Lvalue_cell:
  keep(A,B)
  ld(A,S,POOL_AT)
  cmp A,-1
  take(A,B)
  ne Lallocate_cell
  keep(A,B)
  keep(D,E)
  ld(A,S,REALM_ROOT)
  mov B,A
  plus(B,STRINGS)
  ld(D,B,0)
  plus(D,7)
  mask(D,-8)
  plus(C,D)
  plus(A,COMPACT_SIZE)
  cmp C,A
  hi Lthrow_limit
  st(C,B,0)
  mov C,D
  take(D,E)
  take(A,B)
  ret

// Return C words of scratch from the heap end in A. Room for three.
Lbigint_size:
  imm(D,BIG_WORDS)
  cmp C,D
  hi Lthrow_bigint_size
// The same for a conversion, which can need more words than a BigInt.
Lbigint_scratch:
  shlq(C,3)
  st(C,S,BIG_N)
  ld(A,S,HEAP)
  plus(A,7)
  mask(A,-8)
  mov D,C
  plus(D,C)
  plus(D,C)
  plus(D,A)
  mov E,S
  plus(E,SCRIPT_SIZE)
  cmp D,E
  hi Lthrow_limit
  ret

// A is a tagged integer. Expand into scratch buffer B.
Lbigint_load:
  imm(C,BIG_SIZE)
  st(C,S,BIG_N)
Lbigint_load_sized:
  cell_ptr A
  ld(C,A,0)
  ld(D,A,8)
  plus(A,16)
  ld(E,S,BIG_N)
  plus(E,B)
  plus(C,B)
1:
  mov F,C
  minus(F,B)
  cmp F,16
  lo 11f
  ld(F,A,0)
  st(F,B,0)
  ld(F,A,8)
  st(F,B,8)
  plus(B,16)
  plus(A,16)
  jump 1b
11:
  jz(F,2f)
  ld(F,A,0)
  st(F,B,0)
  plus(B,8)
2:
  st(D,B,0)
  plus(B,8)
  cmp B,E
  lo 2b
  ret

Lbigint_negate:
  ld(B,S,BIG_N)
  plus(B,A)
  imm(C,1)
  imm(E,-1)
  low32 E
1:
  ld(D,A,0)
  xorq(D,E)
  plus(D,C)
  mov C,D
  shrq(C,32)
  low32 D
  st(D,A,0)
  plus(A,8)
  cmp A,B
  lo 1b
  ret

// Return the end of the nonzero words of the magnitude at A in E.
Lbigint_len:
  ld(E,S,BIG_N)
  plus(E,A)
1:
  cmp E,A
  eq 2f
  ld(D,E,-8)
  cmp D,0
  ne 2f
  minus(E,8)
  jump 1b
2:
  ret

#include "bigint_arithmetic.inc"
#include "bigint_convert.inc"
