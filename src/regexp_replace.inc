#define REPLACE_SHORT 4096
// Append C bytes at B to the output at J.
Lreplace_copy:
  mov A,J
  plus(J,C)
  mov D,S
  plus(D,SCRIPT_SIZE)
  cmp J,D
  hs Lthrow_limit
  entry
  system(memcpy)
  leave

// Return the size of the text at A in C. B is 0 for a lone surrogate,
// which can join a new neighbor, and for a dollar sign.
Lreplace_size:
  mov C,A
1:
  byte(b,C,0)
  jz(B,3f)
  plus(C,1)
  cmp B,36
  eq 2f
  cmp B,237
  ne 1b
  byte(b,C,0)
  cmp B,160
  lo 1b
2:
  imm(B,0)
  ret
3:
  minus(C,A)
  imm(B,1)
  ret

// Copy short text around the first match of a string. Other calls quote
// the pattern once and use the same substitution and callback path as
// RegExp.prototype[Symbol.replace].
Lregexp_replace_string:
  ld(A,SP,0)
  imm(C,Template)
  invoke(Lunary)
  st(A,SP,0)
  cmp R,STRING_METHOD_replace
  ne Lregexp_quote
  ld(B,SP,8)
  imm(C,StrTag)
  xorq(C,B)
  shrq(C,48)
  jnz(C,Lregexp_quote)
  keep(P,K)
  keep(J,R)
  mov K,A
  untag K
  mov A,B
  imm(C,Template)
  invoke(Lunary)
  untag A
  mov R,A
  ld(A,SP,48)
  untag A
  mov P,A
  ld32(a,P,STR_COUNTS)
  cmp A,REPLACE_SHORT
  hi 9f
  mov A,R
  invoke(Lreplace_size)
  jz(B,9f)
  mov D,C
  mov A,K
  invoke(Lreplace_size)
  jz(B,9f)
  jz(C,9f)
  // Stack: the sizes of the pattern and the replacement.
  keep(C,D)
  ld(J,S,HEAP)
  mov A,P
  ld32(d,P,STR_COUNTS)
  plus(D,P)
  mov B,K
  ld(C,SP,0)
  jz(C,5f)
  invoke(Lbytes_find)
5:
  jz(A,4f)
  mov B,P
  mov P,A
  mov C,A
  minus(C,B)
  invoke(Lreplace_copy)
  ld(C,SP,0)
  plus(P,C)
  ld(C,SP,8)
  jz(C,2f)
  mov B,R
  invoke(Lreplace_copy)
  jump 4f
2:
  // Removed text can join the halves of a pair.
  byte(a,P,0)
  cmp A,237
  eq 8f
4:
  ld(A,SP,64)
  mov B,A
  untag B
  cmp B,P
  eq 5f
  mov A,P
  system(strlen)
  mov C,A
  plus(C,1)
  mov B,P
  invoke(Lreplace_copy)
  ld(A,S,HEAP)
  st(J,S,HEAP)
5:
  plus(SP,16)
  take(J,R)
  take(P,K)
  plus(SP,32)
  ld(B,S,HEAP)
  cmp A,B
  lo Lreturn_pooled_string
  leave
8:
  plus(SP,16)
9:
  take(J,R)
  take(P,K)
Lregexp_quote:
  ld(A,SP,0)
  imm(C,Template)
  invoke(Lunary)
  untag A
  ld(B,S,HEAP)
  mov D,B
  mov E,S
  plus(E,SCRIPT_SIZE)
  minus(E,2)
1:
  cmp D,E
  hi Lthrow_limit
  byte(c,A,0)
  plus(A,1)
  cmp C,0
  eq 4f
  addr(F,Lregexp_syntax_chars)
2:
  byte(g,F,0)
  cmp G,0
  eq 3f
  plus(F,1)
  cmp G,C
  ne 2b
  imm(G,92)
  put(g,D,0)
  plus(D,1)
3:
  put(c,D,0)
  plus(D,1)
  jump 1b
4:
  put(c,D,0)
  plus(D,1)
  st(D,S,HEAP)
  mov A,B
  invoke(Lpool_string)
  imm(B,StrTag)
  bits(A,B)
  addr(B,Lempty)
  cmp R,STRING_METHOD_replaceAll
  ne 1f
  addr(B,Lregexp_global)
1:
  imm(C,StrTag)
  bits(B,C)
  imm(C,0)
  invoke(Lregexp_compile)
  ld(B,A,8)
  bits(B,REGEXP_QUOTED)
  st(B,A,8)
  invoke(Lregexp_new)
  mov B,A
  take(C,E)
  take(A,F)
  jump Lregexp_replace_start

