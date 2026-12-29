// JSON.parse and the reviver.

Ljson_module:
  addr(C,Ltext_json_module_text)
  jump Lresolution_text
Ljson_invalid:
  ld(B,S,MODULE_CURRENT)
  cmp B,0
  ne Ljson_module
  ld(A,S,JSON_SOURCE)
  minus(SP,512)
  mov B,SP
  imm(C,0)
  cmp R,JsonRaw
  ne 1f
  imm(C,1)
1:
  system(js_json_error)
  imm(B,0)
  st(B,S,JSON_SOURCE)
  mov C,A
  plus(C,1)
  mov B,SP
  invoke(Lerror_copy)
  imm(B,SyntaxErr)
  jump Lraise_error

Ljson_parse:
  keep(P,K)
  keep(J,R)
  st(A,S,JSON_SOURCE)
  mov P,A
  mov J,B
  imm(K,0)
  cmp R,JsonRaw
  ne 1f
  mov J,P
  invoke(Ljson_space)
  cmp P,J
  ne Ljson_invalid
  cmp A,123
  eq Ljson_invalid
  cmp A,91
  eq Ljson_invalid
  jump 2f
1:
  mov A,J
  invoke(Lcallable)
  eq 1f
  imm(J,0)
  jump 2f
1:
  invoke(Lnew_object)
  mov R,A
  keep(K,K)
  mov K,SP
2:
  string_key Lempty
  mov C,R
  invoke(Ljson_value)
  cmp R,JsonRaw
  ne 3f
  byte(a,P,0)
  cmp A,0
  ne Ljson_invalid
  invoke(Lnew_object)
  mov R,A
  tagged A,1
  st(A,C,PROTO)
  imm(A,JsonRaw)
  st(A,C,8)
  imm(A,1)
  st(A,C,NONEXT)
  imm(A,StrTag)
  bits(A,J)
  addr(B,Ljson_raw_key)
  invoke(Ladd_property)
  imm(E,ENUMERABLE)
  st(E,D,24)
  mov A,R
  jump 4f
3:
  keep(A,R)
  invoke(Ljson_space)
  cmp A,0
  ne Ljson_invalid
  take(A,R)
  cmp K,0
  eq 4f
  string_key Lempty
  mov C,R
  invoke(Lput_property)
  invoke(Ljson_index_spans)
  mov A,R
  string_key Lempty
  ld(P,SP,32)
  invoke(Ljson_revive)
  plus(SP,16)
4:
  // Do not keep the text.
  imm(B,0)
  st(B,S,JSON_SOURCE)
  take(J,R)
  take(P,K)
  leave

// Replace the span list at [K] by a hash table and its mask at [K, 8]. The
// list is newest first. Restore source order, then push each span to the
// front of its bucket so a repeated key finds its last spelling.
// In: K = list head
// Clobbers: A, B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Ljson_index_spans:
  entry
  ld(B,K,0)
  imm(A,0)
  imm(G,8)
1:
  jz(B,2f)
  ld(C,B,0)
  st(A,B,0)
  mov A,B
  mov B,C
  plus(G,8)
  jump 1b
2:
  imm(C,64)
3:
  cmp C,G
  hs 4f
  shlq(C,1)
  jump 3b
4:
  mov R,A
  mov G,C
  invoke(Lallocate_cell)
  mov A,C
  st(A,K,0)
  mov C,G
  minus(G,8)
  st(G,K,8)
  imm(B,0)
  system(memset)
5:
  jz(R,6f)
  mov G,R
  ld(R,G,0)
  ld(A,G,8)
  ld(B,G,16)
  invoke(Ljson_bucket)
  ld(A,T,0)
  st(A,G,0)
  st(G,T,0)
  jump 5b
6:
  leave

// In: A = tagged holder, B = tagged flat key, K = table and mask
// Out: T = address of the bucket
// Clobbers: A, B, D, E, F, H
// Preserves: C, G, P, K, J, S, R
Ljson_bucket:
  mov E,A
  shrq(E,4)
  mov H,B
  untag H
  hash_text B
  xorq(D,E)
  calendar_const E,0x9e3779b1
  product D,E
  shrq(D,13)
  ld(T,K,8)
  mask(T,D)
  ld(D,K,0)
  plus(T,D)
  ret

