// Compare with one walk over both strings. Primary weights compare letters.
// The first difference in accents and the first in case break a tie.

// A cursor in one string.
#define CURSOR_PTR 0
#define CURSOR_CHAR 8  // next character, zero at the end
#define CURSOR_AFTER 16  // text after it
#define CURSOR_INFO 24  // its table entry
#define CURSOR_WEIGHT 32  // weight of the second letter in a pair such as æ
#define CURSOR_MARK 40  // rank of a mark that is part of a letter
#define CURSOR_USED 48  // mark that a rule has used
#define CURSOR_DIGITS 56  // digits left in a number
#define CURSOR_CASE 64
#define CURSOR_KANA 72  // last kana as normal hiragana
#define CURSOR_KANA_END 80  // text after it
#define CURSOR_SIZE 88
#define COLLATE_ACCENT 176  // first difference in accents and in case
#define COLLATE_CASE 184
#define COLLATE_PLAIN 192  // each ASCII character has its own weight
#define COLLATE_NORMAL 200  // both strings are in NFD
#define COLLATE_TEMP 208
#define COLLATE_SIZE 224
#define NATIVE_PINYIN 1  // flags of the ranges
#define NATIVE_KANA 2  // of Japanese: small kana first, and ideographs after kana
#define NATIVE_STROKE 4
#define NATIVE_KANA_WEIGHT 0x4000  // of the first kana, after Latin
#define NATIVE_KANJI_WEIGHT 0x4200
#define KANJI_WORDS 656  // of 32 characters
#define MARK_VOICED 0xe0  // ranks of marks outside the table
#define MARK_THAI 0xe1
#define MARK_BEFORE_NONE -1
#define COLLATION_OTHER 0x10000  // no table entry
#define COLLATION_PAIR 0x3fff  // weight of a rule that adds an e

// In: A and B values, R collator, an open entry frame.
// Out: leaves the frame with A = -1, 0 or 1.
Lintl_compare:
  // Two flat strings need no conversion.
  mov C,A
  shrq(C,47)
  mov D,B
  shrq(D,47)
  cmp C,D
  ne 1f
  imm(D,StrTag)
  shrq(D,47)
  cmp C,D
  eq 2f
1:
  keep(B,R)
  imm(C,Template)
  invoke(Lunary)
  invoke(Lflatten)
  take(B,R)
  keep(A,R)
  mov A,B
  imm(C,Template)
  invoke(Lunary)
  invoke(Lflatten)
  take(B,C)
  mov C,A
  mov A,B
  mov B,C
2:
  // The stack keeps the strings alive.
  keep(A,R)
  keep(B,K)
  keep(P,P)
  minus(SP,COLLATE_SIZE)
  check_stack
  mov K,SP
  mov E,A
  untag E
  mov F,B
  untag F
  imm(A,0)
  st(A,K,COLLATE_ACCENT)
  st(A,K,COLLATE_CASE)
  st(A,K,COLLATE_PLAIN)
  st(A,K,COLLATE_NORMAL)
  ld(D,R,INTL_sortMode)
  ld(A,R,INTL_numeric)
  mask(A,1)
  bits(D,A)
  ld(A,R,INTL_ignorePunctuation)
  mask(A,1)
  bits(D,A)
  cmp D,0
  ne 1f
  imm(A,1)
  st(A,K,COLLATE_PLAIN)
1:
  // Skip the equal start in words, then in bytes.
  mov H,E
1:
  mov A,E
  mask(A,4095)
  cmp A,4088
  hi 2f
  mov A,F
  mask(A,4095)
  cmp A,4088
  hi 2f
  ld(C,E,0)
  ld(D,F,0)
  cmp C,D
  ne 2f
  imm(D,0x0101010101010101)
  minus(C,D)
  imm(D,0x8080808080808080)
  mask(C,D)
  cmp C,0
  ne 2f
  plus(E,8)
  plus(F,8)
  jump 1b
2:
  byte(c,E,0)
  byte(d,F,0)
  cmp C,D
  ne 3f
  cmp C,0
  eq Lcollate_end
  plus(E,1)
  plus(F,1)
  mov A,E
  mask(A,7)
  cmp A,0
  ne 2b
  jump 1b
