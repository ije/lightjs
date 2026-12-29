.macro interp_data miss
  test qword ptr [D+24],~(WRITABLE+CONFIG+ENUMERABLE)
  jnz \miss
  mov T,Tag+ArrayHole
  cmp T,[D+16]
  je \miss
  mov R,[D+16]
.endm

// Only a plain, writable data property can change in place.
.macro interp_write miss
  mov T,[D+PROP_FLAGS]
  and T,~(ENUMERABLE+CONFIG)
  cmp T,WRITABLE
  jne \miss
  mov T,Tag+ArrayHole
  cmp T,[D+PROP_VALUE]
  je \miss
  mov [D+PROP_VALUE],R
.endm

// Offset zero selects a descriptor. The high bit selects a prototype
// slot. Reserve the last offsets for other guards.
#define IC_CHAIN_SLOT  -1
#define IC_FN_SLOT     -2
#define IC_ARRAY_SLOT  -3
#define IC_VALUE_SLOT  -4   // one native function
#define IC_STRING_SLOT -5   // own property of String.prototype
#define IC_ABSENT_SLOT -6   // no object of the chain has the property
// The layout of the object has a getter, or a setter for a store. The kind, the
// offset of the function in the object, 0, the last function and the epoch
// follow. No fast path takes it.
#define IC_OWN_GETTER  -7
// A store calls a setter in the list of the object or of a prototype. The
// operands are those of offset 0. No fast path takes it either.
#define IC_LISTED_SETTER -8
// Absent at a site: the receiver's kind, first descriptor and prototype,
// the first descriptor of Object.prototype and the epoch. An insertion into
// any prototype between them ends the epoch (WATCHED_PROTO).
.macro interp_absent miss
  mov T,[C]
  cmp T,[B+16]
  jne \miss
  mov T,[C+PROTO]
  cmp T,[B+24]
  jne \miss
  mov T,[S+OBJECT_PROTO]
  cmp T,[B+32]
  jne \miss
  mov T,[S+MEMBER_EPOCH]
  cmp T,[B+40]
  jne \miss
  mov R,Tag
.endm

// Operands of a named store that adds the property to a constructor's
// object: old and new shape, prototype, first descriptor of
// Object.prototype, epoch and offset. The guards are those of an absent
// property. C = tagged receiver, B = operands.
#define IC_ADD_FROM   24
#define IC_ADD_TO     32
#define IC_ADD_PROTO  40
#define IC_ADD_ROOT   48
#define IC_ADD_EPOCH  56
#define IC_ADD_OFFSET 60
.macro interp_add miss
  mov D,ObjTag
  xor C,D
  mov T,C
  sub T,S
  cmp T,SCRIPT_SIZE
  jae \miss
  mov D,[C+OBJ_KIND]
  cmp D,[B+IC_ADD_FROM]
  jne \miss
  mov D,[C+PROTO]
  cmp D,[B+IC_ADD_PROTO]
  jne \miss
  // A private record does not affect other properties.
  mov D,[C+NONEXT]
  and D,7
  or D,[C+OBJ_HEAD]
  jnz \miss
  mov D,[S+OBJECT_PROTO]
  cmp D,[B+IC_ADD_ROOT]
  jne \miss
  mov ecx,[S+MEMBER_EPOCH]
  cmp ecx,[B+IC_ADD_EPOCH]
  jne \miss
  mov D,[B+IC_ADD_TO]
  mov [C+OBJ_KIND],D
  mov eax,[B+IC_ADD_OFFSET]
  mov [C+A],R
.endm

.macro interp_receiver miss,other
  mov D,ObjTag
  xor C,D
  mov T,C
  sub T,S
  cmp T,SCRIPT_SIZE
  jae \other
  mov D,[C+8]
  cmp D,[B+8]
  jne \miss
.endm

.macro interp_chain miss
  mov H,ObjTag
  xor H,[C+PROTO]
  mov D,H
  sub D,S
  cmp D,SCRIPT_SIZE
  jae \miss
  cmp qword ptr [H],0
  jne \miss
  mov D,[B+16]
  cmp D,[H+8]
  jne \miss
  mov D,[B+24]
  cmp D,[H+PROTO]
  jne \miss
  mov T,[S+MEMBER_EPOCH]
  cmp T,[B+40]
  jne \miss
  mov D,[B+32]
.endm

.macro interp_descriptor miss
  mov D,[B+32]
  test D,D
  jz \miss
  mov T,[S+MEMBER_EPOCH]
  cmp T,[B+40]
  jne \miss
  mov H,[C]
  cmp H,[B+16]
  jne \miss
  mov H,[B+24]
  test H,H
  jz 980f
  cmp H,[C+PROTO]
  jne \miss
980:
.endm

.macro interp_inline_key miss
  mov H,[B+16]
  test H,H
  jz 987f
  cmp H,[C+A-8]
  jne \miss
987:
.endm

// A slot label takes a valid descriptor in D that holds no plain data.
.macro interp_field miss,read,other=0,own=0,slot
.if \read
  interp_receiver \miss,\other
.else
  interp_receiver \miss,\miss
.endif
  mov eax,[B+4]
  test eax,eax
.if \read && !\own
  jz 986f
  js 984f
.elseif !\read
  jz 986f
  js \miss
.else
  jle \miss
.endif
  interp_inline_key \miss
.if \read
  mov R,[C+A]
.if !\own
  jmp 989f
984:
  cmp eax,IC_ABSENT_SLOT
  je 982f
  ja 981f
  cmp qword ptr [C],0
  jne \miss
  mov H,[B+24]
  cmp H,[C+PROTO]
  jne \miss
  untag H
  mov D,[B+16]
  cmp D,[H+8]
  jne \miss
  mov D,[B+32]
  test D,D
  jz 985f
  cmp qword ptr [H],0
  jne \miss
  cmp D,[H+PROTO]
  jne \miss
  mov H,D
  untag H
  mov D,[B+40]
  cmp D,[H+8]
  jne \miss
985:
  and eax,0x7fffffff
  mov R,[H+A]
  jmp 989f
