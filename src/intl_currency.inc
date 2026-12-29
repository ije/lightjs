// Names of currencies. scripts/currencies.mjs describes and compresses them.
// A name is only predicted by the text before it, so reading one decodes the
// block of its language after those of its parents. The script keeps the text.
#include "intl_currency_data.inc"

// The model in zeroed memory. The first level is empty and stands for the
// parent of a block without one.
#define MODEL_LOW      0
#define MODEL_HIGH     8
#define MODEL_CODE     16
#define MODEL_ALIGNED  24     // same place in the last form or the line of the parent
#define MODEL_MATCH    32     // what followed the last four bytes before
#define MODEL_LENGTH   40     // bytes that agree before the match
#define MODEL_START    48     // of the current form
#define MODEL_FORM     56     // forms before it on the line
#define MODEL_WORD     64     // hash of the current word
#define MODEL_LINE     72     // next line start of the level
#define MODEL_LEVEL    80
#define MODEL_CELL_BASE 88
#define MODEL_PLACE    96     // row of weights for the byte
#define MODEL_NONE     104    // two zero bytes: no aligned text or match
#define MODEL_BASES    128
#define MODEL_X        192
#define MODEL_AT       256
#define MODEL_STRETCH  0x1000
#define MODEL_WEIGHTS  0x3000
#define MODEL_RECENT   0x8000
#define MODEL_LEVELS   0xc000
#define MODEL_TEXT     0x11000
#define MODEL_CELLS    0x40000
#define MODEL_SIZE     0x440000
#define MODEL_INPUTS   8
#define MODEL_LIMIT    12
#define LEVEL_LINES    0      // address of each line or zero
#define LEVEL_ALPHABET 1408   // characters of the bytes from 128 on
#define LEVEL_BLOCK    1920
#define LEVEL_UTF8     1928
#define LEVEL_SIZE     2048
#define LEVEL_USED     0x80000000  // the block has declared this character
#define CURRENCY_CELL  24     // next cell, block and text of CURRENCY_NAMES
#define CURRENCY_TEXT  0x10000  // limit for the text of a block
#define SHAPE_MIXED    5      // the name follows the number only for one

.p2align 2
// In: A = x + 2048 for a logistic value x, signed
// Out: A = probability in 1..4095
// Clobbers: B, C, D
// Preserves: E, F, G, H, T, P, K, J, S, R
Lmodel_squash:
  // Clamp without branches, which would be hard to predict.
  mov B,A
  sarq(B,63)
  mask(B,A)
  minus(A,B)
  imm(B,4095)
  minus(B,A)
  mov C,B
  sarq(C,63)
  mask(B,C)
  plus(A,B)
  mov C,A
  mask(C,127)
  shrq(A,7)
  shlq(A,1)
  addr(B,Lmodel_curve)
  plus(B,A)
  ld16(d,B,2)
  product D,C
  ld16(a,B,0)
  imm(B,128)
  minus(B,C)
  product A,B
  plus(A,D)
  plus(A,64)
  shrq(A,7)
  ret

// Allocate the model and fill its tables.
// Out: A = model
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lmodel_new:
  entry
  imm(A,1)
  calendar_const B,MODEL_SIZE
  system(calloc)
  mov R,A
  jz(A,Lthrow_limit)
  // The stretched value of a probability is the first with that squash.
  mov E,A
  plus(E,MODEL_STRETCH)
  mov F,E
  plus(F,8192)
  imm(G,1)
1:
  mov A,G
  invoke(Lmodel_squash)
  shlq(A,1)
  plus(A,R)
  plus(A,MODEL_STRETCH)
2:
  cmp E,A
  hi 3f
  st16(g,E,0)
  plus(E,2)
  jump 2b
3:
  plus(G,1)
  cmp G,4095
  ls 1b
  minus(G,1)
4:
  cmp E,F
  hs 5f
  st16(g,E,0)
  plus(E,2)
  jump 4b
5:
  mov A,R
  plus(A,MODEL_WEIGHTS)
  imm(B,20000)
  imm(C,(256+4)*MODEL_INPUTS)
