// The runtime of loops like forEach that have their callback in place. See
// flow_each.

// In: A = method, C = raw array without a list
// Out: ZF = 1 and D = array for the results, or ZF = 0
Lflow_run_result:
  flow_save
  push A
  push C
  // An array of another realm can have other constructors.
  xor D,D
  mov T,C
  sub T,S
  cmp T,SCRIPT_SIZE
  jae 3f
  call Larray_default_species
3:
  pop C
  pop B
  test D,D
  jz 2f
  xor eax,eax
  cmp B,ID_MAP
  jne 1f
  mov A,[C+ARR_LENGTH]
  cmp A,DENSE_LIMIT
  jae 2f
1:
  call Larray_new
  mov D,A
  cmp A,A
  jmp Lflow_run_end
2:
  test SP,SP
  flow_restore
  ret
// Keep the result A of a callback. C = frame at the call site. These run
// where no register has a value.
Lflow_run_mapped:
  mov E,[C+EACH_BYTES(EACH_OUT)]
  untag E
  cvttsd2si B,[C+EACH_BYTES(EACH_I)]
  cmp B,[E+ARR_LENGTH]
  jae 1f
  mov edi,[E+ARR_CAPACITY]
  test edi,INT_ELEMENTS
  jnz 1f
  and edi,~DOUBLE_ELEMENTS
  cmp B,T
  jae 1f
  cmp A,[S+JIT_AT_TAG]
  jb 2f
  and dword ptr [E+ARR_CAPACITY],~DOUBLE_ELEMENTS
2:
  mov E,[E+ARR_ELEMENTS]
  mov [E+B*8],A
  ret
1:
  mov C,[C+EACH_BYTES(EACH_OUT)]
  xor D,D
  jmp Larray_data
Lflow_run_filtered:
  call Lis_truthy
  test A,A
  jz 1f
  mov A,[C+EACH_BYTES(EACH_ITEM)]
  cvttsd2si B,[C+EACH_BYTES(EACH_FILLED)]
  lea D,[B+1]
  xorpd xmm0,xmm0
  cvtsi2sd xmm0,D
  movsd [C+EACH_BYTES(EACH_FILLED)],xmm0
  mov C,[C+EACH_BYTES(EACH_OUT)]
  xor D,D
  jmp Larray_data
1:
  ret

// Make the ARRAY_METHOD_* record R of the loop whose call has its operands at
// J. Clobbers: A, B, C, D, G, T, flags
.macro each_record
  sub SP,ARRAY_METHOD_FRAME
  mov R,SP
  mov T,R
  xor eax,eax
  mov D,ARRAY_METHOD_FRAME/8
  rep stosq
  movsx T,word ptr [J]
  lea G,[K+T*8]
  mov A,[G+FRAME_THIS]
  mov [R+ARRAY_METHOD_OBJ],A
  mov A,[G+FRAME_CALLEE]
  mov B,Tag
  sub A,B
  mov [R+ARRAY_METHOD_ID],A
  mov [R+ARRAY_METHOD_Y],B
  mov [R+ARRAY_METHOD_Z],B
  movzx eax,word ptr [J+2]
  mov [R+ARRAY_METHOD_N],A
  mov A,[G-8]
  mov [R+ARRAY_METHOD_X],A
  cvttsd2si A,[G+EACH_BYTES(EACH_I)]
  mov [R+ARRAY_METHOD_I],A
  cvttsd2si A,[G+EACH_BYTES(EACH_LEN)]
  mov [R+ARRAY_METHOD_LEN],A
  mov [R+ARRAY_METHOD_STOP],A
  cvttsd2si A,[G+EACH_BYTES(EACH_FILLED)]
  mov [R+ARRAY_METHOD_FILLED],A
  mov A,[G+EACH_BYTES(EACH_OUT)]
  mov [R+ARRAY_METHOD_OUT],A
  mov A,[G+EACH_BYTES(EACH_ITEM)]
  mov [R+ARRAY_METHOD_ITEM],A
  mov qword ptr [R+ARRAY_METHOD_STEP],1
.endm
// Run the rest of the loop. In: J = OP_Call, K = frame. Out: A = its result
Lflow_run_rest:
  entry
  add J,2
  mov [S+INTERP_PC],J
  each_record
  jmp Larray_next
// The callback returned A after an exit. K and P are those of the caller, and
// J is behind the call.
Lflow_each_returned:
  mov SP,[K+FRAME_SP]
  call 1f
  add J,FLOW_CALL_SIZE-2
  jmp Lflow_returned
1:
  entry
  mov E,A
  sub J,FLOW_CALL_SIZE-2
  mov [S+INTERP_PC],J
  each_record
  mov A,E
  jmp Larray_called