982:
  interp_absent \miss
  jmp 989f
981:
  cmp eax,IC_CHAIN_SLOT
  jne \miss
  cmp qword ptr [C],0
  jne \miss
  interp_chain \miss
  jmp 988f
986:
  interp_descriptor \miss
988:
.ifb \slot
  interp_data \miss
.else
  interp_data \slot
.endif
989:
.endif
.else
  mov [C+A],R
  jmp 989f
986:
  interp_descriptor \miss
  interp_write \miss
989:
.endif
.endm

.macro interp_other_field miss,array=0
.if !\array
  cmp dword ptr [B+4],IC_FN_SLOT
  jne 982f
  mov T,FnTag
  xor C,T
  cmp C,[B+16]
  jne \miss
  mov T,[C]
  cmp T,[B+24]
  jne \miss
  jmp 980f
982:
  cmp dword ptr [B+4],IC_VALUE_SLOT
  jne 981f
  cmp C,[B+16]
  jne \miss
  jmp 980f
981:
  cmp dword ptr [B+4],IC_STRING_SLOT
  jne 981f
  shr C,48
  cmp C,(StrTag>>48)&65535
  jne \miss
  jmp 980f
981:
.endif
  cmp dword ptr [B+4],IC_ARRAY_SLOT
  jne \miss
  mov T,ArrTag
  xor C,T
  mov T,C
  sub T,S
  cmp T,SCRIPT_SIZE
  jae \miss
  cmp qword ptr [C+24],0
  jne \miss
980:
  mov T,[S+MEMBER_EPOCH]
  cmp T,[B+40]
  jne \miss
  mov D,[B+32]
  interp_data \miss
.endm

.macro interp_element miss,store
  mov D,ArrTag
  xor B,D
  mov T,B
  sub T,S
  cmp T,SCRIPT_SIZE
  jae \miss
  movq xmm0,C
  cvttsd2si T,xmm0
  cmp T,[B]
  jae \miss
  cvtsi2sd xmm1,T
  ucomisd xmm0,xmm1
  jne \miss
.if \store
  test dword ptr [B+8],FROZEN_FLAG+INT_ELEMENTS
  jnz \miss
  mov D,Tag
  cmp R,D
  jb 986f
  and dword ptr [B+8],~DOUBLE_ELEMENTS
986:
.endif
  mov B,[B+16]
  mov D,Tag+ArrayHole
  cmp [B+T*8],D
  je \miss
.endm

// Remember a view kind in the opcode so the baseline can specialize
// the element access. The keyed handlers remain valid on a mismatch.
.macro interp_view receiver,base,offset
  mov T,ObjTag
  xor T,\receiver
  mov H,T
  sub H,S
  cmp H,SCRIPT_SIZE
  jae 987f
  cmp qword ptr [T+8],TypedMarker
  jne 987f
  mov H,[T+TYPED_KIND]
  sub H,TypedMarker
  cmp H,9
  jae 987f
.if \base == OP_SetTyped
  cmp H,2
  je 987f
  // The new form is strict only if the function is.
  cmp word ptr [J-\offset],OP_SetKeyedStrict
  jne 986f
  mov T,[K+FRAME_CONSTS]
  mov T,[T+CODE_HDR_DESC]
  test qword ptr [T+FLAGS],STRICT_FN
  je 987f
986:
.endif
  add H,\base
  mov [J-\offset],xh
987:
.endm

// Read the property that record A caches. Only the global object's own
// data properties are cached, and any dynamic binding could hide them.
.macro interp_late miss
  mov D,[A+LATE_SLOT]
  test D,D
  jz \miss
  mov T,[A+LATE_EPOCH]
  cmp T,[S+MEMBER_EPOCH]
  jne \miss
  mov T,[S+EVAL_BINDINGS]
  or T,[S+SCRIPT_BINDINGS]
  jnz \miss
  interp_data \miss
.endm
Linterp_op_LdaLate:
  interp_const A
Linterp_load_late:
  test qword ptr [A+32],~STRICT_FN
  jnz 1f
  cmp qword ptr [A],0
  jne 1f
  interp_late 2f
  jmp Linterp_dispatch
1:
  xor C,C
  call Llate_binding
  jmp Linterp_result
2:
  // Learn an own property of the global object after a normal load.
  keep(A,A)
  xor C,C
  call Llate_binding
  mov R,A
  take(A,C)
  mov G,A
  mov B,[A+16]
  untag B
  lea C,[S+GLOBAL_THIS]
  tag_object T,C
  cmp T,[S+ROOT_ENV+RECEIVER]
  jne Linterp_dispatch
  push G
  push G
  call Lscan_prototype
  pop G
  pop G
  mov [G+LATE_SLOT],D
  mov T,[S+MEMBER_EPOCH]
  mov [G+LATE_EPOCH],T
  jmp Linterp_dispatch

// interp_field takes the receiver in C and operands in B. On a miss
// Linterp_learn_field reloads the receiver from K using the signed index at J.
// A successful read leaves the value in R and advances J by IC_GET.
Linterp_op_GetNamed:
  movsx T,word ptr [J]
  mov C,[K+T*8]
  mov B,J
  interp_field Linterp_learn_field,1,Linterp_nonobject,0,Linterp_get_slot
  add J,IC_GET
  jmp Linterp_dispatch
Linterp_nonobject:
  xor C,D
  interp_other_field Linterp_learn_field
  add J,IC_GET
  jmp Linterp_dispatch
Linterp_op_SetNamed:
  movsx T,word ptr [J]
  mov C,[K+T*8]
  mov B,J
  interp_field 1f,0
  add J,IC_SET
  jmp Linterp_dispatch
1:
  movsx T,word ptr [J]
  mov C,[K+T*8]
  interp_add Linterp_learn_field
  add J,IC_SET
  jmp Linterp_dispatch

Linterp_op_GetArrayLength:
  movsx T,word ptr [J]
  mov A,[K+T*8]
  mov C,ArrTag
  xor C,A
  mov T,C
  sub T,S
  cmp T,SCRIPT_SIZE
  jae 1f
  array_length R,C,T
  to_double R
  add J,IC_GET
  jmp Linterp_dispatch
