// The writer keeps its cursor in P and the end of the buffer, less room for
// a short item, in K. User code finds the globals through P, see
// json_runtime. The buffer grows geometrically. Callbacks can allocate
// between writes, so it moves if it is no longer at the heap frontier.
#define JS_REPLACER 0
#define JS_LIST 8
#define JS_BASE 16
#define JS_LIMIT 24
#define JS_PARENT 32
#define JS_DEPTH 40
// Facts that hold while the heads and kinds of the prototypes are the same:
// the root prototype and one prototype of objects and of arrays lack toJSON.
#define JS_ROOT 48
#define JS_PROTOS 56  // prototype, head and kind
// Shapes without a toJSON key. Bit 0 marks one that may have index keys.
#define JS_SHAPES 104
#define JS_GAP 168  // bytes of indentation text
#define JS_GAP_TEXT 176
#define JS_CURSOR 208
#define JS_SEEN 216  // table of the open objects, or zero
#define JS_SIZE 224
#define JS_SLACK 64
#define JS_FRAME JS_SIZE+24  // K of the caller, saved above the state

#define ITEM_OBJECT 0
#define ITEM_PARENT 8
#define ITEM_LIST 16   // nonzero for an array
#define ITEM_KEYS 24   // tagged or raw strings
#define ITEM_COUNT 32
#define ITEM_INDEX 40
#define ITEM_WROTE 48
#define ITEM_KEY 56
#define ITEM_VALUE 64
#define ITEM_KIND 72   // layout for direct reads, or zero
#define ITEM_NEXT 80   // layout of the value
#define ITEM_CHAIN 88  // next open object in the same bucket of JS_SEEN
#define ITEM_SIZE 96
// Compare each value with all open objects up to this depth, then use a table.
#define JSON_NEAR 32
#define JSON_BUCKETS 256
// Each item takes two bytes at least.
#define JSON_MAX_ITEMS (SCRIPT_BYTES/2)
// The heap has room for so many elements outside the dense part of an array.
#define JSON_MAX_SPARSE (SCRIPT_BYTES/PROP_SIZE)
#define JSON_GENERIC 0
#define JSON_ARRAY 1
#define JSON_KEYED 2   // no toJSON, but the keys need the general order

// Make room for A more bytes besides the slack.
// In: A = bytes, P = cursor, K = limit, J = state
// Out: P, K
// Clobbers: A-H, T
// Preserves: J, S, R
Ljson_reserve:
  mov D,P
  plus(D,A)
  cmp D,K
  hi Ljson_extend
  ret
Ljson_grow:
  imm(A,0)
Ljson_extend:
  ld(B,J,JS_BASE)
  mov C,P
  minus(C,B)
  plus(A,C)
  plus(A,JS_SLACK)
  mov E,K
  plus(E,JS_SLACK)
  mov F,E
  minus(F,B)
  plus(F,JS_SLACK)
  shlq(F,1)
  cmp F,A
  hs 2f
  mov F,A
2:
  ld(G,S,HEAP)
  cmp E,G
  ne 3f
  mov G,B
3:
  plus(F,G)
  mov H,S
  plus(H,SCRIPT_SIZE)
  cmp F,H
  hi Ljson_overflow
  st(F,S,HEAP)
  st(F,J,JS_LIMIT)
  st(G,J,JS_BASE)
  mov K,F
  minus(K,JS_SLACK)
  mov P,G
  plus(P,C)
  cmp B,G
  eq 4f
  cmp C,0
  eq 4f
  entry
  mov A,G
  system(memcpy)
  leave
4:
  ret

.macro json_room
  cmp P,K
  ls 990f
  invoke(Ljson_grow)
990:
.endm
.macro json_room_kept a,b
  cmp P,K
  ls 990f
  keep(\a,\b)
  invoke(Ljson_grow)
  take(\a,\b)
990:
.endm
.macro json_put char
  imm(E,\char)
  put(e,P,0)
  plus(P,1)
.endm

// Give the engine its globals and frame, which user code and errors need.
.macro json_leave
  mov P,S
  plus(P,GLOBALS)
  ld(K,J,JS_FRAME)
.endm
// Call a routine that can run user code or throw.
.macro json_runtime routine
  st(P,J,JS_CURSOR)
  json_leave
  invoke(\routine)
  ld(P,J,JS_CURSOR)
  ld(K,J,JS_LIMIT)
  minus(K,JS_SLACK)
.endm
Ljson_circular:
  json_leave
  jump Lthrow_circular
Ljson_overflow:
  json_leave
  jump Lthrow_limit

// Find the bucket of open objects for a value in the table at \table.
.macro json_bucket dst,value,table,tmp
  mov \dst,\value
  shrq(\dst,4)
  mov \tmp,\value
  shrq(\tmp,12)
  xorq(\dst,\tmp)
  mask(\dst,JSON_BUCKETS-1)
  shlq(\dst,3)
  plus(\dst,\table)
.endm