Lregexp_replace_start:
  keep(A,B)
  mov A,E
  invoke(Lcallable)
  eq 1f
  imm(C,Template)
  invoke(Lunary)
1:
  mov E,A
  take(A,B)
  imm(C,RegExpReplace)
  invoke(Lregexp_run)
  leave

  js_text Lregexp_global,"g"
.p2align 2

// A native string substitution cannot call user code. Keep its immutable
// result and final match spans in a weak row, just like a cached exec.
Lregexp_reuse_result:
  ld(G,K,32)
  cmp G,2
  hi Lregexp_reuse_failed
  imm(G,REGEXP_Y+REGEXP_QUOTED)
  mask(G,E)
  jnz(G,Lregexp_reuse_failed)
  xorq(B,E)
  mask(B,REGEXP_G)
  jnz(B,Lregexp_reuse_failed)
  ld(B,S,REGEXP_STATE)
  jz(B,Lregexp_reuse_failed)
  ld(H,R,8)
  imm(F,StrTag)
  xorq(F,H)
  shrq(F,47)
  jnz(F,Lregexp_reuse_failed)
  ld(F,S,APPEND_OPEN)
  cmp F,H
  eq Lregexp_reuse_failed
  cmp F,A
  eq Lregexp_reuse_failed
  mov F,A
  untag F
  ld(G,S,POOL_MARK)
  cmp F,S
  lo Lregexp_reuse_failed
  cmp F,G
  hs Lregexp_reuse_failed
  cmp D,S
  lo Lregexp_reuse_failed
  cmp D,G
  hs Lregexp_reuse_failed
  mov T,H
  untag T
  byte(b,T,0)
  jz(B,1f)
  cmp T,S
  lo Lregexp_reuse_failed
  cmp T,G
  hs Lregexp_reuse_failed
1:
  mov T,D
  shrq(T,3)
  xorq(F,T)
  imm(G,0x9e37)
  product F,G
  ld(G,S,REGEXP_MASK)
  mov T,F
  shrq(T,6)
  mask(T,G)
  shrq(F,19)
  mask(F,G)
1:
  shlq(F,6)
  ld(G,S,MEMBER_TABLE)
  minus(G,REGEXP_REPLACE_OFFSET)
  plus(F,G)
  ld(B,S,REGEXP_EPOCH)
  ld(G,F,16)
  cmp G,B
  ne 2f
  ld(B,F,8)
  cmp B,D
  ne 3f
  ld(B,F,0)
  cmp B,A
  ne 3f
  ld(B,F,24)
  cmp B,H
  ne 3f
  imm(A,0)
  invoke(Lregexp_set_last)
  ld(A,F,32)
  ld(B,F,40)
  cmp B,-1
  eq Lregexp_result
  ld(H,S,REGEXP_STATE)
  ld(B,K,48)
  st(B,H,0)
  st(B,H,8)
  ld(B,K,32)
  st(B,H,16)
  plus(H,24)
  plus(F,40)
4:
  ld32(c,F,0)
  ld32(d,F,4)
  st(C,H,0)
  st(D,H,8)
  plus(F,8)
  plus(H,16)
  minus(B,1)
  cmp B,0
  negv Lregexp_result
  jump 4b
3:
  jz(T,4f)
  mov F,T
  imm(T,0)
  jump 1b
4:
  cache_replace B,G,REGEXP_MASK,REGEXP_CONFLICTS,REGEXP_MAX
2:
  st(F,R,40)
  jump Lregexp_reuse_failed

Lregexp_save_result:
  mov B,A
  shlq(B,17)
  shrq(B,17)
  ld(C,S,POOL_MARK)
  cmp B,C
  hs Lregexp_result
  mov C,H
  mask(C,1)
  mask(H,-2)
  ld(B,K,48)
  st(B,H,0)
  ld(B,K,40)
  st(B,H,8)
  ld(B,S,REGEXP_EPOCH)
  st(B,H,16)
  ld(B,R,32)
  st(B,H,24)
  st(A,H,32)
  jnz(C,1f)
  imm(B,-1)
  st(B,H,40)
  jump Lregexp_result
1:
  ld(F,S,REGEXP_STATE)
  plus(F,24)
  plus(H,40)
  ld(B,K,32)
