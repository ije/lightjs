// Super in the object tier. A derived constructor in place has its new.target
// as a raw address in this until its parent has returned. That address is a
// number to the rest of the tier. FR_OBJECT is 0 in such a frame.
#define FLOW_CTOR_FLAGS (FLOW_NO_INLINE-IS_CLASS-DERIVED)
#define FLOW_FORWARD 12     // arguments of a default constructor in place

// Out: A = number of arguments that the call at K passes
// Clobbers: C
Lflow_passed:
  movzx eax,word ptr [K+4]
  cmp word ptr [K],OP_SuperForward
  jne 1f
  mov C,[R+FL_FRAME]
  mov A,[C+FR_ARGC]
1:
  ret
// Out: A = number of slots that they fill in descriptor H
// Clobbers: C
Lflow_arity:
  test qword ptr [H+FLAGS],DEFAULT_CTOR
  jnz Lflow_passed
  mov A,[H+FNDESC_NPARAMS]
  ret

// Find a constructor to run in place of the one at K.
// In: C = its descriptor
// Out: A = G = FR_* record, H = descriptor. Leaves the handler without one.
Lflow_find_constructor:
  mov D,FLOW_CTOR_FLAGS
  call Lflow_can_inline
  test A,A
  jz 1f
  mov G,A
  mov H,[A+FR_DESC]
  test qword ptr [H+FLAGS],METHOD
  jnz Lflow_op_generic
  test qword ptr [H+FLAGS],DEFAULT_CTOR
  jz 1f
  call Lflow_passed
  cmp A,FLOW_FORWARD
  ja Lflow_op_generic
  shl A,3
  cmp A,[H+FNDESC_FRAME]
  ja Lflow_op_generic
  mov A,G
1:
  ret

// new C() for the derived class with descriptor H and record G
Lflow_new_derived:
  flow_slot 2
  sub A,2
  call Lflow_get
  mov [R+FT_B],A
  mov C,H
  call Lflow_callee
  mov A,[R+FT_B]
  flow_value C,A
  movzx eax,byte ptr [C+V_REG]
  dec A
  mov E,A
  // The class is finished.
  flow_mem FX_LOAD,RG_C,E,CLASS_HOME
  call Lflow_home_tag
  call Lflow_result
  mov [R+FT_A],A
  mov byte ptr [C+V_TYPE],VT_NUMBER
  flow_reg FX_LOAD,B,E
  mov qword ptr [G+FR_KIND],FRAME_NEW
  mov qword ptr [G+FR_OBJECT],0
  jmp Lflow_enter
// Guard that rdx is an ordinary object. Clobbers rcx at run time.
Lflow_home_tag:
  flow_emit
    mov D,C
    shr D,48
    cmp D,(ObjTag>>48)&65535
  flow_done
  flow_guard CC_NE
  ret

// super(...) whose parent class is bytecode
Lflow_op_super:
  call Lflow_nospec
  test A,A
  jnz Lflow_op_generic
  // Only a function with its own frame can lack a new.target.
  cmp qword ptr [R+FL_DEPTH],0
  jne 5f
  test D,D
  jnz Lflow_op_generic
5:
  mov edx,[K+6]
  test C,C
  jz Lflow_op_generic
  add C,S
  call Lflow_find_constructor
  test A,A
  jz Lflow_op_generic
  call Lflow_count_passed
  call Lflow_guard_throw
  // The parent class
  flow_slot 2
  sub A,2
  cmp word ptr [K],OP_SuperForward
  jne 1f
  mov eax,FS_ACC
1:
  call Lflow_get
  mov [R+FT_B],A
  mov C,H
  call Lflow_callee
  // new.target
  mov eax,FS_THIS
  call Lflow_get
  mov [R+FT_A],A
  mov qword ptr [G+FR_KIND],FRAME_NEW
  mov qword ptr [G+FR_OBJECT],0
  mov B,RG_C
  test qword ptr [H+FLAGS],DERIVED
  jnz 3f
  cmp qword ptr [R+FL_DEPTH],0
  je 2f
  call Lflow_tagged
  flow_mem FX_LOAD,RG_A,RG_C,CLASS_HOME
  jmp 4f
