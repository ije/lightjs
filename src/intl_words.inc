// Score CJ paths forward, then walk back to store the winning lengths
// and resolve Thai lookahead. Keep only 32 scores on the stack.
// In: B = segments object, F = UTF-16 end
// Out: C = lengths per unit, bit 7 marks Thai, 128/129 are unknown/prefix
// Clobbers: D, E, T
// Preserves: A, B, F, G, H, P, K, J, R, S
Lwords_prepare:
  keep(P,K)
  keep(J,A)
  keep(G,H)
  keep(R,B)
  ld(A,B,40)
  mov C,F
  minus(C,A)
  shrq(C,1)
  invoke(Lallocate_cell)
  st(C,B,80)
  mov R,C
  mov J,C
  mov P,A
  minus(SP,272)
  imm(K,0)
  imm(D,256)
1:
  minus(D,8)
  st(K,SP,D)
  jnz(D,1b)
  jump Lwords_forward

// K packs the score above the length byte. H is the match size in bytes.
.macro words_score
  mov D,P
  plus(D,H)
  mask(D,62)
  shlq(D,2)
  ld(A,SP,D)
.endm

// In: D = current UTF-16 unit, F = end
// Out: A = kana folded for lookup, D = next unit in the original text
// Clobbers: C
// Preserves: B, E, F, G, H, T, P, K, J, R, S
Lwords_read:
  read16(a,D)
  plus(D,2)
  imm(C,0xff66)
  cmp A,C
  lo 1f
  minus(A,C)
  cmp A,55
  ls 3f
  plus(A,C)
  ret
3:
  intl_table(C,TABLE_WORDS_KANA)
  byte(a,C,A)
  plus(A,0x3000)
1:
  cmp A,0x3000
  lo 5f
  imm(C,0x3100)
  cmp A,C
  hs 5f
  cmp D,F
  hs 5f
  // Only the half-width marks belong to the dictionary run.
  read16(c,D)
  minus(C,0xf000)
  minus(C,0xf9e)
  cmp C,1
  hi 5f
  keep(B,A)
  shlq(C,8)
  plus(C,A)
  minus(C,0x3000)
  intl_table(B,TABLE_WORDS_VOICED)
  byte(c,B,C)
  take(B,A)
  jz(C,5f)
  mov A,C
  plus(A,0x3000)
  plus(D,2)
5:
  ret

// For equal scores, the longer final word wins.
.macro words_offer
  words_score
  plus(B,K)
  cmp B,A
  ls 991f
  st(B,SP,D)
991:
.endm

Lwords_advance:
  plus(P,2)
  mov D,P
  mask(D,62)
  shlq(D,2)
  ld(A,SP,D)
  imm(B,0)
  st(B,SP,D)
  plus(K,1)
  cmp K,A
  hs 1f
  mov K,A
1:
  put(k,J,0)
  plus(J,1)
  mask(K,-256)
  cmp P,F
  hs Lwords_back
Lwords_forward:
  mov D,P
  invoke(Lwords_read)
  // Place kana after Han in the first-character index.
  minus(A,0x3000)
  cmp A,0x7000
  hs Lwords_advance
  cmp A,0x100
  hs 1f
  plus(A,0x7000)
1:
  imm(C,0x1e00)
  cmp A,C
  lo Lwords_advance
  minus(A,C)
  mov T,A
  st(D,SP,256)
  // A composed kana still occupies two units when it stands alone.
  mov H,D
  minus(H,P)
  cmp H,4
  ne 1f
  imm(B,2)
  words_offer
  ld(D,SP,256)
1:
  cmp D,F
  hs Lwords_advance
  imm(C,0x52a1)
  cmp T,C
  hs Lwords_katakana
Lwords_pair:
  ld(D,SP,256)
  invoke(Lwords_read)
  st(D,SP,256)
  mov B,A
  minus(B,0x3000)
  cmp B,0x100
  hs 1f
  plus(B,0x7000)
1:
  imm(C,0x1e00)
  minus(B,C)
  imm(C,0x5300)
  cmp B,C
  hs Lwords_advance

  // T holds the low 17 bits of the pair. Hash the pair into 4096 buckets.
