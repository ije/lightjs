// Object spread and rest for a site that knows its names when it is compiled.
// The site remembers source layouts, which slots to copy from each and the
// layout of the result, with room for the names that the literal adds.

// The entry of layout kind in the side record dst of a site.
.macro copy_entry dst,kind,tmp
  eor \tmp,\kind,\kind,lsr 9
  ubfx \tmp,\tmp,3,COPY_HASH_BITS
  add \dst,\dst,\tmp,lsl COPY_ENTRY_SHIFT
.endm

// In: A = source, B = operands of CopyFields
// Out: A = new object
// Clobbers: B, C, D, E, F, G, H, T, x9-x17, d0
// Preserves: P, K, J, S, R, x24-x28
Lcopy_fields:
  entry
  mov R,A
  eor G,A,OBJECT_TAG
  sub D,G,S
  cmp D,SCRIPT_SIZE
  hs Lcopy_generic
  ldr D,[G,OBJ_KIND]
  cbz D,Lcopy_generic
  ldr E,[G,NONEXT]
  tbnz E,SLOTS_BIT,Lcopy_generic
  ldr E,[B,COPY_SOURCE]
  cmp D,E
  ne Lcopy_other
// B = entry, G = raw source, R = tagged source
Lcopy_known:
  ldp F,H,[B,COPY_MASK]
  ldr wb,[B,COPY_SIZE]
  reserve_cell 7f
1:
  stp xzr,H,[C]
  root_proto D,E
  stp D,xzr,[C,PROTO]
  orr A,C,OBJECT_TAG
  add C,C,OBJ_HEADER
  ldr D,[G,OBJ_KIND]
  add G,G,OBJ_HEADER
  lsr D,D,48
  cmp D,OUTLINE_KIND
  ne 2f
  ldr G,[G]
2:
  // Without exclusions, the slots keep their places.
  add D,F,1
  tst D,F
  ne 5f
3:
  tbz F,1,4f
  ldp D,E,[G],16
  stp D,E,[C],16
  lsr F,F,2
  b 3b
4:
  tbz F,0,6f
  ldr D,[G]
  str D,[C]
  leave
5:
  rbit D,F
  clz D,D
  ldr E,[G,D,lsl 3]
  str E,[C],8
  sub D,F,1
  ands F,F,D
  ne 5b
6:
  leave
7:
  keep(F,H)
  keep(G,G)
  bl Lreserve
  take(G,D)
  take(F,H)
  jump 1b

Lcopy_other:
  cbz E,Lcopy_learn
  ldr T,[B,COPY_MORE]
  cbz T,Lcopy_learn
  copy_entry T,D,E
  ldr E,[T,COPY_SOURCE]
  cmp D,E
  ne Lcopy_learn
  mov B,T
  jump Lcopy_known

// Work out the entry for the layout D of source G and add it to the site.
.set COPY_SITE,0       // operands
.set COPY_KIND,8       // layout of the source
.set COPY_KEYS,16      // names of the site, like a layout
.set COPY_AT,24        // offset of the current name
.set COPY_KEEP,32      // slots to copy
.set COPY_ADDED,40     // names that the source lacks
.set COPY_LEFT,48      // slots that the new layout still lacks
.set COPY_LAYOUT,56    // new layout and its bytes
.set COPY_ROOT,72
.set COPY_FRAME,80
Lcopy_learn:
  lsr E,D,48
  compare_shape E
  ne Lcopy_generic
  and E,D,0xffffffffffff
  ldr F,[E]
  sub F,F,8
  cmp F,MAX_SHAPE_FIELDS*8
  hs Lcopy_generic
  sub SP,SP,COPY_FRAME
  stp B,D,[SP,COPY_SITE]
  bl Lcopy_site_names
  stp C,xzr,[SP,COPY_KEYS]
  mov D,MAX_SHAPE_FIELDS-1
  sub D,D,F,lsr 3
  mov E,-1
  lsr E,E,D
  ldr D,[SP,COPY_KIND]
  untag D
  mov G,1
11:
  // Leave out private names.
  ldr H,[D,8]!
  ldrb wh,[H]
  cmp H,HIDDEN_NAME
  ne 12f
  bic E,E,G
12:
  lsl G,G,1
  subs F,F,8
  hs 11b
  stp E,xzr,[SP,COPY_KEEP]
1:
  bl Lcopy_next_name
  cbz B,3f
  ldr E,[SP,COPY_SITE]
  ldrh we,[E,COPY_FLAGS]
  tbz E,0,2f
  cbz D,1b
  // Leave out a name that the pattern has read.
  ldr E,[SP,COPY_KIND]
  untag E
  sub D,D,E
  lsr D,D,3
  sub D,D,1
  mov E,1
  lsl E,E,D
  ldr F,[SP,COPY_KEEP]
  bic F,F,E
  str F,[SP,COPY_KEEP]
  jump 1b
