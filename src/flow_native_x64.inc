// Built-in functions in the object tier. A GetNamed whose descriptor holds
// one of them guards that value, which makes the callee of the next Call a
// constant. The call then needs no frame, and values keep their registers.
// An id is the value of the function without Tag.
#define ID_VIEW_GET  (NativeRef+ViewMethods+4)
#define VIEW_COUNT   11      // getters or setters of a DataView
#define ID_VIEW_SET  (ID_VIEW_GET+VIEW_COUNT)
#define ID_VIEW_END  (ID_VIEW_SET+VIEW_COUNT)
#define ID_MATH      (NativeRef+Abs)
#define ID_MATH_END  (NativeRef+Exp)
#define ID_UNARY     (NativeRef+MathBase+7)
#define ID_UNARY_END (NativeRef+Clz32)
#define ID_CHAR_CODE (StringMethods+STRING_METHOD_charCodeAt)
#define ID_CHAR_AT   (StringMethods+STRING_METHOD_at)
#define ID_PUSH      ArrayMethods
#define ID_POP       (ArrayMethods+2)
#define SETS_END     (CollectionMethods+32)   // of Set and Map
#define CALL_ADD     0       // or set
#define CALL_DELETE  2
#define CALL_GET     8

// Find the built-in function that a constant property holds.
// In: C = value
// Out: ZF = 1 and C = id if Lflow_native knows it
// Clobbers: A, T
Lflow_is_native:
  mov T,Tag
  sub C,T
  .irp id,BigIntN,BigUintN,NativeRef+Big,NativeRef+ToNumber
    cmp C,\id
    je 9f
  .endr
  cmp C,NativeRef+Imul
  je 9f
  cmp C,ID_PUSH
  je 9f
  cmp C,ID_POP
  je 9f
  call Lflow_is_each
  je 9f
  call Lflow_is_date
  je 9f
  lea A,[C-CollectionMethods]
  cmp A,SETS_END-CollectionMethods
  jb 2f
  .macro native_range first,last
    lea A,[C-(\first)]
    cmp A,\last-(\first)
    jbe 1f
  .endm
  native_range StringMethods,ID_CHAR_AT
  native_range ID_VIEW_GET,ID_VIEW_END-1
  native_range ID_MATH,ID_MATH_END
  native_range ID_UNARY,ID_UNARY_END
  native_range NativeRef+Min,NativeRef+Max
  .purgem native_range
  test SP,SP
  ret
1:
  cmp A,A
9:
  ret
2:
  and A,15
  cmp A,CALL_DELETE
  jbe 1b
  cmp A,CALL_GET
  ret

// Load the property in the descriptor of record G. A function that
// Lflow_native knows becomes a constant.
// In: K = GetNamed that has the address of the descriptor
Lflow_get_slot:
  flow_mem FX_LOAD,RG_C,RG_S,G
  flow_emit
    test qword ptr [C+PROP_FLAGS],~(WRITABLE+CONFIG+ENUMERABLE)
  flow_done
  flow_guard CC_NE
  mov D,[K+34]
  mov A,[K+42]
  cmp A,[S+MEMBER_EPOCH]
  jne 1f
  mov E,[D+PROP_VALUE]
  mov C,E
  call Lflow_is_native
  je 2f
1:
  call Lflow_result
  mov E,A
  mov F,B
  flow_mem FX_LOAD,F,RG_C,PROP_VALUE
  flow_mem FX_CMP,F,RG_S,JIT_AT_HOLE
  flow_guard CC_E
  mov A,E
  jmp Lflow_define
2:
  mov C,E
  mov A,RG_A
  call Lflow_const
  flow_emit
    cmp A,[C+PROP_VALUE]
  flow_done
  flow_guard CC_NE
  call Lflow_new
  mov [C+V_CONST],E
  mov byte ptr [C+V_FLAGS],VF_CONST
  jmp Lflow_define