3:
  // Go back to an ASCII character that starts a letter, pair or number.
  cmp E,H
  eq 4f
  minus(E,1)
  minus(F,1)
  byte(c,E,0)
  cmp C,128
  hs 3b
  ld(A,K,COLLATE_PLAIN)
  cmp A,0
  ne 4f
  mov A,C
  minus(A,48)
  cmp A,9
  ls 3b
  bits(C,32)
  minus(C,97)
  cmp C,25
  ls 3b
4:
  st(E,K,CURSOR_PTR)
  st(F,K,CURSOR_SIZE+CURSOR_PTR)
  ld(A,K,COLLATE_PLAIN)
  cmp A,0
  eq Lcollate_normalize

Lcollate_ascii:
  ld(E,K,CURSOR_PTR)
  ld(F,K,CURSOR_SIZE+CURSOR_PTR)
  addr(B,Lintl_collation_ascii)
1:
  byte(c,E,0)
  byte(d,F,0)
  mov G,C
  bits(G,D)
  cmp G,128
  hs 5f
  plus(E,1)
  plus(F,1)
  cmp C,D
  ne 2f
  cmp C,0
  ne 1b
  jump Lcollate_end
2:
  mov G,C
  shlq(G,1)
  plus(G,B)
  ld16(g,G,0)
  mov H,D
  shlq(H,1)
  plus(H,B)
  ld16(h,H,0)
  cmp G,0
  eq 4f
  cmp H,0
  eq 4f
  mov C,G
  mov D,H
  mask(C,0x3fff)
  mask(D,0x3fff)
  cmp C,D
  ne Lcollate_order
  ld(A,K,COLLATE_CASE)
  cmp A,0
  ne 1b
  minus(G,H)
  st(G,K,COLLATE_CASE)
  jump 1b
4:
  // One side ends here or has a control character.
  minus(E,1)
  minus(F,1)
  st(E,K,CURSOR_PTR)
  st(F,K,CURSOR_SIZE+CURSOR_PTR)
  ld(A,K,COLLATE_NORMAL)
  cmp A,0
  ne Lcollate_marks
  jump Lcollate_normalize
5:
  st(E,K,CURSOR_PTR)
  st(F,K,CURSOR_SIZE+CURSOR_PTR)
  ld(A,K,COLLATE_NORMAL)
  cmp A,0
  ne Lcollate_marks
  // A mark can change the character before it. Compare that one again.
  ld(A,SP,COLLATE_SIZE+32)
  untag A
  cmp A,E
  eq Lcollate_normalize
  minus(E,1)
  minus(F,1)
  st(E,K,CURSOR_PTR)
  st(F,K,CURSOR_SIZE+CURSOR_PTR)
Lcollate_normalize:
  mov E,K
  plus(E,CURSOR_KANA_END)
  imm(A,0)
  mov B,K
  mov C,K
  plus(C,CURSOR_SIZE)
1:
  plus(B,8)
  plus(C,8)
  st(A,B,0)
  st(A,C,0)
  cmp B,E
  lo 1b
  imm(A,1)
  st(A,K,COLLATE_NORMAL)
  ld(A,K,CURSOR_PTR)
  imm(B,0)
  invoke(Lnormalize_string)
  st(A,SP,COLLATE_SIZE+32)
  untag A
  st(A,K,CURSOR_PTR)
  ld(A,K,CURSOR_SIZE+CURSOR_PTR)
  imm(B,0)
  invoke(Lnormalize_string)
  st(A,SP,COLLATE_SIZE+16)
  untag A
  st(A,K,CURSOR_SIZE+CURSOR_PTR)

Lcollate_marks:
  mov P,K
  invoke(Lcollate_mark)
  st(A,K,COLLATE_TEMP)
  mov P,K
  plus(P,CURSOR_SIZE)
  invoke(Lcollate_mark)
  ld(B,K,COLLATE_TEMP)
  mov C,A
  bits(C,B)
  cmp C,0
  eq 1f
  minus(B,A)
  ld(C,K,COLLATE_ACCENT)
  cmp C,0
  ne Lcollate_marks
  st(B,K,COLLATE_ACCENT)
  jump Lcollate_marks
1:
  mov P,K
  invoke(Lcollate_letter)
  st(A,K,COLLATE_TEMP)
  mov P,K
  plus(P,CURSOR_SIZE)
  invoke(Lcollate_letter)
  mov D,A
  ld(C,K,COLLATE_TEMP)
  cmp C,D
  ne Lcollate_order
  cmp C,0
  eq Lcollate_end
  ld(A,K,COLLATE_CASE)
  cmp A,0
  ne 2f
  ld(A,K,CURSOR_CASE)
  ld(B,K,CURSOR_SIZE+CURSOR_CASE)
  minus(A,B)
  st(A,K,COLLATE_CASE)