1:
  ld32(c,F,0)
  ld32(d,F,8)
  st32(c,H,0)
  st32(d,H,4)
  plus(F,16)
  plus(H,8)
  minus(B,1)
  cmp B,0
  negv Lregexp_result
  jump 1b

#include "regexp_replace_ascii.inc"

Lregexp_replace_hit:
  ld(A,R,0)
  invoke(Lcallable)
  eq Lregexp_replace_call
  ld(H,R,40)
  bits(H,1)
  st(H,R,40)
  ld(A,K,56)
  ld(B,K,80)
  invoke(Lregexp_join_slice)
  st(P,K,56)
  ld(A,R,0)
  untag A
  mov E,A
  mov F,E

// Fall through to Lregexp_repl_scan.
#include "regexp_replace_template.inc"

// A callback can read lastIndex and the legacy properties, which then belong
// to the last match. Save the spans of a global search before the first call.
// R + 32 holds the first block and R + 40 the last one.
#define SPANS_NEXT 0
#define SPANS_END 8
#define SPANS_LIMIT 16
#define SPANS_DATA 24
#define SPANS_MIN 256
#define SPANS_MAX 0x8000
Lregexp_replace_call:
  ld(A,R,24)
  imm(B,REGEXP_G+REGEXP_QUOTED)
  mask(A,B)
  cmp A,REGEXP_G
  ne Lregexp_replacer
  ld(D,K,32)
  plus(D,1)
  shlq(D,3)
  ld(B,R,40)
  imm(C,SPANS_MIN)
  jz(B,1f)
  ld(E,B,SPANS_END)
  ld(F,B,SPANS_LIMIT)
  mov G,E
  plus(G,D)
  cmp G,F
  ls 3f
  mov C,F
  minus(C,B)
  cmp C,SPANS_MAX
  hs 1f
  shlq(C,1)
1:
  mov F,C
  plus(F,D)
  regexp_alloc H,F,E,G
  imm(E,0)
  st(E,H,SPANS_NEXT)
  plus(F,H)
  st(F,H,SPANS_LIMIT)
  mov E,H
  plus(E,SPANS_DATA)
  st(H,R,40)
  jz(B,2f)
  st(H,B,SPANS_NEXT)
  jump 4f
2:
  st(H,R,32)
4:
  mov B,H
3:
  plus(D,E)
  st(D,B,SPANS_END)
  mov C,K
  // Zero marks a capture without a match.
  ld(H,K,0)
  minus(H,2)
5:
  ld(A,C,80)
  ld(F,C,88)
  jz(A,6f)
  minus(A,H)
  minus(F,H)
6:
  st32(a,E,0)
  st32(f,E,4)
  plus(C,16)
  plus(E,8)
  cmp E,D
  lo 5b
  jump Lregexp_replaced

// All matches are known. R + 32 now holds the block to read and R + 40 the
// next spans in it.
Lregexp_replace_saved:
  ld(E,R,32)
  plus(E,SPANS_DATA)
  st(E,R,40)
Lregexp_replace_next:
  ld(B,R,32)
  ld(E,R,40)
  ld(D,B,SPANS_END)
  cmp E,D
  ne 1f
  ld(B,B,SPANS_NEXT)
  st(B,R,40)
  jz(B,Lregexp_replace_end)
  st(B,R,32)
  mov E,B
  plus(E,SPANS_DATA)
1:
  ld(D,K,32)
  plus(D,1)
  shlq(D,3)
  plus(D,E)
  st(D,R,40)
  mov C,K
  ld(H,K,0)
  minus(H,2)
2:
  ld32(a,E,0)
  ld32(f,E,4)
  jz(A,3f)
  plus(A,H)
  plus(F,H)
3:
  st(A,C,80)
  st(F,C,88)
  plus(C,16)
  plus(E,8)
  cmp E,D
  lo 2b
  ld(P,K,88)

Lregexp_replacer:
  ld(A,K,56)
  ld(B,K,80)
  invoke(Lregexp_join_slice)
  st(P,K,56)
  ld(A,R,0)
  imm(B,Tag)
  keep(A,B)
  imm(E,0)
1:
  check_stack
  mov D,E
  shlq(D,4)
  plus(D,K)
  ld(A,D,80)
  ld(B,D,88)
  cmp A,0
  ne 2f
  imm(A,Tag)
  jump 3f
2:
  keep(E,R)
  minus(B,A)
  shrq(B,1)
  invoke(Lregexp_piece)
  take(E,R)