1:
  mov T,A
  shr T,48
  cmp T,(StrTag>>48)&65535
  je 2f
  mov B,A
  call Linterp_arguments_at
  jne Linterp_get_named
  mov R,[T+ARG_COUNT]
  to_double R
  add J,IC_GET
  jmp Linterp_dispatch
2:
  call Linterp_text_length
  add J,IC_GET
  jmp Linterp_result
Linterp_text_length:
  entry
  jmp Lget_length

// Kinds whose instances keep only ordinary properties in their list.
// Clobbers tmp and flags.
.macro interp_builtin_kind kind,tmp,yes
  cmp \kind,RegExpCtor
  je \yes
  cmp \kind,DateCtor
  je \yes
  cmp \kind,ViewMarker
  je \yes
  cmp \kind,BufferMarker
  je \yes
  // Reflect itself
  cmp \kind,RefApply
  je \yes
  lea \tmp,[\kind-SetCtor]
  cmp \tmp,PromiseCtor-SetCtor
  jbe \yes
.endm

// B = key of the named load at J. Clobbers A.
.macro interp_key
  movzx eax,word ptr [J+2]
  mov B,[K+FRAME_CONSTS]
  mov B,[B+A*8]
  untag_key B
.endm

// End to fill the cache at J. The next collection clears a cache with the
// properties of one object, which would keep that object alive.
// Clobbers: all but D, P, K, J, S and R
.macro cache_epoch
  mov T,[S+MEMBER_EPOCH]
  cmp T,[J+40]
  je 980f
  mov [J+40],T
  cmp qword ptr [J+16],0
  je 980f
  keep(D,D)
  mov B,J
  mov A,S
  system(js_cache_site)
  take(D,D)
980:
.endm

Linterp_learn_field:
  movsx T,word ptr [J]
  mov C,ObjTag
  xor C,[K+T*8]
  mov T,C
  sub T,S
  cmp T,SCRIPT_SIZE
  jae Linterp_learn_nonobject
  interp_key
  // A new index in slots changes neither the list nor the epoch.
  test B,B
  js 1f
  movzx eax,byte ptr [B]
  sub al,'0'
  cmp al,9
  jbe Linterp_field_slow
1:
  mov D,[C+8]
  cmp dword ptr [J+4],IC_LISTED_SETTER
  je Linterp_cached_setter
Linterp_learn_kind:
  test D,D
  jz Linterp_dictionary
  cmp dword ptr [J+4],IC_OWN_GETTER
  je Linterp_own_getter
Linterp_learn_layout:
  mov F,D
  shr F,48
  fold_attributes F
  cmp F,SHAPE_KIND
  jne 1f
  call Lshape_find
  test D,D
  jnz 3f
  mov D,[C+OBJ_KIND]
  if_attributes D,F,Linterp_learn_attribute
31:
  cmp word ptr [J-2],OP_GetNamed
  je Linterp_prototype
  call Linterp_chain_setter
  jnz Linterp_learn_setter
  // Only shapes in this area have room for another field.
  mov D,[C+OBJ_KIND]
  untag D
  sub D,[S+SHAPE_BASE]
  cmp D,0x1000000
  jb Linterp_add_field
  jmp Linterp_field_slow
// The object has an ordinary field with the name, or its layout has data with
// the same meaning for this instruction.
3:
  mov A,[C+8]
  untag A
  cmp word ptr [J-2],OP_GetNamed
  je 4f
  // A frozen field cannot change and a sealed one is not configurable.
  test byte ptr [C+NONEXT],1
  jz 4f
  cmp dword ptr [J+IC_SET-8],FIELD_STORE
  je Linterp_field_slow
  fixed_level F,A
  cmp F,FIXED_FREEZE
  je Linterp_field_slow
  jmp 4f
Linterp_learn_attribute:
  call Lattr_find
  test D,D
  jz 31b
  mov F,[D]
  mov F,[F+ATTR_FLAGS]
  test F,ACCESSOR
  jnz 32f
  cmp word ptr [J-2],OP_GetNamed
  je 3b
  // A definition changes the attributes.
  cmp dword ptr [J+IC_SET-8],FIELD_STORE
  je Linterp_field_slow
  test F,WRITABLE
  jnz 3b
  jmp Linterp_field_slow
32:
  cmp word ptr [J-2],OP_GetNamed
  je 34f
  cmp dword ptr [J+IC_SET-8],FIELD_STORE
  je Linterp_field_slow
  add D,8
34:
  mov B,[C+OBJ_KIND]
  mov A,B
  untag A
  sub D,A
  add D,OBJ_HEADER-8
  mov dword ptr [J+4],IC_OWN_GETTER
  mov [J+8],B
  mov [J+16],D
  mov qword ptr [J+24],0
  mov T,[S+MEMBER_EPOCH]
  mov [J+40],T
33:
  mov A,[C+D]
  mov [J+32],A
  cmp word ptr [J-2],OP_GetNamed
  je Linterp_get_function
// Call a setter. The value of the assignment stays in R.
// In: A = setter or undefined, J = operands of the store
Linterp_call_setter:
  mov T,Tag
  cmp A,T
  je Linterp_field_slow
  interp_reg C
  sub J,2
  keep(A,C)
  keep(R,R)
  mov eax,1
  mov B,SP
  call Ldispatch
  add SP,32
  add J,IC_SET
  jmp Linterp_dispatch
// In: C = raw object, D = its kind, J = operands of a load or store
Linterp_own_getter:
  cmp D,[J+8]
  jne Linterp_learn_layout
  // A collection clears the offset if the site had a descriptor before.
  cmp qword ptr [J+16],0
  je Linterp_learn_layout
  mov D,[J+16]
  mov T,[S+MEMBER_EPOCH]
  mov [J+40],T
  jmp 33b
// The same for a store that has cached the property with a setter.
Linterp_cached_setter:
  cmp D,[J+8]
  jne 5f
  mov B,J
  interp_descriptor 5f
  test byte ptr [D+PROP_FLAGS],ACCESSOR
  mov A,[D+PROP_SETTER]
  jnz Linterp_call_setter
