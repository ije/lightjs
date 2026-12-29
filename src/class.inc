#include "class_super.inc"
#include "decorator.inc"

Lclass_member:
  entry
  cmp C,256
  hs Ldecorate
  cmp C,16
  eq Lclass_inherit
  imm(D,Tag)
  cmp A,D
  lo Ldecorated_define
  mov D,A
  untag D
  cmp C,8
  hs 1f
  st(F,D,HOME_OBJECT)
  jump 2f
1:
  st(E,D,HOME_OBJECT)
2:
Lclass_member_ready:
  mov R,C
  keep(E,F)
  mov C,R
  mask(C,7)
  cmp C,4
  eq Lclass_record
  mov C,F
  cmp R,8
  lo 1f
  mov C,E
1:
  invoke(Lfind_own)
  imm(D,Tag)
  cmp B,D
  hs 1f
  cmp R,8
  lo 2f
  keep(A,B)
  mov A,B
  addr(B,Lproto_key)
  system(strcmp)
  cmp A,0
  eq Lthrow_static_prototype
  take(A,B)
2:
  imm(D,StrTag)
  bits(B,D)
1:
  mov C,R
  mask(C,7)
  cmp C,3
  eq Lclass_record
  cmp C,5
  eq Lclass_auto
  if_private B,D,Lclass_brand
  take(E,F)
  cmp R,8
  hs 1f
  mov E,F
1:
  plus(C,OwnData)
  cmp C,OwnData
  ne 1f
  imm(C,OwnNamed)
1:
  invoke(Lbinary)
  ld(E,D,24)
  mask(E,-5)
  st(E,D,24)
  leave

// Auto-accessors share a private backing name across the getter, setter
// and initializer. A new class evaluation creates a fresh name.
Lclass_auto:
  if_private B,D,Lclass_record
  keep(A,B)
  mov A,B
  invoke(Lauto_pair)
  take(A,B)
// A = initializer, B = key, D = getter, G = setter, H = backing name and
// R = kind. The class and its prototype are on the stack.
Lclass_accessor:
  keep(A,H)
  keep(B,G)
  mov A,D
  mov C,R
  minus(C,4)
  ld(E,SP,32)
  ld(F,SP,40)
  invoke(Ldecorated_member)
  take(B,A)
  mov C,R
  minus(C,3)
  ld(E,SP,16)
  ld(F,SP,24)
  invoke(Ldecorated_member)
  take(A,B)
  jump Lclass_record

// In: A = tagged key
// Out: D = getter, G = setter, H = private name of their backing field
Lauto_pair:
  entry
  imm(D,StrTag)
  cmp A,D
  hs 1f
  addr(A,Lempty)
  bits(A,D)
1:
  imm(C,SymbolFn)
  invoke(Lunary)
  bits(A,PrivateBase)
  mov R,A
  addr(B,Lempty)
  addr(D,Lauto_get)
  imm(E,0)
  invoke(Lclass_native)
  keep(A,A)
  mov A,R
  addr(B,Lempty)
  addr(D,Lauto_set)
  imm(E,1)
  invoke(Lclass_native)
  mov G,A
  take(D,E)
  mov H,R
  leave
Lauto_get:
  ld(A,K,SELF)
  untag A
  ld(A,A,HOME_OBJECT)
  ld(B,K,RECEIVER)
  imm(C,At)
  jump Lbinary
Lauto_set:
  entry
  ld(B,K,SELF)
  untag B
  ld(B,B,HOME_OBJECT)
  ld(A,K,FIRST_SLOT)
  ld(C,K,RECEIVER)
  invoke(Lset_index_value)
  jump Lreturn_undefined

// Add a private method to the table of its class for instances or for the
// class itself. Instances only store the table, so their size does not depend
// on the number of methods.
// A = method, B = private name, R = kind. The class is on the stack.
Lclass_brand:
  keep(A,B)
  keep(R,R)
  mask(R,7)
  imm(C,OwnNamed)
  jz(R,1f)
  imm(C,OwnData)
  plus(C,R)
