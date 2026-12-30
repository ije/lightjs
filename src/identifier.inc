// Search a sorted list of transitions between Unicode identifier classes.
Lidentifier_class:
  addr(E,Lidentifier_ranges)
  addr(F,Lidentifier_end)
  mov T,A
  shlq(T,2)
  plus(T,3)
1:
  mov G,F
  minus(G,E)
  cmp G,4
  eq 2f
  shrq(G,1)
  mask(G,-4)
  plus(G,E)
  ld(B,G,0)
  low32 B
  cmp B,T
  hi 3f
  mov E,G
  jump 1b
3:
  mov F,G
  jump 1b
2:
  ld(B,E,0)
  mask(B,3)
  ret

// Search symbol records B..A for the identifier C..T.
Lfind_span:
  mov D,T
  minus(D,C)
1:
  cmp A,B
  ls 4f
  minus(A,40)
  ld(E,A,8)
  cmp D,E
  ne 1b
  ld(F,A,0)
  mov G,C
2:
  byte(e,F,0)
  byte(h,G,0)
  cmp E,H
  ne 1b
  plus(F,1)
  plus(G,1)
  cmp G,T
  lo 2b
  ret
4:
  imm(A,0)
  ret

// Find the newest global variable with a name.
// In: A = end of the records to search, none of which may go away before
//   the run ends, B = 1 for let and const only, C..T = name
// Out: A = record or 0
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lfind_global:
  entry
  mov R,S
  plus_far R,SYMBOLS
  // The end is zero while no module has its base yet.
  cmp A,R
  ls 10f
  minus(A,R)
  shrq(A,3)
  calendar_const D,0xcccd
  product A,D
  shrq(A,18)
  keep(B,A)
  keep(C,T)
  mov D,S
  plus(D,CACHE_PAGE)
  ld(E,D,NAMES_INDEXED-CACHE_PAGE)
  cmp E,A
  hs 3f
  st(A,D,NAMES_INDEXED-CACHE_PAGE)
1:
  mov D,E
  calendar_mul D,40
  plus(D,R)
  ld(C,D,0)
  ld(T,D,8)
  plus(T,C)
  invoke(Lname_bucket)
  ld32(b,G,0)
  invoke(Lname_link)
  st32(b,H,0)
  plus(E,1)
  st32(e,G,0)
  cmp E,A
  lo 1b
  ld(C,SP,0)
  ld(T,SP,8)
3:
  invoke(Lname_bucket)
  ld32(e,G,0)
4:
  jz(E,8f)
  minus(E,1)
  ld(A,SP,24)
  cmp E,A
  hs 7f
  mov F,E
  calendar_mul F,40
  plus(F,R)
  ld(C,SP,0)
  ld(T,SP,8)
  minus(T,C)
  ld(D,F,8)
  cmp D,T
  ne 7f
  ld(D,F,0)
5:
  byte(a,D,0)
  byte(b,C,0)
  cmp A,B
  ne 7f
  plus(D,1)
  plus(C,1)
  minus(T,1)
  jnz(T,5b)
  mov A,F
  ld(B,SP,16)
  jz(B,9f)
  ld(D,F,16)
  minus(D,Let)
  cmp D,1
  ls 9f
7:
  invoke(Lname_link)
  ld32(e,H,0)
  jump 4b
8:
  imm(A,0)
9:
  plus(SP,32)
  leave
10:
  imm(A,0)
  leave

// G = address of the bucket of the name C..T. Clobbers B, C and H.
Lname_bucket:
  imm(G,0)
1:
  byte(b,C,0)
  mov H,G
  shlq(H,5)
  plus(G,H)
  plus(G,B)
  plus(C,1)
  cmp C,T
  lo 1b
  mov H,G
  shrq(H,15)
  xorq(G,H)
  mask(G,NAME_BUCKETS-1)
  shlq(G,2)
  plus(G,S)
  plus_far G,NAME_HEADS
  ret

// H = address of the link of record E.
Lname_link:
  mov H,E
  shlq(H,2)
  plus(H,S)
  plus_far H,NAME_CHAIN
  ret

// Intern the identifier spanning C..F. A returns the owned name and
// B its size including the terminator.
// In: A = 1 to keep a new name for later evals or 0, C = first byte, F = end
// Out: A = owned name, B = size with the terminator
// Clobbers: C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lintern_name:
#ifdef __aarch64__
  mov x11,A
  ldr A,[S,HEAP]
  add A,A,STR_HEAD
  mov B,A
  add D,S,SCRIPT_SIZE
  mov H,0