// Move the list of open objects into a table at E.
// In: D = innermost item, E = memory for JSON_BUCKETS words
// Out: JS_SEEN
// Clobbers: C, D, F, G, H
// Preserves: A, B, E, T, P, K, J, S, R
Ljson_seen:
  st(E,J,JS_SEEN)
  mov C,E
  plus(E,JSON_BUCKETS*8)
  imm(F,0)
1:
  st(F,C,0)
  plus(C,8)
  cmp C,E
  lo 1b
  minus(E,JSON_BUCKETS*8)
2:
  ld(F,D,ITEM_OBJECT)
  json_bucket C,F,E,G
  ld(H,C,0)
  st(H,D,ITEM_CHAIN)
  st(D,C,0)
  ld(D,D,ITEM_PARENT)
  jnz(D,2b)
  ret

Ljson_indent:
  ld(A,J,JS_GAP)
  cmp A,0
  ne 1f
  ret
1:
  entry
  mov R,A
  ld(B,J,JS_DEPTH)
#ifdef __aarch64__
  mul A,A,B
#else
  imul A,B
#endif
  invoke(Ljson_reserve)
  json_put 10
  ld(B,J,JS_DEPTH)
#ifdef __aarch64__
  ldp q0,q1,[J,JS_GAP_TEXT]
#else
  movdqu xmm0,[J+JS_GAP_TEXT]
  movdqu xmm1,[J+JS_GAP_TEXT+16]
#endif
  byte(a,J,JS_GAP_TEXT)
  cmp A,SURROGATE_LEAD
  eq 4f
2:
  cmp B,0
  eq 3f
#ifdef __aarch64__
  stp q0,q1,[P]
#else
  movdqu [P],xmm0
  movdqu [P+16],xmm1
#endif
  plus(P,R)
  minus(B,1)
  jump 2b
3:
  leave
4:
  // The surrogates at the ends of two copies can form a pair.
  mov H,B
  mov F,R
  mov R,P
5:
  jz(H,3b)
  mov T,J
  plus(T,JS_GAP_TEXT+1)
  surrogate_tail T
  mov D,P
  mov C,K
  plus(C,JS_SLACK)
  invoke(Lencode_utf8)
  mov P,D
  mov C,F
  minus(C,3)
6:
  jz(C,7f)
  byte(a,T,0)
  put(a,P,0)
  plus(T,1)
  plus(P,1)
  minus(C,1)
  jump 6b
7:
  minus(H,1)
  jump 5b

Ljson_hex: .ascii "0123456789abcdef"
  js_text Ljson_spaces,"          "
.p2align 2
// Write a string with quotes and escapes.
// In: A = raw or tagged string, P = cursor, K = limit, J = state
// Out: P, K
// Clobbers: A-H, T
// Preserves: J, S, R
Ljson_quote:
  entry
  if_rope A,9f
1:
  untag A
  mov R,A
  json_room
  json_put 34
  jump Ljson_quote_blocks
9:
  json_runtime Lflatten
  jump 1b
Ljson_quote_blocks:
  addr(H,Ljson_special)
  json_block_load H
1:
  // Copy 16 bytes and step over those that need no escape.
  cmp P,K
  hi 8f
  mov F,R
  mask(F,4095)
  cmp F,4096-JSON_BLOCK
  hi 12f
  json_block R,P,F,H,11f
  plus(R,F)
  plus(P,F)
  jump 12f
11:
  plus(R,16)
  plus(P,16)
  jump 1b
12:
  cmp P,K
  hi 8f
  byte(a,R,0)
  plus(R,1)
  cmp A,0
  eq 9f
  cmp A,34
  eq 4f
  cmp A,92
  eq 4f
  cmp A,32
  lo 3f
  cmp A,192
  ne 2f
  plus(R,1)
  imm(A,0)
  jump 6f
2:
  cmp A,237
  ne 5f
  byte(b,R,0)
  cmp B,160
  lo 5f
  // Isolated UTF-16 surrogate; paired code units use four-byte UTF-8.
  byte(a,R,1)
  plus(R,2)
  mask(A,63)
  mask(B,63)
  shlq(B,6)
  bits(A,B)
  imm(B,0xd000)
  bits(A,B)
  jump 6f
3:
  addr(B,Ljson_decoded)
  plus(B,3)
  imm(E,5)
3:
  byte(f,B,0)
  cmp F,A
  eq 3f
  plus(B,1)
  minus(E,1)
  cmp E,0
  ne 3b
  jump 6f
3:
  byte(a,B,-8)
4:
  imm(E,92)
  put(e,P,0)
  plus(P,1)
5:
  put(a,P,0)
  plus(P,1)
  // Escapes often come in groups. Return to blocks at a multiple of 16.
  mov F,R
  mask(F,15)
  jnz(F,12b)
  jump 1b
6:
  imm(E,92)
  put(e,P,0)
  imm(E,117)
  put(e,P,1)
  plus(P,2)
  addr(B,Ljson_hex)
  imm(E,4)
7:
  mov F,A
  shrq(F,12)
  mask(F,15)
  plus(F,B)
  byte(f,F,0)
  put(f,P,0)
  plus(P,1)
  shlq(A,4)
  minus(E,1)
  cmp E,0
  ne 7b
  jump 12b
