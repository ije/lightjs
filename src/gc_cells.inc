// Find and mark cells. The mark functions share C = start of the pool, D = its bytes in
// use and E = the row of page 0 (POOL_ROWS). The record of page I ends 16*I bytes below E.
//
// The mark stack has a word for each cell: the place of the cell in the pool in words
// (28 bits), its words (28 bits) and these flags.
#define CELL_BITS 28
#define CELL_FLAGS 56
#define CELL_WEAK 1     // a weak container
#define CELL_WAITED 2   // weak map entries wait for this cell

#ifdef __aarch64__
// Mark the live cell with the byte at OFF of the pool.
// Out: x9 = its word for the mark stack. Goes to SKIP if there is nothing to trace, to DEAD
// if the page has no live cell there, and to ODD if the cell is marked but needs a look at
// its page.
// Clobbers: x9 to x14
.macro mark_cell off,skip,dead,odd,shared=0
  lsr x9,\off,PAGE_BITS
  sub x10,E,x9,lsl 4
  ldr x10,[x10,-16]
  and x11,\off,PAGE_BYTES-1
  umull x11,w11,w10
  lsr x11,x11,32
  add x12,E,x9,lsl ROW_SHIFT
  lsr x13,x11,6
  add x12,x12,x13,lsl 4
  ldp x13,x14,[x12]
  lsr x13,x13,x11
  tbz x13,0,\dead
  lsr x13,x14,x11
  tbnz x13,0,\skip
  mark_bit \skip,\shared
  tbnz x10,PAGE_KIND+KIND_LEAF_BIT,\skip
  lsr x13,x10,PAGE_KIND+KIND_WEAK_BIT
  cbnz x13,\odd
  ubfx x10,x10,PAGE_CELL_WORDS,16
  lsl x9,x9,PAGE_BITS-3
  madd x9,x11,x10,x9
  orr x9,x9,x10,lsl CELL_BITS
.endm

// Set bit x11 of the marks at x12, whose old value is x14. Only one thread gets past this.
.macro mark_bit skip,shared
  mov x13,1
  lsl x13,x13,x11
.if \shared
  add x12,x12,8
  ldset x13,x14,[x12]
  lsr x14,x14,x11
  tbnz x14,0,\skip
.else
  orr x14,x14,x13
  str x14,[x12,8]
.endif
.endm

// The other cases of mark_cell, which returns here.
.macro mark_rest skip,done,dead,odd,name=
\dead:
  mov x15,x30
  bl Lmark_dead\name
  mov x30,x15
  cbz x9,\skip
  b \done
\odd:
  mov x15,x30
  bl Lmark_odd
  mov x30,x15
  cbz x9,\skip
  b \done
.endm

// In: x9 to x14 of mark_cell
// Out: x9 = word for the mark stack, or 0
.macro mark_dead name,shared
Lmark_dead\name:
  tst x10,STATE_TAIL<<PAGE_STATE
  b.EQ 1f
  sub x10,E,x9,lsl 4
  ldr w9,[x10,PAGE_LINK-16]
  sub x10,E,x9,lsl 4
  ldr x10,[x10,-16]
  mov x11,0
  add x12,E,x9,lsl ROW_SHIFT
  ldp x13,x14,[x12]
  tbz x13,0,1f
  tbnz x14,0,1f
  mark_bit 1f,\shared
  tbz x10,PAGE_KIND+KIND_LEAF_BIT,Lmark_odd
1:
  mov x9,0
  ret
.endm
mark_dead ,0
#if POOL_WORKERS
mark_dead _shared,1
#endif
Lmark_odd:
  ubfx x13,x10,PAGE_KIND,8
  tbz x10,PAGE_STATE,1f
  add x13,E,x9,lsl ROW_SHIFT
  add x13,x13,x11
  ldrb w13,[x13,ROW_KINDS]
  tbnz x13,KIND_LEAF_BIT,3f
1:
  // CELL_WEAK
  ubfx x13,x13,KIND_WEAK_BIT,1
  tst x10,STATE_WAITING<<PAGE_STATE
  b.EQ 2f
  mov x12,POOL_WAITS-POOL_ROWS
  add x12,x12,E
  add x12,x12,x9,lsl WAIT_SHIFT
  lsr x14,x11,6
  ldr x14,[x12,x14,lsl 3]
  lsr x14,x14,x11
  bfi x13,x14,1,1
