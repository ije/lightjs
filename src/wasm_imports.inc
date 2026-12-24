// Store imports in declaration order, with the index in their own index space.
Limports:
  st32(r,J,ImportCount)
  cmp R,0
  eq Lsection_end
  mov T,J
  plus(T,VmImports)
Limport:
  invoke(Lname)
  st(B,T,0)
  st(A,T,8)
  invoke(Lname)
  st(B,T,16)
  st(A,T,24)
  read(a)
  cmp A,4
  hi Lbad
  st(A,T,32)
  addr(B,Lcounts)
  byte(b,B,A)
  ld32(b,J,B)
  st(B,T,40)
  cmp A,0
  eq Limport_function
  cmp A,1
  eq Ltable_type
  cmp A,2
  eq Lmemory_type
  cmp A,4
  eq Ltag
  mov G,B
  plus(B,1)
  st32(b,J,ImportGlobals)
  st32(b,J,Globals)
  shlq(G,3)
  plus(G,GlobalTypes)
  plus(G,J)
  invoke(Lnumeric)
  st32(a,G,0)
  read(b)
  cmp B,1
  hi Lbad
  st32(b,G,4)
  jump Limport_next

Limport_function:
  invoke(Ltag_type)
  ld32(g,J,Imports)
  mov B,G
  plus(B,1)
  st32(b,J,Imports)
  st32(b,J,Funcs)
  st32(b,J,Bodies)
  mov B,G
  shlq(B,FuncShift)
  plus(B,VmFuncs)
  plus(B,J)
  ld(S,J,CodeEnd)
  st(A,B,FuncType)
  st(S,B,FuncEntry)
#ifdef __aarch64__
  emit mov x0,x1
  emit mov w1,#OpCall
  template movz w2,#0
  orr w16,w16,w6,lsl #5
  str w16,[S],#4
  emit br x20
#else
  push rdi
  emit LTimport,LTimport_end
  pop rdi
  mov [r15-7],r10d
#endif
  st(S,J,CodeEnd)
Limport_next:
  invoke(Lbuiltin_import)
  plus(T,48)
  minus(R,1)
  cmp R,0
  ne Limport
  jump Lsection_end

// Signature bytes are parameter count, result, then up to three parameters.
// A 1 denotes a nullable mutable i16 array.
Lstring_module: .asciz "wasm:js-string"
Lstring_builtins:
  .byte 1,239,111,0,0
  .asciz "cast"
  .byte 1,127,111,0,0
  .asciz "test"
  .byte 3,239,1,127,127
  .asciz "fromCharCodeArray"
  .byte 3,127,111,1,127
  .asciz "intoCharCodeArray"
  .byte 1,239,127,0,0
  .asciz "fromCharCode"
  .byte 1,239,127,0,0
  .asciz "fromCodePoint"
  .byte 2,127,111,127,0
  .asciz "charCodeAt"
  .byte 2,127,111,127,0
  .asciz "codePointAt"
  .byte 1,127,111,0,0
  .asciz "length"
  .byte 2,239,111,111,0
  .asciz "concat"
  .byte 3,239,111,127,127
  .asciz "substring"
  .byte 2,127,111,111,0
  .asciz "equals"
  .byte 2,127,111,111,0
  .asciz "compare"
.p2align 2

Limport_name_eq:
  ld(B,A,8)
  ld(A,A,0)
1:
  byte(d,C,0)
  cmp B,0
  eq 2f
  cmp D,0
  eq 3f
  byte(e,A,0)
  cmp D,E
  ne 3f
  plus(A,1)
  plus(C,1)
  minus(B,1)
  jump 1b
2:
  cmp D,0
  ret
3:
  imm(D,1)
  cmp D,0
  ret

Lbuiltin_import:
  entry
  ld(G,J,Options)
  ld(C,G,8)
  cmp C,0
  eq Lbuiltin_check_string
  mov A,T
  invoke(Limport_name_eq)
  ne Lbuiltin_check_string
  ld(A,T,32)
  cmp A,3
  ne Lbad
  ld(A,T,40)
  shlq(A,3)
  plus(A,GlobalTypes)
  ld(A,J,A)
  mask(A,-129)
  cmp A,111
  ne Lbad
  imm(H,14)
  jump Lbuiltin_record
Lbuiltin_check_string:
  ld(A,G,0)
  cmp A,0
  eq Lbuiltin_done
  mov A,T
  addr(C,Lstring_module)
  invoke(Limport_name_eq)
  ne Lbuiltin_done
  addr(G,Lstring_builtins)
  imm(H,1)
2:
  mov A,T
  plus(A,16)
  mov C,G
  plus(C,5)
  invoke(Limport_name_eq)
  eq 4f
  plus(H,1)
  cmp H,13
  hi Lbuiltin_done
  plus(G,5)
3:
  byte(a,G,0)
  plus(G,1)
  cmp A,0
  ne 3b
  jump 2b
4:
  ld(A,T,32)
  cmp A,0
  ne Lbad
  ld(A,T,40)
  shlq(A,FuncShift)
  plus(A,VmFuncs)
  ld(A,J,A)
  ld32(b,A,24)
  cmp B,1
  ne Lbad
  ld(B,A,16)
  ld32(b,B,0)
  byte(c,G,1)
  cmp B,C
  ne Lbad
  ld32(d,A,8)
  byte(b,G,0)
  cmp B,D
  ne Lbad
  ld(E,A,0)
  plus(G,2)
5:
  byte(b,G,0)
  ld32(a,E,0)
  cmp B,1
  ne 6f
  cmp A,256
  lo Lbad
  mov B,A
  mask(B,255)
  cmp B,0
  ne Lbad
  shrq(A,8)
  minus(A,1)
  shlq(A,3)
  mov B,A
  plus(B,TypeInfo)
  byte(b,J,B)
  cmp B,0x5e
  ne Lbad
  shlq(A,2)
  plus(A,VmTypes)
  ld(A,J,A)
  ld32(a,A,0)
  imm(B,0x80000000)
  plus(B,119)
6:
  cmp A,B
  ne Lbad
  plus(G,1)
  plus(E,4)
  minus(D,1)
  cmp D,0
  ne 5b
Lbuiltin_record:
  st32(h,T,36)
Lbuiltin_done:
  leave