3:
  keep(A,A)
  plus(E,1)
  ld(B,K,32)
  cmp E,B
  ls 1b
  ld(B,K,80)
  ld(D,K,0)
  minus(B,D)
  shrq(B,1)
  regexp_number B
  keep(A,A)
  ld(A,K,48)
  keep(A,A)
  mov A,E
  plus(A,2)
  ld(B,K,40)
  ld(B,B,72)
  cmp B,0
  eq 5f
  keep(B,A)
  invoke(Lnew_object)
  take(B,G)
  tagged E,1
  st(E,C,PROTO)
4:
  mov A,B
  invoke(Lregexp_named_index)
  mov D,A
  mov E,G
  minus(E,1)
  minus(E,D)
  shlq(E,4)
  mov D,SP
  plus(D,E)
  ld(A,D,0)
  ld(H,B,0)
  ld(B,B,8)
  untag B
  invoke(Ladd_property)
  mov B,H
  cmp B,0
  ne 4b
  tag_object A,C
  keep(A,A)
  mov A,G
  plus(A,1)
5:
  mov B,SP
  // A large frame is in the linear heap. Keep its input and program alive.
  ld(C,K,0)
  ld(D,K,40)
  keep(C,D)
  keep(P,K)
  ld(P,R,48)
  ld(K,R,56)
  invoke(Ldispatch)
  imm(C,Template)
  invoke(Lunary)
  take(P,K)
  ld(B,K,32)
  cmp B,REGEXP_STACK_CAPTURES
  hi 1f
  mov SP,K
  jump 2f
1:
  mov SP,R
2:
  invoke(Lregexp_join_piece)
  ld(A,R,40)
  jnz(A,Lregexp_replace_next)
Lregexp_replaced:
  ld(A,R,24)
  mask(A,REGEXP_G)
  cmp A,0
  eq Lregexp_replace_end
  ld(A,K,80)
  cmp A,P
  eq Lregexp_step_input
  jump Lregexp_seek
Lregexp_replace_end:
  ld(A,K,56)
#ifdef __aarch64__
  // A string replacement that consumed and emitted nothing leaves
  // the original input intact.
  ldr B,[K]
  cmp A,B
  ne 1f
  ldp B,C,[R]
  lsr B,B,48
  mov D,0xfffa
  cmp B,D
  ne 1f
  and C,C,0xffffffffffff
  adr D,Lempty
  cmp C,D
  ne 1f
  ldr A,[K,48]
  b Lregexp_reclaim
1:
#endif
  ld(B,K,8)
  mov C,B
  minus(C,A)
  cmp C,REGEXP_TAIL_BYTES
  lo 1f
  // Refer to a long rest of the input instead of copying it.
  ld(E,K,0)
  mov D,A
  minus(D,E)
  shrq(D,1)
  mov C,B
  minus(C,E)
  shrq(C,1)
  ld(A,K,48)
  invoke(Ltext_slice)
  jump 2f
1:
  ld(A,K,56)
  ld(B,K,8)
  invoke(Lregexp_join_slice)
  jump 5f
2:
  keep(R,A)
  ld(A,R,8)
  ld(B,R,0)
  shrq(B,48)
  imm(C,0xfffa)
  cmp B,C
  ne 3f
  mov B,A
  untag B
  addr(C,Lempty)
  cmp B,C
  eq 4f
  ld(D,S,CONCAT_TOP)
  invoke(Lconcat_result)
  jump 4f
3:
  // Seal the result of a callback before it is visible.
  imm(B,0)
  st(B,S,APPEND_OPEN)
4:
  ld(B,SP,8)
  invoke(Lconcat_pair)
  take(R,B)
  jump Lregexp_return
5:
  ld(A,R,8)
  ld(B,R,0)
  shrq(B,48)
  imm(C,0xfffa)
  cmp B,C
  eq 1f
  // Seal the result of a callback before it is visible.
  imm(B,0)
  st(B,S,APPEND_OPEN)
  jump Lregexp_return
1:
  mov B,A
  untag B
  addr(C,Lempty)
  cmp B,C
  eq Lregexp_reclaim
  ld(C,K,0)
  release_units C,D
  ld(D,S,CONCAT_TOP)
  invoke(Lconcat_result)
  jump Lregexp_done

Lregexp_join_bytes:
  cmp A,B
  hs 3f
  entry
  invoke(Lregexp_bytes)
  invoke(Lregexp_join_piece)
  leave
3:
  ret
Lregexp_bytes:
  entry
  ld(C,S,HEAP)
  mov D,C
  mov E,S
  plus(E,SCRIPT_SIZE)