2:
  flow_call Lflow_run_target
  flow_guard CC_NE
4:
  flow_call Lflow_empty
  call Lflow_made
  mov byte ptr [C+V_FLAGS],VF_PLAIN+VF_HEAD
  mov [R+FT_A],E
  mov [G+FR_OBJECT],E
  jmp Lflow_enter
3:
  cmp qword ptr [R+FL_DEPTH],0
  jne Lflow_enter
  // The frame of a dispatch has no new.target to pass on.
  mov qword ptr [R+FL_EXIT],0
  mov qword ptr [R+FL_COLD],1
  call Lflow_tagged
  flow_emit
    shr C,48
  flow_done
  flow_guard CC_NE
  mov qword ptr [R+FL_EXIT],0
  mov qword ptr [R+FL_COLD],0
  jmp Lflow_enter

// The first frame gets its number of arguments at run time. Its default
// constructor needs one for each parameter of descriptor H.
Lflow_count_passed:
  cmp word ptr [K],OP_SuperForward
  jne 9f
  cmp qword ptr [R+FL_DEPTH],0
  jne 9f
  test qword ptr [H+FLAGS],DEFAULT_CTOR
  jnz Lflow_op_generic
  mov C,[H+FNDESC_NPARAMS]
  mov A,[R+FL_FRAME]
  mov [A+FR_ARGC],C
  test C,C
  jz 9f
  mov qword ptr [R+FL_EXIT],0
  mov qword ptr [R+FL_COLD],1
  mov A,RG_A
  call Lflow_const32
  flow_emit
    cmp [K+FRAME_ARGC],A
  flow_done
  flow_guard CC_B
  mov qword ptr [R+FL_EXIT],0
  mov qword ptr [R+FL_COLD],0
9:
  ret

// The object where the lookup of super starts, or the parent class
Lflow_op_super_base:
  call Lflow_nospec
  test A,A
  jnz Lflow_op_generic
  mov eax,FS_CALLEE
  call Lflow_get
  mov C,VT_FUNCTION
  call Lflow_raw
  mov E,A
  call Lflow_result
  mov F,A
  mov G,B
  cmp word ptr [K+2],SUPER_CLASS
  ja 3f
  je 1f
  flow_mem FX_LOAD,RG_C,E,HOME_OBJECT
  flow_emit
    test C,C
  flow_done
  flow_guard CC_E
  jmp 2f
1:
  flow_mem FX_LOAD,RG_C,E,CLASS_HOME
  call Lflow_home_tag
2:
  flow_emit
    untag C
  flow_done
  mov E,RG_C
3:
  flow_mem FX_LOAD,G,E,PROTO
  mov A,F
  jmp Lflow_define

// ZF = 1 if the accumulator is an object. Out: E = its value
Lflow_known_object:
  flow_acc
  mov E,A
  flow_value C,A
  movzx eax,byte ptr [C+V_TYPE]
  cmp A,VT_ANY
  je 1f
  sub A,VT_OBJECT
  cmp A,VT_FUNCTION-VT_OBJECT
  ja 2f
  cmp A,A
  ret
1:
  mov A,E
  mov C,VT_OBJECT
  call Lflow_raw
  cmp A,A
2:
  ret

Lflow_op_check_this:
  call Lflow_nospec
  test A,A
  jnz Lflow_op_generic
  call Lflow_known_object
  jne Lflow_op_generic
  jmp Lflow_advance

// Without NEED_TARGET, super() runs once and this has no object before.
Lflow_op_bind_this:
  call Lflow_nospec
  test A,A
  jnz 1f
  mov D,[R+FL_FRAME]
  mov D,[D+FR_DESC]
  test qword ptr [D+FLAGS],NEED_TARGET
  jnz 1f
  call Lflow_known_object
  jne 1f
  mov A,E
  mov C,FS_THIS
  call Lflow_put
  jmp Lflow_advance