2:
  ld(A,K,COLLATE_PLAIN)
  cmp A,0
  eq Lcollate_marks
  ld(A,K,CURSOR_WEIGHT)
  ld(B,K,CURSOR_MARK)
  bits(A,B)
  ld(B,K,CURSOR_SIZE+CURSOR_WEIGHT)
  bits(A,B)
  ld(B,K,CURSOR_SIZE+CURSOR_MARK)
  bits(A,B)
  cmp A,0
  eq Lcollate_ascii
  jump Lcollate_marks

Lcollate_order:
  imm(A,1)
  cmp C,D
  hi Lcollate_result
  imm(A,-1)
  jump Lcollate_result
Lcollate_end:
  ld(B,R,INTL_sensitivity)
  untag B
  byte(b,B,0)
  // base, case, accent or variant
  imm(A,0)
  cmp B,98
  eq Lcollate_result
  cmp B,99
  eq 1f
  ld(A,K,COLLATE_ACCENT)
  cmp A,0
  ne 2f
  cmp B,97
  eq Lcollate_result
1:
  ld(A,K,COLLATE_CASE)
  ld(B,R,INTL_caseFirst)
  untag B
  byte(b,B,0)
  cmp B,117
  ne 2f
  imm(B,0)
  minus(B,A)
  mov A,B
2:
  cmp A,0
  eq Lcollate_result
  negv 1f
  imm(A,1)
  jump Lcollate_result
1:
  imm(A,-1)
Lcollate_result:
  plus(SP,COLLATE_SIZE)
  take(P,B)
  take(B,K)
  plus(SP,16)
  invoke(Ldate_number)
  leave

// Decode one character.
// In: A text. Out: C character (1 for an embedded NUL), A text after it.
// Clobbers: B, D.
Lcollate_decode:
  byte(c,A,0)
  plus(A,1)
  cmp C,128
  lo 3f
  imm(D,1)
  cmp C,224
  lo 1f
  imm(D,2)
  cmp C,240
  lo 1f
  imm(D,3)
1:
  // The first byte has 5, 4 or 3 bits of the character.
  mask(C,31)
  cmp D,1
  eq 2f
  mask(C,15)
2:
  shlq(C,6)
  byte(b,A,0)
  mask(B,63)
  bits(C,B)
  plus(A,1)
  minus(D,1)
  cmp D,0
  ne 2b
  cmp C,0
  ne 3f
  imm(C,1)
3:
  ret

// Read the next mark and skip ignored characters.
// In: P cursor, R collator.
// Out: A rank of a mark. Zero before a letter or the end, with CHAR, AFTER
// and INFO filled in.
// Clobbers: B-H, T.
Lcollate_mark:
  entry
  ld(A,P,CURSOR_MARK)
  imm(B,0)
  st(B,P,CURSOR_MARK)
  cmp A,0
  ne Lreturn_value
  ld(B,P,CURSOR_WEIGHT)
  cmp B,0
  ne Lreturn_value
Lcollate_skip:
  ld(A,P,CURSOR_PTR)
  invoke(Lcollate_decode)
  st(C,P,CURSOR_CHAR)
  st(A,P,CURSOR_AFTER)
  cmp C,128
  hs 1f
  cmp C,0
  eq Lcollate_letter_next
  addr(B,Lintl_collation_ascii)
  shlq(C,1)
  plus(B,C)
  ld16(b,B,0)
  jump 4f
1:
  mov B,C
  minus(B,0x300)
  cmp B,112
  hs 2f
  addr(D,Lintl_collation_marks)
  plus(D,B)
  ld(E,P,CURSOR_PTR)
  st(A,P,CURSOR_PTR)
  byte(a,D,0)
  ld(D,P,CURSOR_USED)
  cmp D,E
  eq Lcollate_skip
  cmp A,0
  eq Lcollate_skip
  leave
2:
  // Voiced kana and the marks of Thai and Lao
  mov D,C
  imm(E,0x3099)
  minus(D,E)
  cmp D,1
  hi 6f
  plus(D,MARK_VOICED)
  jump 7f
