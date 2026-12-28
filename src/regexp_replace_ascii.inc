// Replace in one pass over ASCII input.

#ifdef __aarch64__
// Copy through the first candidate, terminator or non-ASCII byte.
.macro regexp_copy_block next
  shrn v1.8b,v1.8h,4
  str q0,[D]
  fmov T,d1
  cbnz T,981f
  add D,D,16
  add E,E,16
  b \next
981:
  rbit T,T
  clz T,T
  add E,E,T,lsr 2
  add D,D,T,lsr 2
.endm

// Search and copy in one pass. The output stays private until the
// entire input is known to be ASCII. A fallback can discard it.
Lregexp_ascii_replace:
  ldr B,[R,24]
  tbz B,1,Lregexp_decode
  ldr x11,[R,8]
  mov B,StrTag
  eor x11,x11,B
  tst x11,0xffff000000000000
  ne Lregexp_decode
  and E,A,0xffffffffffff
  mov F,0
  mov x15,0
  ldr D,[S,CONCAT_TOP]
  mov x10,SCRIPT_MAPPING
  add x10,S,x10
  tbz G,63,1f
  and T,G,0xffffffffffff
  tbnz G,62,Lregexp_remove_edges
  ldp x16,x17,[T]
  ldr q3,[T]
  movi v4.16b,1
  movi v5.16b,7
Lregexp_class_scan:
  and T,E,4095
  cmp T,4080
  hi 3f
  add T,D,16
  cmp T,x10
  hi 3f
  ldr q0,[E]
  regexp_class_bits
  cmle v2.16b,v0.16b,0
  orr v1.16b,v1.16b,v2.16b
  regexp_copy_block Lregexp_class_scan
  ldrb wt,[E]
  cbz T,6f
  tbnz T,7,8f
  b 2f
3:
  cmp D,x10
  hs 8f
  ldrb wt,[E]
  cbz T,6f
  tbnz T,7,8f
  cmp T,64
  csel B,x16,x17,LO
  lsr B,B,T
  tbnz B,0,2f
  strb wt,[D],1
  add E,E,1
  b Lregexp_class_scan
2:
  mov x12,E
2:
  ldrb wt,[x12,1]!
  cbz T,3f
  tbnz T,7,8f
  cmp T,64
  csel B,x16,x17,LO
  lsr B,B,T
  tbnz B,0,2b
3:
  b Lregexp_copy_replacement
1:
  // Filter on the first and last bytes before checking the full literal.
  ldr x17,[K,40]
  ldr x17,[x17,56]
  and H,G,255
  clz T,G
  and T,T,-8
  mov x16,-1
  lsr x16,x16,T
  mov x9,8
  sub x9,x9,T,lsr 3
  eor T,T,56
  lsr x13,T,3
  dup v6.16b,w17
  lsr B,x17,T
  dup v7.16b,wb
  dup v2.16b,wh
  lsr B,G,T
  dup v4.16b,wb
Lregexp_literal_scan:
  and T,E,4095
  // A final 16-byte copy can start at the last candidate.
  cmp T,4049
  hi 3f
  add T,D,32
  cmp T,x10
  hi 3f
  ldp q0,q16,[E]
  cmle v1.16b,v0.16b,0
  cmle v17.16b,v16.16b,0
  orr v3.16b,v0.16b,v6.16b
  orr v18.16b,v16.16b,v6.16b
  cmeq v3.16b,v3.16b,v2.16b
  cmeq v18.16b,v18.16b,v2.16b
  cmp x9,1
  eq 2f
  add B,E,x13
  ldp q5,q19,[B]
  orr v5.16b,v5.16b,v7.16b
  orr v19.16b,v19.16b,v7.16b
  cmeq v5.16b,v5.16b,v4.16b
  cmeq v19.16b,v19.16b,v4.16b
  and v3.16b,v3.16b,v5.16b
  and v18.16b,v18.16b,v19.16b
2:
  orr v1.16b,v1.16b,v3.16b
  orr v17.16b,v17.16b,v18.16b
  shrn v1.8b,v1.8h,4
  shrn v17.8b,v17.8h,4
  stp q0,q16,[D]
  fmov T,d1
  cbnz T,2f
  add E,E,16
  add D,D,16
  fmov T,d17
  cbnz T,2f
  add E,E,16
  add D,D,16
  b Lregexp_literal_scan
2:
  rbit C,T
21:
  clz T,C
  add E,E,T,lsr 2
  add D,D,T,lsr 2
  ldr x12,[E]
  orr B,x12,x17
  and B,x16,B
  eor B,B,G
  lsl C,C,T
  cbnz B,2f
  add x12,E,x9
  lsl B,x9,2
  lsl C,C,B
  b Lregexp_copy_replacement
2:
  and T,x12,255
  cbz T,6f
  tbnz T,7,8f
  // A repeated prefix can give many false candidates. Check the byte
  // that differed on this one in the next vector comparison.
  rbit B,B
  clz B,B
  and B,B,-8
  lsr x13,B,3
  lsr C,x17,B
  dup v7.16b,wc
  lsr C,G,B
  dup v4.16b,wc
  b 5f
