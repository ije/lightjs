#ifdef __aarch64__
#include "private_layout_arm64.inc"
#endif

// Private elements are own slots, never inherited and never proxy traps. On
// ARM64 an object with a layout has them there, under keys that no lookup or
// enumeration sees. Other objects hold them in a record. An array has the
// record on the object with its named properties. Built-in functions, wrapper
// objects and objects with a property index list private elements as properties.

// Load the record from NONEXT word reg. Branch if there is none.
.macro private_record reg,none
  cmp \reg,0
  gev \none
  untag \reg
  mask(\reg,-8)
.endm

// Find the object that can have the private record of a receiver.
// In: C = tagged receiver
// Out: C = raw object or 0, E = kind of the receiver as in PRIVATE_KIND
// Clobbers: F
// Preserves: A, B, D, G, H, T, P, K, J, S, R
Lprivate_holder:
  mov E,C
  imm(F,ObjTag)
  xorq(E,F)
  shrq(E,48)
  untag C
  jz(E,2f)
  cmp E,PRIVATE_BOX
  ls 2f
  cmp E,PRIVATE_ARRAY
  ne 1f
  ld(C,C,ARR_BACKING)
  untag C
  ret
1:
  imm(C,0)
2:
  ret

// Test a receiver for a private name without the generic lookup.
// In: B = private name, C = tagged receiver
// Out: D = 1 if it has the name, 0 if not, 2 if only Lprivate_has can tell
// Clobbers: B, C, E, F
// Preserves: A, G, H, T, P, K, J, S, R
Lprivate_test:
  entry
  // An instance method is found through the brand of its class.
  mov E,B
  cell_ptr E
  ld(E,E,SYMBOL_BRAND)
  jz(E,1f)
  mov B,E
1:
  invoke(Lprivate_holder)
  jz(C,2f)
  invoke(Lprivate_find)
  jnz(D,4f)
  // Neither a layout nor an empty list has private names.
  ld(E,C,OBJ_KIND)
  shrq(E,48)
  minus(E,SHAPE_KIND)
  cmp E,OUTLINE_KIND-SHAPE_KIND
  ls 3f
  ld(E,C,OBJ_HEAD)
  jz(E,3f)
  addr(F,Lclosure_lazy)
  cmp E,F
  eq 3f
  imm(D,2)
  leave
2:
  imm(D,2)
  cmp E,PRIVATE_ARRAY
  ne 3f
  imm(D,0)
3:
  leave
4:
  imm(D,1)
  leave

// In: B = private name, C = raw object
// Out: D = address of the value in its record or layout, or 0
// Clobbers: E, F, x16, x17
// Preserves: A, B, C, G, H, T, P, K, J, S, R
Lprivate_find:
  ld(D,C,NONEXT)
  private_record D,2f
  ld(E,D,PRIVATE_USED)
  plus(E,D)
  plus(D,PRIVATE_FIRST)
1:
  ld(F,D,0)
  cmp F,B
  eq 3f
  plus(D,PRIVATE_ENTRY)
  cmp D,E
  lo 1b
2:
#ifdef __aarch64__
  jump Lprivate_slot
#else
  imm(D,0)
  ret
#endif
3:
  plus(D,PRIVATE_VALUE)
  ret

// Remember where object C has private name B at a site.
// In: B = private name, C = tagged receiver, D = address of the offset
//     in the record
// Out: E = new offset, PRIVATE_LEARNED for a layout, or 0 if the site keeps
//      what it had
// Clobbers: F, x16, x17
// Preserves: A, B, C, D, G, H, T, P, K, J, S, R
Lprivate_learn:
  entry
  keep(B,C)
  invoke(Lprivate_holder)
  keep(D,E)
  imm(E,0)
  jz(C,3f)
  // A method is found through the brand of its class.
  mov F,B
  cell_ptr F
  imm(R,0)
  ld(E,F,SYMBOL_BRAND)
  jz(E,1f)
  mov B,E
  ld(R,F,SYMBOL_METHOD)
1:
#ifdef __aarch64__
  bl Lprivate_slot
  cbnz D,4f
  ldr E,[SP]
  ldur E,[E,PRIVATE_SITE_KIND-PRIVATE_SITE_RECORD]
  cbnz E,31f
#endif
  invoke(Lprivate_find)
  imm(E,0)
  jz(D,3f)
  jz(R,2f)
  ld(F,D,0)
  plus(F,R)
  ld(F,F,PROP_FLAGS-PROP_VALUE)
  jnz(F,3f)
  imm(R,PRIVATE_METHOD)