6:
  st(B,A,0)
  plus(A,8)
  minus(C,1)
  jnz(C,6b)
  mov A,R
  plus(A,MODEL_CELLS)
  st(A,R,MODEL_CELL_BASE)
  mov A,R
  plus(A,MODEL_LEVELS)
  st(A,R,MODEL_LEVEL)
  mov A,R
  leave

// Mix the predictions of the contexts, decode a bit and adapt to it.
// In: R = model, P = 1 and then the bits of the byte so far, K = input
// Out: P = also the new bit, K = rest of the input
// Clobbers: A, B, C, D, E, F, G, H, T
// Preserves: J, S, R
Lmodel_bit:
  entry
  mov G,P
  calendar_mul G,0x9e35
  mov F,P
  shlq(F,6)
  plus(F,R)
  ld(E,R,MODEL_PLACE)
  ld(T,R,MODEL_CELL_BASE)
  mov D,R
  imm(H,0)
1:
  ld(A,D,MODEL_BASES)
  plus(A,G)
  mask(A,0xfffff)
  shlq(A,2)
  plus(A,T)
  st(A,D,MODEL_AT)
  // A cell is zero for the probability of a half.
  ld32(a,A,0)
  shrq(A,20)
  xorq(A,0x800)
  shlq(A,1)
  plus(A,R)
  ld16(a,A,MODEL_STRETCH)
  minus(A,2048)
  st(A,D,MODEL_X)
  ld(B,E,MODEL_WEIGHTS)
  ld(C,F,MODEL_WEIGHTS)
  plus(B,C)
  product B,A
  plus(H,B)
  plus(D,8)
  plus(E,8)
  plus(F,8)
  mov B,D
  minus(B,R)
  cmp B,MODEL_INPUTS*8
  lo 1b
  mov A,H
  sarq(A,17)
  plus(A,2048)
  invoke(Lmodel_squash)
  ld(B,R,MODEL_LOW)
  ld(C,R,MODEL_HIGH)
  ld(E,R,MODEL_CODE)
  mov D,C
  minus(D,B)
  shrq(D,12)
  product D,A
  plus(D,B)
  mov G,P
  shlq(P,1)
  cmp E,D
  hi 2f
  plus(P,1)
  mov C,D
  jump 3f
2:
  mov B,D
  plus(B,1)
3:
  mov D,B
  xorq(D,C)
  shrq(D,24)
  jnz(D,4f)
  shlq(B,8)
  low32 B
  shlq(C,8)
  low32 C
  bits(C,255)
  shlq(E,8)
  low32 E
  byte(d,K,0)
  plus(K,1)
  bits(E,D)
  jump 3b
4:
  st(B,R,MODEL_LOW)
  st(C,R,MODEL_HIGH)
  st(E,R,MODEL_CODE)
  mov F,G
  shlq(F,6)
  plus(F,R)
  ld(E,R,MODEL_PLACE)
  // G is the error and H the new target.
  mov B,P
  mask(B,1)
  mov G,B
  shlq(G,12)
  minus(G,A)
  imm(H,0)
  minus(H,B)
  shlq(H,42)
  shrq(H,42)
  mov D,R
5:
  ld(A,D,MODEL_X)
  product A,G
  plus(A,1024)
  sarq(A,11)
  ld(B,E,MODEL_WEIGHTS)
  plus(B,A)
  st(B,E,MODEL_WEIGHTS)
  ld(B,F,MODEL_WEIGHTS)
  plus(B,A)
  st(B,F,MODEL_WEIGHTS)
  ld(B,D,MODEL_AT)
  ld32(a,B,0)
  calendar_const C,0x80000000
  xorq(A,C)
  mov C,A
  mask(C,1023)
  shrq(A,10)
  shlq(C,1)
  addr(T,Lmodel_rates)
  plus(T,C)
  ld16(c,T,0)
  mov T,H
  minus(T,A)
  product T,C
  sarq(T,16)
  plus(A,T)
  shlq(A,10)
  ld32(c,B,0)
  mask(C,1023)
  // Count up to the limit without a branch.
  bits(A,C)
  minus(C,MODEL_LIMIT)
  shrq(C,63)
  plus(A,C)
  calendar_const C,0x80000000
  xorq(A,C)
  st32(a,B,0)
  plus(D,8)
  plus(E,8)
  plus(F,8)
  mov B,D
  minus(B,R)
  cmp B,MODEL_INPUTS*8
  lo 5b
  leave