5:
  interp_key
  mov D,[C+OBJ_KIND]
  jmp Linterp_learn_kind
// Cache the setter that an object inherits.
// In: C = raw object, D = property of a watched prototype
Linterp_learn_setter:
  mov T,[C+PROTO]
// The same with T = the prototype, or zero for an own property
Linterp_learn_listed:
  mov dword ptr [J+4],IC_LISTED_SETTER
  mov A,[C+OBJ_KIND]
  mov [J+8],A
  mov A,[C+OBJ_HEAD]
  mov [J+16],A
  mov [J+24],T
  mov [J+32],D
  cache_epoch
  mov A,[D+PROP_SETTER]
  jmp Linterp_call_setter
4:
  sub D,A
  add D,24
  xor B,B
  jmp 2f
1:
  cmp F,SHAPE_KIND+1
  jne 1f
  cmp word ptr [J-2],OP_GetNamed
  je Linterp_prototype
  call Linterp_chain_setter
  jnz Linterp_learn_setter
  jmp Linterp_add_field
1:
  // Instances of a class name their constructor and keep a list.
  cmp F,0xffff
  je Linterp_dictionary
  // So do a built-in object and the instances of a built-in class.
  cmp F,0xfff9
  je Linterp_dictionary
  interp_builtin_kind D,F,Linterp_dictionary
  cmp D,TypedMarker
  je Linterp_learn_typed
  sub D,INLINE_BASE
  cmp D,INLINE_BYTES
  ja Linterp_field_slow
  call Linline_find
  cmp D,E
  je Linterp_prototype
  cmp [D],B
  jne Linterp_field_slow
  sub D,C
  add D,8
2:
  mov A,[C+8]
  mov [J+4],ecx
  mov [J+8],A
  mov [J+16],B
  cmp word ptr [J-2],OP_GetNamed
  jne 3f
  mov R,[C+D]
  add J,IC_GET
  jmp Linterp_dispatch
3:
  mov [C+D],R
  add J,IC_SET
  jmp Linterp_dispatch

// A name that can be a number never reaches the prototype of a typed array.
Linterp_learn_typed:
  cmp word ptr [J-2],OP_GetNamed
  jne Linterp_field_slow
  test B,B
  js Linterp_field_slow
  movzx eax,byte ptr [B]
  cmp al,'-'
  je Linterp_field_slow
  cmp al,'I'
  je Linterp_field_slow
  cmp al,'N'
  je Linterp_field_slow
  sub al,'0'
  cmp al,9
  jbe Linterp_field_slow
  jmp Linterp_dictionary

// A store learns only an own property. The first write is generic. A field
// definition also sets the attributes, so it stays generic.
Linterp_own_descriptor:
  cmp dword ptr [J+IC_SET-8],FIELD_STORE
  je Linterp_set_named
  call Lscan_prototype
  test D,D
  jz Linterp_set_named
  xor T,T
  test byte ptr [D+PROP_FLAGS],ACCESSOR
  jnz Linterp_learn_listed
  mov dword ptr [J+4],0
  mov qword ptr [J+8],0
  mov H,[C]
  mov [J+16],H
  mov qword ptr [J+24],0
  mov [J+32],D
  cache_epoch
  jmp Linterp_set_named
Linterp_dictionary:
  cmp word ptr [J-2],OP_GetNamed
  jne Linterp_own_descriptor
  call Lscan_prototype
  test D,D
  jz Linterp_inherited
  xor T,T
  jmp Linterp_cache_data
Linterp_learn_nonobject:
  cmp word ptr [J-2],OP_GetNamed
  jne Linterp_set_named
  // Function descriptors live on the closure. The identity and head
  // guards let the site reuse the slot through ordinary value writes.
  mov T,FnTag^ObjTag
  xor C,T
  mov D,C
  sub D,S
  cmp D,SCRIPT_SIZE
  jae 1f
  lea T,[rip+Lproxy_marker]
  cmp T,[C+8]
  je Linterp_get_named
  interp_key
  // A scan would not see the length, name and prototype of a new closure.
  call Lclosure_expand
  call Lscan_prototype
  test D,D
  jnz 2f
  // Its first property also tells that it still inherits this one.
  push C
  mov A,[C+PROTO]
  lea C,[S+FUNCTION_PROTO]
  tag_object T,C
  cmp A,T
  jne 5f
  call Lscan_prototype
5:
  pop C
  test D,D
  jz Linterp_get_named
2:
  mov dword ptr [J+4],IC_FN_SLOT
  mov [J+16],C
  mov T,[C]
  mov [J+24],T
  jmp 3f
1:
  mov T,ArrTag^FnTag
  xor C,T
  sub C,S
  cmp C,SCRIPT_SIZE
  jae Linterp_learn_primitive
  mov D,[S+C+ARR_BACKING]
  movzx eax,word ptr [J+2]
  mov B,[K+FRAME_CONSTS]
  mov B,[B+A*8]
  mov A,B
  // A symbol has no text to compare.
  bt B,49
  jnc Linterp_get_named
  untag B
  cmp dword ptr [B],0x676e656c
  jne 2f
  cmp word ptr [B+4],0x6874
  jne 2f
  cmp byte ptr [B+6],0
  jne 2f
  mov word ptr [J-2],OP_GetArrayLength
  jmp Linterp_op_GetArrayLength
2:
  test D,D
  jnz Linterp_get_named
  // Learn from this lookup. Alternating names can overwrite the
  // shared read cache between visits to the same bytecode.
  interp_reg B
  mov C,At
  call Lbinary
  mov R,A
  sub J,2
  movzx eax,word ptr [J+2]
  mov B,[K+FRAME_CONSTS]
  mov B,[B+A*8]
  untag_key B
  lea C,[S+ARRAY_PROTO]
  mov D,ObjTag
  or D,C
  call Lchain_place
  jne 4f
  test cl,PLACE_PROPERTY
  jz 4f
  test cl,PLACE_ACCESSOR
  jnz 4f
  and D,-8
  sub D,PROP_VALUE
  mov dword ptr [J+4],IC_ARRAY_SLOT
