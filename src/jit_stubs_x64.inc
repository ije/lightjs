// Shared slow paths and cache checks of machine code. J = opcode address.
// K, P, S and R hold the frame, globals, state and accumulator. Other
// registers are scratch unless a contract says otherwise.

// Run the binary operation at J. In: R = right operand. Out: R = result.
Ljit_operate:
  push R
  movzx eax,word ptr [J]
  add J,2
  mov [S+INTERP_PC],J
  movsx T,word ptr [J]
  mov B,[K+T*8]
  lea C,[rip+Linterp_tokens]
  movzx edx,byte ptr [C+A-OP_Add]
  mov A,R
  call Loperate
  mov R,A
  add SP,8
  ret

// Compare operands that are not both numbers.
Ljit_equal:
  movsx T,word ptr [J+2]
  mov B,[K+T*8]
  mov T,[S+JIT_AT_TAG]
  cmp B,R
  je Ljit_same
  mov D,B
  sub D,T
  mov E,R
  sub E,T
  cmp word ptr [J],OP_TestSeq
  jae 1f
  // Loose: null and undefined are equal to each other and to HostDDA.
  mov A,R
  cmp D,1
  jbe 2f
  mov A,B
  cmp E,1
  ja 1f
2:
  // A = the operand that may not be nullish.
  mov C,A
  sub C,T
  cmp C,1
  jbe Ljit_same
  // The object can belong to another realm.
  mov C,A
  shr C,48
  cmp C,(ObjTag>>48)&65535
  jne Ljit_differ
  untag A
  cmp qword ptr [A+OBJ_KIND],HostDDA
  je Ljit_same
  jmp Ljit_differ
1:
  mov A,ArrTag
  cmp B,A
  jae 3f
  cmp R,A
  jae 4f
  mov C,StrTag
  mov G,B
  sub G,C
  mov H,R
  sub H,C
  mov C,G
  or C,H
  shr C,47
  jnz 5f
  // Flat text. A difference between ASCII bytes decides.
  mov C,16
1:
  movzx eax,byte ptr [G]
  movzx de,byte ptr [H]
  cmp al,we
  jne 2f
  test al,al
  jz Ljit_same
  inc G
  inc H
  dec C
  jnz 1b
  jmp Ljit_operate
2:
  or eax,de
  test al,al
  jns Ljit_differ
  jmp Ljit_operate
3:
  // An object equals a primitive only after a loose conversion.
  cmp R,A
  jae Ljit_differ
4:
  cmp word ptr [J],OP_TestSeq
  jb Ljit_operate
  jmp Ljit_differ
5:
  cmp word ptr [J],OP_TestSeq
  jb Ljit_operate
  cmp D,3
  jbe Ljit_differ
  cmp E,3
  ja Ljit_operate
Ljit_differ:
  movzx eax,word ptr [J]
  not eax
  jmp 1f
Ljit_same:
  movzx eax,word ptr [J]
1:
  // Odd opcodes test for equality.
  and eax,1
  mov R,[S+JIT_AT_FALSE]
  add R,A
  ret
#if !(OP_TestEq & 1) || OP_TestSeq != OP_TestEq+2
#error "Equality results depend on opcode parity"
#endif

// In: R = value. Out: A = 1 if truthy, else 0.
Ljit_truthy:
  mov A,R
  jmp Lis_truthy

#ifndef LJS_VM_NOOPT
// Leave an optimized loop. B = its slot, H = the baseline. The baseline
// enters the slot again after a few iterations. When no retry is left, it
// runs until the optimizer has a new profile.
Ljit_loop_exit:
  mov dword ptr [B-4],LOOP_RETRY
  cmp dword ptr [B+8],1
  jne 1f
  mov [B],H
  push H
  call Ljit_start_profile
  pop H
1:
  jmp H

