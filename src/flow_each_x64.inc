// forEach, map, filter and reduce of an array with a callback in place.
// The state of the loop is in free words of the frame at the call site, where
// the runtime can continue: before an element when the array is no longer
// simple, or behind the callback after an exit in it. All live slots are in
// their homes at the start of a pass, so no path needs a snapshot.
#define EACH_I      3       // slots above the operand of the call: index
#define EACH_LEN    4       // length at the start
#define EACH_OUT    5       // result so far
#define EACH_FILLED 6       // length of the result of filter
#define EACH_ITEM   7       // element of this pass
#define EACH_BYTES(n) ((n)*8)

#define ID_MAP      (ArrayMethods+13)
#define ID_FILTER   (ArrayMethods+14)
#define ID_EACH     (ArrayMethods+17)
#define ID_REDUCE   (ArrayMethods+18)

// The loop, in FR_OBJECT of the callback
#define EA_CODE     0       // start of a pass
#define EA_SLOW     8       // patches to the runtime loop
#define EA_END      16      // patches to the end
#define EA_ID       24
#define EA_SLOT     32      // slot index of the operand
#define EA_KEEP     40      // slots of the state
#define EA_SIZE     48

// Out: ZF = 1 if C is such a method. Clobbers: none
Lflow_is_each:
  cmp C,ID_MAP
  je 1f
  cmp C,ID_FILTER
  je 1f
  cmp C,ID_EACH
  je 1f
  cmp C,ID_REDUCE
1:
  ret

// Set state slot n of loop H to value A.
.macro each_put n
  mov C,[H+EA_SLOT]
  sub C,\n
  call Lflow_put
.endm
// Emit an access to its home.
.macro each_home op,reg,n
  mov A,[H+EA_SLOT]
  sub A,\n
  mov E,\reg
  mov F,\op
  call Lflow_each_home
.endm
Lflow_each_home:
  mov C,[R+FL_DEPTH]
  shl C,6
  add C,A
  call Lflow_place
  mov D,F
  mov A,E
  jmp Lflow_mem
// Give the state slot a value that only its home has. In: C = slot, A = VT_*
Lflow_each_fresh:
  push A
  push C
  call Lflow_new
  mov D,[SP+8]
  mov [C+V_TYPE],cl
  pop C
  call Lflow_put
  mov [D+C*2+FLOW_TO_HOMES],ax
  pop A
  ret

// In: H = method, FT_H = argument count, K = call
Lflow_each:
  mov A,[R+FT_H]
  mov C,1
  cmp H,ID_REDUCE
  jne 1f
  inc C
1:
  cmp A,C
  jne Lflow_op_generic
  xor eax,eax
  native_argument
  flow_value C,A
  cmp byte ptr [C+V_TYPE],VT_FUNCTION
  jne Lflow_op_generic
  test byte ptr [C+V_FLAGS],VF_KIND
  jz Lflow_op_generic
  mov [R+FT_B],A
  mov C,[C+V_KIND]
  mov D,FLOW_NO_INLINE-LEXICAL
  call Lflow_can_inline
  test A,A
  jz Lflow_op_generic
  mov G,A
  // The record of the loop
  mov B,EA_SIZE
  call Lflow_reserve
  mov [G+FR_OBJECT],C
  mov [C+EA_ID],H
  mov H,C
  flow_slot 2
  mov [H+EA_SLOT],A
  lea D,[A-EACH_ITEM]
  mov C,0x1f                 // the state words
  shl C,cl
  bts C,A
  dec A
  bts C,A                    // receiver
  dec A
  bts C,A                    // method
  add A,3
  bts C,A                    // callback
  mov [H+EA_KEEP],C
  // The array
  call Lflow_guard_throw
  mov A,[H+EA_SLOT]
  dec A
  call Lflow_get
  mov C,VT_ARRAY
  call Lflow_raw
  mov E,A
  call Lflow_plain_array
  // The result so far
  mov A,[H+EA_ID]
  cmp A,ID_REDUCE
  je 2f
  cmp A,ID_EACH
  je 3f
  flow_reg FX_LOAD,RG_C,E
  mov A,RG_A
  mov C,[H+EA_ID]
  call Lflow_const32
  // rdx is the array again
  flow_reg FX_LOAD,RG_C,E
  flow_call Lflow_run_result
  flow_guard CC_NE
  inc qword ptr [R+FL_ERA]
  call Lflow_result
  mov F,A
  flow_reg FX_LOAD,B,RG_D
  mov A,F
  jmp 4f