3:
  cmp D,x10
  hs 8f
  ldrb wt,[E]
  cbz T,6f
  tbnz T,7,8f
  orr B,T,x17
  cmp H,wb,uxtb
  ne 5f
  lsr C,x17,8
  add x12,E,1
  lsr B,G,8
4:
  cbz B,4f
  ldrb wt,[x12],1
  orr wt,wt,w2
  and wt,wt,255
  lsr C,C,8
  cmp wt,wb,uxtb
  lsr B,B,8
  eq 4b
  ldrb wt,[E]
5:
  strb wt,[D],1
  add E,E,1
  b Lregexp_literal_scan
4:
  mov C,0
Lregexp_copy_replacement:
  mov F,E
  mov x14,x12
  mov E,x12
  mov x12,x11
4:
  ldrb wt,[x12],1
  cbz T,5f
  cmp T,36
  eq 8f
  orr x15,x15,T
  cmp D,x10
  hs 8f
  strb wt,[D],1
  b 4b
5:
  tbnz G,63,Lregexp_class_scan
  cbz C,Lregexp_literal_scan
  // Resume at the next candidate in this block. Refresh the speculative
  // bytes after the replacement since their output offset may differ.
  add B,D,16
  cmp B,x10
  hi Lregexp_literal_scan
  ldr q0,[E]
  str q0,[D]
  b 21b
Lregexp_remove_edges:
  ldrb wb,[x11]
  cbnz B,8f
  ldp G,x9,[T]
  cbz G,3f
  ldr H,[G,48]
  and H,H,0xffffffffffff
  ldp x16,x17,[H]
  mov x12,E
1:
  ldrb wt,[x12]
  cbz T,2f
  tbnz T,7,8f
  cmp T,64
  csel B,x16,x17,LO
  lsr B,B,T
  tbz B,0,2f
  add x12,x12,1
  b 1b
2:
  ldr H,[G,24]
  sub B,x12,E
  cmp B,H
  lo 3f
  mov F,E
  mov x14,x12
  mov E,x12
3:
  mov x12,E
  mov x16,0
  mov x17,0
  cbz x9,4f
  ldr H,[x9,48]
  and H,H,0xffffffffffff
  ldp x16,x17,[H]
  // Advance one unit after an empty prefix match.
  cmp E,F
  cinc x12,x12,EQ
4:
  // Copy ASCII in blocks. Only the trailing run can match the suffix.
  and B,E,4095
  cmp B,4080
  hi 41f
  add B,D,16
  cmp B,x10
  hi 41f
  ldr q0,[E]
  cmle v1.16b,v0.16b,0
  shrn v1.8b,v1.8h,4
  fmov T,d1
  str q0,[D]
  cbnz T,42f
  add E,E,16
  add D,D,16
  b 4b
42:
  rbit T,T
  clz T,T
  add E,E,T,lsr 2
  add D,D,T,lsr 2
41:
  cmp D,x10
  hs 8f
  ldrb wt,[E]
  cbz T,5f
  tbnz T,7,8f
  strb wt,[D],1
  add E,E,1
  b 4b
5:
  cbz x9,6f
  mov B,E
51:
  cmp B,x12
  ls 52f
  ldurb wt,[B,-1]
  cmp T,64
  csel H,x16,x17,LO
  lsr H,H,T
  tbz H,0,52f
  sub B,B,1
  b 51b
52:
  cmp E,x12
  lo 6f
  mov x12,B
  ldr H,[x9,24]
  sub B,E,x12
  cmp B,H
  b.lt 6f
  // A nullable suffix also matches once at the end of the input.
  cmp H,0
  csel F,E,x12,EQ
  mov x14,E
  sub D,D,B
6:
  mov A,0
  bl Lregexp_set_last
  ldr A,[K,48]
  ldr B,[S,CONCAT_TOP]
  sub x12,D,B
  cbz F,9f
  ldr H,[R,40]
  orr H,H,1
  str H,[R,40]
  // Legacy RegExp properties use byte offsets in a UTF-16 buffer.
  ldr B,[K,40]
  ldr B,[B,8]
  tbnz B,9,7f
  ldr B,[S,REGEXP_STATE]
  cbz B,7f
  stp A,A,[B]
  and T,A,0xffffffffffff
  sub F,F,T
  sub E,x14,T
  lsl F,F,1
  lsl E,E,1
  str xzr,[B,16]
  stp F,E,[B,24]
7:
  strb wzr,[D],1
  ldr B,[S,CONCAT_TOP]
  tbz x15,7,7f
  bl Lconcat_result
  b Lregexp_done
7:
  // Both input and replacement were ASCII. Reuse the byte count.
  bl Lconcat_bytes
  cmp B,32
  ls 7f
  sub B,B,1
  orr D,B,B,lsl 32
  mov C,32
  bl Lallocate_cell
  stp D,A,[C],STR_HEAD
  stp xzr,xzr,[C,STR_LEFT]
  orr A,C,0x800000000000
7:
  mov B,StrTag
  orr A,A,B
  b Lregexp_done
9:
  cmp x12,32
  lo Lregexp_done
  str A,[S,LENGTH_SOURCE]
  str x12,[S,LENGTH_UNITS]
  b Lregexp_done
8:
  ldr D,[K,40]
  b Lregexp_decode
#endif