1:
  cmp B,D
  hs Lthrow_limit
  ldrb we,[C],1
  add H,H,H,lsl 5
  add H,H,E
  strb we,[B],1
  cmp C,F
  lo 1b
  cmp B,D
  hs Lthrow_limit
  strb wzr,[B],1
  // A lazy script body still allocates among the permanent keys.
  ldr D,[S,HEAP_START]
  cmp D,0
  ccmp A,D,0,NE
  cset x12,HS
  entry
  bl Lkey_slot
  take(R,x30)
  cbnz D,5f
  cbnz x12,2f
  cbz x10,4f
  str A,[x10]
  b 4f
2:
  // Keep a new name of eval code among the permanent keys, so that its
  // properties can use shapes and later evals share it.
  cbz x11,3f
  cbz x10,3f
  sub E,B,A
  keep(E,x30)
  mov G,EVAL_NAMES
  bl Lname_save
  take(E,x30)
  cbz D,3f
  mov B,E
  mov A,D
  ret
3:
  // Share other names only within this compilation.
  ldr T,[S,MEMBER_TABLE]
  sub T,T,EVAL_KEYS_OFFSET
  ldr x9,[T,-8]
  eor H,H,H,lsr 13
  and H,H,1023
  add T,T,H,lsl 4
  ldp D,E,[T]
  cmp E,x9
  ne 3f
  mov C,A
  mov F,D
2:
  ldrb we,[C],1
  ldrb wg,[F],1
  cmp E,G
  ne 3f
  cbnz E,2b
  b 5f
3:
  str B,[S,HEAP]
  sub B,B,A
  keep(T,x30)
  keep(B,x9)
  bl Ltext_own
  take(B,x9)
  take(T,x30)
  stp A,x9,[T]
  ret
4:
  str B,[S,HEAP]
  sub B,B,A
  keep(B,x30)
  bl Ltext_seal
  take(B,x30)
  ret
5:
  sub B,B,A
  mov A,D
  ret
#else
  entry
  ld(A,S,HEAP)
  plus(A,STR_HEAD)
  mov B,A
  mov D,S
  plus(D,SCRIPT_SIZE)
  imm(H,0)
1:
  cmp B,D
  hs Lthrow_limit
  byte(e,C,0)
  mov G,H
  shlq(H,5)
  plus(H,G)
  plus(H,E)
  put(e,B,0)
  plus(B,1)
  plus(C,1)
  cmp C,F
  lo 1b
  cmp B,D
  hs Lthrow_limit
  imm(E,0)
  put(e,B,0)
  plus(B,1)
  // Share keys in both eager and deferred parts of the script.
  ld(D,S,HEAP_START)
  cmp D,0
  eq 51f
  cmp A,D
  hs 7f
51:
  invoke(Lkey_slot)
  cmp D,0
  eq 6f
  minus(B,A)
  mov A,D
  leave
6:
  cmp H,KEY_SLOTS
  eq 5f
  mov [S+H*8+KEY_CACHE],A
5:
  st(B,S,HEAP)
  minus(B,A)
  keep(B,B)
  invoke(Ltext_seal)
  take(B,C)
  leave
7:
  st(B,S,HEAP)
  minus(B,A)
  keep(B,B)
  invoke(Ltext_own)
  take(B,C)
  leave
#endif

// Let the blocks of eval code own text that its compilation just built, so
// that the collector can free both. Other late code uses the linear heap.
// Once the code needs a second block, short text shares cells.
// In: A = raw text at the end of the linear heap with STR_HEAD bytes before it
// Out: A = owned text with its counts
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Ltext_own:
  ld(B,S,EVAL_BLOCK)
  jz(B,Ltext_seal)
  entry
  invoke(Ltext_seal)
  minus(A,STR_HEAD)
  ld(B,S,EVAL_BLOCK)
  cmp B,-1
  eq 3f
  ld(B,B,0)
  jz(B,3f)
  ld(C,S,HEAP)
  minus(C,A)
  cmp C,EVAL_TEXT_MAX
  hi 3f
  ld(B,S,EVAL_TEXT)
  plus(C,7)
  mask(C,-8)
  mov D,B
  plus(D,C)
  ld(E,S,EVAL_TEXT_END)
  cmp D,E
  ls 1f
  keep(A,C)
  imm(C,EVAL_TEXT_BYTES)
  invoke(Lallocate_text)
  ld(A,SP,0)
  // A full pool gives linear memory after the text. Leave the text there.
  cmp C,A
  hi 2f
  st(C,S,EVAL_TEXT)
  mov A,C
  plus(C,EVAL_TEXT_BYTES)
  st(C,S,EVAL_TEXT_END)
  invoke(Lgen_keep)
  imm(B,0)
  imm(C,EVAL_TEXT_BYTES)
  system(memset)
  take(A,C)
  ld(B,S,EVAL_TEXT)