// Most tokens in compact JSON start at the cursor.
.macro json_token
  byte(a,P,0)
  cmp A,32
  hi 980f
  invoke(Ljson_space)
980:
.endm
Ljson_space:
  byte(a,P,0)
  cmp A,32
  eq 1f
  cmp A,9
  eq 1f
  cmp A,10
  eq 1f
  cmp A,13
  ne 2f
1:
  plus(P,1)
  jump Ljson_space
2:
  ret

// P is the input cursor. Retain source spans only for a callable reviver.
Ljson_value:
  entry
  check_stack
  json_token
  cmp A,123
  eq Ljson_members
  cmp A,91
  eq Ljson_elements
  keep(B,C)
  mov R,P
  cmp A,34
  ne 1f
  invoke(Ljson_text)
  jump 6f
1:
  mov C,A
  cmp C,57
  ls 3f
  addr(B,Ltrue)
  tagged A,3
  cmp C,116
  eq 2f
  addr(B,Lfalse)
  tagged A,2
  cmp C,102
  eq 2f
  addr(B,Lnull)
  tagged A,1
  cmp C,110
  eq 2f
3:
  invoke(Ljson_number)
  jump 6f
2:
  byte(c,B,0)
  cmp C,0
  eq 6f
  byte(d,P,0)
  cmp C,D
  ne Ljson_invalid
  plus(P,1)
  plus(B,1)
  jump 2b
6:
  take(B,C)
  cmp K,0
  eq 7f
  record_cell D,48
  ld(E,K,0)
  st(E,D,0)
  st(C,D,8)
  st(B,D,16)
  st(A,D,24)
  st(R,D,32)
  st(P,D,40)
  st(D,K,0)
7:
  leave

Ljson_members:
  plus(P,1)
  json_token
  cmp A,125
  eq 4f
  // Without a reviver the holder need not exist while parsing its values.
  cmp K,0
  ne 4f
  cmp J,0
  ne Ljson_record
Ljson_first:
  imm(R,0)
  jump Ljson_member_key
4:
  invoke(Lnew_object)
  mov R,A
  invoke(Ljson_space)
  cmp A,125
  eq Ljson_members_done
Ljson_member_key:
  cmp A,34
  ne Ljson_invalid
  // Reuse the previous record's key at this position for plain ASCII names.
  cmp R,INLINE_BYTES
  hs 7f
  cmp J,0
  eq 7f
  ld(D,J,8)
#ifdef __aarch64__
  untag D
  ldr E,[D]
  cmp E,R,lsr 1
  ls 7f
  shape_keys D,E
  add D,D,R,lsr 1
  ldr A,[D,8]
#else
  minus(D,INLINE_BASE)
  cmp R,D
  hs 7f
  mov D,J
  plus(D,R)
  ld(A,D,32)
#endif
  mov D,A
  mov E,P
8:
  plus(E,1)
  byte(f,D,0)
  byte(g,E,0)
  cmp F,0
  eq 8f
  cmp F,G
  ne 7f
  cmp F,34
  ls 7f
  cmp F,92
  eq 7f
  cmp F,128
  hs 7f
  plus(D,1)
  jump 8b
8:
  cmp G,34
  ne 7f
  mov P,E
  plus(P,1)
  imm(B,StrTag)
  bits(A,B)
  jump 8f
7:
#ifdef __aarch64__
  // A plain key that is already a compiled name needs no string.
  sub SP,SP,64
  mov D,0
71:
  add E,D,1
  ldrb wf,[P,E]
  cmp F,34
  eq 72f
  cmp F,92
  eq 73f
  sub G,F,32
  cmp G,95
  hs 73f
  cmp D,63
  eq 73f
  strb wf,[SP,D]
  mov D,E
  b 71b
72:
  strb wzr,[SP,D]
  mov B,SP
  add C,P,E
  bl Lfind_name
  cbz D,73f
  add SP,SP,64
  add P,C,1
  mov A,StrTag
  orr A,A,D
  b 8f
73:
  add SP,SP,64
