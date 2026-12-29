#ifdef __APPLE__
#define ext(name) _##name
#define CONST_SECTION .section __TEXT,__const
#else
#define ext(name) name
#ifdef __linux__
#define CONST_SECTION .text 1
#else
#define CONST_SECTION .section .rodata
#endif
#endif
// Module
.set MemIndex, 200
.set MemType, 204
.macro memory_spec dest, base, idx
  add \dest, \base, #MemSpecs
  add \dest, \dest, \idx, lsl #6
.endm

.macro byte reg
  cmp x19, x20
  b.hs Lbad
  ldrb \reg, [x19], #1
.endm

.macro index field
  bl Lu32
  ldr w1, [x21, #\field]
  cmp w0, w1
  b.hs Lbad
.endm

.macro bounded
  bl Lu32
  cmp w0, #65536
  b.hi Llimit
.endm

.macro need field
  ldr w0, [x21, #\field]
  cbz w0, Lbad
.endm

.macro enter_vm
  stp x29, x30, [sp, #-96]!
  mov x29, sp
  stp x19, x20, [sp, #16]
  stp x21, x22, [sp, #32]
  stp x23, x24, [sp, #48]
  stp x25, x26, [sp, #64]
  stp x27, x28, [sp, #80]
.endm

.macro leave_vm
  mov sp, x29
  ldp x27, x28, [sp, #80]
  ldp x25, x26, [sp, #64]
  ldp x23, x24, [sp, #48]
  ldp x21, x22, [sp, #32]
  ldp x19, x20, [sp, #16]
  ldp x29, x30, [sp], #96
  ret
.endm

.macro addr reg, label
#ifdef __APPLE__
  adrp \reg, \label@PAGE
  add \reg, \reg, \label@PAGEOFF
#else
  adrp \reg, \label
  add \reg, \reg, :lo12:\label
#endif
.endm

// The base is stable across growth. Refresh the limit after calls to grow.
.macro memory_end
  ldr x23, [x21, #MemStates]
  cbz x23, 982f
  add x23, x23, #Pages
  ldar w23, [x23]
  add x23, x22, x23, lsl #16
982:
.endm
