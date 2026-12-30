// Runtime calls made by machine code with live registers. x17 selects the operation.

// x12 is the callee and x13 is the plan. Return EQ on success.
Lopt_stub_replan:
  mov x17,4
  b Lopt_stub_spill
// A deferred closure made on a control-flow edge. x16 is its descriptor.
Lopt_stub_closure:
  mov x17,5
  b Lopt_stub_spill
// Join the x13 & 255 values from x12 down, for JOIN_APPEND in x13 >> 8 if the
// first one is a string. Return as Lopt_stub_concat.
Lopt_stub_join:
  mov A,x12
  and B,x13,255
  lsr C,x13,8
  mov x16,1
  cbz C,4f
  ldr D,[A]
  mov x17,StrTag>>48&65535
  cmp x17,D,lsr 48
  b.EQ 4f
  b 2f
// Add x12 and x13 if one is a string and the other a string, number,
// boolean, null or undefined. Return the string in x16, or zero.
// The caller saves its live registers. Clobbers x0-x15, x17 and d0-d31.
Lopt_stub_concat:
  mov x17,StrTag>>48&65535
  add x16,x25,3
  cmp x17,x12,lsr 48
  b.EQ 1f
  cmp x12,x16
  b.HI 2f
  cmp x17,x13,lsr 48
  b.NE 2f
  b 3f
1:
  cmp x17,x13,lsr 48
  b.EQ 6f
  cmp x13,x16
  b.HI 2f
3:
  mov x16,0
  b 7f
6:
  mov x16,2
7:
  mov A,x13
  mov B,x12
4:
  stp x24,x30,[sp,-48]!
  stp x26,x27,[sp,16]
  str x28,[sp,32]
  cbz x16,1f
  tbnz x16,1,8f
  bl Ljoin_values
  b 5f
8:
  bl Lconcat_shared
  b 5f
1:
  mov C,43
  bl Lbinary
5:
  mov x16,A
  ldp x26,x27,[sp,16]
  ldr x28,[sp,32]
  ldp x24,x30,[sp],48
  ret
2:
  mov x16,0
  ret
// In:  x12 = receiver, x13 = key, x17 = native id - CollectionMethods
// Out: x16 = result and EQ, or NE if the receiver has another class
// Clobbers: as Lopt_stub_concat
Lopt_stub_lookup:
  mov x9,ObjTag
  eor x1,x12,x9
  lsr x9,x1,48
  cmp x9,0
  b.NE 2f
  ldr x9,[x1,8]
  mov x10,SetCtor
  add x10,x10,x17,lsr 4
  cmp x9,x10
  b.NE 2f
  mov E,x13
  mov x9,ArrTag
  cmp E,x9
  b.LO 4f
  object_entry 5f
  b 6f
5:
  mov H,0
  b 6f
4:
  mov x9,StrTag>>48&65535
  cmp x9,E,lsr 48
  b.NE 41f
  mov x10,x30
  bl Lcollection_quick
  mov x30,x10
  b.EQ 6f
41:
  stp x24,x30,[sp,-64]!
  stp x26,x27,[sp,16]
  stp x28,x17,[sp,32]
  bl Lcollection_find
  ldp x26,x27,[sp,16]
  ldp x28,x17,[sp,32]
  ldp x24,x30,[sp],64
6:
  tbz x17,3,1f
  mov x16,x25
  cbz H,3f
  ldr x16,[H,COLLECTION_VALUE]
  b 3f
1:
  add x16,x25,2
  cmp H,0
  cinc x16,x16,NE
3:
  cmp x0,x0
2:
  ret
// The same for Array.isArray(x13), with NE for a proxy.
Lopt_stub_is_array:
  add x16,x25,2
  lsr x9,x13,48
  mov x10,ArrTag>>48&65535
  cmp x9,x10
  b.LO 3b
  mov x10,ErrorTag>>48&65535
  cmp x9,x10
  b.LO 1f
  orr x10,x9,2
  mov x11,FnTag>>48&65535
  cmp x10,x11
  b.NE 3b
  and x9,x13,0xffffffffffff
  ldr x10,[x9,8]
  adr x11,Lproxy_marker
  cmp x10,x11
  b.EQ 2f
  mov x10,ARRAY_PROTO
  add x10,x22,x10
  cmp x9,x10
  b.NE 3b
1:
  add x16,x16,1
  b 3b
2:
  cmp x25,0
  ret
Lopt_stub_grow:
  mov x17,1
  b Lopt_stub_spill
