// Shared operators use A for the result and A..H and T as scratch.
// entry saves R and the return link. Tail branches share the caller's
// frame, including branches from Lbinary to Lget_keyed and Lown_literal.

// The generic writer can introduce a hole or an arbitrary value.
.macro array_widen base
#ifdef __aarch64__
  ldr x17,[\base,ARR_CAPACITY]
  tst x17,ELEMENT_KIND+SHARED_ELEMENTS
  b.EQ 993f
  mov x16,\base
  mov x12,x30
  bl Larray_tagged
  mov x30,x12
993:
#else
  test dword ptr [\base+ARR_CAPACITY],INT_ELEMENTS
  jz 993f
  keep(A,A)
  mov A,\base
  call Larray_unpack
  take(A,A)
993:
  and dword ptr [\base+ARR_CAPACITY],~DOUBLE_ELEMENTS
#endif
.endm

// Load capacity and flags without the x64 marks for known doubles and
// conversions, which only matter when a slot gets another kind of value.
.macro array_flags dst,base
#ifdef __aarch64__
  ldr \dst,[\base,ARR_CAPACITY]
#else
  mov \dst,[\base+ARR_CAPACITY]
  shl \dst,33
  shr \dst,33
#endif
.endm

#ifdef __aarch64__
// Copy D dense slots. Consumes D, src, dst and q0-q3.
.macro copy_elements src,dst
  cmp D,8
  lo 992f
991:
  ldp q0,q1,[\src],32
  ldp q2,q3,[\src],32
  stp q0,q1,[\dst],32
  stp q2,q3,[\dst],32
  sub D,D,8
  cmp D,8
  hs 991b
992:
  tbz D,2,992f
  ldp q0,q1,[\src],32
  stp q0,q1,[\dst],32
992:
  tbz D,1,992f
  ldr q0,[\src],16
  str q0,[\dst],16
992:
  tbz D,0,992f
  ldr d0,[\src]
  str d0,[\dst]
992:
.endm
#endif

#include "runtime_values.inc"
#include "runtime_unary.inc"
#include "runtime_binary.inc"
#include "runtime_concat.inc"
#include "runtime_length.inc"
#include "runtime_index.inc"
#include "runtime_store.inc"
#include "runtime_property.inc"
