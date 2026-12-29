// Named access in the object tier. Guards come from the site's cache. A
// descriptor address is only valid during one MEMBER_EPOCH, so it lives in a
// record outside the code. Lflow_refresh looks the key up again. The code
// owns the pages of its records. vm_sweep moves them to FREE_RECORDS.
#define RC_SLOT     0       // descriptor, or first descriptor of Object.prototype
#define RC_HOLDER   8       // tagged prototype, or first descriptor of the receiver
#define RC_KEY      16
#define RC_EPOCH    24
#define RC_SIZE     32
#define RC_INHERIT  0       // property of a prototype
#define RC_ADD      1       // no prototype has the key
#define RC_OWN      2       // own property of one dictionary
#define RC_LISTED   3       // property of a prototype of one object with a list
// Record of a forwarding constructor, in the room of two others.
#define RF_CLOSURE  32
#define RF_INIT     40      // descriptor of the method
#define RF_APPLY    48      // descriptor of Function.prototype.apply
#define RF_TARGET   56      // code of the method
#define RP_NEXT     0
#define RP_FIRST    8
#define RP_SIZE     (RP_FIRST+4*RC_SIZE)

// Take room for a record of this code.
// In: C = size, at most RP_SIZE - RP_FIRST
// Out: G = record
// Clobbers: A, T, flags
Lflow_new_record:
  mov G,[R+FL_RECORD]
  lea A,[G+C]
  cmp A,[R+FL_RECORD_END]
  ja 1f
  mov [R+FL_RECORD],A
  ret
1:
  mov G,[S+FREE_RECORDS]
  test G,G
  jz 2f
  mov A,[G+RP_NEXT]
  mov [S+FREE_RECORDS],A
  jmp 3f
2:
  mov G,[S+SHAPE_NEXT]
  lea A,[G+RP_SIZE]
  mov T,A
  sub T,[S+SHAPE_BASE]
  cmp T,0x1000000-16
  ja Lflow_fail
  mov T,A
  sub T,S
  shr T,31
  jnz Lflow_fail
  mov [S+SHAPE_NEXT],A
3:
  mov A,[R+FL_PAGES]
  mov [G+RP_NEXT],A
  mov [R+FL_PAGES],G
  lea A,[G+RP_SIZE]
  mov [R+FL_RECORD_END],A
  add G,RP_FIRST
  mov [R+FL_RECORD],G
  jmp Lflow_new_record

// Hand the pages to the published code at A, which has the address of
// JIT_BLOCK_VALID. Clobbers C, D.
Lflow_own_records:
  mov C,[R+JIT_PLAN]
  mov C,[A+C]
  mov D,[R+FL_PAGES]
  mov [C+JIT_BLOCK_RECORDS-JIT_BLOCK_VALID],D
  ret

// Give the pages of a failed compilation back. Clobbers A, C, D, flags.
Lflow_drop_records:
  mov C,[R+FL_PAGES]
  mov qword ptr [R+FL_PAGES],0
1:
  test C,C
  jz 2f
  mov A,C
  mov C,[A+RP_NEXT]
  mov D,[S+FREE_RECORDS]
  mov [A+RP_NEXT],D
  mov [S+FREE_RECORDS],A
  jmp 1b
2:
  ret

// Find or make the record for this instruction and emit its check.
// In: C = holder, D = RC_* type, E = register of the receiver
// Out: G = offset of the record from S
// Clobbers: A, B, C, D, T, flags
Lflow_fresh:
  keep(F,H)
  mov H,C
  mov F,D
  mov C,[R+FL_FRAME]
  mov C,[C+FR_DESC]
  mov C,[C+FNDESC_CONSTS]
  movzx eax,word ptr [K+4]
  mov B,[C+A*8]
  untag_key B
  xor D,D
1:
  cmp D,[R+FL_RECORDS]
  jae 2f
  mov G,[R+FL_PLACED+D*8]
  cmp B,[G+RC_KEY]
  jne 3f
  cmp H,[G+RC_HOLDER]
  jne 3f
  cmp F,[R+FL_TYPES+D*8]
  je 4f
3:
  inc D
  jmp 1b