1:
  st(A,S,HEAP)
  mov D,B
  plus(D,C)
  st(D,S,EVAL_TEXT)
  mov D,A
  mov A,B
  mov B,D
  system(memcpy)
  plus(A,STR_HEAD)
  leave
2:
  st(C,S,HEAP)
  take(A,C)
  plus(A,STR_HEAD)
  leave
3:
  invoke(Lpool_bytes)
  plus(A,STR_HEAD)
  invoke(Lgen_keep)
  leave

#ifdef __aarch64__
// In: A = text, E = its size with the terminator, G = limit of names,
//     x10 = slot in the key table
// Out: D = permanent copy, or zero if there is no room
// Clobbers: C, F, G, x9
Lname_save:
  // The area opens once the first script is compiled.
  ldr C,[S,NAME_AREA]
  cbz C,1f
  add C,C,NAME_AREA_NEXT
  ldp D,x9,[C]
  cmp E,64
  ccmp x9,G,2,LS
  hs 1f
  add D,D,STR_HEAD
  add F,D,E
  add F,F,7
  and F,F,-8
  ldr G,[S,HEAP_START]
  cmp F,G
  hi 1f
  add x9,x9,1
  stp F,x9,[C]
  str D,[x10]
  mov C,0
2:
  ldrb wg,[A,C]
  strb wg,[D,C]
  add C,C,1
  cmp C,E
  lo 2b
  keep(A,x30)
  keep(B,D)
  mov A,D
  bl Ltext_seal
  take(B,D)
  take(A,x30)
  ret
1:
  mov D,0
  ret

// Look up a short run-time key among the compiled names. Index keys sort
// first, so they stay out of shapes.
// In: B = raw key
// Out: D = permanent name or zero, G = size of a key that can have one,
//      or zero, x10 = its slot in the table
// Clobbers: E, F, H, T, x9, x16, x17
// Preserves: A, B, C
Lfind_name:
  mov D,0
  mov G,0
  cmp B,JS_TAG
  hs 3f
  ldrb wf,[B]
  sub F,F,48
  cmp F,9
  ls 3f
  mov H,0
1:
  ldrb wf,[B,G]
  add G,G,1
  cbz F,2f
  add H,H,H,lsl 5
  add H,H,F
  cmp G,64
  lo 1b
  mov G,0
3:
  ret
2:
  keep(A,x30)
  keep(C,G)
  mov A,B
  bl Lkey_slot
  take(C,G)
  take(A,x30)
  ret

// Find the compiled name with the bytes of a run-time key, as caches hold only
// compiled names. A key that comes once costs no hash. A row without a name can
// be out of date, so NE only means that the full path has to compare the text.
// In: x9 = raw key that is not a compiled name. The member table exists.
// Out: EQ with x9 = compiled name, or NE
// Clobbers: x9, x11, x13, x14 and flags
// Preserves: all others
Lrow_name:
  name_row x11,x9,x13
  ldp x13,x14,[x11]
  cmp x13,x9
  ne 1f
  ldr w13,[S,REGEXP_EPOCH]
  cmp x13,x14,lsr 32
  ne 1f
  cmp w14,NAME_NONE
  eq 3f
  lo 4f
  add x9,S,w14,uxtw
  cmp S,S
  ret
1:
  // Only sealed text of the pool keeps its bytes until the next collection.
  ldr x13,[S,POOL_START]
  ldr x14,[S,POOL_FRESH]
  cmp x9,x13
  ccmp x9,x14,2,HS
  hs 3f
  ldr x13,[S,APPEND_OPEN]
  and x13,x13,0xffffffffffff
  cmp x13,x9
  eq 3f
  ldr w14,[S,REGEXP_EPOCH]
  lsl x14,x14,32
  stp x9,x14,[x11]
3:
  cmp S,0
  ret
4:
  stp x0,x1,[sp,-128]!
  stp x2,x3,[sp,16]
  stp x4,x5,[sp,32]
  stp x6,x7,[sp,48]
  stp x8,x30,[sp,64]
  stp x9,x10,[sp,80]
  stp x11,x12,[sp,96]
  stp x16,x17,[sp,112]
  mov B,x9
  bl Lfind_name
  mov F,NAME_NONE
  cbz D,5f
  permanent_name D,E
  hs 5f
  str D,[sp,80]
  sub F,D,S