3:
  mov qword ptr [J+8],-1
  mov [J+32],D
  mov T,[S+MEMBER_EPOCH]
  mov [J+40],T
  cmp dword ptr [J+4],IC_FN_SLOT
  je Linterp_data
4:
  add J,IC_GET
  jmp Linterp_dispatch
// A string or a native function.
Linterp_learn_primitive:
  movsx T,word ptr [J]
  mov A,[K+T*8]
  mov T,A
  shr T,48
  cmp T,(StrTag>>48)&65535
  je 2f
  cmp T,(Tag>>48)&65535
  jne Linterp_get_named
  mov C,[S+NATIVE_CACHE]
1:
  test C,C
  jz Linterp_get_named
  cmp A,[C+OBJ_KIND]
  je 1f
  mov C,[C+32]
  jmp 1b
1:
  interp_key
  call Lscan_prototype
  test D,D
  jz Linterp_get_named
  // Until here the slot can hold the property of another function.
  movsx T,word ptr [J]
  mov A,[K+T*8]
  mov [J+16],A
  mov dword ptr [J+4],IC_VALUE_SLOT
  jmp Linterp_cache_slot
2:
  interp_key
  mov eax,[B]
  cmp al,'0'
  jb 1f
  cmp al,'9'
  jbe Linterp_get_named
1:
  cmp eax,0x676e656c
  jne 3f
  mov eax,[B+3]
  cmp eax,0x687467
  jne 3f
  mov word ptr [J-2],OP_GetArrayLength
  jmp Linterp_op_GetArrayLength
3:
  lea C,[S+STRING_PROTO]
  call Lscan_prototype
  test D,D
  jz Linterp_get_named
  mov dword ptr [J+4],IC_STRING_SLOT
Linterp_cache_slot:
  mov qword ptr [J+8],-1
  mov [J+32],D
  mov T,[S+MEMBER_EPOCH]
  mov [J+40],T
  jmp Linterp_data
// Give the raw object in reg descriptors if it has a layout. Only those can
// be watched and cached for all objects that inherit from it.
// Out: ZF = 1 if it had a layout. Clobbers: E, F, G, H, T
.macro dictionary_proto reg
  mov T,[\reg+OBJ_KIND]
  shr T,48
  sub T,SHAPE_KIND
  cmp T,1
  ja 971f
  keep(A,B)
  keep(C,D)
  mov C,\reg
  call Linterp_expand
  take(C,D)
  take(A,B)
  cmp A,A
971:
.endm
Linterp_expand:
  mov D,[C+OBJ_KIND]
  mov T,EMPTY_KIND
  cmp D,T
  jne Lshape_expand
  mov qword ptr [C+OBJ_KIND],0
  ret
Linterp_prototype:
  cmp qword ptr [C],0
  jne Linterp_field_slow
  cmp word ptr [J-2],OP_GetNamed
  jne Linterp_field_slow
Linterp_inherited:
  mov D,ObjTag
  xor D,[C+PROTO]
  mov T,D
  sub T,S
  cmp T,SCRIPT_SIZE
  jae Linterp_learn_absent
  cmp qword ptr [D+8],0
  je 1f
  dictionary_proto D
  je 1f
  lea T,[S+REGEXP_PROTO]
  cmp D,T
  jne Linterp_proto_shape
1:
  mov C,D
  call Lscan_prototype
  test D,D
  jz Linterp_grandparent
  mov T,ObjTag
  xor T,C
  movsx F,word ptr [J]
  mov C,ObjTag
  xor C,[K+F*8]
Linterp_cache_data:
  // The descriptor head and shape establish absence on the receiver.
  // Deletion and collection invalidate descriptor addresses by epoch.
  mov A,[C+8]
  test A,A
  jz 1f
  cmp A,RegExpCtor
  je 1f
  mov H,A
  shr H,48
  cmp H,0xffff
  je 1f
  cmp H,0xfff9
  je 1f
  fold_attributes H
  sub H,SHAPE_KIND
  cmp H,1
  jbe 1f
  interp_builtin_kind A,H,1f
  cmp A,TypedMarker
  je 1f
  jmp Linterp_data
1:
  mov dword ptr [J+4],0
  mov [J+8],A
  mov H,[C]
  mov [J+16],H
  mov [J+24],T
  mov [J+32],D
  cache_epoch
Linterp_data:
  interp_data Linterp_get_slot
  add J,IC_GET
  jmp Linterp_dispatch
// Test if a GetNamed reads a property of super, whose getter gets this of the
// frame.
// In: J = operands of the load
// Out: ZF = 1 for super
// Clobbers: H, T
Linterp_super_site:
  mov H,[K+FRAME_CONSTS]
  movsx T,word ptr [J]
  cmp T,[H+CODE_HDR_HOME]
  ret
Linterp_super_value:
  interp_reg C
  interp_const B
  add J,IC_GET-4
  tagged T,1
  cmp C,T
  je Lthrow_super_value
  mov A,[K+FRAME_THIS]
  call Llookup_receiver
  jmp Linterp_result
// Call the getter of descriptor D. J = the operands of the load.
Linterp_get_slot:
  test byte ptr [D+PROP_FLAGS],ACCESSOR
  jz Linterp_field_slow
  mov A,[D+PROP_VALUE]
// The same for the getter A.
Linterp_get_function:
  mov T,Tag
  cmp A,T
  je Linterp_field_slow
  add T,NativeTypeThrow
  cmp A,T
  je Linterp_field_slow
  mov B,[K+FRAME_THIS]
  call Linterp_super_site
  je 1f
  movsx T,word ptr [J]
  mov B,[K+T*8]
1:
  mov C,A
  mov T,Tag+NativeRef
  sub C,T
  lea D,[C-RegExpSource]
  cmp D,RegExpMatch-RegExpSource
  jb 2f
1:
  keep(A,B)
  xor eax,eax
  mov B,SP
  call Ldispatch
  add SP,16
  add J,IC_GET
  jmp Linterp_result