9:
  imm(E,34)
  put(e,P,0)
  plus(P,1)
  leave
8:
  invoke(Ljson_grow)
  jump Ljson_quote_blocks

// Replacer entries and space accept strings, numbers and their wrappers.
// B is nonzero only when coercing a numeric space argument.
Ljson_option:
  entry
  mov R,B
  mov C,A
  imm(B,BoxTag)
  cmp A,B
  lo 4f
  imm(B,FnTag)
  cmp A,B
  hs Lreturn_undefined
  untag C
  ld(C,C,BOX_VALUE)
1:
  imm(B,Tag)
  cmp C,B
  hs 2f
  cmp R,0
  eq 3f
  invoke(Lto_number)
  leave
2:
  imm(B,StrTag)
  cmp C,B
  lo Lreturn_undefined
  imm(B,ArrTag)
  cmp C,B
  hs Lreturn_undefined
3:
  imm(B,2)
  invoke(Lto_primitive)
  invoke(Lis_symbol)
  eq Lthrow_symbol_string
  jump Lbox_text
  // String.prototype has [[StringData]].
4:
  imm(B,ObjTag)
  cmp A,B
  lo 1b
  mov B,A
  untag B
  ld(B,B,8)
  cmp B,StringProto
  ne 1b
  jump 3b

Ljson_replacer:
  entry
  invoke(Lcallable)
  ne 1f
  st(A,J,JS_REPLACER)
  leave
1:
  imm(B,ArrTag)
  cmp A,B
  lo 5f
  mov R,A
  imm(C,ArrayIs)
  invoke(Lunary)
  tagged B,3
  cmp A,B
  ne 5f
  imm(C,91)
  invoke(Lunary)
  st(A,J,JS_LIST)
  invoke(Lnew_object)
  keep(A,R)
  mov A,R
  invoke(Larray_length)
  imm(B,0)
2:
  cmp B,A
  hs 4f
  keep(B,A)
  mov A,B
  invoke(Llength_number_value)
  mov B,R
  imm(C,At)
  invoke(Lbinary)
  imm(B,0)
  invoke(Ljson_option)
  imm(B,Tag)
  cmp A,B
  eq 3f
  // The list has flat keys.
  invoke(Lflatten)
  ld(C,SP,16)
  mov B,A
  invoke(Lfind_own)
  cmp D,0
  ne 3f
  invoke(Ladd_property)
  ld(B,J,JS_LIST)
  imm(C,91)
  invoke(Lbinary)
3:
  take(B,A)
  plus(B,1)
  jump 2b
4:
  plus(SP,16)
5:
  leave

Ljson_gap:
  entry
  imm(B,1)
  invoke(Ljson_option)
  imm(B,Tag)
  cmp A,B
  eq 3f
  hi 1f
  invoke(Larray_integer)
  cmp A,0
  negv 3f
  eq 3f
  cmp A,10
  ls 2f
  imm(A,10)
2:
  addr(B,Ljson_spaces)
  jump 4f
1:
  invoke(Lstring_units)
  cmp B,0
  eq 3f
  cmp B,10
  ls 2f
  imm(B,10)
2:
  invoke(Lstring_text)
  untag A
  mov R,A
  system(strlen)
  mov B,R
4:
  st(A,J,JS_GAP)
  mov C,A
  mov A,J
  plus(A,JS_GAP_TEXT)
  system(memcpy)
3:
  leave

// For a dense element without a replacer, only toJSON needs the index text.
Ljson_element:
  entry
  keep(C,A)
  mov R,SP
  mov A,C
  jump Ljson_to

// SerializeJSONProperty before cycle checks. The replacer sees the value
// returned by toJSON and is called with the original holder as receiver.
Ljson_convert:
  entry
  keep(A,B)
  mov R,SP
  mov A,B
  ld(B,R,0)
  imm(C,At)
  invoke(Lbinary)
Ljson_got:
  imm(B,ArrTag)
  cmp A,B
  hs Ljson_to
  big_test A,B
  eq Ljson_to
  invoke(Lcallable)
  ne 2f
Ljson_to:
  keep(A,R)
  mov B,A
  addr(A,Ljson_to_key)
  imm(C,StrTag)
  bits(A,C)
  imm(C,At)
  invoke(Lbinary)
  invoke(Lcallable)
  mov C,A
  take(A,R)
  ne 2f
  keep(C,A)
  ld(A,R,8)
  imm(B,Tag)
  cmp A,B
  hs 1f
  invoke(Ljson_index)
1:
  keep(A,A)
  mov B,SP
  imm(A,1)
  invoke(Ldispatch)
  plus(SP,32)
2:
  ld(B,J,JS_REPLACER)
  cmp B,0
  eq 3f
  ld(C,R,0)
  keep(B,C)
  ld(C,R,8)
  keep(C,C)
  keep(A,A)
  mov B,SP
  imm(A,2)
  invoke(Ldispatch)
  plus(SP,48)