2:
  ld(E,C,NONEXT)
  untag E
  mask(E,-8)
  minus(D,E)
  minus(D,PRIVATE_VALUE)
  bits(D,R)
  ld(E,SP,8)
  bits(E,D)
  ld(D,SP,0)
  st16(e,D,0)
  jump 3f
#ifdef __aarch64__
31:
  mov E,0
#endif
3:
  take(D,F)
  take(B,C)
  leave
#ifdef __aarch64__
4:
  // The field is in the layout. Only an accessor has no value to load.
  ldr x16,[C,OBJ_KIND]
  lsr F,x16,48
  cmp F,SHAPE_KIND
  ne 3b
  cbz R,41f
  ldr F,[D]
  add F,F,R
  ldr F,[F,PROP_FLAGS-PROP_VALUE]
  cbnz F,3b
  // A store to a method throws.
  ldr F,[SP]
  ldurh wf,[F,-PRIVATE_SITE_RECORD-2]
  cmp F,OP_SetPrivate
  eq 3b
  mov R,PRIVATE_METHOD
41:
  sub D,D,C
  ldr F,[SP]
  sub F,F,PRIVATE_SITE_RECORD
  ldr C,[F,PRIVATE_SITE_KIND]
  cbz C,42f
  // After some changes, the site compares the name in each layout.
  tbnz C,0,3b
  ldrh wc,[F,PRIVATE_SITE_CHANGES]
  add C,C,1
  strh wc,[F,PRIVATE_SITE_CHANGES]
  cmp C,PRIVATE_SITE_LAYOUTS
  cset x17,HS
  orr x16,x16,x17
42:
  str wd,[F,PRIVATE_SITE_OFFSET]
  str x16,[F,PRIVATE_SITE_KIND]
  strh wr,[F,PRIVATE_SITE_RECORD]
  ldr C,[SP,16]
  str C,[F,PRIVATE_SITE_NAME]
  mov E,PRIVATE_LEARNED
  jump 3b
#endif

// Add a private name that object C does not have yet.
// In: A = value, B = private name, C = raw object
// Clobbers: D, E, F, G, T
// Preserves: A, B, C, H, P, K, J, S, R
Lprivate_append:
  entry
  imm(E,PRIVATE_FIRST)
  imm(G,PRIVATE_FIRST+PRIVATE_ENTRY)
  ld(R,C,NONEXT)
  cmp R,8
  gev 6f
  private_record R,2f
  ld(E,R,PRIVATE_USED)
  ld(G,R,PRIVATE_SIZE)
  cmp E,G
  lo 5f
  shlq(G,1)
  cmp G,PRIVATE_LIMIT
  hi 6f
2:
  // E = bytes to copy from record R, G = size of the new one
  keep(C,C)
  mov C,G
  invoke(Lallocate_cell)
  mov T,C
  take(C,D)
  st(G,T,PRIVATE_SIZE)
  mov D,E
3:
  minus(D,8)
  cmp D,PRIVATE_FIRST
  lo 4f
  mov F,R
  plus(F,D)
  ld(G,F,0)
  mov F,T
  plus(F,D)
  st(G,F,0)
  jump 3b
4:
  mov R,T
  imm(D,1)
  shlq(D,63)
  bits(D,R)
  ld(F,C,NONEXT)
  mask(F,7)
  bits(D,F)
  st(D,C,NONEXT)
5:
  mov D,R
  plus(D,E)
  st(B,D,0)
  st(A,D,PRIVATE_VALUE)
  plus(E,PRIVATE_ENTRY)
  st(E,R,PRIVATE_USED)
  leave
6:
  invoke(Lprivate_spill)
  invoke(Ladd_property)
  leave

// Move the record of object C to its property list.
// In: C = raw object
// Clobbers: D, E, F, T
// Preserves: A, B, C, G, H, P, K, J, S, R
Lprivate_spill:
  entry
  ld(R,C,NONEXT)
  mov D,R
  private_record R,2f
  mask(D,7)
  st(D,C,NONEXT)
  keep(A,B)
  keep(G,H)
  ld(G,R,PRIVATE_USED)
  plus(G,R)
  plus(R,PRIVATE_FIRST)
1:
  ld(B,R,0)
  ld(A,R,PRIVATE_VALUE)
  invoke(Ladd_property)
  plus(R,PRIVATE_ENTRY)
  cmp R,G
  lo 1b
  take(G,H)
  take(A,B)
2:
  leave