// Count the branches of a loop for the next OPT_LOOP_THRESHOLD iterations.
// Counts from any other time would not match that number. The optimizer
// rejects outer loops, so leave the counts of their inner loops alone.
// In: B = slot of the loop
// Out: nothing
// Clobbers: A, C, D, F, T, flags
// Preserves: B, E, G, H, P, K, J, S, R
Ljit_start_profile:
  mov dword ptr [B-4],OPT_LOOP_THRESHOLD
  mov dword ptr [B+8],0
  movsxd F,dword ptr [B-8]
  lea F,[B+F*2-4]
  lea C,[rip+Lop_length]
  mov T,F
1:
  movzx ecx,word ptr [T]
  cmp D,OP_JmpLoop
  je 2f
  movzx ecx,byte ptr [C+D]
  lea T,[T+D+2]
  jmp 1b
2:
  lea A,[B-10]
  cmp T,A
  jne 4f
1:
  cmp F,A
  jae 4f
  movzx ecx,word ptr [F]
  cmp D,OP_JmpIfTrue
  jb 3f
  cmp D,OP_JmpIfFalse
  ja 3f
  mov dword ptr [F+6],0
3:
  movzx ecx,byte ptr [C+D]
  lea F,[F+D+2]
  jmp 1b
4:
  ret
#endif

// Load the global name at J.
Ljit_load_late:
  movzx eax,word ptr [J+2]
  mov B,[K+FRAME_CONSTS]
  mov A,[B+A*8]
  test qword ptr [A+32],~STRICT_FN
  jnz Ljit_step
  cmp qword ptr [A],0
  jne Ljit_step
  interp_late Ljit_step
  ret

// Named access at J with the receiver in C. A miss runs the bytecode, which
// teaches the cache.
Ljit_get_other:
  movsx T,word ptr [J+2]
  mov C,[K+T*8]
Ljit_get_field:
  lea B,[J+2]
  interp_field 2f,1,1f
  ret
2:
  mov D,ObjTag
  or C,D
  mov F,[K+FRAME_CONSTS]
  call Lfield_other
  jne Ljit_step
  mov R,A
  ret
1:
  xor C,D
  interp_other_field Ljit_step
  ret

Ljit_set_field:
  lea B,[J+2]
  interp_field 1f,0
  ret
1:
  movsx T,word ptr [B]
  mov C,[K+T*8]
  interp_add 2f
  ret
2:
  movsx T,word ptr [B]
  mov C,[K+T*8]
  mov D,ObjTag
  xor C,D
  mov T,C
  sub T,S
  cmp T,SCRIPT_SIZE
  jae Ljit_step
  mov D,[C+OBJ_KIND]
  // The interpreter calls the setter that the site has cached.
  cmp dword ptr [B+4],0
  jns 1f
  cmp D,[B+8]
  je Ljit_step
1:
  share_step Ljit_step
  test D,D
  jz Ljit_set_dictionary
  // A frozen field cannot change.
  test byte ptr [C+NONEXT],1
  jnz Ljit_step
  mov T,D
  shr T,48
  fold_attributes T
  cmp T,SHAPE_KIND
  jne 3f
  mov F,[K+FRAME_CONSTS]
  movzx eax,word ptr [B+2]
  mov B,[F+A*8]
  untag_key B
  // One row serves all properties of a layout with attributes.
  call Llayout_find
  test E,E
  jz 3f
  mov T,[D]
  cmp byte ptr [T],ATTR_NAME
  je 4f
2:
  and E,-8
  mov [C+E],R
  ret
3:
  call Ladd_other
  jne Ljit_step
  ret
4:
  // A field definition also sets the attributes.
  cmp dword ptr [J+IC_SET-6],FIELD_STORE
  je Ljit_step
  mov T,[T+ATTR_FLAGS]
  and T,ACCESSOR+WRITABLE
  cmp T,WRITABLE
  je 2b
  jmp Ljit_step