2:
  cbnz D,1b
  ldr E,[SP,COPY_ADDED]
  add E,E,1
  str E,[SP,COPY_ADDED]
  jump 1b
3:
  // F = slots to copy, T = fields, x9 = bytes with room for computed keys.
  ldp H,T,[SP,COPY_KEEP]
  str H,[SP,COPY_LEFT]
  fmov d0,H
  cnt v0.8b,v0.8b
  addv b0,v0.8b
  fmov wf,s0
  add T,T,F
  cbz T,Lcopy_unknown
  cmp T,MAX_SHAPE_FIELDS
  hi Lcopy_unknown
  ldp B,D,[SP,COPY_SITE]
  ldrh we,[B,COPY_FLAGS]
  add x9,T,E,lsr 1
  mov E,MAX_SHAPE_FIELDS
  cmp x9,E
  csel x9,x9,E,LO
  lsl x9,x9,3
  // Go on from the layout of the source if it fits.
  and E,D,0xffffffffffff
  lsr D,D,48
  cmp D,SHAPE_KIND
  ne 5f
  ldr C,[E]
  cmp C,F,lsl 3
  ne 5f
  mov F,C
  ldr D,[S,SHAPE_BASE]
  sub D,E,D
  cmp D,0x1000000-4096
  hs 4f
  ldr D,[E,SHAPE_FACT]
  tbz D,FACT_FIXED_BIT,41f
  ldr E,[E,FIXED_PLAIN]
41:
  ldr D,[E,-24]
  ldr C,[D,-16]
  cmp x9,C
  hi 5f
  mov x9,D
  str xzr,[SP,COPY_LEFT]
  jump 7f
4:
  // The layout of a literal has no spare slots.
  cmp x9,C
  eq 9f
5:
  add E,S,SHAPE_ROOTS
  add E,E,24
51:
  ldr C,[E,-16]
  cmp C,x9
  hs 52f
  add E,E,32
  jump 51b
52:
  mov x9,E
  mov F,0
6:
  ldr H,[SP,COPY_LEFT]
  cbz H,7f
  sub T,H,1
  and T,T,H
  str T,[SP,COPY_LEFT]
  rbit H,H
  clz H,H
  ldr T,[SP,COPY_KIND]
  untag T
  add T,T,H,lsl 3
  ldr B,[T,8]
  bl Lshape_child
  cbz G,Lcopy_unknown
  mov E,G
  add F,F,8
  jump 6b
7:
  // Append the names of the literal.
  str xzr,[SP,COPY_AT]
  ldr D,[SP,COPY_ADDED]
  cbz D,82f
8:
  stp E,F,[SP,COPY_LAYOUT]
  str x9,[SP,COPY_ROOT]
81:
  bl Lcopy_next_name
  cbz B,83f
  cbnz D,81b
  permanent_name B,F
  lo 811f
  bl Lintern_key
  cbz B,Lcopy_unknown
811:
  ldp E,F,[SP,COPY_LAYOUT]
  ldr x9,[SP,COPY_ROOT]
  str B,[S,NAMED_STORE]
  bl Lshape_child
  str xzr,[S,NAMED_STORE]
  cbz G,Lcopy_unknown
  mov E,G
  add F,F,8
  jump 8b
83:
  ldr E,[SP,COPY_LAYOUT]
  ldr x9,[SP,COPY_ROOT]
82:
  ldr C,[x9,-16]
9:
  // Copies do not join. E = new layout, C = its bytes
  mov x9,E
  bl Lfact_drop
  mov D,SHAPE_TAG
  orr H,E,D
  add C,C,OBJ_HEADER
  ldp B,D,[SP,COPY_SITE]
  ldr F,[SP,COPY_KEEP]
  mov T,B
  ldr E,[B,COPY_SOURCE]
  cbz E,92f
  // A second layout: remember more of them outside the bytecode.
  ldr T,[B,COPY_MORE]
  cbnz T,91f
  interp_pool T,COPY_MORE_BYTES,E,G,93f
  str T,[B,COPY_MORE]
  mov E,COPY_MORE_BYTES
90:
  sub E,E,1<<COPY_ENTRY_SHIFT
  add G,T,E
  str xzr,[G,COPY_SOURCE]
  cbnz E,90b
91:
  copy_entry T,D,E
