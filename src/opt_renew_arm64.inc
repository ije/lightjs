// Renew cached lookups that a collection or an unrelated change has expired.
// The baseline watches prototypes instead of the epoch, so that nothing else
// renews the caches of functions that no longer run in the interpreter.

// In:  x2 = address of an object, S = root realm
// Out: EQ if it is not a live object that this pass can check
// Clobbers: x3-x5 and flags
Lopt_alive:
  sub x3,x2,S
  cmp x3,FUNCTION_PROTO
  mov x4,OBJECT_PROTO
  ccmp x3,x4,4,NE
  b.EQ 3f
  // Machine code keeps the prototypes that it depends on.
  add x3,S,CACHE_PAGE
  ldr x3,[x3,JIT_PROTO_TABLE-CACHE_PAGE]
  cbz x3,2f
  proto_bucket x3,x2,x4,x5
1:
  cbz x3,2f
  ldr x4,[x3,8]
  cmp x4,x2
  b.EQ 3f
  ldr x3,[x3,24]
  b 1b
2:
  cmp x3,0
  ret
3:
  cmp x2,0
  ret

// Repeat the lookup of a property read. Leave its cache alone if the path to
// the value has changed.
// In: BCP = GetNamedSame, GetNamedChain, GetNamedOne or GetNamedFn
// Clobbers: x0-x15 and flags
Lopt_renew:
  ldr w8,[S,MEMBER_EPOCH]
  ldur w0,[BCP,6]
  cmp w0,w8
  b.EQ 9f
  ldr x0,[S,REALM_ROOT]
  cmp x0,S
  b.NE 9f
  str x30,[sp,-16]!
  ldr x0,[CTX,OPT_DESC]
  ldr x0,[x0,FNDESC_CONSTS]
  ldrh w1,[BCP,4]
  ldr x1,[x0,x1,lsl 3]
  and x1,x1,0xffffffffffff
  ldur x2,[BCP,18]
  ldur x11,[BCP,26]
  mov x10,0
  cmp w28,OP_GetNamedSame
  b.EQ 2f
  ldur x9,[BCP,34]
  cbz x9,8f
  ldp x11,x10,[x9],16
2:
  and x2,x2,0xffffffffffff
  bl Lopt_alive
  b.EQ 8f
  cbz x10,4f
  // The same first property or shape excludes a new key.
  ldp x3,x4,[x9],8
  cmp x3,x2
  b.NE 8f
  ldp x5,x6,[x2]
  ldr x7,[x9,8]
  cmp x4,x5
  ccmp x6,x7,0,EQ
  b.NE 8f
  add x9,x9,16
  cbz x5,3f
  bl Lscan_linear
  cbnz x3,8f
  ldr x0,[x2,NONEXT]
  orr x0,x0,WATCHED_PROTO
  str x0,[x2,NONEXT]
3:
  sub x10,x10,1
  ldr x2,[x2,PROTO]
  b 2b
4:
  ldr x0,[x2]
  cbz x0,8f
  bl Lscan_linear
  cbz x3,8f
  add x0,x3,16
  cmp x0,x11
  ldr x0,[x3,24]
  bic x0,x0,WRITABLE+ENUMERABLE+CONFIG
  ccmp x0,0,0,EQ
  b.NE 8f
  stur w8,[BCP,6]
8:
  ldr x30,[sp],16
9:
  ret