6:
  mov D,C
  mask(D,-0x81)
  minus(D,0xe47)
  cmp D,7
  hi 6f
  cmp D,5
  ne 8f
  imm(D,-1)
8:
  plus(D,MARK_THAI+1)
7:
  st(A,P,CURSOR_PTR)
  mov A,D
  leave
6:
  imm(B,0)
  cmp C,160
  lo 4f
  imm(B,COLLATION_OTHER)
  // The tables have nothing for Greek to Hebrew, most of CJK and the
  // supplementary planes.
  mov D,C
  minus(D,0x2b0)
  cmp D,0x3b0
  lo 4f
  imm(D,0x3010)
  cmp C,D
  lo 3f
  imm(D,0xa620)
  cmp C,D
  lo 4f
  imm(D,65535)
  cmp C,D
  hi 9f
3:
  mov A,C
  shlq(A,16)
  addr(B,Lintl_collation_rows)
  invoke(Lnormalize_find)
  low32 B
  mov C,B
  shrq(C,16)
  ld(D,P,CURSOR_CHAR)
  mask(B,65535)
  cmp C,D
  eq 4f
  // Variation selectors change no order.
  imm(B,0)
  mov C,D
  shrq(C,4)
  cmp C,0xfe0
  eq 4f
  addr(B,Lintl_collation_numbers)
  invoke(Lnormalize_find)
  low32 B
  shrq(B,16)
  ld(D,P,CURSOR_CHAR)
  minus(B,D)
  // A digit of another script is a variant of the ASCII digit.
  imm(C,9)
  minus(C,B)
  imm(B,COLLATION_OTHER)
  cmp C,9
  hi 4f
  mov B,C
  shlq(B,6)
  bits(B,0x8000)
  bits(B,63)
  jump 4f
9:
  // The Latin letters of mathematics are variants in 13 styles, upper case first.
  mov A,C
  calendar_const D,0x1d400
  minus(A,D)
  cmp A,13*52
  hs 4f
  calendar_div 52
  imm(B,0x8000|10<<6|63)
  cmp C,26
  lo 91f
  minus(C,26)
  jump 92f
91:
  plus(B,1<<14)
92:
  shlq(C,6)
  plus(B,C)
4:
  st(B,P,CURSOR_INFO)
  cmp B,0
  eq 5f
  ld(A,R,INTL_ignorePunctuation)
  mask(A,1)
  cmp A,0
  eq Lcollate_letter_next
  mov A,B
  mask(A,0x3fff)
  cmp A,COLLATION_SYMBOLS
  hs Lcollate_letter_next
  cmp B,0x8000
  hs Lcollate_letter_next
  // Skip the marks on punctuation too.
  ld(A,P,CURSOR_AFTER)
1:
  st(A,P,CURSOR_PTR)
  invoke(Lcollate_decode)
  minus(C,0x300)
  cmp C,112
  lo 1b
  jump Lcollate_skip
5:
  ld(A,P,CURSOR_AFTER)
  st(A,P,CURSOR_PTR)
  jump Lcollate_skip
Lcollate_letter_next:
  imm(A,0)
  leave

// Take the letter that Lcollate_mark has found.
// In: P cursor, R collator. Out: A weight, zero at the end.
// Clobbers: B-H, T.
Lcollate_letter:
  entry
  ld(A,P,CURSOR_WEIGHT)
  imm(B,0)
  st(B,P,CURSOR_WEIGHT)
  cmp A,0
  ne Lreturn_value
  ld(C,P,CURSOR_CHAR)
  cmp C,0
  eq Lcollate_letter_next
  ld(A,P,CURSOR_AFTER)
  st(A,P,CURSOR_PTR)
  st(B,P,CURSOR_CASE)
  ld(H,P,CURSOR_INFO)
  cmp H,COLLATION_OTHER
  eq Lcollate_other
  mov A,H
  shrq(A,14)
  mask(A,1)
  st(A,P,CURSOR_CASE)
  ld(G,R,INTL_sortMode)
  cmp G,0
  ne Lcollate_rules
Lcollate_known:
  cmp H,0x8000
  hs 1f
  mov A,H
  mask(A,0x3fff)
  jump Lcollate_digit
1:
  // A variant of one or two letters.
  addr(B,Lintl_collation_letters)
  mov D,H
  mask(D,63)
  cmp D,63
  eq 2f
  shlq(D,1)
  plus(D,B)
  ld16(d,D,0)
  shlq(D,32)
  st(D,P,CURSOR_WEIGHT)