#endif
  invoke(Ljson_string)
  // Match the compiler's identifier cache so dot reads can compare
  // pointers. Never keep a runtime allocation in that cache.
  mov B,A
  untag B
  mov C,B
  imm(H,0)
971:
  byte(e,C,0)
  cmp E,0
  eq 972f
  mov G,H
  shlq(H,5)
  plus(H,G)
  plus(H,E)
  plus(C,1)
  jump 971b
972:
  mov A,B
  invoke(Lkey_slot)
  cmp D,0
#ifdef __aarch64__
  csel D,D,A,NE
#else
  cmove D,A
#endif
  imm(A,StrTag)
  bits(A,D)
8:
  keep(A,R)
  json_token
  cmp A,58
  ne Ljson_invalid
  plus(P,1)
  ld(B,SP,0)
  mov C,R
  invoke(Ljson_value)
  take(B,C)
  cmp R,INLINE_BYTES
  hi 4f
  untag B
  mov D,SP
  mov E,D
  plus(E,R)
  invoke(Linline_pairs)
  cmp D,E
  ne 5f
  keep(B,A)
  plus(R,16)
  jump 6f
5:
  st(A,D,8)
6:
  json_token
  cmp A,125
  eq 5f
  cmp R,INLINE_BYTES
  ne 6f
5:
#ifdef __aarch64__
  // Follow the layouts from the root that has room for these fields.
  sub x9,R,1
  clz x9,x9
  mov E,59
  subs x9,E,x9
  csel x9,x9,xzr,HI
  lsl x9,x9,5
  add E,S,SHAPE_ROOTS
  add x9,x9,24
  add E,E,x9
  add J,SP,R
51:
  ldr B,[J,-16]!
  permanent_name B,F
  lo 52f
  // The parser has just missed it in the table.
  ldr x9,[S,NAME_AREA]
  cbz x9,54f
  add x9,x9,NAME_AREA_NEXT
  ldr x9,[x9,8]
  cmp x9,RUNTIME_NAMES
  hs 54f
  bl Lintern_key
  cbz B,54f
52:
  ldr F,[E]
  ldr x9,[E,-24]
  bl Lshape_child
  cbz G,54f
  mov E,G
  mov x9,G
  ldr x10,[x9,SHAPE_FACT]
  bl Lfact_any
  cmp SP,J
  lo 51b
  mov J,E
  ldr x9,[E,-24]
  ldr B,[x9,-16]
  add B,B,32
  bl Lallocate_object
  mov T,SHAPE_TAG
  orr T,T,J
  str T,[C,8]
  add C,C,32
  add D,C,R,lsr 1
53:
  ldp E,F,[SP],16
  str F,[D,-8]!
  cmp D,C
  hi 53b
  sub J,C,32
  mov R,A
  ldrb wa,[P]
  cmp A,125
  eq Ljson_members_done
  mov J,0
  b 6f
54:
  mov J,0
#endif
  mov B,R
  plus(B,32)
  invoke(Lallocate_object)
  mov B,R
  plus(B,INLINE_BASE)
  st(B,C,8)
  plus(C,32)
  plus(C,R)
5:
  take(E,F)
  minus(C,16)
  st(E,C,0)
  st(F,C,8)
  minus(R,16)
  cmp R,0
  ne 5b
  mov R,A
  byte(a,P,0)
  cmp A,125
  ne 6f
#ifndef __aarch64__
  mov J,C
  minus(J,32)
#endif
  jump Ljson_members_done
4:
  invoke(Lput_data)
  invoke(Ljson_space)
6:
  cmp A,125
  eq Ljson_members_done
  cmp A,44
  ne Ljson_invalid
  plus(P,1)
  json_token
  jump Ljson_member_key
Ljson_members_done:
  plus(P,1)
  mov A,R
  leave

// Reuse the ordered keys of the preceding small object. Stage a fresh
// record and its strings beyond HEAP until the entire row matches.
Ljson_record:
  cmp A,34
  ne Ljson_first
  ld(D,J,8)
#ifdef __aarch64__
  untag D
  ldr x9,[D,-24]
  ldr E,[x9,-16]
#else
  minus(D,INLINE_BASE)
  cmp D,INLINE_BYTES
  hi Ljson_first
  cmp D,0
  eq Ljson_first
  mov E,D