// Allocate x16 bytes for a cell of kind x17 in machine code. If the cell has a small bin,
// bits 8 and up of x17 are the bin instead (KIND_BIN).
// Out: x16 = cell
// Clobbers: x17, x30
Lopt_stub_alloc:
  tbz x17,KIND_BIN,1f
  // Go on with the next free run of the bin, as Lreserve_step does.
  stp x0,x30,[sp,-16]!
  add x30,x22,x17,lsr 8
  ldr x0,[x30,BIN_NEXT]
  cbz x0,2f
  ldr x17,[x0]
  str xzr,[x0]
  add x16,x0,x16
  str x16,[x30]
  lsr x16,x17,48
  add x16,x0,x16,lsl 3
  and x17,x17,0xffffffffffff
  stp x16,x17,[x30,BIN_END]
  mov x16,x0
  ldp x0,x30,[sp],16
  ret
2:
  ldp x0,x30,[sp],16
  and x17,x17,~(1<<KIND_BIN)
  sub x17,x17,x16,lsl 10
1:
  lsl x17,x17,4
Lopt_stub_spill:
  stp x23,x30,[sp,-416]!
  stp x24,x26,[sp,16]
  stp x27,x28,[sp,32]
  stp x0,x1,[sp,48]
  stp x2,x3,[sp,64]
  stp x4,x5,[sp,80]
  stp x6,x7,[sp,96]
  stp x8,x9,[sp,112]
  stp x10,x11,[sp,128]
  stp d0,d1,[sp,144]
  stp d2,d3,[sp,160]
  stp d4,d5,[sp,176]
  stp d6,d7,[sp,192]
  stp d8,d9,[sp,208]
  stp d10,d11,[sp,224]
  stp d12,d13,[sp,240]
  stp d14,d15,[sp,256]
  stp d16,d17,[sp,272]
  stp d18,d19,[sp,288]
  stp d20,d21,[sp,304]
  stp d22,d23,[sp,320]
  stp d24,d25,[sp,336]
  stp d26,d27,[sp,352]
  stp d28,d29,[sp,368]
  stp x12,x13,[sp,384]
  stp x14,x15,[sp,400]
  mov x24,SCRIPT_BYTES
  mov x26,ArrTag
  mov x27,ObjTag
  mov x28,FnTag
  tbz x17,2,6f
  tbz x17,0,7f
  mov A,x16
  bl Lclosure
  and x9,A,0xffffffffffff
  ldr x10,[K,FRAME_CONTEXT]
  ldr x11,[x9,8]
  ldr w11,[x11,FNDESC_SKIP]
  cbz x11,2f
1:
  ldr x10,[x10]
  subs x11,x11,1
  b.NE 1b
2:
  str x10,[x9,32]
  mov C,A
  b 3f
7:
  mov x9,x13
  mov x11,0
  bl Linterp_validate_this
  b 3f
6:
  tbnz x17,1,5f
  tbnz x17,0,2f
  mov B,x16
  lsr D,x17,4
  bl Lreserve
  b 3f
2:
  mov C,x16
  ldp F,D,[C]
  ldr E,[C,16]
  mov B,x13
  and G,D,ELEMENT_KIND
  and D,D,SEALED_FLAG-1
  bl Lgrow_elements
  b 3f
5:
  // Linterp_char_view has the index behind this frame.
  mov A,x16
  ldr D,[sp,416+8]
  bl Ltext_span
  text_units E,B
  mov C,-1
  cmp D,E
  b.HS 3f
  bl Ltext_unit
  mov C,A
3:
  mov x16,C
  ldp x14,x15,[sp,400]
  ldp x12,x13,[sp,384]
  ldp d28,d29,[sp,368]
  ldp d26,d27,[sp,352]
  ldp d24,d25,[sp,336]
  ldp d22,d23,[sp,320]
  ldp d20,d21,[sp,304]
  ldp d18,d19,[sp,288]
  ldp d16,d17,[sp,272]
  ldp d14,d15,[sp,256]
  ldp d12,d13,[sp,240]
  ldp d10,d11,[sp,224]
  ldp d8,d9,[sp,208]
  ldp d6,d7,[sp,192]
  ldp d4,d5,[sp,176]
  ldp d2,d3,[sp,160]
  ldp d0,d1,[sp,144]
  ldp x10,x11,[sp,128]
  ldp x8,x9,[sp,112]
  ldp x6,x7,[sp,96]
  ldp x4,x5,[sp,80]
  ldp x2,x3,[sp,64]
  ldp x0,x1,[sp,48]
  ldp x27,x28,[sp,32]
  ldp x24,x26,[sp,16]
  ldp x23,x30,[sp],416
  ret