2:
  mov A,H
  shrq(A,6)
  mask(A,63)
  shlq(A,1)
  plus(A,B)
  ld16(a,A,0)
  imm(D,255)
  mask(H,0x1000)
  cmp H,0
  eq 3f
  st(D,P,CURSOR_MARK)
  jump Lcollate_digit
3:
  ld(D,P,CURSOR_CASE)
  plus(D,2)
  st(D,P,CURSOR_CASE)
Lcollate_digit:
  mov B,A
  minus(B,COLLATION_DIGITS)
  cmp B,COLLATION_NINE-COLLATION_DIGITS
  hi Lcollate_weight
  ld(C,P,CURSOR_DIGITS)
  cmp C,0
  eq 1f
  minus(C,1)
  st(C,P,CURSOR_DIGITS)
  jump Lcollate_weight
1:
  ld(C,R,INTL_numeric)
  mask(C,1)
  cmp C,0
  eq Lcollate_weight
  // Skip leading zeros, then put the number of digits before the digits.
  st(A,P,CURSOR_AFTER)
  ld(E,P,CURSOR_PTR)
1:
  minus(E,1)
  byte(c,E,0)
  mask(C,192)
  cmp C,128
  eq 1b
  mov A,E
  invoke(Lcollate_number)
  cmp B,9
  ls 2f
  // A character such as ½ is not part of a number.
  ld(A,P,CURSOR_AFTER)
  jump Lcollate_weight
1:
  mov E,A
  invoke(Lcollate_number)
2:
  cmp B,0
  eq 1b
  st(E,P,CURSOR_PTR)
  imm(F,0)
  jump 2f
1:
  plus(F,1)
  invoke(Lcollate_number)
2:
  cmp B,9
  ls 1b
  st(F,P,CURSOR_DIGITS)
  imm(B,0)
  st(B,P,CURSOR_CASE)
  imm(A,COLLATION_DIGITS)
  shlq(A,32)
  plus(A,F)
  leave
Lcollate_weight:
  shlq(A,32)
  leave

// Other characters keep the order of their lower case code points.
Lcollate_other:
  mov D,C
  imm(E,0x3041)
  minus(D,E)
  cmp D,0xbb
  ls Lcollate_kana
  mov D,C
  minus(D,0xe00)
  cmp D,0xff
  ls Lcollate_thai
Lcollate_plain:
  invoke(Lcollate_compose)
  mov A,C
  mov B,C
  imm(D,0x2e80)
  minus(B,D)
  imm(D,0x77c0)
  cmp B,D
  lo 2f
  addr(B,Lcase_lower)
  invoke(Lcase_lookup)
  ld(C,P,CURSOR_CHAR)
  cmp A,C
  eq 2f
  imm(B,0x110000)
  cmp A,B
  hs 1f
  imm(D,1)
  st(D,P,CURSOR_CASE)
  jump 2f
1:
  mov A,C
2:
  // Symbols come before the currencies and digits.
  mov B,A
  minus(B,0x2000)
  cmp B,0xc00
  hs 3f
  mov A,B
  plus(A,0x1000)
  jump Lcollate_weight
3:
  mov B,A
  shrq(B,10)
  minus(B,124)
  cmp B,3
  hs 4f
  // Letters and digits in frames are no symbols.
  mov B,A
  shrq(B,8)
  cmp B,0x1f1
  ne 5f
  mov B,A
  mask(B,255)
  cmp B,0xe6
  lo 4f
5:
  // Emoji follow the other symbols.
  imm(B,0x1c00)
  shlq(B,32)
  plus(A,B)
  leave
4:
  // Marks for a repetition or a long vowel follow the emoji.
  imm(B,0x30fe)
  cmp A,B
  hi 7f
  addr(D,Lcollate_repeats)
6:
  ld16(b,D,0)
  jz(B,7f)
  plus(D,2)
  cmp B,A
  ne 6b
  imm(B,0x1c80)
  shlq(B,32)
  plus(A,B)
  leave
7:
  invoke(Lcollate_native)
  leave