2:
  cmp D,FLOW_RECORDS
  jae Lflow_fail
  mov C,RC_SIZE
  call Lflow_new_record
  mov [R+FL_PLACED+D*8],G
  mov qword ptr [G+RC_SLOT],0
  mov [G+RC_HOLDER],H
  mov [G+RC_KEY],B
  mov qword ptr [G+RC_EPOCH],-1
  mov [R+FL_TYPES+D*8],F
  mov qword ptr [R+FL_ERAS+D*8],0
  inc qword ptr [R+FL_RECORDS]
4:
  sub G,S
  mov A,[R+FL_ERA]
  cmp F,RC_OWN
  jae 5f
  cmp A,[R+FL_ERAS+D*8]
  je 9f
  mov [R+FL_ERAS+D*8],A
5:
  flow_mem FX_LOAD,RG_A,RG_S,MEMBER_EPOCH
  lea C,[G+RC_EPOCH]
  mov D,FX_CMP
  mov A,RG_A
  mov B,RG_S
  call Lflow_mem
  mov word ptr [J],0x0075    // jne to the refresh
  add J,2
  mov H,J
  cmp F,RC_INHERIT
  je 7f
  cmp F,RC_ADD
  je 6f
  flow_mem FX_LOAD,RG_A,E,OBJ_HEAD
  lea C,[G+RC_HOLDER]
  jmp 61f
6:
  flow_mem FX_LOAD,RG_A,RG_S,OBJECT_PROTO
  mov C,G
61:
  mov A,RG_A
  mov B,RG_S
  mov D,FX_CMP
  call Lflow_mem
7:
  mov word ptr [J],0x0074    // je over it
  add J,2
  push J
  mov A,J
  sub A,H
  mov [H-1],al
  flow_reg FX_LOAD,RG_C,E
  mov A,RG_A
  mov C,G
  call Lflow_const32
  mov A,RG_D
  mov C,F
  call Lflow_const32
  flow_call Lflow_refresh
  pop C
  mov A,J
  sub A,C
  mov [C-1],al
  flow_guard CC_NE
9:
  take(F,H)
  ret

// Make a record. In: C = key of the method, D = its code
// Out: A = offset from S. Clobbers C, D, T, flags.
Lflow_forward_record:
  keep(G,C)
  mov C,2*RC_SIZE
  call Lflow_new_record
  mov A,G
  take(G,C)
  mov [A+RC_KEY],C
  mov [A+RF_TARGET],D
  mov qword ptr [A+RF_CLOSURE],0
  sub A,S
  ret

// Guard the kind C of the object in register E with record F.
Lflow_kind:
  test byte ptr [F+V_FLAGS],VF_KIND
  jz 1f
  cmp C,[F+V_KIND]
  jne Lflow_bail
  ret
1:
  mov [F+V_KIND],C
  mov T,C
  mov B,E
  mov C,OBJ_KIND
  call Lflow_same_word
  or byte ptr [F+V_FLAGS],VF_KIND
  ret
// Guard that the word at register B + C equals T. Clobbers A, B, C, D, T.
Lflow_same_word:
  call Lflow_test_word
  flow_guard CC_NE
  ret
// Compare them.
Lflow_test_word:
  keep(G,H)
  mov G,B
  mov H,C
  mov C,T
  mov A,T
  shr A,48
  cmp A,SHAPE_KIND
  jne 1f
  // The address identifies a shape.
  push C
  mov A,7
  mov C,H
  mov D,0x81
  call Lflow_mem
  pop C
  mov [J],edx
  add J,4
  jmp 2f
1:
  mov A,RG_A
  call Lflow_const
  flow_mem FX_CMP,RG_A,G,H
2:
  take(G,H)
  ret

// Guard that the object in register E with record F has no property list.
Lflow_head:
  test byte ptr [F+V_FLAGS],VF_HEAD+VF_PLAIN
  jnz 1f
  mov eax,OBJ_HEAD
  call Lflow_zero
  or byte ptr [F+V_FLAGS],VF_HEAD
1:
  ret
// Guard its prototype C.
Lflow_proto:
  test byte ptr [F+V_FLAGS],VF_PROTO
  jz 1f
  cmp C,[F+V_PROTO]
  jne Lflow_bail
  ret
1:
  mov [F+V_PROTO],C
  mov T,C
  mov B,E
  mov C,PROTO
  call Lflow_same_word
  or byte ptr [F+V_FLAGS],VF_PROTO
  ret

// Load the receiver of the access at K. Out: E = register, F = record
Lflow_receiver:
  flow_slot 2
  call Lflow_get
  mov C,VT_OBJECT
  call Lflow_raw
  mov E,A
  mov F,D
  ret