// A method of a string, an array or an object like Math. Other sites use the
// bytecode. In: A = IC_STRING_SLOT, IC_ARRAY_SLOT or IC_VALUE_SLOT
Lflow_get_static:
  mov H,A
  mov D,[K+34]
  mov C,[K+42]
  cmp C,[S+MEMBER_EPOCH]
  jne Lflow_op_generic
  mov C,[D+PROP_VALUE]
  call Lflow_is_native
  jne Lflow_op_generic
  flow_slot 2
  call Lflow_get
  mov E,A
  flow_value F,A
  mov G,S
  add G,STRING_PROTO
  cmp dh,IC_STRING_SLOT
  je 3f
  mov G,S
  add G,ARRAY_PROTO
  cmp dh,IC_ARRAY_SLOT
  je 5f
  // The properties of a built-in function are in a list of the realm.
  mov C,[K+18]
  mov G,[S+NATIVE_CACHE]
1:
  test G,G
  jz Lflow_op_generic
  cmp C,[G+OBJ_KIND]
  je 2f
  mov G,[G+32]
  jmp 1b
2:
  mov A,RG_C
  call Lflow_const
  mov A,E
  mov B,RG_A
  call Lflow_tagged
  flow_emit
    cmp A,C
  flow_done
  flow_guard CC_NE
  jmp 4f
5:
  push G
  mov C,VT_ARRAY
  call Lflow_raw
  mov E,A
  call Lflow_plain_array
  pop G
  jmp 4f
3:
  mov A,E
  call Lflow_string
4:
  tag_object T,G
  mov C,T
  mov D,RC_INHERIT
  mov E,RG_C
  call Lflow_fresh
  jmp Lflow_get_slot

// Guard that value A is a string.
Lflow_string:
  keep(E,F)
  mov E,A
  flow_value F,A
  cmp byte ptr [F+V_TYPE],VT_STRING
  je 9f
  cmp byte ptr [F+V_TYPE],VT_ANY
  jne Lflow_bail
  test byte ptr [F+V_FLAGS],VF_CONST
  jnz Lflow_bail
  mov B,RG_A
  call Lflow_tagged
  flow_emit
    shr A,48
    cmp eax,(StrTag>>48)&65535
  flow_done
  flow_guard CC_NE
  mov byte ptr [F+V_TYPE],VT_STRING
  mov qword ptr [R+FL_EXIT],0
9:
  take(E,F)
  ret

// Value of argument A of the call at K. Clobbers: C, flags
.macro native_argument
  mov D,A
  flow_slot 2
  lea A,[A+D+1]
  call Lflow_get
.endm

// Run the call at K in place, or go to Lflow_op_generic.
// In: C = value of the callee
Lflow_native:
  call Lflow_is_native
  jne Lflow_op_generic
  mov H,C
  movzx eax,word ptr [K+4]
  mov [R+FT_H],A
  mov C,H
  call Lflow_is_each
  je Lflow_each
  cmp H,ID_PUSH
  je Lflow_push_pop
  cmp H,ID_POP
  je Lflow_push_pop
  call Lflow_is_date
  je Lflow_date
  mov A,[R+FT_H]
  test A,A
  jz Lflow_op_generic
  .irp id,BigIntN,BigUintN,NativeRef+Big,NativeRef+ToNumber
    cmp H,\id
    je Lflow_big_native
  .endr
  lea C,[H-StringMethods]
  cmp C,STRING_METHOD_at
  jbe Lflow_char_code
  cmp H,NativeRef
  jb Lflow_collection
  lea C,[H-ID_VIEW_GET]
  cmp C,ID_VIEW_END-ID_VIEW_GET
  jb Lflow_data_view