3:
  plus(SP,16)
  imm(B,BoxTag)
  cmp A,B
  lo 5f
  imm(B,FnTag)
  cmp A,B
  hs Lreturn_undefined
  mov C,A
  untag C
  ld(C,C,BOX_VALUE)
  imm(B,Tag)
  cmp C,B
  hs 4f
  invoke(Lto_number)
  leave
4:
  plus(B,3)
  cmp C,B
  ls 4f
  big_test C,B
  eq Lthrow_bigint_json
  imm(B,StrTag)
  cmp C,B
  lo 6f
  imm(B,0)
  invoke(Ljson_option)
  leave
4:
  mov A,C
  leave
5:
  imm(B,ObjTag)
  cmp A,B
  lo 7f
  mov B,A
  untag B
  ld(B,B,8)
  cmp B,FnPrototype
  eq Lreturn_undefined
  cmp B,HostDDA
  eq Lreturn_undefined
  cmp B,StringProto
  ne 6f
  imm(B,0)
  invoke(Ljson_option)
  leave
7:
  big_test A,B
  eq Lthrow_bigint_json
  invoke(Lis_symbol)
  eq Lreturn_undefined
  invoke(Lcallable)
  eq Lreturn_undefined
6:
  leave

// Look for toJSON and a layout with direct reads. Every fact is checked
// against words that any added property changes, so callbacks need no reset.
// In: A = value, J = state
// Out: B = JSON_GENERIC if toJSON is possible, JSON_KEYED, JSON_ARRAY or the kind word
// Clobbers: C-H, T
// Preserves: A, P, K, J, S, R
Ljson_plain:
  imm(E,ArrTag)
  cmp A,E
  lo Ljson_not_plain
  imm(E,BoxTag)
  cmp A,E
  hs Ljson_not_plain
  mov C,A
  untag C
  mov E,C
  minus(E,S)
  cmp E,SCRIPT_SIZE
  hs Ljson_not_plain
  mov G,J
  plus(G,JS_PROTOS)
  imm(E,ObjTag)
  cmp A,E
  hs 1f
  imm(E,ErrorTag)
  cmp A,E
  hs Ljson_not_plain
  ld(E,C,ARR_BACKING)
  cmp E,0
  ne Ljson_not_plain
  mov F,S
  plus(F,ARRAY_PROTO)
  imm(B,JSON_ARRAY)
  plus(G,24)
  jump 5f
1:
  object_slots E,C,1f
  jump Ljson_not_plain
1:
  ld(B,C,OBJ_KIND)
  mov E,B
  shrq(E,48)
  fold_attributes E
  compare_shape E
  ne 3f
  mov D,B
  shrq(D,1)
  mask(D,56)
  plus(D,J)
  ld(E,D,JS_SHAPES)
  xorq(E,B)
  cmp E,0
  eq 4f
  cmp E,1
  ne Ljson_learn_shape
2:
  imm(B,JSON_KEYED)
  jump 4f
3:
  mov E,B
  minus(E,INLINE_BASE)
  cmp E,INLINE_BYTES
  hi Ljson_not_plain
  entry
  keep(G,B)
  mov D,E
  addr(B,Ljson_to_key)
  invoke(Linline_find)
  take(G,B)
  cmp D,E
  ne Ljson_learn_failed
#ifdef __aarch64__
  take(R,x30)
#else
  pop R
#endif
4:
  ld(F,C,PROTO)
  untag F
5:
  // F is the first prototype and G its record.
  mov H,S
  plus(H,OBJECT_PROTO)
  cmp F,H
  eq 6f
  ld(D,G,0)
  cmp D,F
  ne Ljson_learn_proto
  ld(D,F,OBJ_HEAD)
  ld(E,G,8)
  cmp D,E
  ne Ljson_learn_proto
  ld(D,F,OBJ_KIND)
  ld(E,G,16)
  cmp D,E
  ne Ljson_learn_proto
  ld(D,F,PROTO)
  untag D
  cmp D,H
  ne Ljson_not_plain
6:
  ld(D,H,OBJ_HEAD)
  ld(E,J,JS_ROOT)
  cmp D,E
  ne Ljson_learn_root
  // A list of keys replaces the layout.
  ld(D,J,JS_LIST)
  jz(D,7f)
  cmp B,JSON_ARRAY
  eq 7f
  imm(B,JSON_KEYED)
7:
  ret
Ljson_not_plain:
  imm(B,JSON_GENERIC)
  ret

// Check the keys of shape B. A key that starts with a digit can be an index.
Ljson_learn_shape:
  mov E,S
  plus(E,CACHE_PAGE)
  ld(E,E,JSON_LAYOUT-CACHE_PAGE)
  cmp E,B
  ne 1f
  st(B,D,JS_SHAPES)
  jump 4b
1:
  entry
  mov R,D
  invoke(Ljson_rows)
  imm(H,0)
  jz(D,Ljson_learn_failed)
1:
  ld(F,E,0)
  byte(t,F,0)
  cmp T,116
  lo 2f
  eq 3f
  cmp T,ATTR_NAME
  ne 2f
  ld(F,F,ATTR_BASE)
  byte(t,F,0)
  cmp T,116
  ne 2f