// Install a private name when a constructor initializes its instance or a
// class its static elements.
// In: A = value, B = private name, C = OwnData or OwnNamed, E = receiver
// Clobbers: A, B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lclass_private_install:
  imm(D,ArrTag)
  cmp E,D
  lo Lbinary
  mov D,E
  untag D
  // Permanent objects and those outside of the pool are listed.
  mov G,D
  minus(G,S)
  imm(F,COMPACT_SIZE)
  cmp G,F
  lo Lbinary
  imm(G,ObjTag)
  xorq(G,E)
  shrq(G,48)
  jnz(G,1f)
  // A returned built-in function has its fields on its property object.
  ld(F,D,OBJ_KIND)
  cmp F,ModuleMarker
  eq Lthrow_private_module
  cmp F,DeferredMarker
  eq Lthrow_private_module
  cmp F,GlobalThis
  eq Lbinary
1:
  cmp G,PRIVATE_BOX
  eq Lbinary
  entry
  mov R,C
  mov C,E
  imm(D,ErrorTag)
  cmp C,D
  hs 1f
  invoke(Larray_backing)
1:
  untag C
  cmp R,OwnNamed
  ne 1f
  keep(A,B)
  keep(C,C)
  invoke(Lkey_name)
  take(C,D)
  take(A,B)
1:
  invoke(Lprivate_find)
  jnz(D,Lthrow_private_twice)
  // Only a property list can hold private names that left the record.
  ld(E,C,OBJ_KIND)
  shrq(E,48)
  minus(E,SHAPE_KIND)
  cmp E,OUTLINE_KIND-SHAPE_KIND
  ls 1f
  invoke(Lscan_own)
  jnz(D,Lthrow_private_twice)
1:
  sealed_object D,C
  ne Lthrow_not_definable
#ifdef __aarch64__
  bl Lprivate_add
#else
  invoke(Lprivate_append)
#endif
  leave

// In: B = private name, C = tagged receiver
// Out: A = value
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lprivate_get:
  entry
  imm(R,At)
  jump Lprivate_element
// In: A = value, B = private name, C = tagged receiver
// Clobbers: A, B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lprivate_set:
  entry
  jump Lprivate_write

Lprivate_read:
  mov C,B
  mov B,A
  imm(R,At)
  jump Lprivate_element
Lprivate_has:
  mov C,A
  imm(R,InOp)
  jump Lprivate_element
Lprivate_write:
  imm(R,61)
Lprivate_element:
  st(B,S,ERROR_NAME)
  keep(C,R)
  // An instance method is found through the brand of its class.
  mov E,B
  cell_ptr E
  ld(D,E,SYMBOL_BRAND)
  imm(R,0)
  jz(D,1f)
  mov B,D
  ld(R,E,SYMBOL_METHOD)
1:
  imm(D,ArrTag)
  cmp C,D
  lo 3f
11:
  invoke(Lprivate_holder)
  jz(C,2f)
  invoke(Lprivate_find)
  jnz(D,Lprivate_value)
  invoke(Lscan_own)
  jz(R,4f)
  jz(D,4f)
  plus(D,PROP_VALUE)
12:
  // An entry of the method table has the end of a property.
  ld(D,D,0)
  plus(D,R)
  minus(D,PROP_VALUE)
  jump 4f
Lprivate_value:
  jnz(R,12b)
  take(C,R)
  cmp R,InOp
  eq Lreturn_true
  cmp R,At
  ne 1f
  ld(A,D,0)
  leave
1:
  st(A,D,0)
  leave
3:
  keep(A,B)
  mov A,C
  invoke(Lcallable)
  take(A,B)
  ne Lthrow_private_value
  invoke(Lnative_object)
  jump 11b
2:
  imm(D,0)
4:
  take(C,R)
  cmp R,InOp
  ne 1f
  cmp D,0
  ne Lreturn_true
  jump Lreturn_false
1:
  cmp D,0
  eq Lthrow_private
  ld(E,D,24)
  mov F,E
  mask(F,ACCESSOR)
  cmp F,0
  ne 2f
  cmp R,At
  ne 1f
  ld(A,D,16)
  leave
1:
  mask(E,WRITABLE)
  cmp E,0
  eq Lthrow_private_constant
  st(A,D,16)
  leave
2:
  imm(F,Tag)
  cmp R,At
  ne 3f
  ld(A,D,16)
  cmp A,F
  eq Lthrow_private_getter
  keep(A,C)
  mov B,SP
  imm(A,0)
  invoke(Ldispatch)
  plus(SP,16)
  leave
3:
  ld(E,D,32)
  cmp E,F
  eq Lthrow_private_setter
  keep(E,C)
  keep(A,A)
  mov B,SP
  imm(A,1)
  invoke(Ldispatch)
  take(A,B)
  plus(SP,16)
  leave
