// Sites with several layouts or callees in the object tier. When a guess
// fails, Lflow_remember keeps what the cache of the site held before the
// interpreter learns the new case. The next compilation tests all of them.
// The records of a function follow its map of failed guesses.
#define WAY_PC       0      // offset in the bytecode + 1, or 0
#define WAY_CACHE    8      // the instruction from IC_WAY
#define WAY_SIZE     56
#define WAY_BYTES    44     // of the cache
#define WAY_RECORDS  8      // of a function
#define WAY_ROOM     (WAY_RECORDS*WAY_SIZE)
#define IC_WAY       6      // first word of the cache in GetNamed, SetNamed and Call
#define WAYS         4      // tests of one site
#define CALL_WAYS    3      // inlined callees of one site

// Calls: an inlined function with other callees behind it
#define WY_NEXT      0      // LB_* record of the state before the call
#define WY_JOIN      8      // LB_* record after it
#define WY_COUNT     16     // callees left
#define WY_LIST      24
#define WY_SIZE      (WY_LIST+WAYS*8)

// Size of the map of a function without the records.
// In: G = descriptor
// Out: D = size
.macro flow_map_size
  mov D,[G+FNDESC_CODE_END]
  sub D,[G+FNDESC_CODE]
  shr D,3
  add D,8
  and D,-8
.endm

// Out: ZF = 0 if the instruction at B has a case that can be tested
// Clobbers: C, T
Lflow_is_way:
  cmp word ptr [B],OP_Call
  je 2f
  mov edx,[B+IC_WAY]
  test edx,edx
  jg 9f
  jz 1f
  cmp edx,IC_OWN_GETTER
  jae 8f
  cmp word ptr [B],OP_GetNamed
  jne 8f
  test SP,SP
9:
  ret
1:
  // A property of a prototype, not of the list of the receiver
  cmp word ptr [B],OP_GetNamed
  jne 8f
  cmp qword ptr [B+18],0
  jne 8f
  mov T,[B+42]
  cmp T,[S+MEMBER_EPOCH]
  jne 11f
  mov T,[B+34]
  test T,T
  jz 9b
  test qword ptr [T+PROP_FLAGS],~(WRITABLE+CONFIG+ENUMERABLE)
  jnz 8f
11:
  cmp qword ptr [B+26],0
  ret
2:
  cmp qword ptr [B+IC_WAY],0
  ret
8:
  cmp C,C
  ret
// The word that tells two cases of the instruction at B apart: its callee or
// its layout. Out: T. Clobbers flags.
Lflow_way_key:
  mov T,[B+IC_WAY]
  cmp word ptr [B],OP_Call
  je 1f
  mov T,[B+IC_WAY+4]
1:
  ret

// In: G = descriptor, A = its map, J = instruction whose guess failed
// Clobbers: B, C, D, H, T, flags
// Preserves: the others
Lflow_remember:
  // The access runs next, and its site learns instead of sharing.
  mov dword ptr [S+SHARED_READS],0
  movzx edx,word ptr [J]
  cmp C,OP_Call
  je 1f
  cmp C,OP_GetNamed
  je 1f
  cmp C,OP_SetNamed
  jne 9f
1:
  mov B,J
  call Lflow_is_way
  jz 9f
  call Lflow_way_key
  flow_map_size
  lea H,[A+D]
  mov C,J
  sub C,[G+FNDESC_CODE]
  inc C
  mov D,WAY_RECORDS
2:
  cmp dword ptr [H+WAY_PC],0
  je 4f
  cmp [H+WAY_PC],edx
  jne 3f
  cmp T,[H+WAY_CACHE]
  je 9f
  cmp T,[H+WAY_CACHE+4]
  je 9f
3:
  add H,WAY_SIZE
  dec D
  jnz 2b
9:
  ret