3:
  byte(t,F,1)
  cmp T,111
  ne 2f
  byte(t,F,2)
  cmp T,74
  eq Ljson_learn_failed
2:
  byte(t,F,0)
  minus(T,48)
  cmp T,9
  hi 2f
  imm(H,1)
2:
  plus(E,8)
  cmp E,D
  lo 1b
  bits(H,B)
  st(H,R,JS_SHAPES)
  cmp H,B
  ne 4f
  mov E,S
  plus(E,CACHE_PAGE)
  st(B,E,JSON_LAYOUT-CACHE_PAGE)
4:
#ifdef __aarch64__
  take(R,x30)
#else
  pop R
#endif
  jump Ljson_plain
Ljson_learn_failed:
  imm(B,JSON_GENERIC)
  leave

// Lfield_rows also for a layout with attributes, without F.
Ljson_rows:
  ld(D,C,OBJ_KIND)
  if_attributes D,E,1f
  jump Lfield_rows
1:
  mov E,D
  untag E
  ld(D,E,0)
#ifdef __aarch64__
  shape_keys E,D
#endif
  plus(E,8)
  plus(D,E)
  imm(G,8)
  ret

// Read a property with a getter, then go on like Ljson_convert.
// In: A = raw key, B = tagged object with attributes
Ljson_get:
  entry
  mov R,B
  mov B,A
  key_value A
  keep(R,A)
  mov C,R
  untag C
  invoke(Lattr_any)
  ld(A,D,0)
  imm(B,Tag)
  cmp A,B
  eq 1f
  keep(A,R)
  mov B,SP
  imm(A,0)
  invoke(Ldispatch)
  plus(SP,16)
1:
  mov R,SP
  jump Ljson_got

// Accept an ordinary prototype with no own toJSON.
Ljson_learn_proto:
  mov D,F
  minus(D,S)
  cmp D,SCRIPT_SIZE
  hs Ljson_not_plain
  ld(D,F,OBJ_KIND)
  cmp D,0
  eq 1f
  cmp D,ArrayProto
  eq 1f
  shrq(D,48)
  compare_shape D
  ne Ljson_not_plain
  ld(D,F,OBJ_HEAD)
  cmp D,0
  ne Ljson_not_plain
1:
  entry
  mov R,G
  mov C,F
  addr(B,Ljson_to_key)
  invoke(Lscan_own)
  cmp D,0
  ne Ljson_learn_failed
  st(C,R,0)
  ld(D,C,OBJ_HEAD)
  st(D,R,8)
  ld(D,C,OBJ_KIND)
  st(D,R,16)
  jump 2f
Ljson_learn_root:
  entry
  mov C,H
  addr(B,Ljson_to_key)
  invoke(Lscan_own)
  cmp D,0
  ne Ljson_learn_failed
  ld(D,C,OBJ_HEAD)
  st(D,J,JS_ROOT)
2:
#ifdef __aarch64__
  take(R,x30)
#else
  pop R
#endif
  jump Ljson_plain

Ljson_words: .ascii "null\0\0\0\0null\0\0\0\0false\0\0\0true\0\0\0\0"

// Write a value that toJSON and the replacer have already changed.
// In: A = value, P = cursor, K = limit, J = state
// Out: P, K
// Clobbers: A-H, T
// Preserves: J, S, R
Ljson_write:
  entry
  invoke(Ljson_plain)
  jump Ljson_write_framed
// The same for a value that is no string, object or function.
Ljson_primitive:
  entry
  jump Ljson_write_value
// The same with B from Ljson_plain.
Ljson_write_kind:
  entry
Ljson_write_framed:
  check_stack
Ljson_write_value:
  json_room_kept A,B
  imm(C,Tag)
  mov D,A
  minus(D,C)
  cmp A,C
  lo Ljson_number_value
  cmp D,3
  ls 3f
  imm(C,StrTag)
  cmp A,C
  lo Ljson_integer
  imm(C,ArrTag)
  cmp A,C
  hs Ljson_open
  invoke(Ljson_quote)
  leave
3:
  addr(B,Ljson_words)
  mov C,D
  shlq(C,3)
  plus(B,C)
  ld(B,B,0)
  st(B,P,0)
  plus(P,4)
  cmp D,2
  ne 4f
  plus(P,1)
4:
  leave
Ljson_integer:
  // A packed element. The low half is signed.
#ifdef __aarch64__
  sxtw D,w0
  scvtf d0,D
  fmov A,d0
#else
  movsxd D,eax
  cvtsi2sd xmm0,D
  movq A,xmm0
#endif
  jump 5f
Ljson_number_value:
#ifdef __aarch64__
  fmov d0,A
  fcvtzs D,d0
  scvtf d1,D
  fmov C,d1
#else
  movq xmm0,A
  cvttsd2si D,xmm0
  cvtsi2sd xmm1,D
  movq C,xmm1
#endif
  cmp A,C
  ne 7f