// Change plain data that an object has in its list.
// In: B = operands of the site, C = raw object with kind 0, R = value
Ljit_set_dictionary:
  // A field definition also sets the attributes.
  cmp dword ptr [B+IC_SET-8],FIELD_STORE
  je Ljit_step
  movzx eax,word ptr [B+2]
  mov F,[K+FRAME_CONSTS]
  mov B,[F+A*8]
  untag_key B
  mov D,ObjTag
  or C,D
  call Lplace_own
  test D,D
  jle Ljit_step
  test cl,PLACE_ACCESSOR+PLACE_FIXED
  jnz Ljit_step
  and D,-8
  mov [D],R
  ret

// Add a property to a layout that any site has seen with this key.
// In: J = opcode of the store, C = raw object, R = value
// Out: ZF = 1 if the property was added
// Clobbers: A, B, D-H, T. Preserves: C, P, K, J, S, R
Ladd_other:
  cmp qword ptr [S+MEMBER_TABLE],0
  je 9f
  movzx eax,word ptr [J+4]
  mov F,[K+FRAME_CONSTS]
  mov F,[F+A*8]
  untag F
  mov D,[C+PROTO]
  mov A,[C+OBJ_KIND]
  add_row E,A,D
  cmp F,[E+ADD_KEY]
  jne 9f
  cmp A,[E+ADD_FROM]
  jne 9f
  cmp D,[E+ADD_PROTO]
  jne 9f
  // A private record does not affect other properties.
  mov A,[C+NONEXT]
  and A,7
  or A,[C+OBJ_HEAD]
  jnz 9f
  mov B,F
  push E
  call Lchain_place
  pop E
  jne 9f
  test cl,PLACE_ACCESSOR+PLACE_FIXED
  jnz 9f
  mov D,[E+ADD_TO]
  mov [C+OBJ_KIND],D
  untag D
  mov D,[D]
  mov [C+D+OBJ_HEADER-8],R
  cmp A,A
  ret
9:
  test SP,SP
  ret

// Run the InstanceOf at J. The site keeps a constructor without its own
// @@hasInstance, MEMBER_EPOCH and the property with its prototype.
// In and Out: R = accumulator. Clobbers: A-H, T, flags
#define INSTANCE_CALLEE 8
#define INSTANCE_EPOCH  16
#define INSTANCE_PROTO  24
Ljit_instance:
  mov D,[S+MEMBER_EPOCH]
  cmp R,[J+INSTANCE_CALLEE]
  jne 5f
  cmp D,[J+INSTANCE_EPOCH]
  jne 5f
  movsx T,word ptr [J+2]
  mov B,[K+T*8]
  mov E,[J+INSTANCE_PROTO]
  mov E,[E+PROP_VALUE]
  mov F,ObjTag
  cmp E,F
  jb Ljit_step
  lea H,[rip+Lproxy_marker]
  mov D,B
  sub D,F
1:
  mov T,D
  sub T,S
  cmp T,SCRIPT_SIZE
  jae 3f
  cmp H,[D+OBJ_KIND]
  je Ljit_step
  mov D,[D+PROTO]
  cmp D,E
  je 2f
  sub D,F
  jmp 1b
2:
  mov R,Tag+3
  ret
3:
  // The end of a chain is null. The value itself can be a primitive.
  add D,F
  mov T,Tag+3
  cmp D,T
  jbe 4f
  mov T,StrTag
  sub D,T
  shr D,48
  jnz Ljit_step
4:
  mov R,Tag+2
  ret
5:
  push D
  mov A,R
  mov B,R
  call Lordinary_constructor
  pop D
  test G,G
  jz Ljit_step
  // An own prototype property cannot be hidden or deleted.
  mov C,FnTag
  mov E,R
  sub E,C
  jb Ljit_step
6:
  mov E,[E]
  test E,E
  jz Ljit_step
  cmp E,G
  jne 6b
  mov [J+INSTANCE_CALLEE],R
  mov [J+INSTANCE_EPOCH],D
  mov [J+INSTANCE_PROTO],G
  jmp Ljit_step