4:
  mov [H+WAY_PC],edx
  lea B,[J+IC_WAY]
  lea T,[H+WAY_CACHE]
  mov ecx,WAY_BYTES/4
  rep movsd
  ret

// Collect the cases of the instruction at K.
// Out: A = number, C = list of WAYS addresses of instructions
// Clobbers: B, D, T, flags
Lflow_find_ways:
  keep(E,F)
  keep(G,H)
  mov B,WAYS*8
  call Lflow_reserve
  mov E,C
  xor F,F
  mov B,K
  call Lflow_add_way
  mov D,[R+FL_FRAME]
  mov G,[D+FR_DESC]
  mov A,[G+FNDESC_CONSTS]
  mov A,[A+CODE_HDR_NOSPEC]
  test A,A
  jz 9f
  flow_map_size
  lea H,[A+D]
  mov D,[R+FL_FRAME]
  mov G,K
  sub G,[D+FR_CODE]
  inc G
  mov A,WAY_RECORDS
1:
  cmp dg,[H+WAY_PC]
  jne 2f
  push A
  // A copy of the instruction with this case
  mov B,64
  call Lflow_reserve
  movdqu xmm0,[K]
  movdqu [C],xmm0
  lea T,[C+IC_WAY]
  lea B,[H+WAY_CACHE]
  mov ecx,WAY_BYTES/4
  rep movsd
  mov B,C
  call Lflow_add_way
  pop A
2:
  add H,WAY_SIZE
  dec A
  jnz 1b
9:
  mov A,F
  mov C,E
  take(G,H)
  take(E,F)
  ret
// Add instruction B to the list E of F cases unless it has the same one.
Lflow_add_way:
  call Lflow_is_way
  jz 9f
  call Lflow_way_key
  mov C,T
  mov D,B
  xor eax,eax
1:
  cmp A,F
  jae 2f
  mov B,[E+A*8]
  call Lflow_way_key
  cmp T,C
  je 9f
  inc A
  jmp 1b
2:
  cmp F,WAYS
  jae 9f
  mov [E+F*8],D
  inc F
9:
  ret

// GetNamed and SetNamed. The code tests the layouts in turn, and the last
// test leaves. A read ends with the value in rcx.
#define FT_LIST   FT_A
#define FT_LEFT   FT_B
#define FT_PC     FT_C
#define FT_EXIT   FT_D
#define FT_DONE   FT_E      // list of branches behind the last test
Lflow_field_ways:
  call Lflow_find_ways
  cmp A,2
  jb Lflow_op_generic
  mov [R+FT_LIST],C
  mov [R+FT_LEFT],A
  mov [R+FT_PC],K
  mov qword ptr [R+FT_DONE],0
  mov qword ptr [R+FL_COLD],1
  call Lflow_receiver
  cmp word ptr [K],OP_SetNamed
  jne 1f
  flow_acc
  mov B,RG_D
  call Lflow_tagged
1:
  // The tests change no state, so they share one exit.
  mov C,[R+FL_EXIT]
  test C,C
  jnz 2f
  push E
  call Lflow_exit_data
  pop E
  mov [R+FL_EXIT],C
2:
  mov [R+FT_EXIT],C
3:
  // A record without facts for the guards
  mov B,V_SIZE
  call Lflow_reserve
  mov F,C
  mov C,[R+FT_LIST]
  mov K,[C]
  add qword ptr [R+FT_LIST],8
  mov T,[K+IC_WAY+4]
  mov B,E
  mov C,OBJ_KIND
  call Lflow_test_word
  dec qword ptr [R+FT_LEFT]
  jnz 4f
  flow_guard CC_NE
  call Lflow_way_body
  mov K,[R+FT_PC]
  lea C,[R+FT_DONE]
  call Lflow_link
  inc qword ptr [R+FL_ERA]
  cmp word ptr [K],OP_SetNamed
  je Lflow_advance
  call Lflow_result
  mov E,A
  flow_reg FX_LOAD,B,RG_D
  mov A,E
  jmp Lflow_define