#endif
  ld(R,S,HEAP)
  mov C,R
  plus(C,32)
  mov T,C
  plus(T,E)
  mov H,S
  plus(H,SCRIPT_SIZE)
  cmp T,H
  hi Ljson_first
  keep(P,J)
#ifdef __aarch64__
  add B,D,8
  ldr D,[D]
#else
  mov B,J
  plus(B,32)
#endif
  plus(D,B)
Ljson_field:
  ld(E,B,0)
#ifndef __aarch64__
  st(E,C,0)
#endif
1:
  plus(P,1)
  byte(f,E,0)
  byte(a,P,0)
  cmp F,0
  eq 2f
  cmp F,A
  ne Ljson_retry
  cmp F,34
  ls Ljson_retry
  cmp F,92
  eq Ljson_retry
  cmp F,128
  hs Ljson_retry
  plus(E,1)
  jump 1b
2:
  cmp A,34
  ne Ljson_retry
  byte(a,P,1)
  cmp A,58
  ne Ljson_retry
  plus(P,2)
  byte(a,P,0)
  mov F,A
  minus(F,48)
  cmp F,9
  hi Ljson_atom
  plus(P,1)
  cmp F,0
  eq 2f
1:
  byte(a,P,0)
  minus(A,48)
  cmp A,9
  hi 2f
  mov G,F
  shrq(G,27)
  cmp G,0
  ne Ljson_retry
  mov G,F
  shlq(G,3)
  shlq(F,1)
  plus(F,G)
  plus(F,A)
  plus(P,1)
  jump 1b
2:
#ifdef __aarch64__
  ucvtf d0,F
#else
  cvtsi2sd xmm0,F
#endif
  fpout(A)
  jump Ljson_field_done
Ljson_atom:
  cmp A,34
  eq 3f
  imm(F,Tag)
  addr(E,Ltrue)
  plus(F,3)
  cmp A,116
  eq 1f
  addr(E,Lfalse)
  minus(F,1)
  cmp A,102
  eq 1f
  addr(E,Lnull)
  minus(F,1)
  cmp A,110
  ne Ljson_retry
1:
  byte(a,E,0)
  cmp A,0
  eq 2f
  byte(g,P,0)
  cmp A,G
  ne Ljson_retry
  plus(P,1)
  plus(E,1)
  jump 1b
2:
  mov A,F
  jump Ljson_field_done
3:
  imm(F,StrTag)
  bits(F,T)
4:
  plus(P,1)
  cmp T,H
  hs Ljson_retry
  byte(a,P,0)
  cmp A,34
  eq 5f
  cmp A,32
  lo Ljson_retry
  cmp A,92
  eq Ljson_retry
  cmp A,128
  hs Ljson_retry
  put(a,T,0)
  plus(T,1)
  jump 4b
5:
  imm(A,0)
  put(a,T,0)
  plus(T,1)
  plus(P,1)
  mov A,F
Ljson_field_done:
#ifdef __aarch64__
  str A,[C],8
  add B,B,8
#else
  st(A,C,8)
  plus(C,16)
  plus(B,16)
#endif
  byte(a,P,0)
  cmp B,D
  eq 1f
  cmp A,44
  ne Ljson_retry
  plus(P,1)
  byte(a,P,0)
  cmp A,34
  eq Ljson_field
  jump Ljson_retry
1:
  cmp A,125
  ne Ljson_retry
  plus(SP,16)
  plus(P,1)
  st(T,S,HEAP)
  ld(D,S,POOL_AT)
  cmp R,D
  hs Ljson_record_pool
  ld(B,J,8)
  mov J,R
  mov C,R
  invoke(Linit_object)
  st(B,C,8)
  leave
// The linear heap is never collected. Once the pool is open, move the
// record and its strings there. The collector scans the staged fields.
// In: R = staged record, C = end of its fields, T = end of its strings,
//     J = preceding record
// Out: A = tagged object, J = raw object
Ljson_record_pool:
  keep(P,K)
  mov K,C
  mov P,R
  plus(P,32)
