// Calls of an array callback. A dense array and an ordinary bytecode function
// need no dispatch for each element. Each call has the frame of
// Linterp_invoke, so exceptions, returns and stack walks work as usual.
#define ARRAY_RUN_DESC   ARRAY_METHOD_START   // descriptor, or 0 to call through Ldispatch
#define ARRAY_RUN_ENV    ARRAY_METHOD_COUNT
#define ARRAY_RUN_THIS   ARRAY_METHOD_AUX     // receiver, unless the function is an arrow
#define ARRAY_RUN_BYTES  ARRAY_METHOD_DEST    // register frame
#define ARRAY_RUN_ARGS   4                    // most that a method passes
#define ARRAY_RUN_RECORD 96                   // saved state above the frame header

// Check what does not change between the calls.
// In: R = method frame, C = method
// Clobbers: A, B, D, E, F, G, H, T
// Preserves: C, P, K, J, S, R
Larray_prepare:
  str xzr,[R,ARRAY_RUN_DESC]
  ldr A,[R,ARRAY_METHOD_VIEW]
  cbnz A,9f
  ldr A,[R,ARRAY_METHOD_OBJ]
  lsr A,A,48
  mov B,ArrTag>>48&65535
  cmp A,B
  b.NE 9f
  ldr A,[R,ARRAY_METHOD_X]
  cmp A,FUNCTION_TAG
  b.LO 9f
  eor A,A,FUNCTION_TAG
  sub B,A,S
  cmp B,SCRIPT_SIZE
  b.HS 9f
  ldr D,[A,8]
  sub B,D,S
  cmp B,STRINGS
  b.LO 9f
  cmp B,SCRIPT_SIZE
  b.HS 9f
  ldr E,[D,ENTRY_PC]
  adr F,Linterp_enter
  cmp E,F
  b.NE 9f
  ldr G,[D,FLAGS]
  mov E,BOUND+NEED_ARGS+NEED_TARGET+REST_PARAM+IS_CLASS
  tst G,E
  b.NE 9f
  mov H,JS_TAG
  cmp C,ARRAY_METHOD_reduce
  b.EQ 1f
  cmp C,ARRAY_METHOD_reduceRight
  b.EQ 1f
  ldr H,[R,ARRAY_METHOD_Y]
1:
  tbnz G,1,3f
  tbnz G,14,3f
  // A sloppy function gets an object as this.
  cmp H,ARRAY_TAG
  b.HS 3f
  sub E,H,JS_TAG
  cmp E,1
  b.HI 9f
  ldr H,[S,ROOT_ENV+RECEIVER]
3:
  ldr E,[D,FNDESC_NPARAMS]
  cmp E,16
  b.HI 9f
  ldr E,[D,FNDESC_FRAME]
  mov F,ARRAY_RUN_ARGS*8
  cmp E,F
  csel E,E,F,HI
  mov F,sp
  sub F,F,E
  sub F,F,256
  add F,F,STACK_BUDGET
  cmp F,BP
  b.LO 9f
  str E,[R,ARRAY_RUN_BYTES]
  ldr E,[A,32]
  stp D,E,[R,ARRAY_RUN_DESC]
  str H,[R,ARRAY_RUN_THIS]
9:
  ret

// Call the function for the element at ARRAY_METHOD_I.
// In: A = index, R = method frame, sp = R, x9 = descriptor
// Out: A = result at Larray_called. Elements that need a lookup go to
//      Larray_visit with the index in A.
// Clobbers: every register not preserved
// Preserves: P, K, J, S, R
Larray_run:
  ldr F,[R,ARRAY_METHOD_OBJ]
  and B,F,0xffffffffffff
  ldr C,[B]
  cmp A,C
  b.HS Larray_visit
  ldr C,[B,16]
  ldr E,[C,A,lsl 3]
  add C,JS_TAG,ArrayHole
  cmp E,C
  b.EQ Larray_visit
  array_value E
  ldr w10,[S,INTERRUPT]
  cbnz w10,Larray_visit
  scvtf d0,A
  ldr C,[R,ARRAY_METHOD_ID]
  mov G,3
  sub x17,sp,ARRAY_RUN_RECORD+80
  cmp C,ARRAY_METHOD_reduce
  b.EQ 1f
  cmp C,ARRAY_METHOD_reduceRight
  b.NE 2f
1:
  // Without an initial value the first element starts the result.
  ldr H,[R,ARRAY_METHOD_OUT]
  add C,JS_TAG,ArrayHole
  cmp H,C
  b.EQ Larray_visit
  mov G,4
2:
  // Cover the new frame before anything is in it.
  ldr x15,[R,ARRAY_RUN_BYTES]
  sub x15,x17,x15
  mov sp,x15
  mov x12,x17
  tbz G,2,3f
  str H,[x12,-8]!
3:
  str E,[R,ARRAY_METHOD_ITEM]
  fmov x10,d0
  stp x10,E,[x12,-16]
  str F,[x12,-24]
  bl Larray_enter
  b Larray_called
// In: x9 = descriptor, x17 = frame with its arguments and room for the record
//     above it, x15 = sp = end of the frame, G = argument count
// Out: A = result
// Clobbers: every register not preserved
// Preserves: P, K, J, S, R
Larray_enter:
  ldr x10,[S,INTERP_TOP]
  ldr x11,[S,INTERP_PC]
  add x12,x17,80
  stp R,x30,[x12,80]
  stp K,J,[x12,64]
  stp x10,x11,[x12,48]
  stp P,J,[x12,32]
  stp K,R,[x12,16]
  ldr x10,[S,HANDLER]
  adr x11,Linterp_caught
  stp x10,x11,[x12]
  str x12,[S,HANDLER]
  ldp x12,x13,[R,ARRAY_RUN_ENV]
  ldr x10,[x9,FLAGS]
  tbz x10,1,3f
  ldr x13,[x12,RECEIVER]
3:
  ldr x10,[R,ARRAY_METHOD_X]
  stp x12,x13,[x17,FRAME_CONTEXT]
  stp x10,xzr,[x17,FRAME_CALLEE]
  stp xzr,K,[x17,FRAME_RETURN]
  str G,[x17,FRAME_ARGC]
  ldr x16,[x9,FNDESC_CONSTS]
  ldr x14,[x9,FNDESC_NPARAMS]
  str x16,[x17,FRAME_CONSTS]
4:
  cmp x14,G
  b.LS 5f
  add G,G,1
  sub x10,x17,G,lsl 3
  str JS_TAG,[x10]
  b 4b
5:
  str x15,[x17,FRAME_SP]
  mov K,x17
  str K,[S,INTERP_TOP]
  mov x14,x9
  b Linterp_jit_enter