#ifdef __aarch64__
  madd T,T,C,B
  imm(C,0x9e37)
  mul A,T,C
#else
  imul T,C
  plus(T,B)
  imul A,T,0x9e37
#endif
  mask(T,0x1ffff)
  shrq(A,17)
  mask(A,4095)
  shlq(A,1)
  intl_table(D,TABLE_WORDS_CJ)
  plus(D,A)
  // Each 16-bit offset is relative to 48 * bucket - 0x2000.
  ld16(e,D,0)
  ld16(g,D,2)
  mov C,A
  shlq(A,1)
  plus(A,C)
  shlq(A,3)
  intl_table(D,TABLE_WORDS_CJ_DATA)
  plus(D,A)
  plus(G,48)
  plus(E,D)
  plus(G,D)
Lwords_cj_next:
  cmp E,G
  hs Lwords_advance
  ld32(a,E,0)
  plus(E,3)
  mask(A,0xffffff)
  mov B,A
  mask(B,127)
  shrq(A,7)
  cmp A,T
  hi Lwords_advance
  eq Lwords_cj_hit
  cmp B,96
  lo Lwords_cj_next
  mask(B,15)
  plus(E,B)
  jump Lwords_cj_next
Lwords_cj_hit:
  ld(D,SP,256)
  cmp B,96
  hs Lwords_cj_long
  shlq(B,8)
  jump Lwords_cj_match
Lwords_cj_long:
  mov H,E
  mov A,B
  mask(A,15)
  plus(E,A)
  cmp B,112
  hs 2f
  // A UTF-16 suffix leaves an odd byte count for a one-byte weight.
  mask(A,1)
  jz(A,2f)
  byte(b,H,0)
  plus(H,1)
  shlq(B,8)
  jump 1f
2:
  ld16(a,H,0)
  plus(H,2)
  shlq(A,8)
  mask(B,16)
  plus(B,A)
1:
  cmp H,E
  eq 4f
  cmp D,F
  hs Lwords_cj_next
  invoke(Lwords_read)
  mov C,B
  mask(C,16)
  jz(C,2f)
  byte(c,H,0)
  plus(C,0x3000)
  plus(H,1)
  jump 3f
2:
  read16(c,H)
  plus(H,2)
3:
  cmp A,C
  ne Lwords_cj_next
  jump 1b
4:
  mask(B,-256)
Lwords_cj_match:
  minus(D,P)
  mov H,D
  shrq(D,1)
  plus(B,D)
  words_offer
  jump Lwords_cj_next

// A run of two to eight katakana can compete with dictionary paths.
// Longer runs cost more than their individual characters.
Lwords_katakana:
  cmp J,R
  eq 1f
  mov D,P
  minus(D,2)
  invoke(Lwords_read)
  imm(C,0xff9e)
  mov B,A
  minus(B,C)
  cmp B,1
  ls Lwords_pair
  imm(C,0x30a1)
  minus(A,C)
  cmp A,93
  hi 1f
  cmp A,90
  ne Lwords_pair
1:
  mov D,P
  imm(E,0)
  imm(H,0)
2:
  mov G,D
  cmp D,F
  hs 3f
  invoke(Lwords_read)
  imm(C,0x30a1)
  minus(A,C)
  cmp A,93
  hi 3f
  cmp A,90
  eq 3f
  plus(H,2)
  cmp H,16
  hi Lwords_pair
  intl_table(C,TABLE_WORDS_KANA_COST)
  byte(a,C,A)
  plus(E,A)
  jump 2b
3:
  cmp H,4
  lo Lwords_pair
  addr(C,Lwords_run_cost)
  ld16(b,C,H)
  cmp E,B
  lo Lwords_pair
  minus(E,B)
  mov B,E
  shlq(B,8)
  minus(G,P)
  mov H,G
  shrq(G,1)
  plus(B,G)
  words_offer
  jump Lwords_pair

Lwords_run_cost:
  .short 0,984,408,240,204,252,300,372,480
.p2align 2