2:
  // Read the pattern without a native frame.
  mov D,ObjTag
  xor D,B
  mov T,D
  sub T,S
  cmp T,SCRIPT_SIZE
  jae 1b
  cmp qword ptr [D+OBJ_KIND],RegExpCtor
  jne 1b
  mov A,B
  call Lregexp_method
  add J,IC_GET
  jmp Linterp_result

// Watch the prototypes below the owner. The site then only depends on the
// receiver and MEMBER_EPOCH. Without that, look the key up each time.
Linterp_grandparent:
  push C
  movsx T,word ptr [J]
  mov C,ObjTag
  xor C,[K+T*8]
  push C
  call Linterp_watch_absent
  pop C
  pop E
  test D,D
  mov T,[C+PROTO]
  jnz Linterp_cache_data
  mov C,E
Linterp_ancestor:
  mov D,ObjTag
  xor D,[C+PROTO]
  mov T,D
  sub T,S
  cmp T,SCRIPT_SIZE
  jae Linterp_learn_absent
  dictionary_proto D
  cmp qword ptr [D+OBJ_KIND],0
  jne Linterp_field_slow
  mov C,D
  call Lscan_prototype
  test D,D
  jz Linterp_ancestor
  jmp Linterp_data

// The lookups reached the end of the chain without a match. Cache that
// if the objects between the receiver and Object.prototype can be watched.
Linterp_learn_absent:
  interp_key
  movsx T,word ptr [J]
  mov C,ObjTag
  xor C,[K+T*8]
  push C
  push C
  call Linterp_watch_absent
  pop C
  pop C
  jne Linterp_field_slow
  // The kind of an inline object gives its size, not its keys.
  mov A,[C+OBJ_KIND]
  sub A,INLINE_BASE
  cmp A,INLINE_BYTES
  jbe Linterp_field_slow
  mov dword ptr [J+4],IC_ABSENT_SLOT
  mov A,[C+OBJ_KIND]
  mov [J+8],A
  mov A,[C+OBJ_HEAD]
  mov [J+16],A
  mov A,[C+PROTO]
  mov [J+24],A
  mov A,[S+OBJECT_PROTO]
  mov [J+32],A
  mov A,[S+MEMBER_EPOCH]
  mov [J+40],A
  mov R,Tag
  add J,IC_GET
  jmp Linterp_dispatch

// Find an accessor that a store of a property to an object calls.
// In: B = raw key, C = raw object without the property, J = operands of the store
// Out: ZF = 0 and D = property of a watched prototype, or ZF = 1
// Clobbers: A, D, E, F, G, H, T
// Preserves: B, C, P, K, J, S, R
Linterp_chain_setter:
  cmp dword ptr [J+IC_SET-8],FIELD_STORE
  je 1f
  push C
  call Linterp_watch_absent
  pop C
  test D,D
  jz 1f
  test byte ptr [D+PROP_FLAGS],ACCESSOR
1:
  ret

// Watch the prototypes of an object without key B. EQ means that no object
// above it has the key, and that a later insertion changes MEMBER_EPOCH or
// the first descriptor of Object.prototype.
// In: C = raw object, B = raw key
// Out: flags, D = the first property with the key if all objects below it
//      are watched, or zero
// Clobbers: A, C, E, F, G, H, T
// Preserves: B, P, K, J, S, R
Linterp_watch_absent:
  push C
1:
  // Another kind of prototype, such as an array, ends the walk.
  mov T,ObjTag
  xor T,[C+PROTO]
  mov C,T
  sub T,S
  cmp T,SCRIPT_SIZE
  jae 1f
  dictionary_proto C
  jmp 1b
1:
  pop C
// The same if no prototype has a layout.
Linterp_watch_plain:
  mov A,[C+PROTO]
1:
  mov T,Tag+1
  cmp A,T
  je 4f
  mov C,ObjTag
  xor C,A
  mov D,C
  sub D,S
  cmp D,SCRIPT_SIZE
  jae 5f
  cmp qword ptr [C+OBJ_KIND],0
  jne 5f
  cmp D,OBJECT_PROTO
  je 2f
  cmp D,COMPACT_SIZE
  jb 5f
  or qword ptr [C+NONEXT],WATCHED_PROTO
2:
  push C
  push C
  call Lscan_prototype
  pop C
  pop C
  test D,D
  jnz 3f
  mov A,[C+PROTO]
  jmp 1b
4:
  xor D,D
3:
  ret
5:
  xor D,D
  test SP,SP
  ret

// Shapes identify immutable keys. Check the prototype links and each
// shape at use time, then reload the current value from its owner.
Linterp_proto_shape:
  cmp qword ptr [C],0
  jne Linterp_field_slow
  mov A,[C+8]
  shr A,48
  cmp A,SHAPE_KIND
  jne Linterp_field_slow
  mov A,2
1:
  mov C,D
  mov D,[C+8]
  test D,D
  jz Linterp_shape_dictionary
  mov T,D
  shr T,48
  cmp T,SHAPE_KIND
  jne Linterp_field_slow
  call Lshape_find
  test D,D
  jnz 2f
  dec A
  jz Linterp_field_slow
  cmp qword ptr [C],0
  jne Linterp_field_slow
  mov D,ObjTag
  xor D,[C+PROTO]
  mov T,D
  sub T,S
  cmp T,SCRIPT_SIZE
  jb 1b
  jmp Linterp_field_slow
2:
  mov A,[C+8]
  untag A
  sub D,A
  add D,24
  mov R,[C+D]
  or ecx,0x80000000
  mov [J+4],ecx
  movsx A,word ptr [J]
  mov T,ObjTag
  xor T,[K+A*8]
  mov A,[T+8]
  mov [J+8],A
  mov A,[T+PROTO]
  mov [J+24],A
  untag A
  mov D,[A+8]
  mov [J+16],D
  mov qword ptr [J+32],0
  cmp A,C
  je 3f
  mov A,[A+PROTO]
  mov [J+32],A
  mov D,[C+8]
  mov [J+40],D
3:
  add J,IC_GET
  jmp Linterp_dispatch