// This site has no cache yet, so the path is probably rare. If it ran after
// all and still has no cache, it uses the bytecode.
Lflow_cold:
  call Lflow_nospec
  test D,D
  jnz Lflow_op_generic
  mov qword ptr [R+FL_COLD],1
  jmp Lflow_bail

Lflow_op_get:
  call Lflow_nospec
  test D,D
  jnz Lflow_op_generic
  test A,A
  jnz Lflow_get_ways
  call Lflow_accessor
  jnz Lflow_get_accessor
  mov eax,[K+6]
  cmp eax,IC_OWN_GETTER
  je Lflow_get_own_accessor
  test eax,eax
  jg Lflow_get_own
  js Lflow_get_guarded
  mov C,[K+10]
  cmp qword ptr [K+34],0
  jne 1f
  or C,[K+42]
  jnz Lflow_op_generic
  jmp Lflow_cold
1:
  // Without a prototype it is the receiver that has the property. That is a
  // dictionary or a built-in object such as Math.
  cmp qword ptr [K+26],0
  je Lflow_get_own_listed
  test C,C
  jz Lflow_op_generic
  call Lflow_inherits
  jnz Lflow_op_generic
  call Lflow_get_inherited
  jmp Lflow_get_slot
Lflow_get_own_listed:
  call Lflow_get_listed
  jmp Lflow_get_slot

// Out: ZF = 1 if an object without a list inherits what K has cached. Its
// kind then tells that it has no such property, like in interp_descriptor.
Lflow_inherits:
  cmp qword ptr [K+26],0
  je 2f
  cmp qword ptr [K+18],0
  ret
2:
  test SP,SP
  ret
// Guard the receiver of the access at K and find the record of the property.
// Out: G = record. Clobbers E and F.
Lflow_get_inherited:
  call Lflow_receiver
  mov C,[K+10]
  call Lflow_kind
  call Lflow_head
  mov C,[K+26]
  call Lflow_proto
  mov C,[K+26]
  mov D,RC_INHERIT
  jmp Lflow_fresh
// The same for a receiver with a list, such as one with private names.
Lflow_get_behind:
  call Lflow_receiver
  mov C,[K+10]
  call Lflow_kind
  mov C,[K+26]
  call Lflow_proto
  xor C,C
  mov D,RC_LISTED
  jmp Lflow_fresh
// The same for a property in the list of an object.
Lflow_get_listed:
  call Lflow_receiver
  mov C,[K+10]
  call Lflow_kind
  xor C,C
  mov D,RC_OWN
  jmp Lflow_fresh

// Out: ZF = 0 and D = descriptor if the GetNamed at K has cached a getter
// Clobbers: A, C, T
Lflow_accessor:
  mov eax,[K+6]
  test eax,eax
  jz 1f
  cmp eax,IC_FN_SLOT
  jne 2f
1:
  mov D,[K+34]
  test D,D
  jz 3f
  mov T,[K+42]
  cmp T,[S+MEMBER_EPOCH]
  jne 2f
  test byte ptr [D+PROP_FLAGS],ACCESSOR
  ret
2:
  xor eax,eax
3:
  ret
Lflow_get_ways:
  cmp dword ptr [K+6],IC_OWN_GETTER
  jne Lflow_field_ways
// The object has the getter in a field.
Lflow_get_own_accessor:
  mov T,[K+42]
  cmp T,[S+MEMBER_EPOCH]
  jne Lflow_op_generic
  mov C,[K+34]
  jmp 1f
// Enter a small getter like a method without arguments. In: D = descriptor
Lflow_get_accessor:
  mov C,[D+PROP_VALUE]
1:
// Enter the getter or setter C of the access at K.
Lflow_accessor_call:
  sub C,[S+JIT_AT_FUNCTION]
  cmp C,SCRIPT_SIZE
  jae Lflow_op_generic
  mov C,[S+C+8]
  mov A,C
  sub A,S
  cmp A,SCRIPT_SIZE
  jae Lflow_op_generic
  mov D,FLOW_NO_INLINE
  call Lflow_can_inline
  test A,A
  jz Lflow_op_generic
  mov [R+FT_C],A
  mov H,[A+FR_DESC]
  cmp dword ptr [K+6],IC_OWN_GETTER
  je 7f
  cmp dword ptr [K+6],IC_LISTED_SETTER
  je 32f
  cmp dword ptr [K+6],0
  jne 2f