// Weigh a letter that has no table entry.
// In: A = character, R = collator
// Out: A = weight
// Clobbers: B, C, D, E, T
Lcollate_native:
  // The language can put its scripts before Latin.
  ld(D,R,INTL_nativeScripts)
  jz(D,3f)
  mov B,A
  imm(E,0x4e00)
  minus(B,E)
  imm(E,0x5200)
  cmp B,E
  hs 5f
  ld16(e,D,8)
  cmp E,NATIVE_KANA
  eq 4f
  jz(E,1f)
  cmp E,NATIVE_PINYIN
  intl_table(E,TABLE_PINYIN)
  eq 0f
  intl_table(E,TABLE_STROKE)
0:
  jz(E,1f)
  shlq(B,1)
  plus(B,E)
  ld16(a,B,0)
  imm(E,0x4e00)
  plus(A,E)
1:
  mov B,A
  ld16(e,D,0)
  minus(B,E)
  ld16(e,D,2)
  cmp B,E
  lo 2f
  mov B,A
  ld16(e,D,4)
  minus(B,E)
  ld16(e,D,6)
  cmp B,E
  hs 3f
2:
  imm(B,COLLATION_NATIVE)
  shlq(B,32)
  plus(A,B)
  ret
3:
  plus(A,0x10000)
  shlq(A,32)
  ret
4:
  // Count the characters of JIS before this one.
  intl_table(E,TABLE_KANJI)
  jz(E,3b)
  mov D,B
  shrq(D,5)
  shlq(D,1)
  plus(E,D)
  ld16(a,E,KANJI_WORDS*4)
  plus(E,D)
  ld32(c,E,0)
  minus(E,D)
  minus(E,D)
  mov D,B
  mask(D,31)
6:
  jz(D,7f)
  minus(D,1)
  mov T,C
  mask(T,1)
  plus(A,T)
  shrq(C,1)
  jump 6b
7:
  mask(C,1)
  jnz(C,8f)
  mov A,B
  imm(C,KANJI_COUNT)
  plus(A,C)
  jump 9f
8:
  shlq(A,1)
  plus(A,E)
  ld16(a,A,KANJI_WORDS*6)
9:
  imm(C,NATIVE_KANJI_WEIGHT)
  plus(A,C)
  shlq(A,32)
  ret
5:
  ld16(e,D,8)
  cmp E,NATIVE_KANA
  ne 1b
  mov B,A
  imm(E,0x3041)
  minus(B,E)
  cmp B,0xbf
  hs 3b
  mov A,B
  imm(E,NATIVE_KANA_WEIGHT)
  plus(A,E)
  shlq(A,32)
  ret

// Hiragana and katakana are the same letters. Japanese only sorts the small ones first,
// other languages also the hiragana.
// In: C = character, D = its number from U+3041 on
Lcollate_kana:
  cmp D,0xbb
  eq Lcollate_long_kana
  // E adds 1 for normal size and 2 for katakana. In Japanese only the size counts.
  imm(E,1)
  cmp D,0x60
  lo 1f
  minus(D,0x60)
  imm(E,3)
1:
  cmp D,0x55
  hi Lcollate_plain
  imm(C,0x3041)
  plus(C,D)
  addr(D,Lcollate_small_kana)
2:
  byte(a,D,0)
  jz(A,3f)
  byte(b,D,1)
  plus(D,2)
  imm(F,0x3000)
  plus(A,F)
  cmp A,C
  ne 2b
  mov C,B
  imm(D,0x3000)
  plus(C,D)
  minus(E,1)
3:
  ld(D,R,INTL_nativeScripts)
  jz(D,4f)
  ld16(d,D,8)
  mask(D,NATIVE_KANA)
  jz(D,4f)
  mask(E,1)
  shlq(E,1)
4:
  st(E,P,CURSOR_CASE)
  st(C,P,CURSOR_KANA)
  ld(A,P,CURSOR_PTR)
  st(A,P,CURSOR_KANA_END)
  mov A,C
  invoke(Lcollate_native)
  leave

// The mark for a long vowel stands for the vowel of the kana before it.
Lcollate_long_kana:
  ld(A,P,CURSOR_PTR)
  minus(A,3)
  ld(B,P,CURSOR_KANA_END)
  cmp A,B
  eq 1f
  // A voiced mark can be between them.
  minus(A,3)
  cmp A,B
  ne Lcollate_plain
1:
  ld(B,P,CURSOR_KANA)
  addr(D,Lcollate_vowels-0x3041)
  plus(D,B)
  byte(d,D,0)
  jz(D,Lcollate_plain)
  imm(A,MARK_BEFORE_NONE)
  st(A,P,CURSOR_MARK)
  imm(A,0x3000)
  plus(A,D)
  st(A,P,CURSOR_KANA)
  ld(B,P,CURSOR_PTR)
  st(B,P,CURSOR_KANA_END)
  imm(B,2)
  st(B,P,CURSOR_CASE)
  invoke(Lcollate_native)
  leave