// A dictionary after one intermediate shaped object. The shape and
// an empty descriptor list rule out shadowing on the intermediate.
Linterp_shape_dictionary:
  call Lscan_prototype
  test D,D
  jz Linterp_field_slow
  movsx A,word ptr [J]
  mov T,ObjTag
  xor T,[K+A*8]
  mov dword ptr [J+4],IC_CHAIN_SLOT
  mov A,[T+8]
  mov [J+8],A
  mov A,[T+PROTO]
  untag A
  mov A,[A+8]
  mov [J+16],A
  mov T,ObjTag
  xor T,C
  mov [J+24],T
  mov [J+32],D
  mov T,[S+MEMBER_EPOCH]
  mov [J+40],T
  jmp Linterp_data

Linterp_field_slow:
  cmp word ptr [J-2],OP_GetNamed
  jne Linterp_set_named
  movsx T,word ptr [J]
  mov B,[K+T*8]
  call Linterp_arguments_at
  jne Linterp_get_named
  interp_key
  test B,B
  js Linterp_get_named
  cmp dword ptr [B],0x676e656c
  jne Linterp_get_named
  mov eax,[B+3]
  cmp eax,0x687467
  jne Linterp_get_named
  mov word ptr [J-2],OP_GetArrayLength
  jmp Linterp_op_GetArrayLength
Linterp_get_named:
  call Linterp_super_site
  je Linterp_super_value
  interp_reg B
  interp_const A
  add J,IC_GET-4
  jmp Linterp_get
Linterp_op_GetKeyed:
  movsx T,word ptr [J]
  mov B,[K+T*8]
  mov C,R
  interp_element 1f,0
  mov R,[B+T*8]
  array_value R
  add J,2
  jmp Linterp_dispatch
1:
  interp_reg B
  mov C,B
  mov D,R
  call Ltext_char
  jc Linterp_result
  call Linterp_argument_value
  je Linterp_dispatch
  interp_view B,OP_GetTyped,4
  mov A,R
Linterp_get:
  call Lkeyed_get
  jmp Linterp_result

// Read a keyed property. An own field that a site has seen needs no frame.
// In: A = key, B = receiver
// Out: A = value
// Clobbers: B-H, T, the XMM registers. Preserves: P, K, J, S, R
Lkeyed_get:
  mov C,At
  mov D,StrTag
  xor D,A
  mov E,D
  shr E,47
  jnz Lbinary
  mov E,ObjTag
  xor E,B
  mov F,E
  sub F,S
  cmp F,SCRIPT_SIZE
  jae Lbinary
  cmp qword ptr [S+MEMBER_TABLE],0
  je Lbinary
  mov G,[E+OBJ_KIND]
  field_row F,D,G,T
  cmp [F+FIELD_KEY],D
  jne Lbinary
  cmp [F+FIELD_LAYOUT],G
  jne Lbinary
  mov F,[F+FIELD_AT]
  test F,F
  jz Lbinary
  and F,-8
  mov A,[E+F]
  ret
// Find an arguments object that has no descriptors yet.
// In: B = value
// Out: ZF set and T = its address, or ZF clear
// Clobbers: H
Linterp_arguments_at:
  mov T,ObjTag
  xor T,B
  mov H,T
  sub H,S
  cmp H,SCRIPT_SIZE
  jae 1f
  cmp qword ptr [T+OBJ_KIND],Arguments
  jne 2f
  cmp qword ptr [T+ARG_FRAME],0
  je 1f
  cmp T,T
2:
  ret
1:
  or T,1
  ret
// Test that an object inherits only from Object.prototype, or from nothing, and
// that no prototype has an index. In: receiver = tagged object. Out: T = raw object. Clobbers: H, flags
.macro plain_chain receiver,miss
  cmp qword ptr [S+INDEXED_PROTO],0
  jne \miss
  mov H,ObjTag
  mov T,H
  xor T,\receiver
  xor H,[T+PROTO]
  sub H,S
  cmp H,OBJECT_PROTO
  je 988f
  mov H,Tag+1
  cmp H,[T+PROTO]
  jne \miss
988:
.endm

// Find an index that an object has in its slots.
// In: receiver, key = tagged values
// Out: A = address of the slot. Branch to \outside if the index is not between
//      the slots, with A = slots and T = its distance from the first one. The
//      key can be a value other than a number then, with a huge distance.
// Clobbers: H, T, xmm0, xmm1
.macro indexed_slot receiver,key,miss,outside,hole
  mov T,ObjTag
  xor T,\receiver
  mov H,T
  sub H,S
  cmp H,SCRIPT_SIZE
  jae \miss
  object_slots A,T,\miss
  movq xmm0,\key
  cvttsd2si T,xmm0
  cvtsi2sd xmm1,T
  ucomisd xmm1,xmm0
  jne \miss
  sub T,[A+SLOTS_BASE]
  cmp T,[A+ARR_LENGTH]
  jae \outside
  mov A,[A+ARR_ELEMENTS]
  lea A,[A+T*8]
  mov T,Tag+ArrayHole
  cmp [A],T
  je \hole
.endm
// Read one element of such an object, or an index in the slots of an object.
// In: B = receiver, R = key
// Out: ZF set and R = value, or ZF clear
// Clobbers: A, H, T, xmm0, xmm1
Linterp_argument_value:
  call Linterp_arguments_at
  jne 4f
  movq xmm0,R
  cvttsd2si A,xmm0
  cmp A,[T+ARG_COUNT]
  jae 2f
  cvtsi2sd xmm1,A
  ucomisd xmm1,xmm0
  jne 1f
  cmp A,[T+ARG_MAPPED]
  jae 3f
  // A mapped parameter lives in its context slot.
  mov T,[T+ARG_FRAME]
  mov R,[T+A*8+FIRST_SLOT]
  cmp A,A
1:
  ret
3:
  mov R,[T+A*8+ARG_VALUES]
  cmp A,A
  ret
2:
  or T,1
  ret
4:
  test T,1
  jnz 1b
  indexed_slot B,R,2b,5f,6f
  mov R,[A]
  cmp A,A
  ret