1:
  cmp P,K
  hs 4f
  ld(A,P,0)
  imm(B,StrTag)
  plus(B,K)
  mov E,A
  minus(E,B)
  mov B,T
  minus(B,K)
  cmp E,B
  hs 3f
  untag A
  mov E,A
2:
  byte(f,E,0)
  plus(E,1)
  jnz(F,2b)
  minus(E,A)
  mov B,E
  cmp B,32
  hs 2f
  imm(B,32)
2:
  invoke(Lreserve)
  imm(B,StrTag)
  bits(B,C)
  st(B,P,0)
2:
  byte(f,A,0)
  put(f,C,0)
  plus(A,1)
  plus(C,1)
  minus(E,1)
  jnz(E,2b)
3:
  plus(P,8)
  jump 1b
4:
#ifdef __aarch64__
  ldr B,[J,8]
  untag B
  ldr B,[B,-24]
  ldr B,[B,-16]
  add B,B,32
#else
  mov B,K
  minus(B,R)
#endif
  invoke(Lallocate_object)
  ld(B,J,8)
  st(B,C,8)
  mov J,C
  mov P,R
  plus(P,32)
  plus(C,32)
1:
  cmp P,K
  hs 2f
  ld(B,P,0)
  st(B,C,0)
  plus(P,8)
  plus(C,8)
  jump 1b
2:
  // Release the staging area unless the pool was full and used it.
  ld(B,S,HEAP)
  cmp B,T
  ne 3f
  st(R,S,HEAP)
3:
  take(P,K)
  leave
Ljson_retry:
  take(P,J)
  imm(A,34)
  jump Ljson_first

Ljson_elements:
  plus(P,1)
  imm(C,91)
  invoke(Lunary)
  mov R,A
  invoke(Ljson_space)
  cmp A,93
  eq 3f
1:
  cmp K,0
  eq 2f
  mov C,R
  untag C
  ld(A,C,0)
  invoke(Ljson_index)
  mov B,A
2:
  mov C,R
  invoke(Ljson_value)
  mov B,R
  invoke(Larray_append)
  json_token
  cmp A,93
  eq 3f
  cmp A,44
  ne Ljson_invalid
  plus(P,1)
  jump 1b
3:
  plus(P,1)
  mov A,R
  leave

Ljson_index:
  entry
  invoke(Llength_number_value)
  invoke(Lformat_number)
  jump Lreturn_pooled_string

// Validate the complete decimal grammar before binary64 conversion.
Ljson_number:
  entry
  mov R,P
  byte(a,P,0)
  cmp A,45
  ne 1f
  plus(P,1)
1:
  byte(b,P,0)
  minus(B,48)
  cmp B,9
  hi Ljson_invalid
  plus(P,1)
  cmp B,0
  eq 2f
1:
  byte(a,P,0)
  minus(A,48)
  cmp A,9
  hi 2f
  mov C,B
  shlq(C,3)
  shlq(B,1)
  plus(B,C)
  plus(B,A)
  plus(P,1)
  jump 1b
2:
  byte(a,P,0)
  cmp A,46
  eq 4f
  bits(A,32)
  cmp A,101
  eq 3f
  // At most 15 decimal digits are always exact, including signed zero.
  mov A,P
  minus(A,R)
  cmp A,15
  hi 5f
  mov A,B
  invoke(Llength_number_value)
  byte(b,R,0)
  cmp B,45
  ne 8f
  imm(B,0x8000000000000000)
  bits(A,B)
8:
  leave
4:
  plus(P,1)
  invoke(Ljson_digits)
3:
  byte(a,P,0)
  bits(A,32)
  cmp A,101
  ne 5f
  plus(P,1)
  byte(a,P,0)
  cmp A,43
  eq 6f
  cmp A,45
  ne 7f
6:
  plus(P,1)
7:
  invoke(Ljson_digits)
5:
  mov A,R
  invoke(Lread_decimal)
  cmp P,B
  ne Ljson_invalid
  leave

Ljson_digits:
  byte(a,P,0)
  minus(A,48)
  cmp A,9
  hi Ljson_invalid
1:
  plus(P,1)
  byte(a,P,0)
  minus(A,48)
  cmp A,9
  ls 1b
  ret