2:
  mov A,1
  native_argument
  jmp 4f
3:
  call Lflow_each_undefined
4:
  each_put EACH_OUT
  call Lflow_each_zero
  each_put EACH_I
  call Lflow_each_zero
  each_put EACH_FILLED
  call Lflow_each_zero
  each_put EACH_ITEM
  call Lflow_result_number
  mov F,A
  mov G,B
  flow_reg FX_XORPD,G,G
  flow_mem FX_CVT,G,E,ARR_LENGTH
  mov A,F
  each_put EACH_LEN
  // Everything goes home. The state also stays there in the callback.
  mov A,[H+EA_KEEP]
  mov [R+FL_KEEP],A
  call Lflow_after
  mov C,A
  call Lflow_sync
  call Lflow_each_state
  mov [H+EA_CODE],J
  // The next element, or an end
  each_home FX_LOADSD,0,EACH_I
  each_home FX_UCOMISD,0,EACH_LEN
  mov A,CC_AE
  lea C,[H+EA_END]
  call Lflow_branch
  flow_emit
    cmp dword ptr [S+INTERRUPT],0
  flow_done
  call Lflow_each_slow
  each_home FX_LOAD,RG_C,1
  flow_emit
    untag C
    cmp qword ptr [C+ARR_BACKING],0
  flow_done
  call Lflow_each_slow
  flow_emit
    cvttsd2si A,xmm0
    cmp A,[C+ARR_LENGTH]
  flow_done
  mov A,CC_AE
  lea C,[H+EA_SLOW]
  call Lflow_branch
  flow_emit
    mov C,[C+ARR_ELEMENTS]
    mov D,[C+A*8]
    mov C,[S+JIT_AT_HOLE]
    cmp D,C
  flow_done
  mov A,CC_E
  lea C,[H+EA_SLOW]
  call Lflow_branch
  flow_emit
    mov A,D
    sar A,32
    cmp A,IntTag>>32
    jne 1f
    movsxd A,ecx
    xorpd xmm0,xmm0
    cvtsi2sd xmm0,A
    movq D,xmm0
1:
  flow_done
  call Lflow_result
  mov G,A
  flow_reg FX_LOAD,B,RG_D
  cmp qword ptr [H+EA_ID],ID_FILTER
  jne 5f
  each_home FX_STORE,RG_D,EACH_ITEM
5:
  // The parameters: the result for reduce, element, index and array
  lea T,[R+FL_ARGV]
  mov B,[R+FL_MAP]
  mov C,[H+EA_SLOT]
  mov D,3
  cmp qword ptr [H+EA_ID],ID_REDUCE
  jne 6f
  inc D
  mov ax,[B+C*2-EACH_OUT*2]
  mov [T],ax
  add T,2
6:
  mov [T],xg
  mov ax,[B+C*2-EACH_I*2]
  mov [T+2],ax
  mov ax,[B+C*2-2]
  mov [T+4],ax
  mov E,D
  mov G,[R+FL_FRAME]
  add G,1<<FR_SHIFT
  mov [G+FR_ARGC],E
  mov F,[G+FR_DESC]
7:
  cmp E,[F+FNDESC_NPARAMS]
  jae 8f
  call Lflow_each_undefined
  mov [R+FL_ARGV+E*2],ax
  inc E
  jmp 7b