// Hash the context in A for input I of the next byte. Clobbers A, B and T.
.macro model_context i
  calendar_const B,((\i*0x2f0b4c47)&0xffffffff)
  plus(A,B)
  calendar_mul A,0x9e3779b1
  low32 A
  shrq(A,12)
  st(A,R,MODEL_BASES+\i*8)
.endm

// Decode the next byte of a block.
// In: R = model, J = end of the text, K = input
// Out: P = the byte in its low 8 bits, K = rest of the input
// Clobbers: A, B, C, D, E, F, G, H, T
// Preserves: J, S, R
Lmodel_byte:
  entry
  byte(c,J,-1)
  mov A,C
  model_context 6
  shlq(C,8)
  byte(a,J,-2)
  bits(C,A)
  mov A,C
  model_context 0
  shlq(C,8)
  byte(a,J,-3)
  bits(A,C)
  model_context 1
  ld(D,R,MODEL_ALIGNED)
  byte(e,D,0)
  mov A,E
  model_context 7
  byte(c,J,-1)
  shlq(C,8)
  bits(E,C)
  ld(F,R,MODEL_FORM)
  mov A,F
  shlq(A,16)
  bits(A,E)
  model_context 5
  mov A,C
  shlq(A,8)
  byte(c,D,1)
  shlq(C,8)
  bits(A,C)
  byte(c,D,0)
  bits(A,C)
  model_context 2
  ld(A,R,MODEL_WORD)
  model_context 3
  ld(D,R,MODEL_MATCH)
  byte(a,D,0)
  ld(C,R,MODEL_LENGTH)
  cmp C,3
  ls 1f
  bits(A,256)
1:
  model_context 4
  // The weights depend on the form being the first and on a match.
  imm(A,0)
  cmp F,0
  eq 2f
  imm(A,64)
2:
  mov C,R
  plus(C,MODEL_NONE)
  cmp D,C
  eq 3f
  plus(A,128)
3:
  plus(A,R)
  plus(A,0x4000)
  st(A,R,MODEL_PLACE)
  imm(P,1)
4:
  invoke(Lmodel_bit)
  cmp P,256
  lo 4b
  leave

// Append a decoded byte and move the contexts past it.
// In: R = model, J = end of the text, P = byte in the low 8 bits
// Out: J = new end, A = the byte
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, S, R
Lmodel_append:
  entry
  mov A,P
  put(a,J,0)
  invoke(Lmodel_match)
  byte(a,J,0)
  plus(J,1)
  ld(E,R,MODEL_ALIGNED)
  imm(B,0)
  cmp A,10
  eq 2f
  cmp A,126
  eq 1f
  cmp A,9
  eq 1f
  cmp A,32
  eq 4f
  // Hash the character and advance within the aligned word.
  ld(B,R,MODEL_WORD)
  plus(B,A)
  plus(B,1)
  calendar_mul B,0x2f0b4c47
  low32 B
  st(B,R,MODEL_WORD)
  byte(c,E,0)
  cmp C,32
  ls 7f
  cmp C,126
  eq 7f
  plus(E,1)
  st(E,R,MODEL_ALIGNED)
  jump 7f
1:
  // Align the next form with this one.
  ld(E,R,MODEL_START)
  ld(B,R,MODEL_FORM)
  plus(B,1)
  jump 3f
2:
  ld(D,R,MODEL_LINE)
  st(J,D,0)
  mov E,D
  minus(E,LEVEL_SIZE)
  ld(E,E,0)
  plus(D,8)
  st(D,R,MODEL_LINE)
  jnz(E,3f)
  mov E,R
  plus(E,MODEL_NONE)