Ljson_escapes: .ascii "\"\\/bfnrt"
Ljson_decoded: .byte 34,92,47,8,12,10,13,9
// The value of each hexadecimal digit from 0 on, or 255
#define JSON_HEX_FIRST 48
#define JSON_HEX_COUNT 55
Ljson_hex_values:
  .byte 0,1,2,3,4,5,6,7,8,9
  .fill 7,1,255
  .byte 10,11,12,13,14,15
  .fill 26,1,255
  .byte 10,11,12,13,14,15
// The character of each escape from \" on, or 0
#define JSON_ESCAPE_FIRST 34
#define JSON_ESCAPE_COUNT 83
Ljson_unescape:
  .set Lescape,JSON_ESCAPE_FIRST
  .rept JSON_ESCAPE_COUNT
    .if Lescape == '"' || Lescape == '/' || Lescape == '\\'
      .byte Lescape
    .elseif Lescape == 'b'
      .byte 8
    .elseif Lescape == 'f'
      .byte 12
    .elseif Lescape == 'n'
      .byte 10
    .elseif Lescape == 'r'
      .byte 13
    .elseif Lescape == 't'
      .byte 9
    .else
      .byte 0
    .endif
    .set Lescape,Lescape+1
  .endr
.p2align 2
// Bytes to read one by one behind an escape
#define JSON_NEAR_ESCAPE 6
// Bytes that json_block reads
#define JSON_BLOCK 17
// First byte of a surrogate in a string, and the least second one
#define SURROGATE_LEAD 0xed
#define SURROGATE_NEXT 0xa0
// Control characters, both escaped characters and the first bytes of NUL
// and surrogates.
.p2align 4
Ljson_special:
  .fill 16,1,0x1f
  .fill 16,1,34
  .fill 16,1,92
  .fill 16,1,0xc0
  .fill 16,1,SURROGATE_LEAD
#ifndef __aarch64__
  .fill 16,1,SURROGATE_NEXT
#endif
.p2align 2
.macro json_block_load table
#ifdef __aarch64__
  ldp q2,q3,[\table]
  ldp q4,q5,[\table,32]
  ldr q6,[\table,64]
#endif
.endm
// Copy 16 bytes from SRC to DST. INDEX is the first byte that needs a closer
// look. Go to PLAIN without one. The page of SRC must have JSON_BLOCK bytes.
// Clobbers: x17, v0, v1, v7 and v16, or xmm0-xmm3
.macro json_block src,dst,index,table,plain
#ifdef __aarch64__
  ldr q0,[\src]
  str q0,[\dst]
  cmhs v1.16b,v2.16b,v0.16b
  .irp special,v3.16b,v4.16b,v5.16b,v6.16b
    cmeq v7.16b,v0.16b,\special
    orr v1.16b,v1.16b,v7.16b
  .endr
  shrn v16.8b,v1.8h,4
  fmov \index,d16
  cbz \index,\plain
  rbit \index,\index
  clz \index,\index
  lsr \index,\index,2
  ldrb w17,[\src,\index]
  cmp x17,SURROGATE_LEAD
  b.NE 984f
  // Hangul shares this byte. Drop it from the matches in v7 if the next one
  // is not of a surrogate.
  ldur q16,[\src,1]
  movi v0.16b,SURROGATE_NEXT
  cmhs v16.16b,v16.16b,v0.16b
  bic v7.16b,v7.16b,v16.16b
  bic v1.16b,v1.16b,v7.16b
  shrn v1.8b,v1.8h,4
  fmov \index,d1
  cbz \index,\plain
  rbit \index,\index
  clz \index,\index
  lsr \index,\index,2
984:
#else
  movdqu xmm0,[\src]
  movdqu [\dst],xmm0
  movdqa xmm1,[\table]
  pminub xmm1,xmm0
  pcmpeqb xmm1,xmm0
  .irp at,16,32,48,64
    movdqa xmm2,[\table+\at]
    pcmpeqb xmm2,xmm0
    por xmm1,xmm2
  .endr
  pmovmskb \index,xmm1
  test \index,\index
  jz \plain
  bsf \index,\index
  cmp byte ptr [\src+\index],SURROGATE_LEAD
  jne 984f
  // Hangul shares this byte. Drop it from the matches in xmm2 if the next one
  // is not of a surrogate.
  movdqu xmm0,[\src+1]
  movdqa xmm3,[\table+80]
  pmaxub xmm3,xmm0
  pcmpeqb xmm3,xmm0
  pandn xmm3,xmm2
  pandn xmm3,xmm1
  pmovmskb \index,xmm3
  test \index,\index
  jz \plain
  bsf \index,\index