// B = matched length in UTF-16 units.
.macro words_thai_match
  mov H,B
  shlq(H,1)
  // Prefer a complete run or three consecutive words. If every path
  // stops at two, keep the shortest viable prefix.
  words_score
  mov D,A
  mask(D,128)
  jz(D,991f)
  cmp A,512
  hs 991f
  mask(A,-256)
  plus(A,256)
  cmp A,512
  ne 992f
  cmp K,A
  hs 993f
  jump 992f
991:
  imm(A,768)
992:
  plus(A,B)
  cmp A,K
  ls 993f
  mov K,A
993:
.endm

Lwords_save:
  minus(J,1)
  put(k,J,0)
  cmp J,R
  eq Lwords_done
Lwords_back:
  mov D,P
  mask(D,62)
  shlq(D,2)
  st(K,SP,D)
  minus(P,2)
  byte(k,J,-1)
  cmp K,1
  eq 1f
  mov D,K
  minus(D,1)
  minus(J,D)
  shlq(D,1)
  minus(P,D)
  jump Lwords_save
1:
  read16(a,P)
  cmp A,0xe01
  lo Lwords_save
  cmp A,0xe4e
  hi Lwords_save
  cmp A,0xe3a
  ls 1f
  cmp A,0xe40
  lo Lwords_save
1:
  imm(K,0)
  cmp A,0xe44
  hi Lwords_thai_save
  mov B,F
  minus(B,P)
  cmp B,4
  lo Lwords_thai_save
  ld16(b,P,2)
  minus(B,0xe00)
  cmp B,0x4e
  hi Lwords_thai_save
  // Index the first two letters in a table with 80 columns.
  minus(A,0xe00)
  mov T,A
  shlq(T,2)
  plus(A,T)
  shlq(A,4)
  plus(A,B)
  shlq(A,1)
  intl_table(D,TABLE_WORDS_THAI)
  plus(D,A)
  ld16(e,D,0)
  ld16(g,D,2)
  mask(G,0x7fff)
  cmp E,0x8000
  lo 1f
  mask(E,0x7fff)
  imm(B,2)
  words_thai_match
1:
  cmp E,G
  hs Lwords_thai_save
  mov C,P
  plus(C,4)
  cmp C,F
  hs Lwords_thai_save
  byte(a,J,1)
  cmp A,128
  lo Lwords_thai_save
  jnz(K,1f)
  imm(K,1)
1:
  read16(t,C)
  minus(T,0xe00)
  intl_table(D,TABLE_WORDS_THIRD)
  plus(D,E)
Lwords_third_next:
  byte(b,D,2)
  mov A,B
  mask(A,127)
  cmp A,T
  eq 1f
  plus(D,3)
  plus(E,3)
  cmp E,G
  lo Lwords_third_next
  jump Lwords_thai_save
1:
  // Offsets are relative to each three-byte record minus 256.
  intl_table(C,TABLE_WORDS_TAILS)
  plus(C,E)
  ld16(e,D,0)
  ld16(g,D,3)
  plus(G,3)
  plus(E,C)
  plus(G,C)
  cmp B,128
  lo Lwords_thai_next
  imm(B,3)
  words_thai_match
Lwords_thai_next:
  cmp E,G
  hs Lwords_thai_save
  mov C,P
  plus(C,6)
1:
  byte(t,E,0)
  plus(E,1)
  cmp C,F
  hs 2f
  read16(a,C)
  plus(C,2)
  minus(A,0xe00)
  mov D,T
  mask(D,127)
  cmp A,D
  ne 2f
  cmp T,128
  lo 1b
  mov B,C
  minus(B,P)
  shrq(B,1)
  words_thai_match
  jump Lwords_thai_next
2:
  cmp T,128
  hs Lwords_thai_next
  byte(t,E,0)
  plus(E,1)
  jump 2b

Lwords_thai_save:
  bits(K,128)
  jump Lwords_save

Lwords_done:
  plus(SP,272)
  mov C,R
  take(R,B)
  take(G,H)
  take(J,A)
  take(P,K)
  jump Lsegmenter_dictionary