1:
  mov R,C
  invoke(Lkey_name)
  ld(R,SP,32)
  untag R
  ld(D,SP,0)
  cmp D,8
  lo 1f
  plus(R,STATIC_LIST-INSTANCE_LIST)
1:
  ld(R,R,INSTANCE_LIST)
1:
  jz(R,2f)
  ld(A,R,24)
  mask(A,7)
  jz(A,3f)
  ld(R,R,0)
  jump 1b
2:
#ifdef __aarch64__
  ldr B,[SP,24]
  bl Lprivate_brand
#else
  addr(A,Lempty)
  imm(B,StrTag)
  bits(A,B)
  imm(C,SymbolFn)
  invoke(Lunary)
  bits(A,PrivateBase)
#endif
  mov R,A
  imm(B,METHODS_FIRST+METHOD_ENTRY)
  invoke(Lzero_cell)
  imm(D,METHODS_FIRST)
  st(D,A,METHODS_USED)
  st(B,A,METHODS_SIZE)
  mov B,R
  ld(D,SP,0)
  mask(D,8)
  ld(E,SP,32)
  invoke(Lclass_methods)
  mov R,C
3:
  // R = record of the table
  ld(B,SP,24)
  cell_ptr B
  ld(D,B,SYMBOL_METHOD)
  ld(A,B,SYMBOL_BRAND)
  ld(H,R,16)
  jnz(A,5f)
  ld(A,R,8)
  st(A,B,SYMBOL_BRAND)
  ld(D,H,METHODS_USED)
  st(D,B,SYMBOL_METHOD)
  mov G,D
  plus(G,METHOD_ENTRY)
  ld(E,H,METHODS_SIZE)
  cmp G,E
  ls 4f
  // No instance exists yet, so a larger table can replace this one.
  mov C,E
  shlq(C,1)
  invoke(Lallocate_cell)
  st(C,R,16)
  mov F,E
  shlq(F,1)
1:
  minus(E,8)
  mov A,H
  plus(A,E)
  ld(A,A,0)
  mov B,C
  plus(B,E)
  st(A,B,0)
  jnz(E,1b)
  mov H,C
  st(F,H,METHODS_SIZE)
4:
  st(G,H,METHODS_USED)
  mov E,H
  plus(E,D)
  imm(A,0)
  st(A,E,PROP_FLAGS-PROP_VALUE)
  imm(A,Tag)
  st(A,E,0)
  st(A,E,PROP_SETTER-PROP_VALUE)
5:
  plus(H,D)
  mov C,R
  take(R,A)
  mask(R,7)
  take(A,B)
  jz(R,6f)
  imm(B,ACCESSOR)
  st(B,H,PROP_FLAGS-PROP_VALUE)
  cmp R,2
  ne 6f
  plus(H,PROP_SETTER-PROP_VALUE)
6:
  st(A,H,0)
  take(E,F)
  leave

// In: A = table, B = brand, D = 0 for instances or 8 for the class, E = class
// Out: C = new record at the front of the list
Lclass_methods:
  entry
  mov R,D
  keep(E,E)

Lclass_record:
  take(E,F)
  untag E
#ifdef __aarch64__
  // The body does not show how many fields its instances will have.
  cmp R,8
  b.HS 1f
  ldr C,[E,8]
  ldr D,[C,FLAGS]
  tst D,DERIVED
  b.NE 1f
  // Before the first call, -1 keeps the generator from counting.
  ldr D,[C,ENTRY_PC]
  adr x9,Lcompile_lazy_entry
  cmp D,x9
  csetm D,EQ
  str D,[C,FNDESC_CTOR_FIELDS]
1:
#endif
  plus(E,INSTANCE_LIST)
  cmp R,8
  lo 1f
  plus(E,STATIC_LIST-INSTANCE_LIST)