// A site caches one layout. Read what the others need from the shared cache.
// In: B = operands of the site, C = receiver, F = constants of its function
// Out: ZF = 1 and A = value, or ZF = 0
// Clobbers: B, D-H, T. Preserves: C, P, K, J, S, R. A on a miss is lost
Lfield_other:
  share_step 9f
  movzx eax,word ptr [B+2]
  mov F,[F+A*8]
  untag_key F
  // A name that is an index can be in the slots of an object.
  test F,F
  js 5f
  movzx eax,byte ptr [F]
  sub al,'0'
  cmp al,9
  jbe 9f
5:
  cmp dword ptr [B+4],0
  mov B,F
  jg 3f
  call Lmethod_place
  jne 1f
4:
  mov A,Tag
  test D,D
  jz 2f
  test cl,PLACE_ACCESSOR
  jnz 1f
  and D,-8
  mov A,[D]
2:
  cmp A,A
1:
  ret
3:
  call Lproperty_place
  je 4b
  ret
9:
  test SP,SP
  ret

// The length of a string or an array with a list for GetArrayLength. Out: R = result.
Ljit_text_length:
  movsx T,word ptr [J+2]
  mov A,[K+T*8]
  mov T,A
  shr T,48
  sub edi,(StrTag>>48)&65535
  cmp edi,(ArrTag-StrTag)>>48
  ja 1f
  call Linterp_text_length
  mov R,A
  ret
1:
  mov B,A
  call Linterp_arguments_at
  jne Ljit_step
  mov R,[T+ARG_COUNT]
  to_double R
  ret

// A keyed read that is not an array element. In: R = key. Out: R = value.
Ljit_get_element:
  movsx T,word ptr [J+2]
  mov B,[K+T*8]
  // Try the slots before the text of a string.
  indexed_slot B,R,1f,1f,1f
  mov R,[A]
  ret
1:
  mov C,B
  mov D,R
  call Ltext_char
  jnc 1f
  mov R,A
  ret
1:
  call Linterp_argument_value
  jne 2f
  ret
2:
  call Lread_name
  jne 2f
  ret
2:
  mov T,R
  shr T,48
  cmp T,(StrTag>>48)&65535
  jne Ljit_step
  push R
  lea T,[J+2]
  mov [S+INTERP_PC],T
  movsx T,word ptr [J+2]
  mov B,[K+T*8]
  mov A,R
  call Lkeyed_get
  mov R,A
  add SP,8
  ret

// Read a field whose name is that of the layout, without a call of the runtime.
// In: B = receiver, R = key, any values
// Out: ZF set and R = value, or ZF clear
// Clobbers: A, C, D, E
// Preserves: B, F, G, H, T, P, K, J, S
Lread_name:
  mov C,ObjTag
  xor C,B
  mov A,C
  sub A,S
  cmp A,SCRIPT_SIZE
  jae 9f
  mov E,[C+OBJ_KIND]
  mov A,E
  shr A,48
  fold_attributes A
  cmp A,SHAPE_KIND
  jne 9f
  mov D,StrTag
  xor D,R
  untag E
  // Try the key that a for-in loop has just visited.
  mov A,[S+FORIN_KEY]
  sub A,E
  cmp A,[E]
  ja 3f
  cmp [E+A],D
  je 2f
3:
  mov A,[E]
1:
  test A,A
  jz 9f
  cmp [E+A],D
  je 2f
  sub A,8
  jmp 1b
2:
  // The first key follows the size word.
  mov R,[C+A+OBJ_HEADER-8]
  ret
9:
  test SP,SP
  ret
Ljit_set_element:
  movsx T,word ptr [J+2]
  mov C,[K+T*8]
  movsx T,word ptr [J+4]
  mov B,[K+T*8]
  indexed_slot C,B,Ljit_step,1f,Ljit_step
  mov [A],R
  ret
