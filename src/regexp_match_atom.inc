Lregexp_simple:
#ifdef __aarch64__
  ldp D,B,[R,8]
  cbnz D,3f
  ldr D,[K,16]
  tst D,REGEXP_U+REGEXP_V
  ne 3f
  tbnz D,8,3f
  ldr C,[K,8]
  cmp P,C
  hs 2f
  ldrh wa,[P]
  cmp A,B
  eq 1f
  tbz D,2,2f
  orr C,A,B
  cmp C,128
  hs 3f
  sub C,C,97
  cmp C,25
  hi 2f
  eor A,A,B
  cmp A,32
  ne 2f
1:
  add P,P,2
  mov A,1
  ret
2:
  mov A,0
  ret
3:
#endif
  entry
  keep(P,R)
  ld(D,R,8)
  cmp D,REGEXP_REF
  eq Lregexp_backref
  hi Lregexp_assertion
  ld(C,K,16)
  mask(C,REGEXP_REVERSE)
  cmp C,0
  eq 2f
  ld(B,K,0)
  cmp P,B
  ls Lregexp_simple_no
  invoke(Lregexp_previous)
  jump 1f
2:
  ld(B,K,8)
  cmp P,B
  hs Lregexp_simple_no
  rx_unit(a,P)
  plus(P,2)
  cmp P,B
  hs 1f
  ld(C,K,16)
  mask(C,REGEXP_U+REGEXP_V)
  cmp C,0
  eq 1f
  invoke(Lregexp_surrogate)
1:
  ld(B,R,16)
  cmp D,REGEXP_CHAR
  ne 1f
  cmp A,B
  eq Lregexp_simple_yes
  ld(C,K,16)
  mask(C,REGEXP_I)
  jz(C,Lregexp_simple_no)
  jump Lregexp_set_match
1:
  cmp D,REGEXP_ANY
  ne 1f
  ld(B,K,16)
  mask(B,REGEXP_S)
  cmp B,0
  ne Lregexp_simple_yes
  invoke(Lregexp_line)
  xorq(A,1)
  jump Lregexp_simple_result
1:
  cmp D,REGEXP_DIGIT
  lo Lregexp_set_match
  invoke(Lregexp_category)
  jump Lregexp_simple_result

// Folding and long classes are slow to test. Keep the answers for characters
// above ASCII in weak rows of 64: node and first character, epoch, the known
// characters and the members. Sets with strings can depend on the input.
// In: R = node, A = character, D = its operation, B = its operand
Lregexp_set_match:
  cmp A,128
  lo 2f
  // Only this realm's collections change its epoch.
  ld(E,S,POOL_MARK)
  cmp R,E
  hs 2f
  cmp R,S
  lo 2f
  ld(C,R,48)
  cmp C,0
  negv 1f
  ne 2f
1:
  mov C,A
  shrq(C,6)
  mov F,R
  shlq(F,15)
  bits(F,C)
  weak_row E,F,G,REGEXP_MEMBER_BITS,REGEXP_MEMBER_OFFSET
  ld(G,S,REGEXP_EPOCH)
  ld(H,E,0)
  cmp H,F
  ne 1f
  ld(H,E,8)
  cmp H,G
  eq 3f
1:
  st(F,E,0)
  st(G,E,8)
  imm(F,0)
  st(F,E,16)
  st(F,E,24)
3:
  mov F,D
  mov D,A
  mask(D,63)
  ld(G,E,16)
  ld(H,E,24)
  shr_d G
  shr_d H
  mask(G,1)
  jz(G,1f)
  mov A,H
  mask(A,1)
  jump Lregexp_simple_result
1:
  keep(E,D)
  mov D,F
  invoke(Lregexp_member)
  take(E,D)
  imm(G,1)
  shl_d G
  ld(H,E,16)
  bits(H,G)
  st(H,E,16)
  mov G,A
  shl_d G
  ld(H,E,24)
  bits(H,G)
  st(H,E,24)
  jump Lregexp_simple_result
2:
  invoke(Lregexp_member)
  jump Lregexp_simple_result
Lregexp_member:
  cmp D,REGEXP_CHAR
  eq Lregexp_equal
Lregexp_set_contains:
  entry
  check_stack fail=Lregexp_overflow
  mov R,D
Lregexp_set_loop:
  cmp B,0
  eq Lregexp_set_end
  keep(A,B)
  ld(D,B,8)
  cmp D,REGEXP_SET
  lo 1f
  cmp D,REGEXP_NOTSET
  ls 9f
  cmp D,REGEXP_INTERSECT
  lo 8f
  ld(B,B,16)
  imm(D,REGEXP_SET)
  invoke(Lregexp_set_contains)
  cmp A,0
  eq 3f
  ld(A,SP,0)
  ld(B,SP,8)
  ld(D,B,8)
  mask(D,1)
  plus(D,REGEXP_SET)
  ld(B,B,24)
  invoke(Lregexp_set_contains)
  jump 3f