1:
  record_cell C,FIELD_RECORD
  imm(D,0)
  st(D,C,0)
  st(D,C,32)
  st(B,C,8)
  st(A,C,16)
  st(R,C,24)
  ld(D,E,0)
  cmp D,0
  eq 7f
  // Private methods are installed before the first field initializer.
  mov F,R
  mask(F,7)
  cmp F,3
  lo 2f
  cmp F,6
  ne 1f
  mov F,E
4:
  ld(A,D,24)
  mask(A,7)
  cmp A,3
  lo 5f
  cmp A,6
  ne 6f
5:
  mov F,D
  ld(D,D,0)
  cmp D,0
  ne 4b
  jump 1f
2:
  mov F,E
6:
  st(D,C,0)
  st(C,F,0)
  leave
1:
  ld(D,E,8)
  st(C,D,0)
  jump 3f
7:
  st(C,E,0)
3:
  st(C,E,8)
  leave

Lclass_fields:
  entry
  mov R,A
Lclass_next_field:
  cmp B,0
  eq 3f
  keep(B,R)
  ld(A,B,16)
  ld(C,B,24)
  mask(C,7)
  cmp C,3
  lo Lclass_method
  keep(A,R)
  mov B,SP
  imm(A,0)
  invoke(Ldispatch)
  plus(SP,16)
1:
  ld(C,SP,0)
  ld(C,C,32)
2:
  cmp C,0
  eq 4f
  ld(B,C,8)
  ld(C,C,0)
  keep(C,R)
  keep(B,R)
  keep(A,A)
  mov B,SP
  imm(A,1)
  invoke(Ldispatch)
  plus(SP,32)
  take(C,R)
  jump 2b
4:
  take(C,R)
  ld(B,C,0)
  ld(F,C,16)
  ld(C,C,8)
  cmp C,0
  eq Lclass_next_field
  keep(B,R)
  mov E,R
  mov B,C
  imm(C,OwnData)
  untag F
  ld(F,F,8)
  ld(F,F,FLAGS)
  mask(F,NAMED_FIELD)
  cmp F,0
  eq 2f
  imm(C,OwnNamed)
2:
  if_private B,D,4f
  cmp C,OwnNamed
  ne 5f
  keep(A,B)
  mov R,C
  imm(D,StrTag)
  cmp B,D
  lo 6f
  untag B
6:
  invoke(Lkey_name)
  take(A,B)
  ld(R,SP,8)
5:
  mov C,R
  invoke(Ldefine_field)
  jump 6f
4:
  invoke(Lclass_private_install)
6:
  take(B,R)
  jump Lclass_next_field
Lclass_method:
  mov E,R
  ld(B,B,8)
  imm(C,OwnData)
  invoke(Lclass_private_install)
  take(B,R)
  ld(B,B,0)
  jump Lclass_next_field
3:
  mov A,R
  leave

// Define a field. It never calls a setter.
// In: A = value, B = key, C = tagged object
// Clobbers: A, B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Ldefine_field:
  entry
  mov R,C
  imm(D,StrTag)
  xorq(D,B)
  mov E,D
  shrq(E,48)
  jnz(E,3f)
  byte(e,D,0)
#ifdef __aarch64__
  cmp E,HIDDEN_NAME
  eq Ldefine_hidden
#endif
  minus(E,48)
  cmp E,9
  ls 3f
  mov D,C
  shrq(D,48)
  imm(E,0xfffd)
  cmp D,E
  ne 3f
  untag C
  ld(D,C,OBJ_KIND)
  jz(D,1f)
  mov E,D
  shrq(E,48)
  cmp E,EMPTY_KIND>>48
  eq 1f
  fold_attributes E
  compare_shape E
  ne 3f
  sealed_object E,C
  ne 3f
  keep(A,B)
  untag B
  invoke(Lshape_find)
  take(A,B)
  // A field of a shape is an ordinary property.
  jnz(D,2f)
1:
  // A store does the same if the key is absent or a writable value is
  // inherited. It keeps the shape of the object.
  keep(A,B)
  mov C,R
  invoke(Lfind_property)
  imm(F,ObjTag)
  cmp E,F
  hs 4f
  jz(D,5f)
  cmp C,E
  eq 4f
  ld(F,D,PROP_FLAGS)
  bits(F,ENUMERABLE+CONFIG)
  cmp F,WRITABLE+ENUMERABLE+CONFIG
  ne 4f