// Functions of numbers
Lflow_math:
  xor eax,eax
  native_argument
  mov E,A
  flow_value C,A
  cmp byte ptr [C+V_TYPE],VT_NUMBER
  ja Lflow_op_generic
  cmp H,NativeRef+Imul
  je Lflow_math_two
  lea C,[H-NativeRef-Min]
  cmp C,Max-Min
  jbe Lflow_math_two
  mov A,E
  call Lflow_number
  mov E,A
  // Bits 0 to 3 of a rounding mode: down, up or to zero.
  lea G,[H-NativeRef-Floor]
  cmp G,Trunc-Floor
  jbe 1f
  cmp H,NativeRef+Sqrt
  je 2f
  cmp H,NativeRef+Abs
  je 3f
  flow_reg FX_FROM_XMM,E,RG_A
  lea C,[H-NativeRef]
  mov A,RG_C
  call Lflow_const32
  flow_call Lflow_run_math
  jmp Lflow_number_in_rcx
1:
  call Lflow_math_result
  // roundsd result,source,mode
  mov byte ptr [J],0x66
  inc J
  mov A,F
  shr A,3
  lea A,[A*4+0x40]
  mov C,E
  shr C,3
  or A,C
  mov [J],al
  mov dword ptr [J+1],0x0b3a0f
  mov A,F
  and A,7
  shl A,3
  mov C,E
  and C,7
  lea A,[A+C+0xc0]
  mov [J+4],al
  lea A,[G+9]
  mov [J+5],al
  add J,6
  mov A,H
  jmp Lflow_define
2:
  call Lflow_math_result
  flow_reg (FX_ARITH+0x51),F,E
  mov A,H
  jmp Lflow_define
3:
  flow_reg FX_FROM_XMM,E,RG_D
  flow_emit
    btr D,63
  flow_done
// The result is the number in rcx.
Lflow_number_in_rcx:
  call Lflow_math_result
  flow_reg FX_TO_XMM,F,RG_D
  mov A,H
  jmp Lflow_define
// Out: H = id of a number that may be any NaN, F = its register
Lflow_math_result:
  call Lflow_result_number
  or byte ptr [C+V_FLAGS],VF_NAN
  mov F,B
  mov H,A
  ret
Lflow_math_two:
  cmp qword ptr [R+FT_H],2
  jne Lflow_op_generic
  mov eax,1
  native_argument
  mov F,A
  flow_value C,A
  cmp byte ptr [C+V_TYPE],VT_NUMBER
  ja Lflow_op_generic
  mov A,E
  call Lflow_number
  mov E,A
  mov A,F
  call Lflow_number
  mov F,A
  cmp H,NativeRef+Imul
  je 3f
  flow_reg FX_MOVAPD,0,E
  flow_reg FX_MOVAPD,14,F
  // Numbers that are equal or not ordered need the runtime.
  flow_emit
    ucomisd xmm0,xmm14
    je 1f
1:
  flow_done
  mov G,J
  // minsd or maxsd xmm0,xmm14
  mov dword ptr [J],0x5d0f41f2
  lea A,[H-NativeRef-Min]
  add A,A
  add [J+3],al
  mov byte ptr [J+4],0xc6
  add J,5
  flow_emit
    movq D,xmm0
    jmp 1f
1:
  flow_done
  mov A,J
  sub A,G
  mov [G-1],al
  mov G,J
  lea C,[H-NativeRef-Min]
  mov A,RG_C
  call Lflow_const32
  flow_call Lflow_run_extreme
  mov A,J
  sub A,G
  mov [G-1],al
  jmp Lflow_number_in_rcx
3:
  mov G,RG_C
  mov A,E
  call Lflow_to_integer
  mov G,RG_D
  mov A,F
  call Lflow_to_integer
  flow_emit
    imul ecx,edx
    movsxd D,ecx
  flow_done
  call Lflow_result_number
  mov E,A
  mov F,B
  flow_reg FX_XORPD,F,F
  flow_reg FX_CVT,F,RG_D
  mov A,E
  jmp Lflow_define