3:
  st(B,R,MODEL_FORM)
  st(J,R,MODEL_START)
  jump 6f
4:
  // Align the next word with the next aligned one.
  byte(c,E,0)
  cmp C,32
  ls 5f
  cmp C,126
  eq 6f
  plus(E,1)
  jump 4b
5:
  ne 6f
  plus(E,1)
6:
  st(E,R,MODEL_ALIGNED)
  imm(B,0)
  st(B,R,MODEL_WORD)
7:
  leave

// Extend the match or look for a new one after the byte at J.
// In: R = model, J = last byte of the text
// Clobbers: A, B, C, D, E, F, G, T
// Preserves: H, P, K, J, S, R
Lmodel_match:
  ld(D,R,MODEL_MATCH)
  mov F,R
  plus(F,MODEL_NONE)
  imm(E,0)
  cmp D,F
  eq 1f
  ld(E,R,MODEL_LENGTH)
  byte(a,D,0)
  byte(c,J,0)
  plus(D,1)
  plus(E,1)
  cmp A,C
  eq 1f
  mov D,F
  imm(E,0)
1:
  ld32(a,J,-3)
  calendar_mul A,0x9e3779b1
  low32 A
  shrq(A,20)
  shlq(A,2)
  plus(A,R)
  plus(A,MODEL_RECENT)
  // Recent places count from the model.
  mov G,J
  plus(G,1)
  minus(G,R)
  cmp D,F
  ne 4f
  ld32(b,A,0)
  jz(B,4f)
  st32(g,A,0)
  mov D,B
  plus(D,R)
  mov G,J
  mov B,D
2:
  byte(a,B,-1)
  byte(c,G,0)
  cmp A,C
  ne 3f
  // Zeros before the text and the limit end this.
  jz(A,3f)
  minus(B,1)
  minus(G,1)
  plus(E,1)
  cmp E,15
  lo 2b
3:
  cmp E,3
  hs 5f
  mov D,F
  imm(E,0)
  jump 5f
4:
  st32(g,A,0)
5:
  st(D,R,MODEL_MATCH)
  st(E,R,MODEL_LENGTH)
  ret

// Decode a block after its parents into the next level.
// In: A = block, R = model, J = end of the text
// Out: J = new end
// Clobbers: A, B, C, D, E, F, G, H, T, P, K
// Preserves: S, R
Lcurrency_decode:
  entry
  intl_table(K,TABLE_CURRENCY_DATA)
  intl_table(B,TABLE_CURRENCY_BLOCKS)
  mov C,A
1:
  ld32(d,B,0)
  jz(C,2f)
  mask(D,BLOCK_SIZE_MASK)
  plus(K,D)
  plus(B,4)
  minus(C,1)
  jump 1b
2:
  shrq(D,BLOCK_PARENT_SHIFT)
  mask(D,BLOCK_PARENT_MASK)
  jz(D,3f)
  keep(A,K)
  mov A,D
  minus(A,1)
  invoke(Lcurrency_decode)
  take(A,K)
3:
  invoke(Lmodel_text)
  leave

// Decode a block into the next level.
// In: A = block, K = its data, R = model, J = end of the text
// Out: J = new end
// Clobbers: A, B, C, D, E, F, G, H, T, P, K
// Preserves: S, R
Lmodel_text:
  entry
  ld(D,R,MODEL_LEVEL)
  plus(D,LEVEL_SIZE)
  st(D,R,MODEL_LEVEL)
  st(A,D,LEVEL_BLOCK)
  st(J,D,LEVEL_LINES)
  st(J,R,MODEL_START)
  keep(D,J)
  plus(D,8)
  st(D,R,MODEL_LINE)
  mov E,R
  plus(E,MODEL_NONE)
  st(E,R,MODEL_ALIGNED)
  st(E,R,MODEL_MATCH)
  imm(E,0)
  st(E,R,MODEL_LENGTH)
  st(E,R,MODEL_FORM)
  st(E,R,MODEL_WORD)
  st(E,R,MODEL_LOW)
  minus(E,1)
  low32 E
  st(E,R,MODEL_HIGH)
  imm(A,0)
  imm(C,4)