5:
  sealed_object E,C
  ne 4f
  ld(A,SP,0)
  plus(SP,16)
  jump Lset_absent
2:
  mov C,R
  invoke(Lset_index_value)
  leave
4:
  take(A,B)
3:
  mov C,R
  keep(B,C)
  invoke(Lcreate_data_property)
  take(B,C)
  tagged D,3
  cmp A,D
  ne Lthrow_define
  leave

#ifdef __aarch64__
// A constructor that defines its private fields itself has their keys.
Ldefine_hidden:
  mov B,D
  private_name B,E
  mov E,C
  mov C,OwnData
  bl Lclass_private_install
  leave
#endif

Lclass_inherit:
  untag E
  untag F
  tagged C,1
  cmp A,C
  eq 2f
  tagged C,NativeRef+SymbolFn
  cmp A,C
  eq 4f
  tagged C,NativeRef+Function
  cmp A,C
  eq 4f
  invoke(Lis_ctor)
  ne Lthrow_parent
4:
  st(A,E,PROTO)
  keep(E,F)
  mov C,A
  addr(B,Lproto_key)
  imm(D,StrTag)
  bits(B,D)
  invoke(Llookup)
  take(E,F)
  tagged C,1
  cmp A,C
  eq 2f
  invoke(Lis_object)
  lo Lthrow_parent_prototype
2:
  st(A,F,PROTO)
  leave

// Keep the allocated receiver hidden until super has completed successfully.
Lderived_body:
  ld(B,E,FRAME_SIZE)
  plus(B,K)
  ld(C,K,RECEIVER)
  st(C,B,-8)
#ifdef __aarch64__
  // A shaped receiver has no room for new.target, so keep it here. It can
  // also be a native constructor, which has the lowest tag.
  eor x9,C,OBJECT_TAG
  ldr x9,[x9,8]
  ldr x10,[S,NEW_TARGET]
  mov x11,Tag
  cmp x9,x11
  csel x9,x9,x10,HS
  str x9,[B,-16]
#else
  untag C
  mov C,[C+OBJ_KIND]
  push C
  shr C,48
  cmp C,(Tag>>48)&65535
  pop C
  cmovb C,[S+NEW_TARGET]
  mov [B-16],C
#endif
  imm(C,Tag)
  st(C,K,RECEIVER)
  indirect(T)
Lderived_result:
  imm(B,ArrTag)
  cmp A,B
  hs Ldispatch_done
  invoke(Lcallable)
  eq Ldispatch_done
  imm(B,Tag)
  cmp A,B
  ne 1f
  ld(A,K,RECEIVER)
  cmp A,B
  ne Ldispatch_done
  imm(F,RefErr)
  jump 2f
1:
  imm(F,TypeErr)
2:
  // A derived constructor's return is checked in the calling realm.
  ld(D,S,HANDLER)
  cmp D,0
  eq 3f
  ld(C,D,8)
  addr(E,Lrealm_catch)
  cmp C,E
  ne 3f
  ld(C,D,24)
  ld(E,R,8)
  cmp C,E
  ne 3f
  mov R,C
  mov SP,D
  plus(SP,48)
  jump Lrealm_resume
3:
  cmp F,RefErr
  eq Lthrow_this_missing
  jump Lthrow_derived_result

Lsuper_bind:
  entry
  keep(K,R)
  mov R,A
  shlq(R,4)
  plus(R,B)
  ld(K,R,8)
  ld(E,K,RECEIVER)
  invoke(Lsuper_construct)
  ld(C,K,RECEIVER)
  imm(D,Tag)
  cmp C,D
  ne Lthrow_super_twice
  st(A,K,RECEIVER)
  // Bind before running fields: an initializer can call an escaped arrow.
  ld(D,SP,0)
  st(A,D,FRAME_THIS)
  ld(C,K,SELF)
  untag C
  fused_fields B,C,D
  invoke(Lclass_fields)
  mov D,R
  take(K,R)
  leave