9:
  cmp D,REGEXP_NOTSET
  ne 9f
  cmp A,0
  negv 7f
9:
  ld(B,B,16)
  invoke(Lregexp_set_contains)
  jump 3f
8:
  cmp D,REGEXP_EMOJI
  lo 9f
  cmp D,REGEXP_STRINGS
  hi 9f
  invoke(Lregexp_set_string)
  jump 3f
9:
  cmp A,0
  negv 7f
  cmp D,REGEXP_PROPERTY
  lo 8f
  invoke(Lregexp_property_member)
  jump 3f
8:
  invoke(Lregexp_category)
  jump 3f
1:
  cmp A,0
  negv 7f
  ld(C,B,24)
  ld(B,B,16)
  cmp B,C
  ne 2f
  invoke(Lregexp_equal)
  jump 3f
2:
  cmp A,B
  lo 4f
  cmp A,C
  ls 6f
4:
  ld(D,K,16)
  mask(D,REGEXP_I)
  cmp D,0
  eq 7f
  // Folding is not monotonic. Check the canonical character and all
  // its preimages against the original interval.
  invoke(Lregexp_fold)
  cmp A,B
  lo 4f
  cmp A,C
  ls 6f
4:
  cmp A,128
  hs 5f
  mov E,A
  minus(E,97)
  cmp E,25
  hi 7f
  plus(E,65)
  cmp E,B
  lo 4f
  cmp E,C
  ls 6f
4:
  ld(D,K,16)
  mask(D,REGEXP_U+REGEXP_V)
  cmp D,0
  eq 7f
5:
  cmp C,128
  lo 7f
  // Unicode case peers include every legacy pair. Validate candidates
  // in the active mode, which can keep some peers distinct.
  keep(B,A)
  addr(B,Lregexp_fold_unicode)
  invoke(Lcase_lookup)
Lregexp_fold_range:
  ld(B,SP,0)
  cmp A,B
  lo 4f
  cmp A,C
  hi 4f
  keep(A,B)
  invoke(Lregexp_fold)
  ld(B,SP,24)
  cmp A,B
  take(A,B)
  eq 5f
4:
  keep(A,A)
  addr(B,Lregexp_case_peer)
  invoke(Lcase_lookup)
  take(B,D)
  cmp A,B
  ne Lregexp_fold_range
  plus(SP,16)
  jump 7f
5:
  plus(SP,16)
6:
  imm(A,1)
  jump 3f
7:
  imm(A,0)
3:
  cmp A,0
  take(A,B)
  ne 6f
  ld(B,B,0)
  jump Lregexp_set_loop
Lregexp_set_end:
  mov A,R
  mask(A,1)
  leave
6:
  mov A,R
  mask(A,1)
  xorq(A,1)
  leave

Lregexp_reference_index:
  ld(A,R,48)
  cmp A,0
  ne Lregexp_named_index
  ld(A,R,16)
  ret

// Duplicate names in disjoint alternatives share one groups property.
Lregexp_named_index:
  ld(T,A,24)
  cmp T,0
  eq 2f
  ld(T,A,16)
  shlq(T,4)
  plus(T,K)
  ld(T,T,80)
  cmp T,0
  ne 2f
  ld(A,A,24)
  jump Lregexp_named_index
2:
  ld(A,A,16)
  ret

Lregexp_backref:
  invoke(Lregexp_reference_index)
  ld(B,K,32)
  cmp A,B
  hi 3f
  shlq(A,4)
  plus(A,K)
  ld(E,A,80)
  ld(F,A,88)
  // Fail early if the input is shorter than the capture. Unicode case
  // folding can change the length of a character.
  ld(C,K,16)
  mov D,C
  mask(D,REGEXP_I)
  mask(C,REGEXP_U+REGEXP_V)
  cmp C,0
  eq 7f
  cmp D,0
  ne 8f
7:
  ld(B,K,8)
  minus(B,P)
  ld(C,K,16)
  mask(C,REGEXP_REVERSE)
  cmp C,0
  eq 7f
  mov B,P
  ld(C,K,0)
  minus(B,C)
7:
  mov C,F
  minus(C,E)
  cmp C,B
  hi Lregexp_simple_no
8:
  ld(C,K,16)
  mask(C,REGEXP_REVERSE)
  cmp C,0
  eq 9f