32:
  cmp qword ptr [K+26],0
  je 3f
  cmp qword ptr [K+18],0
  jne 31f
  call Lflow_get_inherited
  jmp 4f
31:
  call Lflow_get_behind
  jmp 4f
2:
  // The list belongs to one closure.
  flow_slot 2
  call Lflow_get
  mov C,VT_FUNCTION
  call Lflow_raw
  mov E,A
  xor C,C
  mov D,RC_OWN
  call Lflow_fresh
  jmp 4f
7:
  call Lflow_receiver
  call Lflow_nospec
  test A,A
  jz 8f
  call Lflow_getter_way
8:
  mov C,[K+10]
  call Lflow_kind
  call Lflow_result
  mov [R+FT_B],A
  mov F,B
  mov dg,[K+18]
  flow_mem FX_LOAD,F,E,G
  jmp Lflow_enter_getter
3:
  call Lflow_get_listed
4:
  flow_mem FX_LOAD,RG_C,RG_S,G
  flow_emit
    test byte ptr [C+PROP_FLAGS],ACCESSOR
  flow_done
  flow_guard CC_E
  call Lflow_result
  mov [R+FT_B],A
  mov F,B
  mov G,PROP_VALUE
  cmp word ptr [K],OP_SetNamed
  jne Lflow_load_accessor
  mov G,PROP_SETTER
Lflow_load_accessor:
  flow_mem FX_LOAD,F,RG_C,G
Lflow_enter_getter:
  mov A,[R+FT_B]
  mov C,H
  call Lflow_callee
  mov D,[R+FL_FRAME]
  mov D,[D+FR_DESC]
  movsx T,word ptr [K+2]
  mov eax,FS_THIS
  cmp word ptr [K],OP_SetNamed
  je 5f
  test T,T
  jz 5f
  mov D,[D+FNDESC_CONSTS]
  cmp T,[D+CODE_HDR_HOME]
  je 6f
5:
  flow_slot 2
6:
  call Lflow_get
  mov [R+FT_A],A
  mov G,[R+FT_C]
  mov qword ptr [G+FR_KIND],FRAME_CALL
  mov qword ptr [G+FR_OBJECT],0
  mov qword ptr [G+FR_ARGC],0
  cmp word ptr [K],OP_SetNamed
  je 8f
  call Lflow_no_params
  jmp 9f
8:
  inc qword ptr [G+FR_ARGC]
  call Lflow_params
9:
  call Lflow_push
  jmp Lflow_next

Lflow_get_own:
  call Lflow_receiver
  mov C,[K+10]
  call Lflow_kind
  call Lflow_key
  call Lflow_result
  mov F,A
  mov H,B
  mov dg,[K+6]
  flow_mem FX_LOAD,H,E,G
  mov A,F
  jmp Lflow_define
// Guard the key in front of the field of an inline object.
Lflow_key:
  mov T,[K+18]
  test T,T
  jz 1f
  mov edx,[K+6]
  sub C,8
  mov B,E
  jmp Lflow_same_word
1:
  ret

// The property is on a prototype with a shape, or behind one.
Lflow_get_guarded:
  cmp eax,IC_CHAIN_SLOT
  je Lflow_get_chain
  cmp eax,IC_VALUE_SLOT
  je Lflow_get_static
  cmp eax,IC_STRING_SLOT
  je Lflow_get_static
  cmp eax,IC_ARRAY_SLOT
  je Lflow_get_static
  cmp eax,IC_ABSENT_SLOT
  jae Lflow_op_generic
  call Lflow_receiver
  mov C,[K+10]
  call Lflow_kind
  call Lflow_head
  call Lflow_find_holder
  call Lflow_result
  mov E,A
  mov F,B
  mov eax,[K+6]
  and eax,0x7fffffff
  mov G,A
  flow_mem FX_LOAD,F,RG_C,G
  mov A,E
  jmp Lflow_define
// Guard the prototypes of the access at K and load the owner of the slot
// into rdx. In: E, F = receiver. Clobbers: G, H
Lflow_find_holder:
  mov C,[K+26]
  call Lflow_proto
  mov G,[K+26]
  untag G
  mov H,[K+18]
  cmp qword ptr [K+34],0
  je 1f
  call Lflow_holder
  flow_emit
    cmp qword ptr [C],0
  flow_done
  flow_guard CC_NE
  mov T,[K+34]
  mov B,RG_C
  mov C,PROTO
  call Lflow_same_word
  mov G,[K+34]
  untag G
  mov H,[K+42]