984:
#endif
.endm

// Preserve the raw pointer used to intern a key. Values can own a header.
Ljson_string:
  imm(H,0)
  jump Ljson_decode
Ljson_text:
  imm(H,1)
Ljson_decode:
  entry
  plus(P,1)
  ld(R,S,HEAP)
  mov D,R
  mov C,S
  plus(C,SCRIPT_SIZE)
  addr(T,Ljson_special)
  json_block_load T
  imm(G,0)
  byte(a,P,0)
  cmp A,92
  eq 2f
  cmp A,34
  eq 9f
11:
  mov F,P
  mask(F,4095)
  cmp F,4096-JSON_BLOCK
  hi 1f
  mov F,D
  plus(F,16)
  cmp F,C
  hi 1f
  json_block P,D,F,T,12f
  plus(P,F)
  plus(D,F)
  jump 1f
12:
  plus(P,16)
  plus(D,16)
  jump 11b
1:
  cmp D,C
  hs Lthrow_limit
  byte(a,P,0)
  plus(P,1)
  cmp A,34
  eq 6f
  cmp A,32
  lo Ljson_invalid
  cmp A,192
  hs 7f
  cmp A,92
  ne 3f
  minus(P,1)
2:
  cmp D,C
  hs Lthrow_limit
  byte(a,P,1)
  plus(P,2)
  cmp A,117
  eq 4f
  minus(A,JSON_ESCAPE_FIRST)
  cmp A,JSON_ESCAPE_COUNT
  hs Ljson_invalid
  addr(B,Ljson_unescape)
  plus(B,A)
  byte(a,B,0)
  jz(A,Ljson_invalid)
  put(a,D,0)
  plus(D,1)
  // Escapes often come in groups. Look at the next bytes one by one.
10:
  mov G,P
  plus(G,JSON_NEAR_ESCAPE)
  byte(a,P,0)
  cmp A,92
  eq 2b
  jump 1b
3:
  put(a,D,0)
  plus(D,1)
  cmp P,G
  lo 1b
  jump 11b
4:
  addr(T,Ljson_hex_values)
  imm(A,0)
  imm(F,0)
  mov B,P
  plus(B,4)
4:
  byte(e,P,0)
  plus(P,1)
  minus(E,JSON_HEX_FIRST)
  cmp E,JSON_HEX_COUNT
  hs Ljson_invalid
  plus(E,T)
  byte(e,E,0)
  bits(F,E)
  shlq(A,4)
  bits(A,E)
  cmp P,B
  ne 4b
  cmp F,16
  hs Ljson_invalid
  addr(T,Ljson_special)
  invoke(Lencode_utf8)
  jump 10b
7:
  cmp A,192
  eq Ljson_invalid
  cmp A,237
  ne 3b
  byte(e,P,0)
  cmp E,160
  lo 3b
  surrogate_tail P
  invoke(Lencode_utf8)
  jump 10b
9:
  plus(P,1)
6:
  imm(E,0)
  put(e,D,0)
  plus(D,1)
  mov A,R
  // Short text goes straight to a cell of 32 bytes.
  mov B,D
  minus(B,R)
  cmp B,32
  hi 8f
  ld(E,S,POOL_AT)
  cmp R,E
  lo 8f
  imm(B,32)
  invoke(Lreserve)
#ifdef __aarch64__
  ldp q0,q1,[A]
  stp q0,q1,[C]
#else
  movdqu xmm0,[A]
  movdqu xmm1,[A+16]
  movdqu [C],xmm0
  movdqu [C+16],xmm1
#endif
  mov A,C
  jump Lreturn_string
8:
  st(D,S,HEAP)
  jz(H,Lreturn_pooled_string)
  jump Lreturn_pooled_result