4:
  mov word ptr [J],0x850f    // jne to the next test
  add J,6
  push J
  call Lflow_way_body
  mov A,CC_ALWAYS
  lea C,[R+FT_DONE]
  call Lflow_branch
  pop C
  mov A,J
  sub A,C
  mov [C-4],eax
  inc qword ptr [R+FL_ERA]
  mov C,[R+FT_EXIT]
  mov [R+FL_EXIT],C
  jmp 3b

// The access for one layout.
// In: K = instruction with the case, E = register of the receiver,
//     F = record for facts
// Clobbers: G, H and what Lflow_* routines clobber
Lflow_way_body:
  mov eax,[K+IC_WAY]
  test eax,eax
  jz 1f
  js 2f
  call Lflow_key
  mov dg,[K+IC_WAY]
  cmp word ptr [K],OP_SetNamed
  je 3f
  flow_mem FX_LOAD,RG_D,E,G
  ret
3:
  flow_mem FX_STORE,RG_D,E,G
  ret
1:
  call Lflow_head
  mov C,[K+26]
  call Lflow_proto
  mov C,[K+26]
  mov D,RC_INHERIT
  call Lflow_fresh
  flow_mem FX_LOAD,RG_C,RG_S,G
  flow_emit
    test qword ptr [C+PROP_FLAGS],~(WRITABLE+CONFIG+ENUMERABLE)
  flow_done
  flow_guard CC_NE
  flow_emit
    mov D,[C+PROP_VALUE]
    cmp D,[S+JIT_AT_HOLE]
  flow_done
  flow_guard CC_E
  ret
2:
  call Lflow_head
  call Lflow_find_holder
  mov dg,[K+IC_WAY]
  and dg,0x7fffffff
  flow_mem FX_LOAD,RG_D,RG_C,G
  ret

// Calls. The callees that fit are inlined behind a test, and the others take
// the general call. All paths meet behind the instruction.
Lflow_call_ways:
  call Lflow_find_ways
  test A,A
  jz Lflow_op_generic
  mov qword ptr [R+FL_COLD],1
  cmp A,CALL_WAYS
  jbe 1f
  mov A,CALL_WAYS
1:
  push A
  push C
  mov B,WY_SIZE
  call Lflow_reserve
  mov G,C
  pop B
  pop A
  mov [G+WY_COUNT],A
  xor D,D
1:
  mov C,[B+D*8]
  mov C,[C+IC_WAY]
  and C,~CALL_SHORT
  mov [G+D*8+WY_LIST],C
  inc D
  cmp D,A
  jb 1b
  mov B,LB_SIZE
  call Lflow_reserve
  mov qword ptr [C+LB_PREDS],2
  mov [G+WY_JOIN],C
  mov qword ptr [G+WY_NEXT],0
  mov [R+FL_WAYS],G
// Emit the next call of FL_WAYS at K.
Lflow_next_way:
  mov G,[R+FL_WAYS]
1:
  mov A,[G+WY_COUNT]
  test A,A
  jz 8f
  dec A
  mov [G+WY_COUNT],A
  mov C,[G+A*8+WY_LIST]
  mov D,FLOW_NO_INLINE-LEXICAL
  call Lflow_can_inline
  test A,A
  jz 1b
  mov H,A
  // A sloppy function needs an object as this, see Lflow_op_inline.
  flow_slot 2
  dec A
  call Lflow_get
  flow_value D,A
  mov T,[H+FR_DESC]
  test qword ptr [T+FLAGS],STRICT_FN+LEXICAL
  jnz 3f
  movzx eax,byte ptr [D+V_TYPE]
  cmp A,VT_NIL
  je 3f
  cmp A,VT_OBJECT
  jb 2f
  cmp A,VT_FUNCTION
  jbe 3f
  jmp 1b
2:
  cmp A,VT_ANY
  jne 1b
  test byte ptr [D+V_FLAGS],VF_CONST
  jnz 1b