// Vowels written before a consonant of Thai or Lao follow it.
Lcollate_thai:
  mov D,C
  mask(D,-0x81)
  cmp D,0xe2f
  eq 1f
  cmp D,0xe46
  ne 2f
1:
  // Signs for abbreviation and repetition come before the letters.
  imm(A,0x1c00)
  shlq(A,32)
  plus(A,C)
  leave
2:
  mov D,C
  minus(D,0xe00)
  mov E,D
  shrq(E,5)
  shlq(E,2)
  addr(A,Lcollate_unassigned)
  plus(A,E)
  ld32(a,A,0)
  mask(D,31)
4:
  jz(D,4f)
  shrq(A,1)
  minus(D,1)
  jump 4b
4:
  mask(A,1)
  jz(A,4f)
  // Characters without a meaning follow all others.
  calendar_const A,0x130000
  plus(A,C)
  jump Lcollate_weight
4:
  mov D,C
  mask(D,-0x81)
  minus(D,0xe40)
  cmp D,4
  hi Lcollate_plain
  ld(A,P,CURSOR_PTR)
  byte(b,A,0)
  jz(B,Lcollate_plain)
  invoke(Lcollate_decode)
  mov D,C
  mask(D,-0x81)
  minus(D,0xe01)
  cmp D,0x2d
  hi 3f
  st(A,P,CURSOR_PTR)
  ld(A,P,CURSOR_CHAR)
  st(C,P,CURSOR_CHAR)
  invoke(Lcollate_native)
  st(A,P,CURSOR_WEIGHT)
  ld(C,P,CURSOR_CHAR)
  jump Lcollate_plain
3:
  ld(C,P,CURSOR_CHAR)
  jump Lcollate_plain

// A bit for each unassigned character from U+0E00 to U+0EFF
.p2align 2
Lcollate_unassigned:
  .long 0x1,0x78000000,0xf0000000,0xffffffff,0x829,0xc0000050,0xc0080a0,0xffffffff
// The low byte of small kana and of the normal ones
Lcollate_small_kana:
  .byte 0x41,0x42,0x43,0x44,0x45,0x46,0x47,0x48,0x49,0x4a,0x63,0x64,0x83,0x84
  .byte 0x85,0x86,0x87,0x88,0x8e,0x8f,0x95,0x4b,0x96,0x51,0
// The low byte of the vowel for each hiragana
Lcollate_vowels:
  .byte 66,66,68,68,70,70,72,72,74,74,66,66,68,68,70,70,72,72,74,74
  .byte 66,66,68,68,70,70,72,72,74,74,66,66,68,68,70,70,70,72,72,74
  .byte 74,66,68,70,72,74,66,66,66,68,68,68,70,70,70,72,72,72,74,74
  .byte 74,66,68,70,72,74,66,66,70,70,74,74,66,68,70,72,74,66,66,68
  .byte 72,74,0,70,66,72
.p2align 2
Lcollate_repeats:
  .short 0x3005,0x303b,0x309d,0x309e,0x30fc,0x30fd,0x30fe,0

// Some letters with a mark are letters of their own.
// In: C = character, P = cursor behind it
// Out: C, CURSOR_CHAR = the letter with the mark, if there is one. The cursor
// is behind the mark then.
// Clobbers: A, B, D, E, F
Lcollate_compose:
  mov E,C
  mask(E,-0x21)
  cmp E,0x418
  eq 1f
  cmp C,0x627
  eq 1f
  cmp C,0x648
  eq 1f
  cmp C,0x64a
  eq 1f
  ret
1:
  entry
  mov E,C
  ld(A,P,CURSOR_PTR)
  byte(c,A,0)
  jz(C,3f)
  invoke(Lcollate_decode)
  shlq(C,16)
  bits(C,E)
  addr(B,Lcollate_composed)
2:
  ld32(d,B,0)
  jz(D,3f)
  ld32(f,B,4)
  plus(B,8)
  cmp C,D
  ne 2b
  mov E,F
  st(A,P,CURSOR_PTR)
  st(F,P,CURSOR_CHAR)
3:
  mov C,E
  leave