4:
  shlq(A,8)
  byte(b,K,0)
  bits(A,B)
  plus(K,1)
  minus(C,1)
  jnz(C,4b)
  st(A,R,MODEL_CODE)
5:
  invoke(Lmodel_byte)
  invoke(Lmodel_append)
  jnz(A,5b)
  take(D,A)
  invoke(Lcurrency_alphabet)
  leave

// Read the characters that the first line of a block declares. A character
// takes the byte of its low 7 bits or the next one that the block has not used.
// The others stay those of the parent.
// In: A = first line, D = level
// Clobbers: A, B, C, E, F, G, H, T
// Preserves: D, P, K, J, S, R
Lcurrency_alphabet:
  mov B,D
  imm(C,128)
1:
  mov E,B
  minus(E,LEVEL_SIZE)
  ld32(e,E,LEVEL_ALPHABET)
  shlq(E,33)
  shrq(E,33)
  st32(e,B,LEVEL_ALPHABET)
  plus(B,4)
  minus(C,1)
  jnz(C,1b)
  byte(c,A,0)
  imm(E,1)
  cmp C,255
  eq 6f
2:
  byte(c,A,0)
  cmp C,10
  eq 5f
  plus(A,1)
  // Two or three bytes of UTF-8.
  mov E,C
  mask(C,31)
  cmp E,0xe0
  lo 3f
  mask(C,15)
  byte(b,A,0)
  plus(A,1)
  mask(B,63)
  shlq(C,6)
  bits(C,B)
3:
  byte(b,A,0)
  plus(A,1)
  mask(B,63)
  shlq(C,6)
  bits(C,B)
  mov F,C
4:
  mask(F,127)
  mov G,F
  shlq(G,2)
  plus(G,D)
  ld32(h,G,LEVEL_ALPHABET)
  shrq(H,31)
  plus(F,1)
  jnz(H,4b)
  calendar_const H,LEVEL_USED
  bits(C,H)
  st32(c,G,LEVEL_ALPHABET)
  jump 2b
5:
  imm(E,0)
6:
  st(E,D,LEVEL_UTF8)
  ret

// Write the lines of the last level as UTF-8. An empty line of a region is
// that of its parent.
// In: R = model, D = output
// Out: D = its end
// Clobbers: A, B, C, E, F, G, H, T
// Preserves: P, K, J, S, R
Lcurrency_lines:
  entry
  imm(H,8)
1:
  ld(G,R,MODEL_LEVEL)
2:
  mov A,G
  plus(A,H)
  ld(A,A,LEVEL_LINES)
  jz(A,3f)
  byte(c,A,0)
  cmp C,10
  hi 4f
  // A line that begins with a tab has an empty name.
  cmp C,9
  eq 4f
3:
  ld(C,G,LEVEL_BLOCK)
  intl_table(E,TABLE_CURRENCY_LANGUAGES)
  ld16(e,E,0)
  cmp C,E
  lo 8f
  minus(G,LEVEL_SIZE)
  jump 2b
4:
  invoke(Lmodel_line)
8:
  imm(C,10)
  put(c,D,0)
  plus(D,1)
  plus(H,8)
  cmp H,CURRENCY_COUNT*8
  ls 1b
  leave

// Write a line of a block as UTF-8.
// In: A = line, D = output, G = level
// Out: A = next line, D = end of the output
// Clobbers: B, C, E, F
// Preserves: G, H, T, P, K, J, S, R
Lmodel_line:
  ld(F,G,LEVEL_UTF8)
5:
  byte(c,A,0)
  plus(A,1)
  cmp C,10
  eq 8f
  cmp C,128
  lo 7f
  jnz(F,7f)
  mask(C,127)
  shlq(C,2)
  plus(C,G)
  ld32(c,C,LEVEL_ALPHABET)
  shlq(C,33)
  shrq(C,33)
  mov B,C
  shrq(B,6)
  cmp C,0x800
  lo 6f
  mov E,B
  shrq(E,6)
  bits(E,0xe0)
  put(e,D,0)
  plus(D,1)
  mask(B,63)
  jump 61f
