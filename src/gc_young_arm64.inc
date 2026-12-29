// Only JIT object cells enter this span. A major collection treats them
// like any other pool allocation and cancels the active span.
Lyoung_reserve:
  keep(B,x30)
  keep(P,K)
  keep(J,R)
  ldr C,[S,YOUNG_START]
  tbnz C,63,Lyoung_old
  cbnz C,Lyoung_collect
Lyoung_open:
  ldr A,[S,POOL_FREE]
  cmn A,1
  b.EQ Lyoung_old
  ldr A,[S,POOL_SWEEP]
  cbnz A,Lyoung_old
  ldr A,[S,POOL_USED]
  ldr B,[S,POOL_BUDGET]
  cmp A,B
  b.HS Lyoung_old
  // A trimmed pool has room without growing.
  ldr P,[S,POOL_COLD]
  cbz P,1f
  ldp A,B,[P]
  ldr C,[P,16]
  cmp C,B
  b.NE 1f
  add K,P,YOUNG_BYTES
  add C,K,GC_RELEASE
  cmp C,B
  b.HI 1f
  stp A,B,[K]
  str B,[K,16]
  mov x16,POOL_COLD
  str K,[S,x16]
  b 2f
1:
  // Reserve space for the worst case, including promotion padding.
  ldr P,[S,POOL_FRESH]
  add K,P,YOUNG_BYTES
  add B,K,YOUNG_BYTES
  ldr C,[S,POOL_MARK]
  cmp B,C
  b.HS Lyoung_old
  str K,[S,POOL_FRESH]
2:
  ldr A,[S,POOL_TAG_BASE]
  add A,A,P,lsr 3
  mov B,0
  mov C,YOUNG_BYTES/8
  system(memset)
  mov A,S
  mov B,P
  mov C,K
  mov D,0
  system(js_leaf)
Lyoung_cell:
  str S,[S,YOUNG_CLEAN]
  str P,[S,YOUNG_START]
  str K,[S,YOUNG_END]
  mov C,P
  take(J,R)
  take(P,K)
  take(B,x30)
  add A,C,B
  str A,[S,YOUNG_TOP]
  b Lreserve_tag
Lyoung_old:
  take(J,R)
  take(P,K)
  take(B,x30)
  // Lend the inline bump path part of the current old allocation run.
  ldr C,[S,POOL_TOP]
  ldr D,[S,POOL_END]
  add A,C,B
  cmp A,D
  b.HI 1f
  add E,C,0x10000
  cmp E,D
  csel E,E,D,LO
  str E,[S,POOL_TOP]
  str A,[S,YOUNG_TOP]
  str E,[S,YOUNG_END]
  b Lreserve_tag
1:
  // A can point into the next run. The collector scans saved registers.
  mov A,0
  ldr C,[S,HEAP]
  add C,C,7
  and C,C,-8
  str C,[S,HEAP]
  b Lreserve

Lyoung_collect:
  ldr A,[S,POOL_USED]
  ldr B,[S,POOL_BUDGET]
  cmp A,B
  b.HS Lyoung_defer
  // Old allocations may have used up the promotion reserve.
  ldr A,[S,POOL_FRESH]
  ldr B,[S,POOL_MARK]
  add A,A,YOUNG_BYTES
  cmp A,B
  b.HS Lyoung_defer
  ldr A,[S,YOUNG_CLEAN]
  cbnz A,1f
  // Avoid a conservative old scan larger than the space it could free.
  ldr A,[S,POOL_FRESH]
  ldr B,[S,POOL_START]
  sub A,A,B
  mov B,YOUNG_BYTES*2
  cmp A,B
  b.LS 1f
Lyoung_defer:
  ldr A,[S,POOL_USED]
  add A,A,YOUNG_BYTES
  str A,[S,POOL_USED]
  mov A,-1
  str A,[S,YOUNG_START]
  str xzr,[S,YOUNG_TOP]
  str xzr,[S,YOUNG_END]
  b Lyoung_old
1:
  pool_forget
  ldr C,[S,YOUNG_START]
  ldr D,[S,YOUNG_END]
  sub D,D,C
  str xzr,[S,YOUNG_START]
  str xzr,[S,YOUNG_TOP]
  str xzr,[S,YOUNG_END]
  ldr E,[S,POOL_TAG_BASE]
  add E,E,C,lsr 3
  bl Lpool_roots
  bl Lcode_roots
  // Runtime stores can bypass the JIT. Treat the old pool as conservative
  // roots, including raw interior pointers, weak tables and array storage.
  ldr A,[S,YOUNG_CLEAN]
  cbnz A,1f
  ldr A,[S,POOL_START]
  mov B,C
  bl Lpool_words
  add A,C,D
  ldr B,[S,POOL_FRESH]
  bl Lpool_words
1:
  mov K,F
  mov P,R
  mov J,0
1:
  cmp P,F
  b.HS 2f
  ldr A,[P],8
  ldrb wb,[A]
  and B,B,127
  add J,J,B,lsl 3
  cmp J,D,lsr 3
  b.HI Lyoung_keep
  sub A,A,E
  add A,C,A,lsl 3
  add B,A,B,lsl 3
  bl Lpool_words
  b 1b