1:
  call Lindexed_append
  jne Ljit_step
  ret

// Reads of saved arguments. Out: R = result.
Ljit_arg_length:
  mov T,ObjTag
  cmp [K+FRAME_ARGS],T
  jae Ljit_step
  mov R,[K+FRAME_ARGC]
  to_double R
  ret
Ljit_arg_at:
  mov B,[K+FRAME_ARGS]
  mov T,ObjTag
  cmp B,T
  jae Ljit_step
  movq xmm0,R
  cvttsd2si A,xmm0
  cvtsi2sd xmm1,A
  ucomisd xmm1,xmm0
  jne Ljit_step
  jp Ljit_step
  cmp A,[K+FRAME_ARGC]
  jae 1f
  shl A,4
  sub B,A
  mov R,[B-16]
  ret
1:
  call Largument_absent
  jne Ljit_step
  mov R,[S+JIT_AT_TAG]
  ret

// In: A = integer key at or past the argument count
// Out: ZF set if the argument is undefined, clear if a prototype can have it
// Clobbers: A, B. Preserves: all others
Largument_absent:
  // Negative keys and those from 2^32-1 on are ordinary names.
  mov B,A
  shr B,32
  jnz 1f
  inc eax
  jz 2f
  cmp qword ptr [S+INDEXED_PROTO],0
1:
  ret
2:
  test SP,SP
  ret

// Advance the iterator of IterNext.
// Out: R = value, or ZF set at the end. ZF and CF set and R = next method if the
//      code after the step has to call it
Ljit_iterate:
  push R
  movsx T,word ptr [J+2]
  lea B,[K+T*8]
  mov C,[B+24]
  test C,C
  jne 1f
  mov C,[B+16]
  untag C
  cvttsd2si A,qword ptr [B]
  cmp A,[C+ARR_LENGTH]
  jae 1f
  mov D,[C+ARR_ELEMENTS]
  mov R,[D+A*8]
  cmp R,[S+JIT_AT_HOLE]
  je 1f
  array_value R
  mov A,One
  movq xmm15,A
  addsd xmm15,qword ptr [B]
  movsd qword ptr [B],xmm15
  add SP,8                   // clears both flags
  ret
1:
  add J,2
  mov [S+INTERP_PC],J
  cmp C,2
  jne 3f
  mov A,[B+8]
  cmp A,[S+JIT_TAGS+16]
  jae 4f
  call Literation_native
2:
  mov R,A
  add SP,8
  test B,B
  jz 5f
  ret
5:
  tagged R,2
  test B,B
  ret
3:
  call Literation_next
  jmp 2b
4:
  // The code after the step calls it.
  mov R,A
  add SP,8
  xor eax,eax
  stc
  ret

#define RECORD_DONE 3        // kind of the record of an exhausted array pattern

// Open, step and close the record of an iterator. Plain arrays need no call
// until a script changes how they iterate.
// RestArgs is here because the table has little room.
// In: J = IterOpen, BindNext, BindSkip, BindRest, IterClose, RestArgs or ForInOpen,
//     R = accumulator
// Out: R = value of a step, else the accumulator
// Clobbers: A-H, T, flags. Preserves: P, K, S
Ljit_pattern:
  movzx eax,word ptr [J]
  cmp A,OP_RestArgs
  je Ljit_rest
  cmp A,OP_BindSkip
  ja Ljit_open_keys
  cmp A,OP_IterClose
  ja Ljit_bind_next
  je Ljit_iter_close
  mov C,R
  sub C,[S+JIT_AT_ARRAY]
  cmp C,SCRIPT_SIZE
  jae Ljit_step
  cmp qword ptr [S+C+ARR_BACKING],0
  jne Ljit_step
  cmp qword ptr [S+ITERATION_CHANGED],0
  jne Ljit_step
  movsx T,word ptr [J+2]
  lea B,[K+T*8]
  xor eax,eax
  mov [B],A
  mov [B+8],A
  mov [B+16],R
  mov [B+24],A
  ret