6:
  bits(B,0x40)
61:
  bits(B,0x80)
  put(b,D,0)
  plus(D,1)
  mask(C,63)
  bits(C,0x80)
7:
  put(c,D,0)
  plus(D,1)
  jump 5b
8:
  ret

// Write the strings of a block with names of zones. A zero ends each.
// In: R = model, D = output
// Out: D = its end
// Clobbers: A, B, C, E, F, G, H, T
// Preserves: P, K, J, S, R
Lzone_lines:
  entry
  keep(P,K)
  mov P,D
  ld(G,R,MODEL_LEVEL)
  // The first line has the characters of the block.
  ld(A,G,LEVEL_LINES+8)
1:
  invoke(Lmodel_line)
  imm(C,126)
  put(c,D,0)
  plus(D,1)
  byte(c,A,0)
  jnz(C,1b)
2:
  byte(c,P,0)
  cmp C,126
  ne 3f
  imm(C,0)
  put(c,P,0)
3:
  plus(P,1)
  cmp P,D
  lo 2b
  take(P,K)
  leave

// Find the text of a block in CURRENCY_NAMES or decode it.
// In: A = block of currencies or ZONE_TEXTS + the place of a block of zones
// Out: A = raw text with one line per currency or the strings of the zones
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lnames_text:
  entry
  ld(C,S,CURRENCY_NAMES)
1:
  jz(C,2f)
  ld(B,C,8)
  cmp A,B
  eq 3f
  ld(C,C,0)
  jump 1b
2:
  keep(P,K)
  keep(J,A)
  ld(D,S,HEAP)
  calendar_const E,(SCRIPT_BYTES-CURRENCY_TEXT)
  plus(E,S)
  cmp D,E
  hi Lthrow_limit
  invoke(Lmodel_new)
  mov R,A
  mov J,R
  calendar_const B,(MODEL_TEXT+8)
  plus(J,B)
  ld(A,SP,8)
  cmp A,ZONE_TEXTS
  hs 4f
  invoke(Lcurrency_decode)
  ld(D,S,HEAP)
  mov P,D
  invoke(Lcurrency_lines)
  jump 5f
4:
  intl_table(K,TABLE_ZONE_TEXT)
  plus(K,A)
  minus(K,ZONE_TEXTS)
  invoke(Lmodel_text)
  ld(D,S,HEAP)
  mov P,D
  invoke(Lzone_lines)
5:
  imm(C,0)
  put(c,D,0)
  plus(D,1)
  st(D,S,HEAP)
  mov A,R
  system(free)
  mov A,P
  invoke(Lpool_string)
  take(J,B)
  take(P,K)
  record_cell C,CURRENCY_CELL
  ld(D,S,CURRENCY_NAMES)
  st(D,C,0)
  st(B,C,8)
  st(A,C,16)
  st(C,S,CURRENCY_NAMES)
3:
  ld(A,C,16)
  leave

// Find the block of a locale: its script and region, its script or its language.
// In: A = raw locale
// Out: A = block or -1 without names
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lcurrency_block:
  mov G,A
  ld(A,G,LOCALE_LANG)
  untag A
  imm(B,0)
  imm(D,3)
1:
  calendar_mul B,27
  byte(c,A,0)
  jz(C,2f)
  plus(A,1)
  mask(C,31)
  plus(B,C)
2:
  minus(D,1)
  jnz(D,1b)
  intl_table(C,TABLE_CURRENCY_LANGUAGES)
  ld16(e,C,0)
  imm(A,0)
3:
  plus(C,2)
  ld16(d,C,0)
  cmp D,B
  eq 4f
  plus(A,1)
  cmp A,E
  lo 3b
  imm(A,-1)
  ret