5:
  // Write up to sixteen digits.
  cmp D,10
  hs 6f
  plus(D,48)
  put(d,P,0)
  plus(P,1)
  leave
6:
  imm(C,0x20000000000000)
  cmp D,C
  hs 7f
  mov A,D
  mov B,P
  plus(B,32)
  invoke(Lwrite_pairs)
  mov C,P
  plus(C,32)
  minus(C,B)
  ld(D,B,0)
  ld(E,B,8)
  st(D,P,0)
  st(E,P,8)
  plus(P,C)
  leave
7:
  mov B,A
  shlq(B,1)
  imm(C,0xffe0000000000000)
  cmp B,C
  imm(D,1)
  hs 3b
  mov B,A
  mov A,P
  invoke(Lwrite_number)
  minus(A,1)
  mov P,A
  leave

Ljson_open:
  mov C,A
  untag C
  jnz(B,1f)
  imm(E,ObjTag)
  cmp A,E
  lo 1f
  ld(E,C,OBJ_KIND)
  cmp E,JsonRaw
  ne 1f
  ld(C,C,0)
  ld(A,C,16)
  untag A
  mov R,A
  system(strlen)
  keep(A,R)
  invoke(Ljson_reserve)
  take(C,B)
  mov A,P
  plus(P,C)
  system(memcpy)
  leave
1:
  ld(E,J,JS_SEEN)
  jnz(E,3f)
  ld(E,J,JS_DEPTH)
  cmp E,JSON_NEAR
  hs 2f
  ld(D,J,JS_PARENT)
  mov E,D
1:
  jz(E,5f)
  ld(F,E,ITEM_OBJECT)
  cmp F,A
  eq Ljson_circular
  ld(E,E,ITEM_PARENT)
  jump 1b
2:
  ld(D,J,JS_PARENT)
  minus(SP,JSON_BUCKETS*8)
  mov E,SP
  mov T,C
  invoke(Ljson_seen)
  mov C,T
3:
  json_bucket F,A,E,G
  ld(D,F,0)
  mov E,D
4:
  jz(E,4f)
  ld(G,E,ITEM_OBJECT)
  cmp G,A
  eq Ljson_circular
  ld(E,E,ITEM_CHAIN)
  jump 4b
4:
  minus(SP,ITEM_SIZE)
  mov R,SP
  st(D,R,ITEM_CHAIN)
  st(R,F,0)
  ld(D,J,JS_PARENT)
  jump 6f
5:
  minus(SP,ITEM_SIZE)
  mov R,SP
6:
  st(A,R,ITEM_OBJECT)
  st(D,R,ITEM_PARENT)
  st(R,J,JS_PARENT)
  imm(D,0)
  st(D,R,ITEM_INDEX)
  st(D,R,ITEM_WROTE)
  st(D,R,ITEM_NEXT)
  st(D,R,ITEM_KEYS)
  ld(D,J,JS_DEPTH)
  plus(D,1)
  st(D,J,JS_DEPTH)
  cmp B,JSON_ARRAY
  eq 3f
  cmp B,JSON_KEYED
  hi 4f
  // Any other object: take a list of its keys.
  imm(B,JSON_GENERIC)
  st(B,R,ITEM_KIND)
  ld(B,J,JS_LIST)
  json_runtime Ljson_range
  jump 7f
3:
  st(B,R,ITEM_KIND)
  ld(D,C,ARR_LENGTH)
  imm(E,0)
  imm(C,1)
  jump 7f
4:
  st(B,R,ITEM_KIND)
  invoke(Ljson_rows)
  minus(D,E)
  shrq(D,3)
  cmp G,8
  eq 6f
  // A change of an inline object overwrites its keys. Keep a copy.
  shrq(D,1)
  minus(SP,INLINE_BYTES/2)
  mov B,SP
  mov F,D
5:
  ld(G,E,0)
  byte(h,G,0)
  st(G,B,0)
  plus(E,16)
  plus(B,8)
  mov C,H
  minus(C,48)
  cmp C,9
  ls Ljson_open_keyed
  minus(F,1)
  jnz(F,5b)
  mov E,SP
6:
  imm(C,0)
7:
  st(C,R,ITEM_LIST)
  st(E,R,ITEM_KEYS)
  st(D,R,ITEM_COUNT)
  json_room_kept C,D
  imm(E,123)
  jz(C,1f)
  // Fail now instead of after gigabytes of text.
  imm(E,JSON_MAX_ITEMS)
  cmp D,E
  hi Ljson_overflow
  calendar_const E,(SCRIPT_BYTES+3*JSON_MAX_SPARSE)/5
  cmp D,E
  hi Ljson_open_holes
Ljson_open_array:
  imm(E,91)
1:
  put(e,P,0)
  plus(P,1)
