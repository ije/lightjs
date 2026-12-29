// The size of a map or a set without a call of its getter.

// A Map or Set whose direct prototype has the original getter.
// In:  x0 = GetNamed with a current epoch
// Out: x0 = accessor cell or 0
// Clobbers: x1, x2 and flags
Lopt_size_site:
  str x3,[sp,-16]!
  ldur x1,[x0,10]
  ldur x2,[x0,34]
  ldur x0,[x0,26]
  cbz x0,1f
  cbz x2,1f
  ldr x2,[x2,8]
  cbnz x2,1f
  ldp x2,x3,[x0,PROP_VALUE]
  tbz x3,0,1f
  sub x2,x2,JS_TAG
  mov w3,CollectionMethods+4
  cmp x1,SetCtor
  b.EQ 2f
  mov w3,CollectionMethods+20
  cmp x1,MapCtor
  b.NE 1f
2:
  cmp x2,x3
  b.EQ 3f
1:
  mov x0,0
3:
  ldr x3,[sp],16
  ret

// In: BCP = GetNamed, x0 = accessor cell
Lopt_size:
  mov x9,x0
  ldr x1,[CTX,OPT_MUTABLE]
  cbz x1,Lopt_mutate
  mov x0,BCP
  bl Lopt_excluded
  b.EQ Lopt_invoke
  ldr x0,[CTX,OPT_DEPTH]
  cbnz x0,1f
  bl Ljit_nospec
  cbnz w0,Lopt_invoke
1:
  ldr x0,[x9,PROP_KEY]
  ldur x10,[BCP,18]
  and x10,x10,0xffffffffffff
  mov x11,0
  bl Ljit_depend_key
  cbz x0,Lopt_invoke
  bl Lopt_checkpoint
  bl Lopt_operand
  mov x1,x0
  mov w0,SSAOP_SIZE
  mov x4,BCP
  bl Lopt_unary
  b Lopt_result