4:
  // H is the key of the language and script, F of the region.
  mov H,A
  shlq(H,13)
  ld(D,G,LOCALE_SCRIPT)
  untag D
  jz(D,6f)
  ld32(d,D,0)
  intl_table(C,TABLE_CURRENCY_SCRIPTS)
  imm(E,1)
5:
  ld32(b,C,0)
  jz(B,6f)
  cmp B,D
  eq 51f
  plus(C,4)
  plus(E,1)
  jump 5b
51:
  shlq(E,10)
  plus(H,E)
6:
  imm(F,0)
  ld(D,G,LOCALE_REGION)
  untag D
  jz(D,7f)
  byte(f,D,0)
  mask(F,31)
  calendar_mul F,27
  byte(c,D,1)
  mask(C,31)
  plus(F,C)
7:
  plus(F,H)
  intl_table(C,TABLE_CURRENCY_PLACES)
8:
  ld32(d,C,0)
  jz(D,9f)
  plus(C,4)
  mov E,D
  shrq(E,9)
  cmp E,F
  ne 8b
  mov A,D
  mask(A,511)
  ret
9:
  cmp F,H
  mov F,H
  intl_table(C,TABLE_CURRENCY_PLACES)
  ne 8b
  ret

// Find the names of a currency in the formatter's locale.
// In: A = raw code, R = formatter
// Out: A = raw line, zero without one, B = shape and plural forms of the block
// Clobbers: C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lcurrency_line:
  entry
  keep(P,K)
  mov P,A
  ld(A,R,40)
  invoke(Lcurrency_block)
  imm(K,0)
  cmp A,-1
  eq 5f
  intl_table(B,TABLE_CURRENCY_BLOCKS)
  mov C,A
  shlq(C,2)
  plus(B,C)
  ld32(k,B,0)
  shrq(K,BLOCK_SHAPE_SHIFT)
  invoke(Lnames_text)
  ld32(b,P,0)
  addr(C,Lcurrency_codes)
  imm(D,CURRENCY_COUNT)
1:
  ld32(e,C,0)
  shlq(E,40)
  shrq(E,40)
  cmp E,B
  eq 3f
  plus(C,3)
2:
  byte(e,A,0)
  plus(A,1)
  cmp E,10
  ne 2b
  minus(D,1)
  jnz(D,1b)
  jump 5f
3:
  byte(e,A,0)
  cmp E,10
  ne 6f
5:
  imm(A,0)
6:
  mov B,K
  take(P,K)
  leave

// Find the form for a plural category in the names of a currency.
// In: A = raw forms up to a byte below 32, E = PLURAL_* category,
//     K = shape and plural forms of the block
// Out: A = start of the form, E = its end
// Clobbers: B, C, F, T
// Preserves: D, G, H, P, K, J, S, R
Lcurrency_form:
  mov B,A
  mov C,K
  jz(E,4f)
1:
  minus(E,1)
  mov T,C
  mask(T,1)
  shrq(C,1)
  jz(E,3f)
  jz(T,1b)
2:
  byte(f,A,0)
  cmp F,32
  lo 6f
  plus(A,1)
  cmp F,126
  ne 2b
  jump 1b
3:
  jnz(T,7f)
4:
  // Every other category has the last form.
  mov A,B
  mov E,B
5:
  byte(f,E,0)
  cmp F,32
  lo 8f
  plus(E,1)
  cmp F,126
  ne 5b
  mov A,E
  jump 5b
6:
  mov A,B
7:
  mov E,A
71:
  byte(f,E,0)
  cmp F,32
  lo 8f
  cmp F,126
  eq 8f
  plus(E,1)
  jump 71b
8:
  ret

// Skip the name for DisplayNames.
// In: A = raw line
// Out: A = raw forms, E = end of the name or zero without one
// Clobbers: C
// Preserves: B, D, F, G, H, T, P, K, J, S, R
Lcurrency_forms:
  mov E,A
1:
  byte(c,E,0)
  cmp C,9
  eq 2f
  plus(E,1)
  cmp C,32
  hs 1b
  imm(E,0)
  ret
2:
  mov A,E
  plus(A,1)
  ret