2:
  tst x10,STATE_LARGE<<PAGE_STATE
  ubfx x14,x10,PAGE_CELL_WORDS,16
  b.EQ 4f
  sub x14,E,x9,lsl 4
  ldr w14,[x14,PAGE_LINK-16]
4:
  lsl x9,x9,PAGE_BITS-3
  madd x9,x11,x14,x9
  orr x9,x9,x14,lsl CELL_BITS
  orr x9,x9,x13,lsl CELL_FLAGS
  ret
3:
  mov x9,0
  ret
#else
// Mark the live cell with the byte at G of the pool, see the version for ARM64.
// Out: G = its word for the mark stack
// Clobbers: H, T, P, BITS
.macro mark_cell skip,dead,odd,bits=R
  mov T,G
  shr T,PAGE_BITS
  mov P,T
  shl P,4
  neg P
  mov P,[E+P-16]
  and dg,PAGE_BYTES-1
  mov dh,dp
  imul G,H
  shr G,32
  shl T,ROW_SHIFT
  mov H,G
  shr H,6
  shl H,4
  add H,E
  add H,T
  mov \bits,[H]
  bt \bits,G
  jnc \dead
  mov \bits,[H+8]
  bts \bits,G
  jc \skip
  mov [H+8],\bits
  bt P,PAGE_KIND+KIND_LEAF_BIT
  jc \skip
  mov \bits,P
  shr \bits,PAGE_KIND+KIND_WEAK_BIT
  jnz \odd
  shr P,PAGE_CELL_WORDS
  movzx dp,xp
  imul G,P
  shl T,PAGE_BITS-3-ROW_SHIFT
  add G,T
  shl P,CELL_BITS
  or G,P
.endm

// The other cases of mark_cell for a caller that needs R.
.macro mark_rest skip,done,dead,odd
\dead:
  push R
  call Lmark_dead
  jmp 1f
\odd:
  push R
  call Lmark_odd
1:
  pop R
  jnz(G,\done)
  jmp \skip
.endm

// In: G, H, T, P of mark_cell
// Out: G = word for the mark stack, or 0
// Clobbers: H, T, P, R
Lmark_dead:
  bt P,PAGE_STATE+2
  jnc 9f
  shr T,ROW_SHIFT-4
  neg T
  mov dt,[E+T+PAGE_LINK-16]
  mov P,T
  shl P,4
  neg P
  mov P,[E+P-16]
  shl T,ROW_SHIFT
  xor dg,dg
  bt qword ptr [E+T],0
  jnc 9f
  bts qword ptr [E+T+8],0
  jc 9f
  bt P,PAGE_KIND+KIND_LEAF_BIT
  jc 9f
Lmark_odd:
  mov R,P
  shr R,PAGE_KIND
  movzx dr,wr
  bt P,PAGE_STATE
  jnc 1f
  lea R,[E+T]
  movzx dr,byte ptr [R+G+ROW_KINDS]
  test R,1<<KIND_LEAF_BIT
  jnz 9f
1:
  // CELL_WEAK
  shr R,KIND_WEAK_BIT
  and R,1
  bt P,PAGE_STATE+3
  jnc 2f
  push R
  mov H,T
  shr H,ROW_SHIFT-WAIT_SHIFT
  lea H,[E+H+POOL_WAITS-POOL_ROWS]
  mov R,G
  shr R,6
  mov H,[H+R*8]
  pop R
  bt H,G
  jnc 2f
  or R,CELL_WAITED
2:
  bt P,PAGE_STATE+1
  jnc 3f
  mov P,T
  shr P,ROW_SHIFT-4
  neg P
  mov dp,[E+P+PAGE_LINK-16]
  jmp 4f
3:
  shr P,PAGE_CELL_WORDS
  movzx dp,xp
4:
  imul G,P
  shl T,PAGE_BITS-3-ROW_SHIFT
  add G,T
  shl P,CELL_BITS
  or G,P
  shl R,CELL_FLAGS
  or G,R
  ret
9:
  xor dg,dg
  ret
#endif