// Run the parent constructor for a super() of frame K.
// In: A = argument count, B = last argument, followed by the constructor pair,
//     K = frame of a constructor that a dispatch frame called
// Out: A = new object
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lsuper_new:
  entry
  keep(K,R)
  mov R,A
  shlq(R,4)
  plus(R,B)
  ld(E,K,FRAME_THIS)
#ifdef __aarch64__
  sub C,E,S
  cmp C,SCRIPT_SIZE
  lo 1f
#else
  mov C,E
  sub C,S
  cmp C,SCRIPT_SIZE
  jb 1f
#endif
  ld(K,K,FRAME_CALLER)
  invoke(Lsuper_construct)
#ifdef __aarch64__
  b 2f
1:
  // Without a dispatch frame, this is still the raw new.target. Its flags
  // select the capacity of the object.
  keep(A,B)
  ldr x15,[E,CLASS_HOME]
  orr C,E,FUNCTION_TAG
  str C,[S,NEW_TARGET]
  ldr B,[R]
  keep(B,B)
  str C,[R]
  bl Lfresh_instance
  take(B,C)
  str B,[R]
  take(A,B)
  bl Linvoke_ctor
2:
#else
  jmp 2f
1:
  // Without a dispatch frame, this is still the raw new.target.
  keep(A,B)
  keep(E,E)
  mov C,FnTag
  or C,E
  mov [S+NEW_TARGET],C
  invoke(Lnew_object)
  take(E,E)
  mov D,[S+NEW_TARGET]
  mov [C+OBJ_KIND],D
  mov D,[E+CLASS_HOME]
  mov [C+PROTO],D
  mov D,A
  take(A,B)
  mov [R+8],D
  invoke(Linvoke_ctor)
2:
#endif
  take(K,R)
  leave

// In: A = argument count, B = last argument, R = constructor pair,
//     K = dispatch frame of the derived constructor, E = its this so far
// Out: A = new object
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lsuper_construct:
  entry
  ld(C,K,SELF)
  untag C
  ld(D,C,8)
  ld(D,D,FRAME_SIZE)
  plus(D,K)
  ld(C,D,-16)
  st(C,S,NEW_TARGET)
  ld(D,D,-8)
  // A repeated call must not reset the object already bound to this.
  imm(C,Tag)
  cmp E,C
  eq 1f
  keep(A,B)
  keep(D,D)
  invoke(Lnew_object)
  take(D,E)
  untag D
  ld(E,S,NEW_TARGET)
  ld(D,D,PROTO)
  st(E,C,8)
  st(D,C,PROTO)
  mov D,A
  take(A,B)
1:
  st(D,R,8)
  invoke(Linvoke_ctor)
  leave

Linvoke_ctor:
  entry
  check_stack
  mov R,A
  shlq(R,4)
  plus(R,B)
  ld(C,R,0)
#ifdef __aarch64__
  // Only local bytecode constructors accept a shaped receiver. Others
  // read new.target from the kind word of a plain object.
  ldr x9,[R,8]
  eor x9,x9,OBJECT_TAG
  ldr x10,[x9,8]
  lsr x10,x10,48
  cmp x10,SHAPE_KIND+1
  ne 2f
  eor x10,C,FUNCTION_TAG
  sub x11,x10,S
  cmp x11,SCRIPT_SIZE
  hs 1f
  ldr x10,[x10,8]
  sub x11,x10,S
  cmp x11,STRINGS
  lo 1f
  cmp x11,SCRIPT_SIZE
  hs 1f
  ldr x10,[x10,FLAGS]
  tst x10,BOUND
  eq 2f
1:
  ldr x10,[S,NEW_TARGET]
  str x10,[x9,8]