8:
  call Lflow_each_undefined
  mov [R+FT_A],A
  mov E,H
  mov H,F
  test qword ptr [H+FLAGS],LEXICAL
  jz 9f
  // The home has a function, so this needs no guard.
  mov A,[R+FT_B]
  mov C,VT_FUNCTION
  call Lflow_raw
  call Lflow_lexical_this
  jmp 10f
9:
  test qword ptr [H+FLAGS],STRICT_FN
  jnz 11f
  call Lflow_result
  mov F,A
  flow_mem FX_LOAD,B,RG_S,ROOT_ENV+RECEIVER
  mov A,F
10:
  mov [R+FT_A],A
11:
  mov qword ptr [G+FR_KIND],FRAME_EACH
  mov [G+FR_OBJECT],E
  mov A,[E+EA_KEEP]
  mov [R+FL_KEEP],A
  call Lflow_push
  jmp Lflow_next

// Leave the loop for the runtime if ZF = 0 at run time.
Lflow_each_slow:
  mov A,CC_NE
  lea C,[H+EA_SLOW]
  jmp Lflow_branch
// Out: A = new constant
Lflow_each_zero:
  call Lflow_new
  mov byte ptr [C+V_TYPE],VT_NUMBER
  mov byte ptr [C+V_FLAGS],VF_CONST
  ret
Lflow_each_undefined:
  call Lflow_new
  mov byte ptr [C+V_TYPE],VT_NIL
  mov byte ptr [C+V_FLAGS],VF_CONST
  mov D,Tag
  mov [C+V_CONST],D
  ret
// Another pass can come from the end of the callback. Only homes are valid,
// and the state can have changed.
Lflow_each_state:
  call Lflow_clear
  call Lflow_forget
  .irp slot,EACH_OUT,EACH_ITEM
    mov C,[H+EA_SLOT]
    sub C,\slot
    mov A,VT_ANY
    call Lflow_each_fresh
  .endr
  .irp slot,EACH_I,EACH_FILLED
    mov C,[H+EA_SLOT]
    sub C,\slot
    mov A,VT_NUMBER
    call Lflow_each_fresh
  .endr
  ret

// The callback returned value E, if any path does. G = its record and K = the
// call. Finish the pass and the loop.
Lflow_each_next:
  mov H,[G+FR_OBJECT]
  cmp qword ptr [R+FL_DEAD],0
  jne 4f
  mov C,[H+EA_ID]
  cmp C,ID_EACH
  je 3f
  mov A,E
  mov B,RG_A
  call Lflow_tagged
  mov C,[H+EA_ID]
  cmp C,ID_REDUCE
  jne 1f
  each_home FX_STORE,RG_A,EACH_OUT
  jmp 3f
1:
  each_home FX_LEA,RG_C,0
  cmp qword ptr [H+EA_ID],ID_MAP
  jne 2f
  flow_call Lflow_run_mapped
  jmp 3f
2:
  flow_call Lflow_run_filtered
3:
  each_home FX_LOADSD,0,EACH_I
  flow_emit
    mov eax,1
    cvtsi2sd xmm14,eax
    addsd xmm0,xmm14
  flow_done
  each_home FX_STORESD,0,EACH_I
  mov byte ptr [J],0xe9
  mov A,[H+EA_CODE]
  sub A,J
  sub A,5
  mov [J+1],eax
  add J,5
4:
  mov qword ptr [R+FL_DEAD],0
  call Lflow_each_state
  lea C,[H+EA_SLOW]
  call Lflow_link
  call Lflow_flush
  flow_call Lflow_run_rest
  flow_emit
    mov R,A
  flow_done
  call Lflow_back
  push E
  mov qword ptr [H+EA_SLOW],0
  mov A,CC_ALWAYS
  lea C,[H+EA_SLOW]
  call Lflow_branch
  lea C,[H+EA_END]
  call Lflow_link
  each_home FX_LOAD,RG_R,EACH_OUT
  lea C,[H+EA_SLOW]
  call Lflow_link
  pop A
  jmp Lflow_define
