#include "intl_segmenter_data.inc"

  js_text Lsegmenter_name,"segment"
  js_text Lsegmenter_index,"index"
  js_text Lsegmenter_input,"input"
  js_text Lsegmenter_word,"isWordLike"
  js_text Lsegmenter_tag,"Segmenter String Iterator"
  js_text Lsegmenter_containing,"containing"
.p2align 2

// Keep the immutable UTF-16 input separate from each iterator's cursor.
Lintl_segment:
  imm(C,Template)
  invoke(Lunary)
  keep(A,R)
  ld(B,R,464)
  cmp B,0
  ne 1f
  invoke(Lnew_object)
  st(A,R,464)
  proto_method Lsegmenter_containing,IntlSegmenter+38
  literal Tag+IteratorSymbol
  mov B,A
  literal Tag+IntlSegmenter+39
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
  st(E,D,24)
  invoke(Lnew_object)
  st(A,R,472)
  invoke(Literator_proto)
  st(A,C,PROTO)
  proto_method Literation_next_key,IntlSegmenter+40
  addr(A,Lsegmenter_tag)
  invoke(Ltemporal_tag)
1:
  imm(B,96)
  invoke(Lallocate_object)
  imm(D,0)
  st(D,C,80)
  st(D,C,88)
  take(A,R)
  st(A,C,32)
  ld(B,R,464)
  st(B,C,PROTO)
  ld(B,R,472)
  st(B,C,64)
  ld(B,R,INTL_granularity)
  untag B
  byte(d,B,0)
  imm(B,SEGMENT_GRAPHEME)
  cmp D,103
  eq 2f
  imm(B,SEGMENT_WORD)
  cmp D,119
  eq 2f
  imm(B,SEGMENT_SENTENCE)
2:
  st(B,C,56)
  imm(B,IntlSegmenter+38)
  st(B,C,8)
  mov R,C
  invoke(Lstring_units)
  invoke(Lpool_bytes)
  st(A,R,40)
  st(A,R,72)
  shlq(B,1)
  plus(B,A)
  st(B,R,48)
  tag_object A,R
  leave

Lsegmenter_method:
  cmp R,40
  eq Lsegmenter_next
  cmp B,IntlSegmenter+38
  ne Lthrow_intl_object
  cmp R,38
  eq Lsegmenter_find
  mov R,A
  imm(B,48)
  invoke(Lallocate_object)
  ld(B,R,64)
  st(B,C,PROTO)
  imm(B,IntlSegmenter+40)
  st(B,C,8)
  st(R,C,32)
  ld(B,R,40)
  st(B,C,40)
  leave

Lsegmenter_next:
  cmp B,IntlSegmenter+40
  ne Lthrow_intl_object
  mov R,A
  ld(G,R,40)
  ld(A,R,32)
  ld(B,A,48)
  cmp G,B
  hs 1f
  keep(R,G)
  mov R,A
  mov A,G
  invoke(Lsegmenter_boundary)
  take(C,G)
  st(A,C,40)
  invoke(Lsegmenter_record)
  tagged B,2
  jump 2f
1:
  imm(A,Tag)
  mov B,A
  plus(B,3)
2:
  keep(A,B)
  invoke(Lnew_object)
  take(A,R)
  addr(B,Ldata_key)
  invoke(Ladd_property)
  mov A,R
  addr(B,Literation_done_key)
  invoke(Ladd_property)
  tag_object A,C
  leave

Lsegmenter_find:
  mov R,A
  imm(A,0)
  cmp F,0
  eq 1f
  ld(A,D,-16)
  invoke(Lto_number)
  mov C,A
  shlq(C,1)
  imm(B,0xffe0000000000000)
  cmp C,B
  ls 1f
  imm(A,0)
1:
  invoke(Ldate_integer)
  ld(G,R,40)
  ld(B,R,48)
  minus(B,G)
  shrq(B,1)
  cmp A,B
  hs Lreturn_undefined
  mov H,G
  plus(H,A)
  plus(H,A)
  ld(C,R,88)
  jnz(C,1f)
  // Record the segment start of every 256th unit up to the furthest start
  // found, so that a backward step can begin close to its target.
  mov C,B
  plus(C,255)
  shrq(C,8)
  shlq(C,3)
  invoke(Lallocate_cell)
  st(C,R,88)