6:
  cmp E,F
  hs Lregexp_simple_yes
  ld(B,K,0)
  cmp P,B
  ls Lregexp_simple_no
  invoke(Lregexp_previous)
  keep(A,P)
  mov B,E
  mov P,F
  invoke(Lregexp_previous)
  mov B,A
  mov F,P
  take(A,P)
  invoke(Lregexp_equal)
  cmp A,0
  eq Lregexp_simple_no
  jump 6b
9:
  // Exact units compare as memory. The length was checked above.
  ld(C,K,16)
  mov D,C
  mask(C,REGEXP_I)
  mask(D,REGEXP_U+REGEXP_V)
  bits(C,D)
  cmp C,0
  ne 1f
  mov C,F
  minus(C,E)
  keep(C,C)
  mov A,P
  mov B,E
  system(memcmp)
  take(C,B)
#ifdef __aarch64__
  cmp w0,0
#else
  test eax,eax
#endif
  ne Lregexp_simple_no
  plus(P,C)
  jump Lregexp_simple_yes
1:
  cmp E,F
  hs Lregexp_simple_yes
  ld(B,K,8)
  cmp P,B
  hs Lregexp_simple_no
  rx_unit(a,P)
  plus(P,2)
  ld(C,K,16)
  mask(C,REGEXP_U+REGEXP_V)
  cmp C,0
  eq 2f
  cmp P,B
  hs 4f
  invoke(Lregexp_surrogate)
4:
  keep(A,P)
  mov P,E
  rx_unit(a,P)
  plus(P,2)
  cmp P,F
  hs 4f
  invoke(Lregexp_surrogate)
4:
  mov B,A
  mov E,P
  take(A,P)
  jump 5f
2:
  rx_unit(b,E)
  plus(E,2)
5:
  invoke(Lregexp_equal)
  cmp A,0
  eq Lregexp_simple_no
  jump 1b
3:
  ld(C,K,16)
  mask(C,REGEXP_REVERSE)
  cmp C,0
  eq 2f
  ld(B,K,0)
  cmp P,B
  ls Lregexp_simple_no
  minus(P,2)
  rx_unit(b,P)
  jump 4f
2:
  ld(B,K,8)
  cmp P,B
  hs Lregexp_simple_no
  rx_unit(b,P)
  plus(P,2)
4:
  cmp A,7
  ls 1f
  plus(A,48)
1:
  cmp A,B
  eq Lregexp_simple_yes
  jump Lregexp_simple_no

// Decode the previous character, respecting the lower bound in B.
Lregexp_previous:
  minus(P,2)
  rx_unit(a,P)
  cmp P,B
  ls 1f
  ld(C,K,16)
  mask(C,REGEXP_U+REGEXP_V)
  cmp C,0
  eq 1f
  mov C,A
  shrq(C,10)
  cmp C,55
  ne 1f
  mov B,P
  minus(B,2)
  rx_unit(c,B)
  shrq(C,10)
  cmp C,54
  ne 1f
  mov P,B
  rx_unit(c,P)
  mask(C,1023)
  plus(C,64)
  shlq(C,10)
  mask(A,1023)
  bits(A,C)
1:
  ret

Lregexp_assertion:
  cmp D,REGEXP_BOUND
  hs 3f
  cmp D,REGEXP_START
  ne 1f
  ld(B,K,0)
  cmp P,B
  eq Lregexp_simple_yes
  mov B,P
  minus(B,2)
  jump 2f
1:
  ld(B,K,8)
  cmp P,B
  eq Lregexp_simple_yes
  mov B,P
2:
  ld(C,K,16)
  mask(C,REGEXP_M)
  cmp C,0
  eq Lregexp_simple_no
  rx_unit(a,B)
Lregexp_assert_line:
  invoke(Lregexp_line)
  jump Lregexp_simple_result
3:
  cmp D,REGEXP_NOTBOUND
  hi Lregexp_buffer
  invoke(Lregexp_boundary)
  jump Lregexp_simple_result

// Both the tree and the compiled matcher use the active word rules.
Lregexp_boundary:
  entry
  mov F,D
  mask(F,1)
  ld(B,K,0)
  cmp P,B
  eq 4f
  mov B,P
  minus(B,2)
  rx_unit(a,B)
  invoke(Lregexp_word)
  xorq(F,A)
4:
  ld(B,K,8)
  cmp P,B
  eq 5f
  rx_unit(a,P)
  invoke(Lregexp_word)
  xorq(F,A)
5:
  mov A,F
  xorq(A,1)
  leave
Lregexp_simple_result:
  cmp A,0
  eq Lregexp_simple_no
Lregexp_simple_yes:
  plus(SP,16)
  imm(A,1)
  leave
Lregexp_simple_no:
  take(P,R)
  imm(A,0)
  leave