.p2align 2
Lcollate_composed:
  .long 0x3060418,0x419,0x3060438,0x439
  .long 0x6530627,0x622,0x6540627,0x623,0x6540648,0x624,0x6550627,0x625,0x654064a,0x626
  .long 0

// Out: B value of the digit at A or more than 9, A text after it.
// Clobbers: C, D. Preserves: E, F.
Lcollate_number:
  byte(b,A,0)
  minus(B,48)
  cmp B,80
  hs 1f
  plus(A,1)
  ret
1:
  entry
  keep(E,F)
  imm(B,10)
  byte(c,A,0)
  cmp C,0
  eq 2f
  invoke(Lcollate_decode)
  keep(A,C)
  imm(B,10)
  mov A,C
  shrq(C,16)
  cmp C,0
  ne 1f
  shlq(A,16)
  addr(B,Lintl_collation_numbers)
  invoke(Lnormalize_find)
  low32 B
  shrq(B,16)
  ld(C,SP,8)
  minus(C,B)
  plus(C,9)
  mov B,C
1:
  take(A,C)
2:
  take(E,F)
  leave

// Apply the first rule of the language that fits.
// In: C character, G rules, H table entry.
Lcollate_rules:
  cmp C,73
  ne 1f
  ld(A,G,0)
  mask(A,1)
  cmp A,0
  eq 1f
  ld(A,P,CURSOR_PTR)
  st(A,P,CURSOR_USED)
  invoke(Lcollate_decode)
  imm(D,775)
  cmp C,D
  imm(C,105)
  eq 1f
  imm(C,305)
1:
  mov B,C
  bits(B,32)
  minus(B,96)
  cmp C,128
  lo 2f
  // Letters such as æ follow z in the rules.
  mov A,C
  addr(B,Lcase_lower)
  keep(G,H)
  invoke(Lcase_lookup)
  take(G,H)
  addr(D,Lintl_collation_extras)
  imm(B,27)
1:
  ld16(c,D,0)
  cmp C,0
  eq Lcollate_known
  cmp C,A
  eq 3f
  plus(D,2)
  plus(B,1)
  jump 1b
2:
  minus(B,1)
  cmp B,25
  hi Lcollate_known
  plus(B,1)
  ld(A,G,0)
  low32 A
  mov D,B
1:
  shrq(A,1)
  minus(D,1)
  cmp D,0
  ne 1b
  mask(A,1)
  cmp A,0
  eq Lcollate_known
3:
  plus(G,4)
  ld(E,G,0)
  low32 E
  cmp E,0
  eq Lcollate_known
  mov D,E
  shrq(D,24)
  cmp D,B
  ne 3b
  mov D,E
  shrq(D,17)
  mask(D,127)
  cmp D,127
  eq 6f
  ld(F,P,CURSOR_PTR)
  cmp D,64
  lo 4f
  byte(c,F,0)
  mov A,C
  bits(A,32)
  minus(A,33)
  cmp A,D
  ne 3b
  plus(F,1)
  st(F,P,CURSOR_PTR)
  mask(C,32)
  cmp C,0
  ne 6f
  ld(A,P,CURSOR_CASE)
  plus(A,2)
  st(A,P,CURSOR_CASE)
  jump 6f
4:
  // The mark can follow other marks.
  bits(D,0x300)
  keep(B,D)
5:
  mov A,F
  invoke(Lcollate_decode)
  ld(D,SP,8)
  cmp C,D
  eq 5f
  mov F,A
  minus(C,0x300)
  cmp C,112
  lo 5b
  take(B,D)
  jump 3b
5:
  take(B,D)
  st(F,P,CURSOR_USED)
6:
  mov A,E
  shrq(A,14)
  mask(A,7)
  cmp A,0
  eq 7f
  // Letters with the same weight differ like accents.
  plus(A,247)
  st(A,P,CURSOR_MARK)
7:
  mov A,E
  mask(A,0x3fff)
  imm(D,COLLATION_PAIR)
  cmp A,D
  ne Lcollate_weight
  // The phone book reads ä as ae.
  addr(D,Lintl_collation_letters)
  ld16(a,D,2*14)
  shlq(A,32)
  st(A,P,CURSOR_WEIGHT)
  imm(A,255)
  st(A,P,CURSOR_MARK)
  mov A,B
  shlq(A,1)
  plus(A,D)
  ld16(a,A,2*9)
  jump Lcollate_weight
