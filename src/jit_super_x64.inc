// Constructors of derived classes. They run in direct frames like others, but
// new.target must reach the constructor that makes the object. Until super()
// returns, this is new.target without its tag. In a frame of Ldispatch it is
// undefined, and new.target is next to the arguments.

// Keep the code of constructor E at an OP_New, OP_SuperNew or OP_SuperForward.
// In: J = operands. Clobbers: T, flags
.macro learn_constructor
  cmp E,[S+HEAP_START]
  jae 981f
  mov T,E
  sub T,S
  mov [J+4],edi
981:
.endm

// Branch if constructor E cannot take its A arguments in a direct frame.
// Clobbers: T, flags
.macro direct_constructor other
  test byte ptr [E+FNDESC_DIRECT],1
  jz \other
  test qword ptr [E+FLAGS],METHOD+LEXICAL+GENERATOR+RETURNS_CALL
  jnz \other
  cmp A,[E+FNDESC_NPARAMS]
  je 981f
  // A default constructor passes all of them on.
  test qword ptr [E+FLAGS],DEFAULT_CTOR
  jz \other
981:
  lea T,[A*8]
  cmp [E+FNDESC_FRAME],T
  jb \other
.endm

#ifndef LJS_VM_NOOPT
// new C() for a derived class.
// In: A = argument count, B = raw closure, E = descriptor, G = frame at the
//     site, J = operands, after an entry
// Out: A = object
Ljit_new_derived:
  learn_constructor
  direct_constructor Ljit_stage
  // Its frame can only name a finished class.
  mov C,ObjTag
  xor C,[B+CLASS_HOME]
  sub C,S
  cmp C,SCRIPT_SIZE
  jae Ljit_stage
  mov F,B
  call Ljit_enter_constructor
  leave
#endif

// Run a constructor that can return anything.
// In: F = raw new.target, the rest as above
// Out: A = object; throws like OP_NewResult
Ljit_enter_constructor:
  entry
  keep(F,F)
  call 1f
  take(F,F)
  mov T,ArrTag
  cmp A,T
  jae 2f
  call Lcallable
  je 2f
  cmp A,F
  je Lthrow_this_missing
  jmp Lthrow_derived_result
2:
  leave
1:
  entry
  mov H,[E+FNDESC_FRAME]
  jmp Ljit_local_frame

// super(...) of a constructor whose this no other function shares.
// In: J = OP_SuperNew, OP_SuperSpread or OP_SuperForward, R = argument array
//     or parent class for the last two
// Out: A = result of the parent class
Ljit_super:
  entry
  add J,2
  mov [S+INTERP_PC],J
  movsx T,word ptr [J]
  lea G,[K+T*8]
  mov C,[G+FRAME_CALLEE]
  movzx eax,word ptr [J+2]
  cmp word ptr [J-2],OP_SuperSpread
  je 7f
  cmp word ptr [J-2],OP_SuperForward
  jne 1f
  // The incoming arguments are where a site at K has them.
  mov C,R
  mov G,K
  mov A,[K+FRAME_ARGC]
1:
#ifndef LJS_VM_NOOPT
  jit_callee C,8f,,2f
  jmp 3f
2:
  lea T,[rip+Linterp_class_enter]
  cmp [E+ENTRY_PC],T
  jne 8f
3:
  learn_constructor
  direct_constructor 8f
  mov F,[K+FRAME_THIS]
  mov T,F
  shr T,48
  jnz 4f
  mov H,[F+CLASS_HOME]
  test qword ptr [E+FLAGS],DERIVED
  jz 5f
  call Ljit_enter_constructor
  leave
4:
  // Lsuper_construct finds the prototype in the same place.
  test qword ptr [E+FLAGS],DERIVED
  jnz 8f
  mov T,Tag
  cmp F,T
  jne 8f
  mov H,[K+FRAME_CALLER]
  mov T,[H+SELF]
  untag T
  mov T,[T+8]
  add H,[T+FRAME_SIZE]
  mov H,[H-8]
  untag H
  mov H,[H+PROTO]
  mov T,ObjTag
  xor T,H
  sub T,S
  cmp T,SCRIPT_SIZE
  jae 8f
5:
  // Allocate for the prototype of new.target.
  keep(B,C)
  fresh_layout H
  mov F,D
  reserve_cell 6f,KIND_OBJECT
  mov qword ptr [C],0
  mov [C+OBJ_KIND],F
  mov [C+PROTO],H
  mov qword ptr [C+NONEXT],0
  tag_object F,C
  take(B,C)
  call Ljit_enter_base
  leave
6:
  take(B,C)
8:
#endif
  mov B,C
  mov H,Tag
  sub G,8
  mov F,-8
  jmp Ljit_stage_pair
7:
  mov B,C
  mov H,Tag
  mov G,R
  untag G
  mov A,[G]
  mov G,[G+16]
  mov F,8
  jmp Ljit_stage_pair

#ifndef LJS_VM_NOOPT
// Run a constructor for the new object F.
// Out: A = its result if that is an object, or F
Ljit_enter_base:
  entry
  keep(F,F)
  call 1f
  take(F,F)
  mov T,ArrTag
  cmp A,T
  jae 2f
  call Lcallable
  cmovne A,F
2:
  leave
1:
  entry
  mov H,[E+FNDESC_FRAME]
  jmp Ljit_local_frame
#endif

// Steps with a short path. In: J = instruction, R = accumulator
Ljit_super_base:
  mov C,[K+FRAME_CALLEE]
  untag C
  cmp word ptr [J+2],SUPER_CLASS
  ja 2f
  je 1f
  mov C,[C+HOME_OBJECT]
  test C,C
  jz Ljit_step
  untag C
  jmp 2f
1:
  mov T,ObjTag
  xor T,[C+CLASS_HOME]
  mov C,T
  sub T,S
  cmp T,SCRIPT_SIZE
  jae Ljit_step
2:
  mov R,[C+PROTO]
  ret
Ljit_bind_this:
  mov T,ArrTag
  cmp R,T
  jb Ljit_step
  mov A,[K+FRAME_THIS]
  this_unbound A,T
  jne Ljit_step
  mov [K+FRAME_THIS],R
  ret
// OP_CheckThis or OP_SuperSetter
Ljit_super_value:
  cmp word ptr [J],OP_SuperSetter
  je 1f
  mov T,ArrTag
  cmp R,T
  jb Ljit_step
  ret
1:
  add J,2
  super_setter 2f,2f
  ret
2:
  sub J,2
  jmp Ljit_step