// In: A = raw line, B = shape and plural forms of the block
// Out: A = raw name for DisplayNames
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lcurrency_display:
  entry
  keep(K,K)
  mov K,B
  mov G,A
  invoke(Lcurrency_forms)
  jnz(E,1f)
  // The category without a form of its own takes the last one.
  imm(E,PLURAL_ONE)
  invoke(Lcurrency_form)
  mov G,A
1:
  ld(D,S,HEAP)
  mov A,D
  minus(E,G)
  mov F,E
  invoke(Lcurrency_space)
2:
  byte(c,G,0)
  put(c,D,0)
  plus(G,1)
  plus(D,1)
  minus(F,1)
  jnz(F,2b)
  put(f,D,0)
  plus(D,1)
  st(D,S,HEAP)
  invoke(Lpool_string)
  take(K,B)
  leave

// Make sure that a name fits after D. Clobbers E.
Lcurrency_space:
  calendar_const E,(SCRIPT_BYTES-1024)
  plus(E,S)
  cmp D,E
  hi Lthrow_limit
  ret

// Build the text around the number for each plural category, in the order of
// PLURAL_*. An @ stands for the number after a name.
// In: R = formatter
// Out: slots 464 and 496 = texts and plural rule, if names are asked for
// Clobbers: A, B, C, D, E, F, H, T
// Preserves: G, P, K, J, S, R
Lintl_currency_names:
  entry
  ld(C,R,INTL_currencyDisplay)
  untag C
  ld16(c,C,2)
  // The other values differ from "name" at its third letter.
  imm(B,0x656d)
  cmp C,B
  ne 9f
  keep(G,G)
  keep(P,K)
  invoke(Lintl_plural_rule)
  byte(a,A,0)
  minus(A,1)
  shlq(A,3)
  addr(B,Lintl_plural_rules)
  plus(A,B)
  st(A,R,496)
  ld(A,R,INTL_currency)
  untag A
  invoke(Lcurrency_line)
  mov K,B
  jnz(A,1f)
  ld(A,R,INTL_currency)
  untag A
1:
  invoke(Lcurrency_forms)
  mov P,A
  ld(D,S,HEAP)
  invoke(Lcurrency_space)
  keep(D,D)
  imm(H,0)
2:
  mov G,K
  shrq(G,5)
  cmp G,SHAPE_MIXED
  ne 3f
  imm(G,2)
  cmp H,PLURAL_ONE
  ne 3f
  imm(G,0)
3:
  shlq(G,3)
  addr(A,Lcurrency_shapes)
  plus(G,A)
  invoke(Lcurrency_affix)
  mov A,P
  mov E,H
  invoke(Lcurrency_form)
4:
  cmp A,E
  hs 5f
  byte(c,A,0)
  put(c,D,0)
  plus(A,1)
  plus(D,1)
  jump 4b
5:
  plus(G,4)
  invoke(Lcurrency_affix)
  imm(C,126)
  put(c,D,0)
  plus(D,1)
  plus(H,1)
  cmp H,PLURAL_MANY
  ls 2b
  imm(C,0)
  put(c,D,-1)
  st(D,S,HEAP)
  take(A,D)
  invoke(Lpool_string)
  imm(B,StrTag)
  bits(A,B)
  st(A,R,464)
  take(P,K)
  take(G,T)
9:
  leave

// Copy up to three bytes from G to D. Clobbers A and C.
Lcurrency_affix:
  mov A,G
1:
  byte(c,A,0)
  jz(C,2f)
  put(c,D,0)
  plus(A,1)
  plus(D,1)
  jump 1b
2:
  ret

// Four bytes before and four after a name for each shape.
Lcurrency_shapes:
  .ascii " \0\0\0\0\0\0\0", "\0\0\0\0\0\0\0\0", "\0\0\0\0 @\0\0", "\0\0\0\0@\0\0\0"
  .byte 0xc2,0xa0,0,0,0,0,0,0
  .quad 0
  .byte 0xe2,0x80,0xaf,0,0,0,0,0
.p2align 2