5:
  ldr x11,[sp,96]
  str wf,[x11,8]
  cmp F,NAME_NONE
  cset w13,EQ
  ldp x2,x3,[sp,16]
  ldp x4,x5,[sp,32]
  ldp x6,x7,[sp,48]
  ldp x8,x30,[sp,64]
  ldp x9,x10,[sp,80]
  ldp x11,x12,[sp,96]
  ldp x16,x17,[sp,112]
  ldp x0,x1,[sp],128
  cmp w13,0
  ret

// Share a short run-time key with the compiled names.
// In: B = raw key
// Out: B = permanent name, or zero
// Clobbers: F, G, H, T, x9, x10, x16, x17
// Preserves: A, C, D, E
Lintern_key:
  entry
  keep(A,C)
  keep(D,E)
  bl Lfind_name
  cbnz D,1f
  cbz G,1f
  cbz x10,1f
  mov A,B
  mov E,G
  mov G,RUNTIME_NAMES
  bl Lname_save
  // Its row can say that there is no name.
  ldr x9,[S,MEMBER_TABLE]
  cbz x9,1f
  name_row x9,B,x10
  str xzr,[x9]
1:
  mov B,D
  take(D,E)
  take(A,C)
  leave
#endif

// Probe the same table for source identifiers and parsed JSON keys.
// Lintern_name can fill an empty slot.
Lkey_slot:
#ifdef __aarch64__
  add T,S,KEY_CACHE
  eor H,H,H,lsr 13
  mov x17,H
  mov x16,KEY_SLOTS-1
0:
  mov x9,16
1:
  and H,H,x16
  add x10,T,H,lsl 3
  ldr D,[x10]
  cbz D,4f
#else
  mov T,H
  shr T,13
  xor H,T
  mov T,16
1:
  and H,KEY_SLOTS-1
  mov D,[S+H*8+KEY_CACHE]
  test D,D
  jz 4f
#endif
  mov C,A
  mov F,D
2:
#ifdef __aarch64__
  ldrb we,[C],1
  ldrb wg,[F],1
#else
  byte(e,C,0)
  byte(g,F,0)
  plus(C,1)
  plus(F,1)
#endif
  cmp E,G
  ne 3f
#ifdef __aarch64__
  cbnz E,2b
#else
  test E,E
  jnz 2b
#endif
  ret
3:
#ifdef __aarch64__
  add H,H,1
  subs x9,x9,1
  ne 1b
  // Go on in the larger table, or make it larger.
  add x9,S,KEY_CACHE
  cmp T,x9
  ldr x16,[S,KEY_COUNT]
  ne 5f
  cbnz x16,6f
  mov x16,KEY_MORE_FIRST
  str x16,[S,KEY_COUNT]
6:
  mov T,S
  plus_far T,KEY_MORE
  add T,T,x16,lsl 3
  sub x16,x16,1
  // Similar names have hashes in a row, which would fill 16 slots early.
  mov x9,KEY_MIX
  mul H,x17,x9
  lsr H,H,5
  b 0b
5:
  cmp x16,KEY_MORE_SLOTS/2
  lo 7f
  mov D,0
  mov x10,0
  ret
7:
  stp A,B,[SP,-32]!
  stp x17,x30,[SP,16]
  mov A,S
  plus_far A,KEY_MORE
  lsl B,x16,4
  add B,B,A
  mov x17,KEY_MIX
8:
  // Move the keys from the slots at x9 to B.
  add T,A,x16,lsl 4
  ldr x9,[S,KEY_COUNT]
  add x9,A,x9,lsl 3
  lsl x16,x16,1
  sub F,x16,1
9:
  ldr D,[x9],8
  cbz D,13f
  mov C,D
  mov H,0
10:
  ldrb we,[C],1
  cbz E,11f
  add H,H,H,lsl 5
  add H,H,E
  b 10b
11:
  eor H,H,H,lsr 13
  mul H,H,x17
  lsr H,H,5
  mov x10,16
12:
  and H,H,F
  ldr G,[T,H,lsl 3]
  cbz G,14f
  add H,H,1
  subs x10,x10,1
  ne 12b
  cmp x16,KEY_MORE_SLOTS/2
  lo 8b
  b 13f
14:
  str D,[T,H,lsl 3]
13:
  cmp x9,B
  lo 9b
  str x16,[S,KEY_COUNT]
  ldp x17,x30,[SP,16]
  ldp A,B,[SP],32
  b 6b
#else
  inc H
  dec T
  jnz 1b
  mov H,KEY_SLOTS
  xor D,D
#endif
4:
  ret