92:
  str wc,[T,COPY_SIZE]
  stp D,F,[T,COPY_SOURCE]
  str H,[T,COPY_RESULT]
  mov B,T
  mov w15,0x80000000
  bl Linterp_code_stale
  add SP,SP,COPY_FRAME
  eor G,R,OBJECT_TAG
  jump Lcopy_known
93:
  mov T,B
  jump 92b

// Out: C = names of site B, like a layout. Clobbers: E
Lcopy_site_names:
  ldrh wc,[B,COPY_NAMES]
  ldr E,[K,FRAME_CONSTS]
  ldr C,[E,C,lsl 3]
  untag C
  ret

// In: SP = frame of Lcopy_learn
// Out: B = next name or 0, D = its slot in the source or 0
// Clobbers: C, E, F, G, H, T
Lcopy_next_name:
  ldp C,T,[SP,COPY_KEYS]
  mov B,0
  ldr E,[C]
  cmp T,E
  hs 1f
  add T,T,8
  str T,[SP,COPY_AT]
  ldr B,[C,T]
  ldr D,[SP,COPY_KIND]
  b Lshape_find
1:
  ret

Lcopy_unknown:
  ldr B,[SP,COPY_SITE]
  add SP,SP,COPY_FRAME
// Copy from any value.
Lcopy_generic:
  mov D,0
  ldrh we,[B,COPY_FLAGS]
  tbz E,0,1f
  // The slots of the excluded names do not matter.
  bl Lcopy_site_names
  ldr E,[C]
  cbz E,1f
  mov D,SHAPE_TAG
  orr B,C,D
  bl Lnew_shape
  mov D,A
1:
  keep(D,D)
  bl Lnew_fields
  take(D,E)
  mov B,A
  mov A,R
  mov C,OwnSpread
  bl Lcopy_own
  leave

// Add the fields of a source with a layout to a target that has one. The
// table remembers the resulting layout and the place of each field for pairs
// of layouts.
// In: R = frame of Lcopy_own, C = raw source, D = its layout
// Out: EQ if the target has the fields, else nothing changed
// Clobbers: B, F, G, H, T, x9-x17
// Preserves: A, C, D, E, P, K, J, S, R
Lmerge_fields:
  ldp F,G,[R,16]
  cbnz G,8f
  cmp F,OwnSpread
  mov G,ObjectAssign
  ccmp F,G,4,NE
  ne 8f
  ldr B,[R,8]
  eor B,B,OBJECT_TAG
  sub G,B,S
  cmp G,SCRIPT_SIZE
  hs 8f
  ldp G,H,[B]
  cbnz G,8f
  lsr G,H,48
  sub G,G,SHAPE_KIND
  cmp G,(EMPTY_KIND>>48)-SHAPE_KIND
  hi 8f
  ldp x9,x10,[B,PROTO]
  tst x10,7
  ne 8f
  // The source can have indexes in its layout.
  tbnz x10,SLOTS_BIT,8f
  cmp F,OwnSpread
  eq 1f
  // Object.assign can find a setter.
  add x10,S,OBJECT_PROTO
  orr x10,x10,OBJECT_TAG
  cmp x9,x10
  ne 8f
1:
  ldr T,[S,MERGE_TABLE]
  cbz T,7f
2:
  eor G,H,D,lsr 5
  eor G,G,G,lsr 12
  ubfx G,G,3,MERGE_HASH_BITS
  add T,T,G,lsl MERGE_ROW_SHIFT
  ldp x10,x11,[T,MERGE_TARGET]
  cmp x10,H
  ccmp x11,D,0,EQ
  ne Lmerge_learn
  cmp F,OwnSpread
  eq Lmerge_known
  ldp x10,x11,[T,MERGE_HEAD]
  ldr x12,[S,OBJECT_PROTO]
  ldr x13,[S,MEMBER_EPOCH]
  cmp x10,x12
  ccmp x11,x13,0,EQ
  ne Lmerge_learn
// B = raw target, T = row
Lmerge_known:
  ldp G,x10,[T,MERGE_RESULT]
  str G,[B,OBJ_KIND]
  add x11,C,OBJ_HEADER
  lsr G,D,48
  cmp G,OUTLINE_KIND
  ne 3f
  ldr x11,[x11]
3:
  add x12,T,MERGE_SLOTS
4:
  ldr G,[x11],8
  ldrb wh,[x12],1
  str G,[B,H,lsl 3]
  subs x10,x10,1
  ne 4b
  ret
8:
  cmp S,0
  ret
7:
  function_record T,MERGE_BYTES,x10,xzr,8b
  str T,[S,MERGE_TABLE]
  mov x10,MERGE_BYTES