1:
  cmp D,E
  hs Lthrow_limit
  cmp A,B
  eq 2f
  byte(f,A,0)
  put(f,D,0)
  plus(A,1)
  plus(D,1)
  jump 1b
2:
  imm(F,0)
  put(f,D,0)
  plus(D,1)
  st(D,S,HEAP)
  mov A,C
  jump Lreturn_pooled_string

Lregexp_join_slice:
  cmp A,B
  hs 1f
  entry
  minus(B,A)
  shrq(B,1)
  // Write a short ASCII piece straight to the result of Lregexp_join_piece.
  cmp B,32
  hi 5f
  ld(C,R,24)
  cmp C,RegExpReplace
  eq 5f
  ld(C,R,0)
  shrq(C,48)
  imm(D,0xfffa)
  cmp C,D
  ne 5f
  ld(D,S,CONCAT_TOP)
  imm(C,SCRIPT_MAPPING)
  plus(C,S)
  minus(C,64)
  cmp D,C
  hi 5f
  ld(C,R,8)
  untag C
  addr(E,Lempty)
  cmp C,E
  eq 2f
  minus(D,1)
2:
  mov G,D
  mov T,A
  mov H,B
3:
  read16(e,T)
  mov F,E
  minus(F,1)
  cmp F,127
  hs 4f
  put(e,D,0)
  plus(T,2)
  plus(D,1)
  minus(H,1)
  cmp H,0
  ne 3b
  put(h,D,0)
  plus(D,1)
  ld(C,S,CONCAT_TOP)
  st(D,S,CONCAT_TOP)
  cmp G,C
  ne 2f
  imm(A,StrTag)
  bits(A,G)
  st(A,R,8)
2:
  leave
4:
  imm(E,0)
  put(e,G,0)
5:
  // Copy the text of a longer piece there. A replacement with a custom exec
  // has no match frame.
  ld(C,R,24)
  cmp C,RegExpReplace
  eq 61f
  ld(C,R,0)
  shrq(C,48)
  imm(D,0xfffa)
  cmp C,D
  ne 7f
  part_far 61f
  keep(A,B)
  invoke(Lregexp_range)
  jz(A,6f)
  // A leading low surrogate can meet a high one.
  mov E,B
  shrq(E,62)
  jnz(E,6f)
  mov H,B
  low32 H
  ld(D,S,CONCAT_TOP)
  imm(C,SCRIPT_MAPPING)
  plus(C,S)
  minus(C,64)
  mov E,D
  plus(E,H)
  cmp E,C
  hi 6f
  plus(SP,16)
  ld(C,R,8)
  untag C
  addr(E,Lempty)
  cmp C,E
  mov C,D
  eq 51f
  minus(C,1)
51:
  mov G,D
  mov D,H
  plus(H,C)
  invoke(Lbytes_copy)
  imm(E,0)
  put(e,H,0)
  plus(H,1)
  st(H,S,CONCAT_TOP)
  cmp C,G
  ne 52f
  imm(A,StrTag)
  bits(A,C)
  st(A,R,8)
52:
  leave
6:
  take(A,B)
61:
  invoke(Lstring_text)
  jump 8f
7:
  invoke(Lregexp_piece)
8:
  invoke(Lregexp_join_piece)
  leave
1:
  ret

Lregexp_join_piece:
  entry
  ld(B,R,8)
  // A native string replacement runs without callbacks. Append each
  // piece to the same private result and release the decoded input at exit.
  ld(C,R,24)
  cmp C,RegExpReplace
  eq 4f
  ld(C,R,0)
  shrq(C,48)
  imm(D,0xfffa)
  cmp C,D
  ne 2f
  keep(R,R)
  mov R,A
  untag R
  addr(A,Lempty)
  untag B
  ld(D,S,CONCAT_TOP)
  cmp B,A
  ne 1f
  mov B,D
  jump 3f
1:
  minus(D,1)
3:
  imm(C,SCRIPT_MAPPING)
  plus(C,S)
  invoke(Lconcat_copy)
  st(D,S,CONCAT_TOP)
  take(R,A)
  imm(A,StrTag)
  bits(A,B)
  st(A,R,8)
  leave
4:
  // A custom result before the last position is not part of the output.
  ld(C,R,104)
  ld(D,R,56)
  cmp C,D
  lo 1f
2:
  invoke(Lappend_string)
  st(A,R,8)
1:
  leave

#include "regexp_replace_custom.inc"