// Find a cell and its mark.
// In: G = value or address, C, D, E as above
// Out: G = first word of the live cell or 0, H = 128 if it is marked or outside the pool, else 0
// Clobbers: x9 to x14 on ARM64
// Preserves: all others
Lweak_block:
#ifdef __aarch64__
  and G,G,0x7fffffffffff
  sub G,G,C
  cmp G,D
  b.HS 3f
  lsr x9,G,PAGE_BITS
1:
  sub x10,E,x9,lsl 4
  ldr x11,[x10,-16]
  tst x11,STATE_TAIL<<PAGE_STATE
  b.EQ 2f
  ldr w9,[x10,PAGE_LINK-16]
  mov G,0
  b 1b
2:
  ubfx x10,x11,PAGE_CELL_WORDS,16
  and G,G,PAGE_BYTES-1
  umull x11,wg,w11
  lsr x11,x11,32
  add x12,E,x9,lsl ROW_SHIFT
  lsr x13,x11,6
  add x12,x12,x13,lsl 4
  ldp x13,x14,[x12]
  lsr x13,x13,x11
  lsr H,x14,x11
  ubfiz H,H,7,1
  mul x10,x11,x10
  lsl x9,x9,PAGE_BITS
  add G,C,x9
  add G,G,x10,lsl 3
  tbnz x13,0,4f
  mov G,0
  mov H,0
  ret
3:
  mov G,0
  mov H,128
4:
  ret

// Set the mark of the cell with the value G.
// Clobbers: G, H, x9 to x15
Lweak_keep:
  mov x15,x30
  bl Lweak_block
  mov x30,x15
  cbz G,1f
  mov x13,1
  lsl x13,x13,x11
  orr x14,x14,x13
  str x14,[x12,8]
1:
  ret

// Note that weak map entries wait for a cell.
// In: G = first word of the cell
// Out: H = 0 for the first entry
// Clobbers: x9 to x14
Lweak_wait:
  sub x9,G,C
  and x11,x9,PAGE_BYTES-1
  lsr x9,x9,PAGE_BITS
  sub x10,E,x9,lsl 4
  ldr x12,[x10,-16]
  umull x11,w11,w12
  orr x12,x12,STATE_WAITING<<PAGE_STATE
  str x12,[x10,-16]
  lsr x11,x11,32
  mov x12,POOL_WAITS-POOL_ROWS
  add x12,x12,E
  add x12,x12,x9,lsl WAIT_SHIFT
  lsr x13,x11,6
  add x12,x12,x13,lsl 3
  ldr x14,[x12]
  lsr H,x14,x11
  and H,H,1
  mov x13,1
  lsl x13,x13,x11
  orr x14,x14,x13
  str x14,[x12]
  ret
#else
.macro find_cell keep
  shl G,17
  shr G,17
  sub G,C
  cmp G,D
  jae 3f
  push A
  push B
  push T
  mov A,G
  shr A,PAGE_BITS
1:
  mov T,A
  shl T,4
  neg T
  mov B,[E+T-16]
  bt B,PAGE_STATE+2
  jnc 2f
  mov eax,[E+T+PAGE_LINK-16]
  xor dg,dg
  jmp 1b
2:
  and dg,PAGE_BYTES-1
  mov dh,db
  imul G,H
  shr G,32
  shl A,ROW_SHIFT
  mov T,G
  shr T,6
  shl T,4
  add T,E
  add T,A
  mov H,[T]
  bt H,G
  jnc 4f
  mov H,[T+8]
.if \keep
  bts H,G
  mov [T+8],H
.else
  bt H,G
  sbb H,H
  and H,128
  shr B,PAGE_CELL_WORDS
  movzx db,xb
  imul B,G
  shl A,PAGE_BITS-ROW_SHIFT
  lea G,[C+A]
  lea G,[G+B*8]
.endif
  pop T
  pop B
  pop A
  ret
4:
  xor dg,dg
  xor dh,dh
  pop T
  pop B
  pop A
  ret
3:
  xor dg,dg
  mov dh,128
  ret
.endm
  find_cell 0

// Set the mark of the cell with the value G.
// Clobbers: G, H
Lweak_keep:
  find_cell 1