Ljson_item:
  ld(A,R,ITEM_INDEX)
  ld(D,R,ITEM_COUNT)
  cmp A,D
  hs Ljson_close
  mov D,A
  plus(D,1)
  st(D,R,ITEM_INDEX)
  // Reload the object after each item. A callback can change it.
  ld(D,J,JS_REPLACER)
  jnz(D,Ljson_item_generic)
  ld(B,R,ITEM_KIND)
  jz(B,Ljson_item_generic)
  ld(C,R,ITEM_OBJECT)
  untag C
  cmp B,JSON_ARRAY
  ne 1f
  ld(D,C,ARR_LENGTH)
  cmp A,D
  hs Ljson_item_generic
  ld(C,C,ARR_ELEMENTS)
  jump 3f
1:
  ld(D,C,OBJ_KIND)
  cmp D,B
  ne Ljson_item_generic
  ld(E,R,ITEM_KEYS)
  shlq(A,3)
  plus(E,A)
  ld(E,E,0)
#ifdef __aarch64__
  ldrb wd,[E]
  cmp D,ATTR_NAME
#else
  cmp byte ptr [E],ATTR_NAME
#endif
  hs Ljson_item_record
Ljson_item_field:
  st(E,R,ITEM_KEY)
  shrq(B,48)
  jnz(B,2f)
  plus(C,A)
  plus(C,A)
  ld(D,C,OBJ_HEADER)
  cmp D,E
  ne Ljson_item_generic
  ld(A,C,OBJ_HEADER+8)
  jump 4f
2:
#ifdef __aarch64__
  tbz B,OUTLINE_KIND_BIT-48,21f
  ldr C,[C,OBJ_HEADER]
  sub C,C,OBJ_HEADER
21:
#endif
  plus(C,A)
  ld(A,C,OBJ_HEADER)
  jump 4f
3:
  shlq(A,3)
  plus(C,A)
  ld(A,C,0)
4:
  // Primitive values except BigInt have no toJSON. Skip undefined fields.
  imm(B,Tag)
  mov C,A
  minus(C,B)
  imm(B,0)
  jnz(C,41f)
  ld(D,R,ITEM_LIST)
  jz(D,Ljson_item)
  jump Ljson_item_ready
41:
  imm(D,Tag)
  cmp A,D
  lo Ljson_item_ready
  cmp C,3
  ls Ljson_item_ready
  mov D,C
  shrq(D,32)
  cmp D,1
  eq Ljson_item_ready
  imm(D,StrTag)
  cmp A,D
  lo Ljson_item_generic
  imm(D,ArrTag)
  cmp A,D
  lo Ljson_item_ready
  invoke(Ljson_plain)
  jnz(B,Ljson_item_ready)
Ljson_item_generic:
  ld(A,R,ITEM_INDEX)
  minus(A,1)
  ld(E,R,ITEM_KEYS)
  json_runtime Ljson_next_key
  untag A
  byte(d,A,0)
  cmp D,ATTR_NAME
  lo 1f
  ne Ljson_item
  ld(D,A,ATTR_FLAGS)
  mask(D,ENUMERABLE)
  jz(D,Ljson_item)
  ld(A,A,ATTR_BASE)
  if_hidden A,D,wd,Ljson_item
1:
  key_value A
  st(A,R,ITEM_KEY)
  mov B,A
  ld(A,R,ITEM_OBJECT)
  json_runtime Ljson_convert
Ljson_item_converted:
  ld(C,R,ITEM_LIST)
  jnz(C,1f)
  imm(B,Tag)
  cmp A,B
  eq Ljson_item
1:
  imm(B,-1)
Ljson_item_ready:
  st(A,R,ITEM_VALUE)
  st(B,R,ITEM_NEXT)
  json_room
  ld(A,R,ITEM_WROTE)
  jz(A,1f)
  json_put 44
1:
  imm(A,1)
  st(A,R,ITEM_WROTE)
  ld(A,J,JS_GAP)
  jz(A,1f)
  invoke(Ljson_indent)
1:
  ld(C,R,ITEM_LIST)
  jnz(C,2f)
  ld(A,R,ITEM_KEY)
  invoke(Ljson_quote)
  json_put 58
  ld(A,J,JS_GAP)
  jz(A,2f)
  json_put 32
2:
  ld(A,R,ITEM_VALUE)
  ld(B,R,ITEM_NEXT)
  cmp B,-1
  eq 3f
  jz(B,4f)
  invoke(Ljson_write_kind)
  jump Ljson_item
3:
  invoke(Ljson_write)
  jump Ljson_item
4:
  // A primitive value. Mostly it is a string or a number.
  imm(C,StrTag)
  cmp A,C
  lo 5f
  invoke(Ljson_quote)
  jump Ljson_item
5:
  invoke(Ljson_primitive)
  jump Ljson_item
// The key E of the layout is hidden or has attributes. The setter of an
// accessor is not enumerable.
Ljson_item_record:
  ne Ljson_item
  ld(D,E,ATTR_FLAGS)
  mov F,D
  mask(F,ENUMERABLE)
  jz(F,Ljson_item)
  ld(E,E,ATTR_BASE)
  if_hidden E,F,wf,Ljson_item
  mask(D,ACCESSOR)
  jz(D,Ljson_item_field)
  st(E,R,ITEM_KEY)
  mov A,E
  ld(B,R,ITEM_OBJECT)
  json_runtime Ljson_get
  jump Ljson_item_converted