1:
  ld(A,R,72)
  cmp H,A
  hs 2f
  mov A,H
  minus(A,G)
  shrq(A,9)
  shlq(A,3)
  ld(A,C,A)
2:
  mov G,A
  keep(G,H)
  invoke(Lsegmenter_boundary)
  take(G,H)
  ld(C,R,40)
  mov D,G
  minus(D,C)
  plus(D,511)
  shrq(D,9)
3:
  mov E,D
  shlq(E,9)
  plus(E,C)
  cmp E,A
  hs 4f
  ld(E,R,88)
  mov F,D
  shlq(F,3)
  st(G,E,F)
  plus(D,1)
  jump 3b
4:
  cmp H,A
  hs 2b
  ld(C,R,72)
  cmp G,C
  ls 5f
  st(G,R,72)
5:
  invoke(Lsegmenter_record)
  leave

// G=start, A=end, B=word status.
Lsegmenter_record:
  entry
  keep(G,B)
  mov B,A
  minus(B,G)
  shrq(B,1)
  mov A,G
  invoke(Lstring_text)
  keep(A,R)
  invoke(Lnew_object)
  take(A,R)
  addr(B,Lsegmenter_name)
  invoke(Ladd_property)
  take(A,H)
  ld(B,R,40)
  minus(A,B)
  shrq(A,1)
  invoke(Ldate_number)
  addr(B,Lsegmenter_index)
  invoke(Ladd_property)
  ld(A,R,32)
  addr(B,Lsegmenter_input)
  invoke(Ladd_property)
  ld(B,R,56)
  cmp B,SEGMENT_WORD
  ne 1f
  tagged A,2
  plus(A,H)
  addr(B,Lsegmenter_word)
  invoke(Ladd_property)
1:
  tag_object A,C
  leave

// In: A = segment start, R = segments object
// Out: A = end in UTF-16, B = isWordLike
// Clobbers: C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lsegmenter_boundary:
  entry
  keep(P,K)
  keep(J,R)
  ld(F,R,48)
  ld(K,R,56)
  addr(R,Lsegmenter_ascii)
  addr(J,Lsegmenter_transitions-64)
  mov P,A
  mov G,A
  imm(H,0)
Lsegmenter_scan:
  cmp P,F
  hs Lsegmenter_stop
  read16(a,P)
  plus(P,2)
  cmp A,128
  hs Lsegmenter_unicode
  byte(a,R,A)
Lsegmenter_step:
  // Each state has 64 input classes. Zero ends the segment.
  mask(K,63)
  shlq(K,6)
  plus(K,A)
  byte(k,J,K)
  jz(K,Lsegmenter_stop)
  // Bit 6 requests more input before accepting the text through P.
  mov B,K
  mask(B,64)
  jnz(B,Lsegmenter_scan)
  mov G,P
  mov H,K
  jump Lsegmenter_scan
Lsegmenter_stop:
  mov A,G
  mov B,H
  shrq(B,7)
  take(J,R)
  take(P,K)
  leave

// In: A = first UTF-16 unit, P = following unit, F = end
// Out: A = class and script flags, P = after the code point
// Clobbers: B, C, T
// Preserves: D, E, F, G, H, J, K, R, S
Lsegmenter_class:
  mov C,A
  shrq(C,10)
  cmp C,54
  ne 1f
  cmp P,F
  hs 1f
  read16(c,P)
  imm(B,0xdc00)
  minus(C,B)
  cmp C,1023
  hi 1f
  mask(A,1023)
  shlq(A,10)
  plus(A,C)
  plus(A,65536)
  plus(P,2)
1:
  // A page covers 16 groups of eight blocks of eight code points.
  mov B,A
  shrq(B,10)
  addr(T,Lsegmenter_pages)
  byte(b,T,B)
  shlq(B,5)
  mov C,A
  shrq(C,5)
  mask(C,30)
  plus(B,C)
  addr(T,Lsegmenter_offsets)
  ld16(b,T,B)
  shlq(B,1)
  mov C,A
  shrq(C,2)
  mask(C,14)
  plus(B,C)
  addr(T,Lsegmenter_indices)
  ld16(b,T,B)
  mask(A,7)
  plus(A,B)
  addr(T,Lsegmenter_classes)
  byte(a,T,A)
  ret