2:
#else
  // Only local bytecode constructors accept a shaped receiver. Others
  // read new.target from the kind word of a plain object.
  ld(E,R,8)
  untag E
  mov D,[E+OBJ_KIND]
  shr D,48
  cmp D,EMPTY_KIND>>48
  je 1f
  cmp D,SHAPE_KIND
  jne 2f
1:
  mov F,FnTag
  xor F,C
  mov G,F
  sub G,S
  cmp G,SCRIPT_SIZE
  jae 1f
  mov F,[F+8]
  mov G,F
  sub G,S
  cmp G,STRINGS
  jb 1f
  cmp G,SCRIPT_SIZE
  jae 1f
  test qword ptr [F+FLAGS],BOUND
  jz 2f
1:
  mov D,[S+NEW_TARGET]
  mov [E+OBJ_KIND],D
2:
#endif
  imm(D,FnTag)
  cmp C,D
  hs 3f
  ld(D,R,8)
  untag D
  ld(D,D,PROTO)
  jz(D,Linvoke_target)
  tagged D,ArrayCtor
  cmp C,D
  ne 1f
  imm(C,ArrayCtor)
  invoke(Lunary)
  mov C,A
  invoke(Larray_backing)
  jump Lderived_proto
1:
  tagged D,Object
  cmp C,D
  ne 1f
  // Object as its own new.target converts its argument.
  ld(C,R,8)
  untag C
  ld(C,C,OBJ_KIND)
  cmp C,D
  ne 2f
  invoke(Ldispatch)
  leave
2:
  ld(A,R,8)
  leave
1:
  tagged D,NativeRef+IteratorCtor
  cmp C,D
  ne 1f
  ld(A,R,8)
  leave
1:
  tagged D,NativeRef+FinalCtor
  cmp C,D
  eq 2f
  plus(D,ShadowCtor-FinalCtor)
  cmp C,D
  eq 2f
  tagged D,NativeRef+SetCtor
  cmp C,D
  lo 1f
  plus(D,WeakRefCtor-SetCtor)
  cmp C,D
  ls 2f
  plus(D,1)
  cmp C,D
  ne 1f
  ld(C,R,8)
  untag C
  ld(C,C,PROTO)
  jump Lpromise_derived
2:
  keep(A,C)
  ld(A,R,8)
  untag A
  ld(A,A,PROTO)
  jump Lcollection_create
1:
  invoke(Lconstruct)
  mov C,A
Lderived_proto:
  ld(B,R,8)
  untag B
  ld(B,B,PROTO)
  untag C
  st(B,C,PROTO)
  leave
3:
  mov D,C
  untag D
  ld(E,D,8)
  addr(F,Lrealm_descriptor)
  cmp E,F
  eq Linvoke_target
  keep(A,B)
  ld(B,R,8)
  invoke(Ltarget_descriptor)
  take(A,B)
  ld(F,E,FLAGS)
  mov G,F
  mask(G,BOUND)
  cmp G,0
  eq 4f
  mov H,E
  ld(E,R,8)
  untag E
  ld(E,E,8)
  jump Lbound_construct
4:
  imm(G,LEXICAL+METHOD)
  mask(G,F)
  cmp G,0
  ne Lthrow_constructor
  ld(D,R,8)
  untag D
  ld(G,D,PROTO)
  jnz(G,5f)
  // A derived class leaves the prototype to its parent, a proxy to its target.
  mask(F,DERIVED)
  jnz(F,5f)
  addr(G,Lproxy_marker)
  cmp E,G
  eq 5f
  keep(A,B)
  ld(E,D,OBJ_KIND)
  tagged C,Object
  invoke(Ltarget_proto)
  jnz(A,6f)
  root_proto A,C
6:
  ld(D,R,8)
  untag D
  st(A,D,PROTO)
  take(A,B)
5:
  invoke(Ldispatch_new)
  invoke(Lis_object)
  hs 1f
  ld(A,R,8)
1:
  leave
// The constructor reads the prototype of new.target itself.
Linvoke_target:
  ld(E,R,8)
  untag E
  ld(E,E,OBJ_KIND)
  invoke(Lconstruct_target)
  leave