Ljson_close:
  ld(A,J,JS_DEPTH)
  minus(A,1)
  st(A,J,JS_DEPTH)
  ld(A,R,ITEM_WROTE)
  jz(A,1f)
  invoke(Ljson_indent)
1:
  json_room
  ld(B,R,ITEM_PARENT)
  st(B,J,JS_PARENT)
  ld(C,R,ITEM_LIST)
  imm(E,125)
  jz(C,1f)
  imm(E,93)
1:
  put(e,P,0)
  plus(P,1)
  ld(A,R,ITEM_OBJECT)
  ld(D,R,ITEM_CHAIN)
  mov SP,R
  plus(SP,ITEM_SIZE)
  ld(E,J,JS_SEEN)
  jz(E,2f)
  // Nested items are closed, so this one heads its bucket.
  json_bucket F,A,E,G
  st(D,F,0)
  mov D,SP
  cmp E,D
  ne 2f
  imm(D,0)
  st(D,J,JS_SEEN)
  plus(SP,JSON_BUCKETS*8)
2:
  leave
// Fail now if the holes of an array of D items alone overflow. A hole takes
// the five bytes of "null," unless a replacer or a prototype gives it a value.
Ljson_open_holes:
  ld(A,J,JS_REPLACER)
  jnz(A,Ljson_open_array)
  ld(A,S,INDEXED_PROTO)
  jnz(A,Ljson_open_array)
  ld(C,R,ITEM_OBJECT)
  imm(E,ErrorTag)
  cmp C,E
  hs Ljson_open_array
  untag C
  ld(E,C,ARR_BACKING)
  jz(E,Ljson_open_array)
  untag E
  ld(E,E,PROTO)
  untag E
  mov F,S
  plus(F,ARRAY_PROTO)
  cmp E,F
  ne Ljson_open_array
  ld(F,C,ARR_LENGTH)
  minus(D,F)
  calendar_const E,(SCRIPT_BYTES+3*JSON_MAX_SPARSE)/5
  cmp D,E
  ls Ljson_open_array
  jump Ljson_overflow
// Index keys come first and toJSON may exist.
Ljson_open_keyed:
  mov SP,R
  imm(B,JSON_GENERIC)
  st(B,R,ITEM_KIND)
  ld(A,R,ITEM_OBJECT)
  json_runtime Ljson_range
  jump 7b

Ljson_writer:
  keep(J,R)
  keep(P,K)
  keep(A,D)
  minus(SP,JS_SIZE)
  mov J,SP
  imm(B,0)
  // Clear everything before the indentation text.
#ifdef __aarch64__
  movi v0.16b,0
  .irp at,0,32,64,96,128
    stp q0,q0,[J,\at]
  .endr
  str q0,[J,160]
#else
  pxor xmm0,xmm0
  .irp at,0,16,32,48,64,80,96,112,128,144,160
    movdqu [J+\at],xmm0
  .endr
#endif
  ld(B,S,INITIAL_PROTO_HEAD)
  st(B,J,JS_ROOT)
  imm(B,0)
  st(B,J,JS_SEEN)
  addr(A,Ljson_failed)
  protect
  cmp F,2
  lo 1f
  keep(D,F)
  ld(A,D,-32)
  invoke(Ljson_replacer)
  take(D,F)
  cmp F,3
  lo 1f
  ld(A,D,-48)
  invoke(Ljson_gap)
1:
  // Only toJSON and a replacer can see the holder.
  ld(A,J,JS_REPLACER)
  jnz(A,1f)
  ld(A,J,JS_SIZE)
  invoke(Ljson_plain)
  jnz(B,4f)
1:
  invoke(Lnew_object)
  mov R,A
  ld(A,J,JS_SIZE)
  addr(B,Lempty)
  invoke(Ladd_property)
  mov A,R
  string_key Lempty
  invoke(Ljson_convert)
  imm(B,Tag)
  cmp A,B
  eq 3f
4:
  keep(A,A)
  imm(P,0)
  imm(K,-JS_SLACK)
  imm(A,JS_SLACK)
  invoke(Ljson_extend)
  take(A,B)
  invoke(Ljson_write)
  json_room
  json_put 0
  ld(B,J,JS_LIMIT)
  ld(C,S,HEAP)
  cmp B,C
  ne 2f
  st(P,S,HEAP)
  ld(A,J,JS_BASE)
  invoke(Lpool_string)
  imm(B,StrTag)
  bits(A,B)
  jump 1f
2:
  ld(A,J,JS_BASE)
  invoke(Ltext_measure)
  invoke(Lcopy_text)
1:
3:
  take(B,C)
  st(B,S,HANDLER)
  plus(SP,JS_SIZE+48)
  take(P,K)
  take(J,R)
  leave

// Release the output unless later text follows it, then throw again.
Ljson_failed:
  ld(B,J,JS_LIMIT)
  ld(C,S,HEAP)
  cmp B,C
  ne Lraise
  ld(B,J,JS_BASE)
  st(B,S,HEAP)
  jump Lraise