Lsegmenter_unicode:
  invoke(Lsegmenter_class)
  mov B,A
  mask(A,63)
  mask(B,64)
  jz(B,Lsegmenter_step)
  ld(B,SP,8)
  ld(C,B,56)
  cmp C,SEGMENT_WORD
  ne Lsegmenter_step
  cmp A,SEGMENT_ITERATION
  eq Lsegmenter_iteration
  ld(C,B,80)
  jnz(C,Lsegmenter_dictionary)
  // Without a dictionary, the default rules of Unicode divide these scripts
  // between all characters.
  intl_table(C,TABLE_WORDS_CJ)
  jz(C,Lsegmenter_step)
  jump Lwords_prepare
Lsegmenter_dictionary:
  ld(D,B,40)
  mov E,P
  minus(E,D)
  shrq(E,1)
  plus(C,E)
  byte(d,C,-1)
  cmp D,128
  hs Lsegmenter_thai
  cmp A,SEGMENT_KATAKANA
  ne 1f
  imm(A,SEGMENT_KATAKANA_WORD)
1:
  shlq(D,1)
  minus(D,2)
  plus(P,D)
  jump Lsegmenter_step

Lsegmenter_iteration:
  // A separate 々 is word-like only next to Han or kana.
  ld(E,B,40)
  mov D,P
  cmp P,F
  hs 1f
  read16(a,P)
  plus(P,2)
  invoke(Lsegmenter_class)
  mov P,D
  cmp A,128
  hs 4f
1:
  minus(P,2)
  cmp P,E
  eq 3f
  ld16(a,P,-2)
  mov C,A
  shrq(C,10)
  cmp C,55
  ne 2f
  minus(P,2)
  cmp P,E
  eq 3f
  ld16(a,P,-2)
  mov C,A
  shrq(C,10)
  cmp C,54
  ne 3f
2:
  invoke(Lsegmenter_class)
  cmp A,128
  hs 4f
3:
  imm(A,SEGMENT_ITERATION)
  jump 5f
4:
  imm(A,SEGMENT_IDEOGRAPH)
5:
  mov P,D
  jump Lsegmenter_step

Lsegmenter_thai:
  // Thai runs shorter than five units stay together. Check only at run start.
  minus(D,128)
  cmp E,1
  eq 1f
  byte(b,C,-2)
  cmp B,128
  hs Lsegmenter_thai_word
1:
  mov E,P
  imm(T,0)
2:
  cmp E,F
  hs 3f
  byte(b,C,T)
  cmp B,128
  lo 3f
  plus(E,2)
  plus(T,1)
  cmp T,4
  lo 2b
  jump Lsegmenter_thai_word
3:
  mov P,E
  jump Lsegmenter_step
Lsegmenter_thai_word:
  cmp D,1
  ls Lsegmenter_unknown
  minus(D,1)
  plus(C,D)
  shlq(D,1)
  plus(P,D)
  cmp D,2
  hi 1f
  cmp P,F
  hs Lsegmenter_step
  byte(d,C,0)
  cmp D,129
  eq Lsegmenter_step
  jump Lsegmenter_unknown
1:
  // Attach repetition and abbreviation marks unless they start a word.
  cmp P,F
  hs Lsegmenter_step
  byte(d,C,0)
  cmp D,128
  ne Lsegmenter_step
  read16(d,P)
  cmp D,0xe2f
  ne 1f
  plus(P,2)
  cmp P,F
  hs Lsegmenter_step
  read16(d,P)
1:
  cmp D,0xe46
  ne Lsegmenter_step
  plus(P,2)
  jump Lsegmenter_step
Lsegmenter_unknown:
  // Attach unrecognized Thai to a short prefix up to the next known word.
  // Only Thai lengths are valid at every unit.
  cmp P,F
  hs Lsegmenter_step
  byte(d,C,0)
  cmp D,128
  lo Lsegmenter_step
  cmp D,129
  ls 1f
  // A leading vowel belongs to the next consonant, even in unknown text.
  ld16(d,P,-2)
  cmp D,0xe31
  eq 1f
  minus(D,0xe40)
  cmp D,4
  hi Lsegmenter_step
1:
  plus(C,1)
  plus(P,2)
  jump Lsegmenter_unknown

#include "intl_words.inc"