1:
// Load object G into rdx and guard its kind H.
Lflow_holder:
  mov C,G
  mov A,RG_C
  call Lflow_const
  mov T,H
  mov B,RG_C
  mov C,OBJ_KIND
  jmp Lflow_same_word

Lflow_get_chain:
  call Lflow_receiver
  mov C,[K+10]
  call Lflow_kind
  call Lflow_head
  flow_mem FX_LOAD,RG_C,E,PROTO
  flow_emit
    sub C,[S+JIT_AT_OBJECT]
    cmp C,SCRIPT_SIZE
  flow_done
  flow_guard CC_AE
  flow_emit
    add C,S
    cmp qword ptr [C],0
  flow_done
  flow_guard CC_NE
  mov T,[K+18]
  mov B,RG_C
  mov C,OBJ_KIND
  call Lflow_same_word
  mov T,[K+26]
  mov B,RG_C
  mov C,PROTO
  call Lflow_same_word
  mov C,[K+26]
  mov D,RC_INHERIT
  call Lflow_fresh
  jmp Lflow_get_slot

// Enter a small setter. After an exit in it, the interpreter would take its
// result for the value of the assignment, so nothing may use that.
// In: A = 1 if a guess failed here
Lflow_set_accessor:
  mov D,[R+FL_FRAME]
  mov C,K
  sub C,[D+FR_CODE]
  shl C,2
  add C,[D+FR_LIVE]
  mov C,[C+(IC_SET+2)*4]
  bt C,FS_ACC
  jc Lflow_op_generic
  mov T,[K+42]
  cmp T,[S+MEMBER_EPOCH]
  jne Lflow_op_generic
  mov C,[K+34]
  cmp dword ptr [K+6],IC_OWN_GETTER
  je Lflow_accessor_call
  test A,A
  jnz Lflow_op_generic
  test byte ptr [C+PROP_FLAGS],ACCESSOR
  jz Lflow_op_generic
  mov C,[C+PROP_SETTER]
  jmp Lflow_accessor_call

Lflow_op_set:
  call Lflow_nospec
  test D,D
  jnz Lflow_op_generic
  mov edx,[K+6]
  cmp edx,IC_OWN_GETTER
  je Lflow_set_accessor
  cmp edx,IC_LISTED_SETTER
  je Lflow_set_accessor
  test A,A
  jnz Lflow_field_ways
  flow_slot 2
  call Lflow_get
  flow_value F,A
  mov eax,[K+6]
  mov C,[K+10]
  mov D,[K+2+IC_ADD_FROM]
  test byte ptr [F+V_FLAGS],VF_KIND
  jz 2f
  mov T,[F+V_KIND]
  test eax,eax
  jle 1f
  cmp T,C
  je Lflow_set_own
1:
  test D,D
  jz 2f
  cmp T,D
  je Lflow_set_add
  jmp Lflow_op_generic
2:
  // A new object more likely gets the property here.
  test byte ptr [F+V_FLAGS],VF_PLAIN
  jz 1f
  test D,D
  jnz Lflow_set_add
1:
  test eax,eax
  jg Lflow_set_own
  js Lflow_op_generic
  test D,D
  jnz Lflow_set_add
  or C,[K+34]
  jnz Lflow_op_generic
  jmp Lflow_cold
Lflow_set_own:
  call Lflow_receiver
  mov C,[K+10]
  call Lflow_kind
  call Lflow_key
  flow_acc
  mov B,RG_A
  call Lflow_tagged
  mov dg,[K+6]
  flow_mem FX_STORE,RG_A,E,G
  jmp Lflow_advance
Lflow_set_add:
  call Lflow_receiver
  mov C,[K+2+IC_ADD_FROM]
  call Lflow_kind
  mov C,[K+2+IC_ADD_PROTO]
  call Lflow_proto
  test byte ptr [F+V_FLAGS],VF_PLAIN
  jnz 1f
  call Lflow_head
  // test byte ptr [E+NONEXT],7
  mov A,0
  mov B,E
  mov C,NONEXT
  mov D,0xf6
  call Lflow_mem
  mov byte ptr [J],7
  inc J
  flow_guard CC_NE
  or byte ptr [F+V_FLAGS],VF_PLAIN