// a.push(b) and a.pop()
Lflow_push_pop:
  mov C,H
  sub C,ID_PUSH
  setz cl
  movzx ecx,cl
  cmp A,D
  jne Lflow_op_generic
  call Lflow_guard_throw
  flow_slot 2
  dec A
  call Lflow_get
  mov C,VT_ARRAY
  call Lflow_raw
  mov E,A
  cmp H,ID_PUSH
  jne 1f
  xor eax,eax
  native_argument
  mov B,RG_A
  call Lflow_tagged
  flow_reg FX_LOAD,RG_C,E
  flow_call Lflow_run_push
  jmp 2f
1:
  flow_reg FX_LOAD,RG_C,E
  flow_call Lflow_run_pop
2:
  flow_guard CC_NE
  inc qword ptr [R+FL_ERA]
  cmp H,ID_PUSH
  je Lflow_number_in_rcx
  call Lflow_result
  mov E,A
  flow_reg FX_LOAD,B,RG_D
  mov A,E
  jmp Lflow_define

// a[i] = b that adds an element or changes the kind of the elements.
// In: E = register of the array, F = value of i
Lflow_store_other:
  mov qword ptr [R+FL_COLD],1
  call Lflow_guard_throw
  mov A,F
  call Lflow_number
  flow_reg FX_FROM_XMM,A,RG_D
  flow_acc
  mov B,RG_A
  call Lflow_tagged
  flow_reg FX_LOAD,RG_C,E
  flow_call Lflow_run_store
  flow_guard CC_NE
  inc qword ptr [R+FL_ERA]
  mov qword ptr [R+FL_EXIT],0
  jmp Lflow_advance

// s.charAt(i), s.charCodeAt(i), s.codePointAt(i) and s.at(i)
Lflow_char_code:
  xor eax,eax
  native_argument
  mov E,A
  flow_value C,A
  cmp byte ptr [C+V_TYPE],VT_NUMBER
  ja Lflow_op_generic
  call Lflow_guard_throw
  flow_slot 2
  dec A
  call Lflow_get
  mov F,A
  call Lflow_string
  mov A,E
  call Lflow_number
  flow_reg FX_FROM_XMM,A,RG_D
  mov A,F
  mov B,RG_C
  call Lflow_tagged
  xor eax,eax
  mov C,H
  call Lflow_const32
  flow_call Lflow_run_char
  cmp H,ID_CHAR_CODE
  jb Lflow_text_result
  jne 1f
  inc qword ptr [R+FL_ERA]
  jmp Lflow_number_in_rcx
1:
  cmp A,A
  jmp Lflow_text_result

// get, has, set, add and delete of a Map or a Set
Lflow_collection:
  lea G,[H-CollectionMethods]
  and G,15
  cmp H,CollectionMethods+16+CALL_ADD
  jne 1f
  cmp qword ptr [R+FT_H],2
  jb Lflow_op_generic
1:
  call Lflow_guard_throw
  flow_slot 2
  dec A
  call Lflow_get
  mov [R+FT_A],A
  mov C,VT_OBJECT
  call Lflow_raw
  mov E,A
  mov F,D
  lea C,[H-CollectionMethods]
  shr C,4
  add C,SetCtor
  call Lflow_kind
  flow_reg FX_LOAD,RG_C,E
  xor eax,eax
  native_argument
  mov B,RG_A
  call Lflow_tagged
  cmp G,CALL_ADD
  jne 2f
  cmp H,CollectionMethods
  je 1f
  mov eax,1
  native_argument
  mov B,RG_D
  call Lflow_tagged
  flow_call Lflow_run_set
  jmp 4f
1:
  flow_call Lflow_run_add
4:
  inc qword ptr [R+FL_ERA]
  mov qword ptr [R+FL_EXIT],0
  mov A,[R+FT_A]
  jmp Lflow_define
2:
  cmp G,CALL_GET
  je 3f
  cmp G,CALL_DELETE
  je 5f
  flow_call Lflow_run_has
  jmp 6f
5:
  flow_call Lflow_run_delete
  jmp 6f