Ljit_open_keys:
  cmp A,OP_ForInOpen
  jne Ljit_step
  add J,2
  mov [S+INTERP_PC],J
  movsx T,word ptr [J]
  lea A,[K+T*8]
  mov B,R
  push R
  call Lfor_in_open
  pop R
  ret
Ljit_bind_next:
  movsx T,word ptr [J+2]
  lea B,[K+T*8]
  mov A,[B+24]
  test A,A
  jnz 2f
  mov C,[B+16]
  untag C
  cvttsd2si A,qword ptr [B]
  cmp A,[C+ARR_LENGTH]
  jae 1f
  mov D,[C+ARR_ELEMENTS]
  mov D,[D+A*8]
  cmp D,[S+JIT_AT_HOLE]
  je Ljit_step
  array_value D
  mov R,D
  mov A,One
  movq xmm15,A
  addsd xmm15,qword ptr [B]
  movsd qword ptr [B],xmm15
  ret
1:
  cmp qword ptr [C+ARR_BACKING],0
  jne Ljit_step
  mov eax,RECORD_DONE
  mov [B+24],A
2:
  cmp A,RECORD_DONE
  jne Ljit_step
  mov R,[S+JIT_AT_TAG]
  ret
Ljit_iter_close:
  movsx T,word ptr [J+2]
  mov A,[K+T*8+24]
  cmp A,RECORD_DONE
  je 1f
  or A,[S+ITERATION_CHANGED]
  jnz Ljit_step
1:
  ret

// Collect the arguments behind the parameters. They are in their homes.
#define REST_LIMIT 64       // elements of the arrays that this makes
Ljit_rest:
  movsx G,word ptr [J+2]
  mov F,[K+FRAME_ARGC]
  lea F,[F+G+1]
  xor eax,eax
  test F,F
  cmovs F,A
  cmp F,REST_LIMIT
  ja Ljit_step
  // Reserve space like Ljit_empty.
  mov H,F
  mov eax,4
  cmp H,A
  cmovb H,A
  lea B,[H*8+ARR_HEADER+15]
  and B,-16
  reserve_cell 3f
1:
  lea D,[C+ARR_HEADER]
  mov [C],F
  mov [C+8],H
  mov [C+16],D
  mov qword ptr [C+24],0
  lea B,[K+G*8]
2:
  dec F
  js 4f
  mov A,[B]
  mov [D],A
  sub B,8
  add D,8
  jmp 2b
4:
  tag_array R,C
  ret
3:
  lea A,[J+2]
  mov [S+INTERP_PC],A
  call Lreserve
  jmp 1b

// Advance ForIn. An object that still has the layout which lends its keys
// needs no call. Out: R = key, ZF set at the end.
Ljit_enumerate:
  add J,2
  mov [S+INTERP_PC],J
  movsx T,word ptr [J]
  lea A,[K+T*8]
  mov B,[A+FORIN_CURSOR]
  cmp B,[A+FORIN_END]
  je 2f
  mov C,[A+FORIN_OBJECT]
  untag C
  mov C,[C+OBJ_KIND]
  cmp C,[A+FORIN_SOURCE]
  jne 1f
  mov R,[B]
  mov [S+FORIN_KEY],B
  add B,8
  mov [A+FORIN_CURSOR],B
  imm(C,StrTag)
  or R,C
  cmp R,[S+JIT_AT_TAG]
  ret
1:
  push R
  call Lfor_in_next
  mov R,A
  add SP,8
  cmp A,[S+JIT_AT_TAG]
  ret
2:
  mov R,[S+JIT_AT_TAG]
  ret

// In: A = value
// Out: A = TYPE_*
// Clobbers: T. Preserves: all other registers
Ljit_type_index:
  push B
  call Ltype_index
  mov A,B
  pop B
  ret