5:
  // Other values and numbers name properties outside of the slots.
  add T,[A+SLOTS_BASE]
  mov H,0xffffffff
  cmp T,H
  jae 2b
6:
  // The slots have all indexes of the object. Few prototypes have any.
  plain_chain B,2b
  mov R,Tag
  cmp A,A
  ret
// Write an index that an object has in its slots, or the one behind the last if
// there is room. All of them are writable.
// In: C = receiver, B = key, R = value
// Out: ZF set if the value is written
// Clobbers: A, H, T, xmm0, xmm1
Lindexed_store:
  indexed_slot C,B,1f,Lindexed_append,1f
  mov [A],R
  cmp A,A
  ret
1:
  or T,1
  ret
// The same for an index outside of the slots, with A, T and the flags of
// indexed_slot.
Lindexed_append:
  jne 1b
  // The slots are full, or the first index selects the base.
  cmp T,[A+ARR_CAPACITY]
  jae 1b
  cmp qword ptr [A+SLOTS_USED],0
  je 1b
  add T,[A+SLOTS_BASE]
  mov H,0xffffffff
  cmp T,H
  jae 1b
  plain_chain C,1b
  // plain_chain leaves the raw object in T.
  test byte ptr [T+NONEXT],1
  jnz 1b
  mov T,[A+ARR_LENGTH]
  mov H,[A+ARR_ELEMENTS]
  mov [H+T*8],R
  inc qword ptr [A+ARR_LENGTH]
  inc qword ptr [A+SLOTS_USED]
  cmp A,A
  ret
// A constructor's object gets its fields one by one. Remember the change
// of shape if the store added a field.
Linterp_add_field:
  push qword ptr [C+OBJ_KIND]
  push C
  interp_reg C
  interp_const B
  mov T,B
  untag T
  mov [S+NAMED_STORE],T
  mov A,R
  add J,IC_SET-4
  cmp dword ptr [J-8],FIELD_STORE
  jne 1f
  call Ldefine_field
  xor D,D
  jmp 2f
1:
  call Lset_index_value
2:
  mov qword ptr [S+NAMED_STORE],0
  pop C
  pop F
  cmp D,-1
  je Linterp_set_denied
  mov G,[C+OBJ_KIND]
  mov A,G
  shr A,48
  fold_attributes A
  cmp A,SHAPE_KIND
  jne Linterp_dispatch
  cmp F,G
  je Linterp_dispatch
  // A setter can have added the field and frozen the object.
  test byte ptr [C+NONEXT],1
  jnz Linterp_dispatch
  sub J,IC_SET
  keep(C,F)
  keep(G,G)
  interp_key
  call Linterp_watch_absent
  lea J,[J+IC_SET]
  take(G,T)
  take(C,F)
  je 1f
  // An inherited writable value does not stop the store. A change of its
  // attributes ends the epoch.
  test D,D
  jz Linterp_dispatch
  mov A,[D+PROP_FLAGS]
  and A,ACCESSOR+WRITABLE
  cmp A,WRITABLE
  jne Linterp_dispatch
1:
  // The site no longer calls a setter.
  cmp dword ptr [J-IC_SET+4],0
  jns 1f
  mov dword ptr [J-IC_SET+4],0
1:
  mov [J-IC_SET+IC_ADD_FROM],F
  mov [J-IC_SET+IC_ADD_TO],G
  untag G
  mov eax,[G]
  add eax,OBJ_HEADER-8
  mov [J-IC_SET+IC_ADD_OFFSET],eax
  mov A,[C+PROTO]
  mov [J-IC_SET+IC_ADD_PROTO],A
  mov A,[S+OBJECT_PROTO]
  mov [J-IC_SET+IC_ADD_ROOT],A
  mov A,[S+MEMBER_EPOCH]
  mov [J-IC_SET+IC_ADD_EPOCH],eax
  // Let other sites use it too, see Ladd_other.
  cmp qword ptr [S+MEMBER_TABLE],0
  je Linterp_dispatch
  mov G,F
  movzx eax,word ptr [J-IC_SET+2]
  mov F,[K+FRAME_CONSTS]
  mov F,[F+A*8]
  untag F
  cmp F,[S+HEAP_START]
  jae Linterp_dispatch
  mov B,[C+PROTO]
  add_row E,G,B
  mov A,[E+ADD_KEY]
  test A,A
  jz 1f
  cache_replace A,D
1:
  mov [E+ADD_KEY],F
  mov [E+ADD_FROM],G
  mov [E+ADD_PROTO],B
  mov A,[J-IC_SET+IC_ADD_TO]
  mov [E+ADD_TO],A
  jmp Linterp_dispatch

Linterp_set_named:
  interp_reg C
  interp_const B
  add J,IC_SET-4
  mov A,R
  cmp dword ptr [J-8],FIELD_STORE
  jne 1f
  call Ldefine_field
  jmp Linterp_dispatch
1:
  call Lset_index_value
Linterp_set_denied:
  cmp D,-1
  jne Linterp_dispatch
  cmp dword ptr [J-8],0
  je Linterp_dispatch
  sub J,IC_SET
  interp_reg C
  interp_const B
  add J,IC_SET-4
  jmp Lthrow_denied
Linterp_op_SetKeyedStrict:
Linterp_op_SetKeyed:
  movsx T,word ptr [J]
  mov B,[K+T*8]
  movsx T,word ptr [J+2]
  mov C,[K+T*8]
  interp_element 1f,1
  mov [B+T*8],R
  add J,4
  jmp Linterp_dispatch
1:
  interp_reg C
  interp_reg B
  interp_view C,OP_SetTyped,6
  call Lindexed_store
  je Linterp_dispatch
  mov A,R
  call Lset_index_value
  cmp D,-1
  jne Linterp_dispatch
  cmp word ptr [J-6],OP_SetKeyedStrict
  je 1f
  mov B,[K+FRAME_CONSTS]
  mov B,[B+CODE_HDR_DESC]
  test qword ptr [B+FLAGS],STRICT_FN
  je Linterp_dispatch
1:
  sub J,4
  interp_reg C
  interp_reg B
  jmp Lthrow_denied