3:
  flow_call Lflow_run_get
6:
  inc qword ptr [R+FL_ERA]
  call Lflow_result
  mov E,A
  cmp G,CALL_GET
  je 7f
  mov byte ptr [C+V_TYPE],VT_BOOL
7:
  flow_reg FX_LOAD,B,RG_D
  mov A,E
  jmp Lflow_define

// Accesses of a DataView at an offset inside it. FT_F = method from 0,
// FT_G = byte order
#define ORDER_BIG    0
#define ORDER_LITTLE 1
#define ORDER_VALUE  2       // the boolean decides at run time
Lflow_data_view:
  lea G,[H-ID_VIEW_GET]
  xor F,F
  cmp G,VIEW_COUNT
  jb 1f
  sub G,VIEW_COUNT
  inc F
1:
  mov [R+FT_F],G
  lea A,[rip+Lflow_view_shift]
  cmp byte ptr [A+G],8
  jae Lflow_op_generic
  cmp [R+FT_H],F
  jbe Lflow_op_generic
  xor eax,eax
  native_argument
  mov [R+FT_A],A
  flow_value C,A
  cmp byte ptr [C+V_TYPE],VT_NUMBER
  ja Lflow_op_generic
  test F,F
  jz 1f
  mov A,F
  native_argument
  mov [R+FT_B],A
  flow_value C,A
  cmp byte ptr [C+V_TYPE],VT_NUMBER
  ja Lflow_op_generic
1:
  call Lflow_byte_order
  // The offset stays in rax, which a spill would overwrite.
  test F,F
  jz 1f
  mov A,[R+FT_B]
  call Lflow_number
  mov H,A
1:
  flow_slot 2
  dec A
  call Lflow_get
  mov C,VT_OBJECT
  call Lflow_raw
  mov E,A
  push F
  mov F,D
  mov C,ViewMarker
  call Lflow_kind
  pop F
  test F,F
  jz 1f
  // test byte ptr [E+TYPED_FLAGS],TB_IMMUTABLE
  flow_mem 0xf6,0,E,TYPED_FLAGS
  mov byte ptr [J],TB_IMMUTABLE
  inc J
  flow_guard CC_NE
1:
  cmp qword ptr [R+FT_G],ORDER_VALUE
  jne 1f
  mov A,[R+FT_C]
  mov B,RG_T
  call Lflow_tagged
  flow_emit
    sub T,[S+JIT_AT_FALSE]
    cmp T,1
  flow_done
  flow_guard CC_A
1:
  call Lflow_view_address
  test F,F
  jnz Lflow_view_store

  // The value goes through rcx.
  mov G,[R+FT_F]
  lea A,[rip+Lflow_view_loads]
  mov edx,[A+G*4]
  mov [J],edx
  add J,3
  call Lflow_view_order
  mov G,[R+FT_F]
  cmp G,10
  je 3f
  cmp G,9
  je 2f
  cmp G,5
  jne 1f
  flow_emit
    movsx ecx,cx
  flow_done
1:
  cmp G,8
  je 1f
  flow_emit
    movsxd D,ecx
  flow_done
1:
  call Lflow_result_number
  mov E,A
  mov F,B
  flow_reg FX_XORPD,F,F
  flow_reg FX_CVT,F,RG_D
  mov A,E
  jmp Lflow_define
2:
  flow_emit
    movd xmm0,ecx
    cvtss2sd xmm0,xmm0
    movq D,xmm0
  flow_done
3:
  jmp Lflow_number_in_rcx

// Store the number in XMM register H at rax.
Lflow_view_store:
  mov G,[R+FT_F]
  cmp G,10
  je 2f
  cmp G,9
  je 1f
  mov A,H
  mov G,RG_D
  call Lflow_to_integer
  jmp 3f
1:
  flow_reg FX_TO_FLOAT,0,H
  flow_emit
    movd ecx,xmm0
  flow_done
  jmp 3f