3:
  flow_slot 2
  sub A,2
  call Lflow_get
  flow_value C,A
  test byte ptr [C+V_FLAGS],VF_CONST
  jnz 8f
  mov C,VT_FUNCTION
  call Lflow_raw
  mov E,A
  mov F,D
  test byte ptr [F+V_FLAGS],VF_KIND
  jnz 7f
  mov B,LB_SIZE
  call Lflow_reserve
  mov qword ptr [C+LB_PREDS],1
  mov [G+WY_NEXT],C
  push C
  mov A,C
  call Lflow_live
  call Lflow_arrive
  mov T,[H+FR_DESC]
  mov B,E
  mov C,OBJ_KIND
  call Lflow_test_word
  pop C
  mov A,CC_NE
  call Lflow_jump
  mov G,H
  mov H,[G+FR_DESC]
  mov [F+V_KIND],H
  or byte ptr [F+V_FLAGS],VF_KIND
  jmp Lflow_op_inline
7:
  // An earlier test already found the callee.
  mov C,[F+V_KIND]
  cmp C,[H+FR_DESC]
  jne 1b
8:
  // No other callee fits. Without an inlined one there is nothing to join.
  cmp qword ptr [G+WY_NEXT],0
  jne Lflow_op_generic
  mov qword ptr [R+FL_WAYS],0
  jmp Lflow_op_generic

// Let the other objects of a site with a getter in a field take the general
// read behind the inlined getter.
// In: K = GetNamed, E = register of the receiver, F = its record
// Clobbers: A, B, C, D, G, T
Lflow_getter_way:
  test byte ptr [F+V_FLAGS],VF_KIND
  jnz 9f
  mov qword ptr [R+FL_COLD],1
  mov B,WY_SIZE
  call Lflow_reserve
  mov G,C
  mov qword ptr [G+WY_COUNT],0
  mov B,LB_SIZE
  call Lflow_reserve
  mov qword ptr [C+LB_PREDS],2
  mov [G+WY_JOIN],C
  mov B,LB_SIZE
  call Lflow_reserve
  mov qword ptr [C+LB_PREDS],1
  mov [G+WY_NEXT],C
  mov [R+FL_WAYS],G
  push C
  mov A,C
  call Lflow_live
  call Lflow_arrive
  mov T,[K+10]
  mov B,E
  mov C,OBJ_KIND
  call Lflow_test_word
  pop C
  mov A,CC_NE
  call Lflow_jump
  mov C,[K+10]
  mov [F+V_KIND],C
  or byte ptr [F+V_FLAGS],VF_KIND
9:
  ret

// Out: C = live slots of the current frame before the instruction K
// Clobbers: D, T, flags
Lflow_live:
  mov T,[R+FL_FRAME]
  mov C,K
  sub C,[T+FR_CODE]
  shl C,2
  add C,[T+FR_LIVE]
  mov C,[C]
  ret

// The end of an inlined function that has other callees behind it.
// In: G = FR_* record of the function, K = call
Lflow_end_way:
  mov G,[G+FR_WAYS]
  mov [R+FL_WAYS],G
  mov A,[G+WY_NEXT]
  call Lflow_bind
  mov qword ptr [R+FL_PIN],0
  jmp Lflow_next_way

// The general call of FL_WAYS is done. In: E = result
Lflow_last_way:
  mov G,[R+FL_WAYS]
  mov qword ptr [R+FL_WAYS],0
  mov A,E
  mov C,FS_ACC
  call Lflow_put
  mov A,[R+FL_FRAME]
  mov C,[A+FR_AFTER]
  bts C,FS_ACC
  mov A,[G+WY_JOIN]
  call Lflow_arrive
  mov qword ptr [R+FL_DEAD],1
  mov A,[G+WY_JOIN]
  call Lflow_bind
  jmp Lflow_advance