// Note that weak map entries wait for a cell.
// In: G = first word of the cell
// Out: H = 0 for the first entry
Lweak_wait:
  push A
  push B
  push T
  mov A,G
  sub A,C
  mov T,A
  and dt,PAGE_BYTES-1
  shr A,PAGE_BITS
  mov B,A
  shl B,4
  neg B
  or byte ptr [E+B-16+PAGE_STATE/8],STATE_WAITING
  mov dh,[E+B-16]
  imul T,H
  shr T,32
  shl A,WAIT_SHIFT
  lea A,[E+A+POOL_WAITS-POOL_ROWS]
  mov B,T
  shr B,6
  lea A,[A+B*8]
  mov B,[A]
  xor dh,dh
  bts B,T
  adc H,0
  mov [A],B
  pop T
  pop B
  pop A
  ret
#endif

// Mark what the words from A to B refer to. They can be raw, tagged or interior pointers.
// DATA is the address of the pool or of its copy. C is always that of the pool.
// Clobbers: A, B, G, H, T, x9 to x16 on ARM64
// Preserves: C, D, E, J, P, K, S, R. Pushes at F.
.macro pool_scan name,step,shared=0
Lpool_\name:
#ifdef __aarch64__
.if \step == 1
  sub B,B,7
  // Bits 24..39 of every pool address are within POOL_BYTES >> 24
  // of the base, modulo 65536. Test both byte alignments in parallel.
  lsr x9,C,24
  dup v2.8h,w9
  mov x16,B
5:
  sub x11,x16,16
  cmp A,x11
  hi 1f
  ldur q0,[A,3]
  ldur q1,[A,4]
  sub v0.8h,v0.8h,v2.8h
  sub v1.8h,v1.8h,v2.8h
  umin v0.8h,v0.8h,v1.8h
  uminv h0,v0.8h
  umov w9,v0.h[0]
  add B,A,16
  cmp w9,POOL_BYTES >> 24
  ls 1f
  mov A,B
  mov B,x16
  b 5b
.else
  // Skip eight words at a time in the numeric tail of arrays and buffers.
  // A pool is smaller than 4 GiB. Bits 32..46 of any candidate thus
  // equal the base's or the next value. Discard the string tag at bit 47.
  add x10,A,64
  cmp B,x10
  lo 1f
5:
  sub x9,B,64
  ld4 {v0.8h-v3.8h},[x9]
  shl v2.8h,v2.8h,1
  sub v2.8h,v2.8h,v4.8h
  uminv h2,v2.8h
  umov w11,v2.h[0]
  cmp w11,2
  ls 1f
  mov B,x9
  cmp B,x10
  hs 5b
.endif
1:
  cmp A,B
  hs 4f
.if \step == 1
  ldr G,[A],1
.else
  // Push children in reverse order to visit fields in allocation order.
  ldr G,[B,-8]!
.endif
  and G,G,0x7fffffffffff
  sub G,G,C
  cmp G,D
  hs 1b
  mark_cell G,1b,2f,3f,\shared
7:
  str x9,[F],8
  b 1b
.if \shared
  mark_rest 1b,7b,2,3,_shared
.else
  mark_rest 1b,7b,2,3
.endif
4:
.if \step == 1
  mov B,x16
  cmp A,B
  lo 5b
.endif
  ret
#else
  push P
  push R
  minus(B,7)
1:
  cmp A,B
  hs 4f
  ld(G,A,0)
  plus(A,\step)
  shlq(G,17)
  shrq(G,17)
  minus(G,C)
  cmp G,D
  hs 1b
  mark_cell 1b,2f,3f
7:
  st(G,F,0)
  plus(F,8)
  jump 1b
2:
  call Lmark_dead
  jnz(G,7b)
  jump 1b
3:
  call Lmark_odd
  jnz(G,7b)
  jump 1b
4:
  pop R
  pop P
  ret
#endif
.endm
pool_scan packed,1
pool_scan words,8

// Make the address REG point into the copy at DATA.
.macro in_copy reg,data
.ifnc \data,C
  add \reg,\reg,\data
  sub \reg,\reg,C
.endif
.endm

// Set REG to E as above.
.macro pool_rows reg
  imm(\reg,POOL_ROWS)
#ifdef __aarch64__
  ldr x9,[S,POOL_MARK]
  add \reg,\reg,x9
#else
  add \reg,[S+POOL_MARK]
#endif
.endm