2:
  flow_reg FX_FROM_XMM,H,RG_D
3:
  call Lflow_view_order
  mov G,[R+FT_F]
  lea A,[rip+Lflow_view_shift]
  movzx eax,byte ptr [A+G]
  lea C,[rip+Lflow_view_stores]
  mov edx,[C+A*4]
  mov [J],edx
  add J,3
  call Lflow_new
  mov byte ptr [C+V_TYPE],VT_NIL
  mov byte ptr [C+V_FLAGS],VF_CONST
  mov D,Tag
  mov [C+V_CONST],D
  jmp Lflow_define

// Find the byte order of the call at K. In: F = index of the argument - 1
// Out: FT_G, and FT_C = value for ORDER_VALUE
Lflow_byte_order:
  mov qword ptr [R+FT_G],ORDER_BIG
  lea A,[F+1]
  cmp A,[R+FT_H]
  jae 9f
  native_argument
  mov [R+FT_C],A
  flow_value C,A
  test byte ptr [C+V_FLAGS],VF_CONST
  jnz 1f
  mov qword ptr [R+FT_G],ORDER_VALUE
  movzx eax,byte ptr [C+V_TYPE]
  cmp A,VT_BOOL
  je 9f
  cmp A,VT_ANY
  je 9f
  add SP,8
  jmp Lflow_op_generic
1:
  mov A,[C+V_CONST]
  mov T,Tag
  sub A,T
  cmp A,3
  ja 2f
  jne 9f
  mov qword ptr [R+FT_G],ORDER_LITTLE
9:
  ret
2:
  add SP,8
  jmp Lflow_op_generic

// Load the address of the access into rax.
// In: E = register of the view, FT_A = offset, FT_F = method
// Clobbers: G and what Lflow_* routines clobber
Lflow_view_address:
  mov A,[R+FT_A]
  mov C,TYPED_COUNT
  call Lflow_index_at
  mov G,[R+FT_F]
  lea A,[rip+Lflow_view_shift]
  movzx ecx,byte ptr [A+G]
  test D,D
  jz 1f
  mov eax,1
  shl eax,cl
  // lea rcx,[rax+size]
  mov dword ptr [J],0x488d48
  mov [J+3],al
  add J,4
  flow_mem FX_CMP,RG_D,E,TYPED_COUNT
  flow_guard CC_A
1:
  flow_mem FX_ADD,RG_A,E,TYPED_DATA
  ret

// Swap the bytes of the value in rcx for a big-endian access.
Lflow_view_order:
  mov A,[R+FT_G]
  cmp A,ORDER_LITTLE
  je 9f
  mov G,[R+FT_F]
  lea C,[rip+Lflow_view_shift]
  movzx ecx,byte ptr [C+G]
  test D,D
  jz 9f
  lea C,[rip+Lflow_view_swaps]
  mov edx,[C+D*4]
  mov D,C
  shr D,24
  cmp A,ORDER_VALUE
  jne 1f
  // test edi,edi and jnz over the swap
  mov dword ptr [J],0x0075ff85
  mov [J+3],cl
  add J,4
1:
  and edx,0xffffff
  cmp ecx,4
  jne 1f
  or edx,0x08000000
1:
  mov [J],edx
  add J,D
9:
  ret
.p2align 2
// ror cx,8, bswap ecx and bswap rcx with their lengths in the high byte
Lflow_view_swaps:
  .long 0,0x04c9c166,0x0200c90f,0x03c90f48
// Loads from rax to rcx
Lflow_view_loads:
  .long 0,0,0x08be0f,0x08b60f,0,0x08b70f,0x08b70f,0x90088b,0x90088b,0x90088b,0x088b48
Lflow_view_stores:
  .long 0x900888,0x088966,0x900889,0x088948
// log2 of the size, or 8 for a type that uses the bytecode
Lflow_view_shift:
  .byte 8,8,0,0,8,1,1,2,2,2,3
.p2align 2