Lyoung_keep:
  // High survival: tenure the entire span until the next major mark.
  ldr A,[F,-8]!
  ldrb wb,[A]
  and B,B,127
  strb wb,[A]
  cmp F,R
  b.HI Lyoung_keep
  b Lyoung_defer
2:
  // All live cells are now queued. Keep root marks as pins. Also pin
  // every target of a field we cannot safely rewrite after copying.
  cmp K,F
  b.HS 3f
  ldr A,[K],8
  ldrb wb,[A]
  and B,B,127
  strb wb,[A]
  b 2b
3:
  sub A,R,POOL_RANGES
4:
  stp xzr,xzr,[A],16
  cmp A,R
  b.LO 4b
  mov K,F
  mov P,R
5:
  cmp P,K
  b.HS Lyoung_copy
  ldr x9,[P],8
  sub A,x9,E
  add A,C,A,lsl 3
  ldp x10,x11,[A]
  ldr x12,[A,NONEXT]
  orr x10,x10,x12
  cbnz x10,6f
  lsr x10,x11,48
  cmp x10,SHAPE_KIND
  b.NE 6f
  and x11,x11,0xffffffffffff
  ldr x11,[x11]
  ldrb w10,[x9]
  and x10,x10,127
  add x11,x11,32
  cmp x11,x10,lsl 3
  b.HI 6f
  // Only inline shapes have exclusively tagged JS values after [32].
  orr x9,x9,0x8000000000000000
  str x9,[P,-8]
  add A,A,PROTO
  add B,A,8
  bl Lpool_words
  b 5b
6:
  ldrb wb,[x9]
  orr B,B,128
  strb wb,[x9]
  and B,B,127
  add B,A,B,lsl 3
  bl Lpool_words
  b 5b

Lyoung_copy:
  ldr x17,[S,POOL_USED]
  add x17,x17,J
  str x17,[S,POOL_USED]
  ldr J,[S,POOL_FRESH]
  ldr x16,[S,POOL_TAG_BASE]
  mov P,R
1:
  cmp P,K
  b.HS 4f
  ldr x9,[P],8
  and x9,x9,0x7fffffffffffffff
  ldrb w10,[x9]
  tbnz x10,7,1b
  sub x9,x9,E
  add x9,C,x9,lsl 3
  add x11,x16,J,lsr 3
  add x12,x11,x10
  mov x13,x11
2:
  str xzr,[x13],8
  cmp x13,x12
  b.LO 2b
  strb w10,[x11]
  // The first word of an inline shape is unused. The source now holds
  // its forwarding address and the destination keeps a null list head.
  str J,[x9],8
  str xzr,[J],8
3:
  ldr x11,[x9],8
  str x11,[J],8
  sub x10,x10,1
  cmp x10,1
  b.HI 3b
  b 1b
4:
  // The vector sweep visits 32 tags at a time.
  ldr A,[S,POOL_START]
  sub B,J,A
  add B,B,255
  and B,B,-256
  add A,A,B
  ldr B,[S,POOL_FRESH]
  stp A,C,[sp,-32]!
  stp D,E,[sp,16]
  str A,[S,POOL_FRESH]
  mov C,A
  mov A,S
  mov D,0
  system(js_leaf)
  ldp D,E,[sp,16]
  ldp A,C,[sp],32
  ldr x16,[S,POOL_TAG_BASE]
  add B,x16,J,lsr 3
5:
  cmp J,A
  b.HS Lyoung_fix
  strb wzr,[B],1
  add J,J,8
  b 5b

Lyoung_fix:
  mov P,R
1:
  cmp P,K
  b.HS 4f
  ldr x9,[P],8
  tbz x9,63,1b
  and x9,x9,0x7fffffffffffffff
  sub x9,x9,E
  add x9,C,x9,lsl 3
  ldr x10,[x9]
  cmp x10,0
  csel x9,x9,x10,EQ
  ldr x10,[x9,8]
  and x10,x10,0xffffffffffff
  ldr x10,[x10]
  add x9,x9,32
  add x10,x10,x9
2:
  cmp x9,x10
  b.HS 1b
  ldr x11,[x9],8
  eor x11,x11,OBJECT_TAG
  sub x12,x11,C
  cmp x12,D
  b.HS 2b
  tst x12,7
  b.NE 2b
  lsr x12,x12,3
  ldrb w13,[E,x12]
  tbnz x13,7,2b
  cbz x13,2b
  ldr x11,[x11]
  orr x11,x11,OBJECT_TAG
  str x11,[x9,-8]
  b 2b
4:
  // Return the holes between pinned cells to the old pool. Reuse one
  // large hole directly so workloads with few survivors stay in place.
  ldr x17,[S,POOL_FREE]
  bl Lyoung_sweep
  add A,S,0x2000
  add A,A,POOL_FREE-0x2000
1:
  ldr P,[A]
  cmp P,x17
  b.EQ 3f
  ldp B,K,[P]
  sub K,K,P
  and K,K,-256
  cmp K,YOUNG_BYTES/2
  b.HS 2f
  mov A,P
  b 1b
2:
  str B,[A]
  add K,K,P
  b Lyoung_cell
3:
  // Pinned cells keep this span. The next one makes the pool larger, so it counts.
  ldr A,[S,POOL_USED]
  add A,A,YOUNG_BYTES
  str A,[S,POOL_USED]
  b Lyoung_open