Lregexp_buffer:
  ld(B,K,0)
  cmp D,REGEXP_BUFFER_START
  eq 1f
  ld(B,K,8)
1:
  cmp P,B
  eq Lregexp_simple_yes
  cmp D,REGEXP_SOFT_END
  ne Lregexp_simple_no
  // \Z also matches before a final line terminator or CRLF.
  minus(B,P)
  cmp B,4
  hi Lregexp_simple_no
  rx_unit(a,P)
  cmp B,2
  eq Lregexp_assert_line
  cmp A,13
  ne Lregexp_simple_no
  mov B,P
  plus(B,2)
  rx_unit(a,B)
  cmp A,10
  eq Lregexp_simple_yes
  jump Lregexp_simple_no

Lregexp_equal:
  cmp A,B
  eq Lregexp_true
  ld(D,K,16)
  mask(D,REGEXP_I)
  cmp D,0
  eq Lregexp_false
  entry
  invoke(Lregexp_fold)
  mov C,A
  mov A,B
  invoke(Lregexp_fold)
  cmp A,C
  eq Lyes_raw
  imm(A,0)
  leave
Lyes_raw:
  imm(A,1)
  leave
Lregexp_fold:
  cmp A,128
  hs 1f
  mov D,A
  minus(D,65)
  cmp D,25
  hi 9f
  plus(A,32)
9:
  ret
1:
  keep(B,C)
  ld(D,K,16)
  mask(D,REGEXP_U+REGEXP_V)
  addr(B,Lregexp_fold_legacy)
  cmp D,0
  eq 2f
  addr(B,Lregexp_fold_unicode)
2:
  jump Lcase_lookup_saved
Lcase_lookup:
  keep(B,C)
Lcase_lookup_saved:
  ld(H,B,0)
  plus(B,8)
  imm(G,0)
3:
  cmp G,H
  hs 9f
  mov C,G
  plus(C,H)
  shrq(C,1)
  mov D,C
  shlq(D,4)
  plus(D,B)
  ld(T,D,0)
  low32 T
  cmp A,T
  hs 4f
  mov H,C
  jump 3b
4:
  ld(T,D,0)
  shrq(T,32)
  cmp A,T
  ls 5f
  mov G,C
  plus(G,1)
  jump 3b
5:
  minus(T,A)
  ld(D,D,8)
  mask(T,D)
  mask(T,1)
  cmp T,0
  ne 9f
  shrq(D,32)
  plus(A,D)
  low32 A
9:
  take(B,C)
  ret

Lregexp_category:
  entry
  keep(D,D)
  mask(D,-2)
  cmp D,REGEXP_WORD
  ne 1f
  invoke(Lregexp_word)
  jump 3f
1:
  cmp D,REGEXP_SPACE
  ne 2f
  invoke(Lregexp_whitespace)
  jump 3f
2:
  minus(A,48)
  cmp A,9
  hi 4f
  imm(A,1)
  jump 3f
4:
  imm(A,0)
  jump 3f
3:
  take(D,E)
  mask(D,1)
  xorq(A,D)
  leave

Lregexp_whitespace:
  cmp A,32
  eq Lregexp_true
  mov B,A
  minus(B,9)
  cmp B,4
  ls Lregexp_true
  cmp A,160
  eq Lregexp_true
  imm(B,0x1680)
  cmp A,B
  eq Lregexp_true
  mov B,A
  minus(B,8192)
  cmp B,10
  ls Lregexp_true
  imm(B,0x202f)
  cmp A,B
  eq Lregexp_true
  imm(B,0x205f)
  cmp A,B
  eq Lregexp_true
  cmp A,0x3000
  eq Lregexp_true
  imm(B,0xfeff)
  cmp A,B
  eq Lregexp_true
Lregexp_line:
  cmp A,10
  eq Lregexp_true
  cmp A,13
  eq Lregexp_true
  imm(B,0x2028)
  minus(A,B)
  cmp A,1
  ls Lregexp_true
  jump Lregexp_false
Lregexp_word:
  ld(B,K,16)
  mov C,B
  mask(C,REGEXP_I)
  cmp C,0
  eq 1f
  mask(B,REGEXP_U+REGEXP_V)
  cmp B,0
  eq 1f
  imm(B,0x212a)
  cmp A,B
  eq Lregexp_true
  cmp A,383
  eq Lregexp_true
1:
  cmp A,95
  eq Lregexp_true
  mov B,A
  minus(B,48)
  cmp B,9
  ls Lregexp_true
  bits(A,32)
  minus(A,97)
  cmp A,25
  ls Lregexp_true
Lregexp_false:
  imm(A,0)
  ret
Lregexp_true:
  imm(A,1)
  ret