71:
  sub x10,x10,16
  add x11,T,x10
  stp xzr,xzr,[x11]
  cbnz x10,71b
  jump 2b

.set MERGE_SAVED_FIELDS,64  // places of the fields
.set MERGE_SAVED_AT,80      // offset of the current name
.set MERGE_SAVED_LAYOUT,88  // layout so far, its bytes and root
.set MERGE_FRAME,112
Lmerge_learn:
  and x10,D,0xffffffffffff
  ldr x11,[x10]
  sub x11,x11,8
  cmp x11,MERGE_FIELDS*8
  hs 8b
  // Only the trees have layouts with spare slots, and a root.
  ands x9,H,0xffffffffffff
  ne 1f
  add x9,S,SHAPE_ROOTS
  add x9,x9,SHAPE_DEFAULT_ROOT
1:
  sub x11,x9,S
  cmp x11,COMPACT_SIZE
  lo 2f
  ldr x12,[S,SHAPE_BASE]
  sub x12,x9,x12
  mov x11,0
  cmp x12,0x1000000-4096
  hs 3f
2:
  ldur x11,[x9,-24]
3:
  sub SP,SP,MERGE_FRAME
  stp A,B,[SP]
  stp C,D,[SP,16]
  stp E,F,[SP,32]
  stp T,x30,[SP,48]
  str xzr,[SP,MERGE_SAVED_AT]
  mov E,x9
  ldr F,[E]
  mov x9,x11
  str xzr,[T,MERGE_TARGET]
3:
  stp E,F,[SP,MERGE_SAVED_LAYOUT]
  str x9,[SP,MERGE_SAVED_LAYOUT+16]
  ldr T,[SP,24]
  untag T
  ldr G,[SP,MERGE_SAVED_AT]
  ldr H,[T]
  cmp G,H
  hs 6f
  add G,G,8
  str G,[SP,MERGE_SAVED_AT]
  ldr B,[T,G]
  if_private_key B,H,wh,7f
  // A root has no names to compare.
  cbz F,4f
  mov D,SHAPE_TAG
  orr D,D,E
  bl Lshape_find
  cbz D,4f
  ldp E,F,[SP,MERGE_SAVED_LAYOUT]
  ldr x9,[SP,MERGE_SAVED_LAYOUT+16]
  sub D,D,E
  sub D,D,8
  jump 5f
4:
  ldr F,[SP,40]
  cmp F,OwnSpread
  eq 41f
  if_symbol_key B,H,wh,71f
40:
  add C,S,OBJECT_PROTO
  bl Lscan_prototype
  cbnz D,7f
  ldr G,[SP,MERGE_SAVED_AT]
  ldr T,[SP,24]
  untag T
  ldr B,[T,G]
41:
  ldp E,F,[SP,MERGE_SAVED_LAYOUT]
  ldr x9,[SP,MERGE_SAVED_LAYOUT+16]
  cbz x9,7f
  ldr G,[x9,-16]
  cmp F,G
  hs 7f
  bl Lshape_child
  cbz G,7f
  mov D,F
  mov E,G
  add F,F,8
5:
  add D,D,OBJ_HEADER
  lsr D,D,3
  ldr G,[SP,MERGE_SAVED_AT]
  lsr G,G,3
  add G,SP,G
  strb wd,[G,MERGE_SAVED_FIELDS-1]
  jump 3b
6:
  // E = result, H = bytes of the names. Copies do not join.
  mov x9,E
  bl Lfact_drop
  lsr x10,H,3
  mov G,SHAPE_TAG
  orr G,G,E
  ldp T,x30,[SP,48]
  stp G,x10,[T,MERGE_RESULT]
  // Only Object.assign has looked for setters.
  ldr F,[SP,40]
  ldr x10,[S,OBJECT_PROTO]
  ldr x11,[S,MEMBER_EPOCH]
  cmp F,OwnSpread
  csinv x10,x10,xzr,NE
  stp x10,x11,[T,MERGE_HEAD]
  ldr q0,[SP,MERGE_SAVED_FIELDS]
  str q0,[T,MERGE_SLOTS]
  ldp A,B,[SP]
  ldp C,D,[SP,16]
  ldp E,F,[SP,32]
  add SP,SP,MERGE_FRAME
  ldr H,[B,OBJ_KIND]
  stp H,D,[T,MERGE_TARGET]
  jump Lmerge_known
71:
  ldr B,[B,-SYMBOL_TEXT]
  jump 40b
7:
  ldp A,B,[SP]
  ldp C,D,[SP,16]
  ldp E,F,[SP,32]
  ldp T,x30,[SP,48]
  add SP,SP,MERGE_FRAME
  cmp S,0
  ret