1:
  mov C,[K+2+IC_ADD_PROTO]
  mov D,RC_ADD
  call Lflow_fresh
  flow_acc
  mov B,RG_A
  call Lflow_tagged
  mov dg,[K+2+IC_ADD_OFFSET]
  flow_mem FX_STORE,RG_A,E,G
  mov G,[K+2+IC_ADD_TO]
  mov A,RG_A
  mov C,G
  call Lflow_const
  flow_mem FX_STORE,RG_A,E,OBJ_KIND
  // Another value can be the same object.
  mov A,[R+FL_COUNT]
  lea C,[R+FL_VALUES+V_SIZE]
  mov B,[K+2+IC_ADD_FROM]
2:
  cmp B,[C+V_KIND]
  jne 3f
  and byte ptr [C+V_FLAGS],~VF_KIND
3:
  add C,V_SIZE
  dec A
  jns 2b
  mov [F+V_KIND],G
  or byte ptr [F+V_FLAGS],VF_KIND
  mov qword ptr [R+FL_EXIT],0
  jmp Lflow_advance

// The code after an allocation cannot know if there was a collection.
Lflow_op_object:
  call Lflow_guard_throw
  mov D,[R+FL_FRAME]
  mov E,[D+FR_DESC]
  mov H,EMPTY_KIND
  cmp word ptr [K],OP_Object
  jne 1f
  xor H,H
  jmp 2f
1:
  op_literal K,E
  mov H,A
  mov C,EMPTY_KIND
  cmp H,C
  jne 1f
  xor H,H
  jmp 2f
1:
  // Take the tree of the literal if it has one.
  mov D,H
  untag D
  mov D,[D-8]
  test D,D
  jz 2f
  mov H,SHAPE_TAG
  or H,D
2:
  mov C,H
  mov A,RG_A
  call Lflow_const
  flow_call Lflow_literal
  call Lflow_made
  mov [C+V_KIND],H
  mov A,OBJECT_PROTO
  add A,S
  mov D,ObjTag
  or A,D
  mov [C+V_PROTO],A
  mov byte ptr [C+V_FLAGS],VF_FACTS
  mov A,E
  jmp Lflow_define
// Out: E = id, C = record of the new object in register rdx
Lflow_made:
  inc qword ptr [R+FL_ERA]
  call Lflow_result
  mov E,A
  mov F,C
  mov byte ptr [C+V_TYPE],VT_OBJECT
  mov byte ptr [C+V_RAW],1
  flow_reg FX_LOAD,B,RG_C
  mov C,F
  ret
Lflow_op_init:
  call Lflow_receiver
  flow_acc
  mov B,RG_A
  call Lflow_tagged
  movzx dg,word ptr [K+4]
  flow_mem FX_STORE,RG_A,E,G
  jmp Lflow_advance

// Global names that are not in a slot. The record stays with the script.
Lflow_op_late:
  mov D,[R+FL_FRAME]
  mov D,[D+FR_DESC]
  cmp D,[S+HEAP_START]
  jae Lflow_op_generic
  mov D,[D+FNDESC_CONSTS]
  movzx eax,word ptr [K+2]
  mov E,[D+A*8]
  test qword ptr [E+32],~STRICT_FN
  jnz Lflow_op_generic
  cmp qword ptr [E],0
  jne Lflow_op_generic
  call Lflow_nospec
  test A,A
  jnz Lflow_op_generic
  mov A,RG_A
  mov C,E
  call Lflow_const
  flow_call Lflow_run_late
  flow_guard CC_NE
  // BigInt and Number become constants.
  mov F,[E+LATE_SLOT]
  mov A,[E+LATE_EPOCH]
  cmp A,[S+MEMBER_EPOCH]
  jne 1f
  test F,F
  jz 1f
  mov F,[F+PROP_VALUE]
  tagged A,NativeRef+Big
  cmp F,A
  je 2f
  tagged A,NativeRef+ToNumber
  cmp F,A
  je 2f
1:
  call Lflow_result
  mov E,A
  flow_reg FX_LOAD,B,RG_C
  mov A,E
  jmp Lflow_define
2:
  mov A,RG_A
  mov C,F
  call Lflow_const
  flow_emit
    cmp C,A
  flow_done
  flow_guard CC_NE
  call Lflow_new
  mov [C+V_CONST],F
  mov byte ptr [C+V_FLAGS],VF_CONST
  jmp Lflow_define