1:
  call Lflow_flush
  flow_call Ljit_bind_this
  call Lflow_back
  // Its home has the same value.
  mov A,E
  mov C,FS_THIS
  call Lflow_put
  mov [D+C*2+FLOW_TO_HOMES],ax
  jmp Lflow_define

// Load the only initializer of a class. The call that follows knows it if
// there is one. Else the runtime runs all of them.
// Offset of that OP_Call, behind JmpIfNullish, Star, Ldar and Star
#define FIELDS_CALL 20
Lflow_op_class_fields:
  call Lflow_nospec
  test A,A
  jnz Lflow_op_generic
  cmp word ptr [K+FIELDS_CALL],OP_Call
  jne Lflow_op_generic
  cmp qword ptr [K+FIELDS_CALL+6],0
  je Lflow_op_generic
  mov eax,FS_CALLEE
  call Lflow_get
  mov C,VT_FUNCTION
  call Lflow_raw
  mov E,A
  call Lflow_result
  mov F,A
  mov G,B
  flow_mem FX_LOAD,RG_C,E,INSTANCE_LIST
  flow_emit
    test C,C
  flow_done
  flow_guard CC_E
  flow_emit
    mov eax,[C+24]
    and eax,7
    xor eax,4
    or A,[C]
    or A,[C+8]
    or A,[C+32]
  flow_done
  flow_guard CC_NE
  flow_mem FX_LOAD,G,RG_C,16
  mov A,F
  jmp Lflow_define

// The setter that super.x = v calls. The call that follows knows it.
Lflow_op_super_setter:
  call Lflow_nospec
  test A,A
  jnz Lflow_op_generic
  mov H,[K+2+SETTER_BASE]
  mov A,[K+2+SETTER_EPOCH]
  cmp A,[S+MEMBER_EPOCH]
  jne Lflow_op_generic
  cmp qword ptr [K+2+SETTER_SLOT],0
  je Lflow_op_generic
  test H,H
  jz Lflow_op_generic
  flow_slot 2
  call Lflow_get
  mov C,VT_OBJECT
  call Lflow_raw
  mov E,A
  mov G,H
  sub G,S
  flow_mem FX_LEA,RG_A,RG_S,G
  flow_reg FX_CMP,RG_A,E
  flow_guard CC_NE
  mov C,ObjTag
  or C,H
  mov D,RC_INHERIT
  call Lflow_fresh
  flow_mem FX_LOAD,RG_C,RG_S,G
  flow_emit
    test byte ptr [C+PROP_FLAGS],ACCESSOR
  flow_done
  flow_guard CC_E
  call Lflow_result
  mov F,A
  mov G,B
  flow_mem FX_LOAD,RG_C,RG_C,PROP_SETTER
  flow_emit
    mov D,C
    shr D,48
    cmp D,FnTag>>48&65535
  flow_done
  flow_guard CC_NE
  flow_reg FX_LOAD,G,RG_C
  mov A,F
  jmp Lflow_define

// Add what the super instruction A reads and writes besides its operands.
// In: C = slots that it reads, D = slots that it writes, K = instruction,
//     E = descriptor of the function
// Clobbers: A, B, T, flags
Lflow_super_effects:
  cmp A,OP_GetNamed
  je 3f
  cmp A,OP_SuperSetter
  je 2f
  cmp A,OP_SuperSpread
  je 2f
  sub A,OP_SuperBase
  cmp A,OP_ClassFields-OP_SuperBase
  ja 9f
  bts C,FS_THIS
  bts C,FS_CALLEE
  cmp A,OP_BindThis-OP_SuperBase
  jne 1f
  bts D,FS_THIS
1:
  cmp A,OP_SuperForward-OP_SuperBase
  jne 9f
  or C,(1<<FLOW_FORWARD)-1
9:
  ret
2:
  bts C,FS_THIS
  bts C,FS_CALLEE
  ret
3:
  // A getter of super gets this.
  movsx T,word ptr [K+2]
  test T,T
  jz 9b
  mov A,[E+FNDESC_CONSTS]
  cmp T,[A+CODE_HDR_HOME]
  jne 9b
  bts C,FS_THIS
  ret