// Snapshot array length or enumerable own keys before visiting children.
// B is the optional ordered list supplied by a stringify replacer.
Ljson_range:
  entry
  imm(C,ErrorTag)
  cmp A,C
  lo 1f
  imm(C,ObjTag)
  cmp A,C
  hs 1f
  imm(C,0)
  imm(D,0)
  imm(E,0)
  leave
1:
  keep(A,B)
  imm(C,ArrayIs)
  invoke(Lunary)
  tagged C,3
  cmp A,C
  take(A,B)
  ne 1f
  invoke(Larray_length)
  mov D,A
  imm(E,0)
  imm(C,1)
  leave
1:
  cmp B,0
  ne 2f
  imm(C,Keys)
  invoke(Lunary)
  mov B,A
2:
  untag B
  ld(D,B,0)
  ld(E,B,16)
  imm(C,0)
  leave

Ljson_next_key:
  cmp E,0
  eq Ljson_index
  shlq(A,3)
  plus(A,E)
  ld(A,A,0)
  ret

// Read each value at visit time. A reviver can mutate unvisited siblings.
Ljson_revive:
  entry
  check_stack
  minus(SP,64)
  mov R,SP
  st(A,R,0)
  st(B,R,8)
  mov C,B
  mov B,A
  mov A,C
  imm(C,At)
  invoke(Lbinary)
  st(A,R,16)
  invoke(Lis_object)
  lo 4f
  imm(B,0)
  invoke(Ljson_range)
  st(E,R,32)
  st(D,R,40)
  imm(A,0)
1:
  st(A,R,48)
  cmp A,D
  hs 4f
  invoke(Ljson_next_key)
  st(A,R,56)
  mov B,A
  ld(A,R,16)
  invoke(Ljson_revive)
  ld(B,R,56)
  ld(C,R,16)
  imm(E,Tag)
  cmp A,E
  eq 2f
  invoke(Lcreate_data_property)
  jump 3f
2:
  mov A,B
  mov B,C
  imm(C,Delete)
  invoke(Lbinary)
3:
  ld(A,R,48)
  plus(A,1)
  ld(D,R,40)
  ld(E,R,32)
  jump 1b
4:
  invoke(Lnew_object)
  st(A,R,24)
  ld(A,R,16)
  imm(B,ArrTag)
  cmp A,B
  hs 8f
  ld(B,R,8)
  invoke(Lflatten_b)
  ld(A,R,0)
  invoke(Ljson_bucket)
  mov D,T
5:
  st(D,R,48)
  ld(D,D,0)
  cmp D,0
  eq 8f
  ld(E,D,8)
  ld(F,R,0)
  cmp E,F
  ne 5b
  ld(A,D,16)
  ld(B,R,8)
  keep(D,R)
  imm(C,StrictEq)
  invoke(Lbinary)
  take(D,R)
  tagged B,3
  cmp A,B
  ne 5b
  ld(E,R,48)
  ld(F,D,0)
  st(F,E,0)
  keep(D,R)
  ld(A,D,24)
  ld(B,R,16)
  imm(C,Is)
  invoke(Lbinary)
  take(D,R)
  tagged B,3
  cmp A,B
  ne 8f
  ld(B,D,32)
  ld(C,D,40)
  minus(C,B)
  ld(A,S,HEAP)
  mov D,A
  plus(D,C)
  mov E,S
  plus(E,SCRIPT_SIZE)
  cmp D,E
  hs Lthrow_limit
  imm(E,0)
  put(e,D,0)
  plus(D,1)
  st(D,S,HEAP)
  system(memcpy)
  invoke(Lpool_string)
  imm(B,StrTag)
  bits(A,B)
  ld(C,R,24)
  untag C
  addr(B,Ljson_source_key)
  invoke(Ladd_property)
8:
  ld(A,R,0)
  keep(J,A)
  ld(A,R,8)
  keep(A,A)
  ld(A,R,16)
  keep(A,A)
  ld(A,R,24)
  keep(A,A)
  mov B,SP
  imm(A,3)
  invoke(Ldispatch)
  plus(SP,128)
  leave

#include "json_write.inc"
