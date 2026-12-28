// Analyze a function body before emitting it.

// A = with environment whose object a function or eval captures.
Lgen_with_capture:
  entry
  mov R,A
  imm(A,40)
  invoke(Lgen_heap)
  ld(B,S,GEN_WITH)
  st(B,A,0)
  st(A,S,GEN_WITH)
  ld(B,R,AST_WITH_SCOPE)
  st(B,A,8)
  ld(D,R,AST_D)
  ld32(b,R,AST_C)
  ld32(f,R,AST_C+4)
  jnz(F,1f)
  ld(C,D,FUNC_ARG_PREFIX)
  plus(B,C)
1:
  shlq(B,3)
  st(B,A,24)
  invoke(Lgen_depth_fn)
  minus(B,F)
  imm(C,-1)
  minus(C,B)
  st(C,A,32)
  leave

// Check uses of arguments. C is its local alias and D its declaration.
// Chain the reads in E and rewrite only after the entire walk.
Lgen_check_body:
  entry
  check_stack 0,Lcompile_limit
  mov R,A
Lgen_check_node:
  jz(R,Lgen_check_success)
  cmp R,D
  ne 0f
  imm(D,0)
  jump Lgen_check_next
0:
  ld32(b,R,AST_KIND)
  cmp B,AST_IDENT
  ne 2f
  ld(A,R,AST_B)
  jz(A,Lgen_check_next)
  cmp A,C
  eq Lgen_check_fail
  ld32(a,A,VAR_KIND)
  cmp A,VAR_ARGUMENTS
  eq Lgen_check_fail
  jump Lgen_check_next
2:
  cmp B,AST_MEMBER
  eq 21f
  cmp B,AST_INDEX
  ne 3f
21:
  ld(A,R,AST_A)
  ld32(f,A,AST_KIND)
  cmp F,AST_IDENT
  ne Lgen_check_mask
  ld(F,A,AST_B)
  jz(F,Lgen_check_mask)
  cmp F,C
  ne 211f
  // A hoisted alias stays undefined until its initializer runs.
  jnz(D,Lgen_check_fail)
  jump 22f
211:
  ld32(f,F,VAR_KIND)
  cmp F,VAR_ARGUMENTS
  ne Lgen_check_mask
22:
  st(E,A,AST_C)
  mov E,R
  cmp B,AST_INDEX
  ne 23f
  imm(H,2)
  jump Lgen_check_children
23:
  keep(C,D)
  ld(A,R,AST_B)
  addr(B,Llength_name)
  system(strcmp)
  take(C,D)
  mov E,R
  jnz(A,Lgen_check_fail)
  jump Lgen_check_next
3:
#ifdef __aarch64__
  // A method receiving (this, arguments) can defer materialization.
  cmp B,AST_CALL
  ne 30f
  ld(A,R,AST_C)
  cmp A,2
  ne 30f
  ld(A,R,AST_A)
  ld32(f,A,AST_KIND)
  cmp F,AST_MEMBER
  ne 30f
  ld(G,R,AST_B)
  ld32(f,G,AST_KIND)
  cmp F,AST_THIS
  ne 30f
  ld(G,G,AST_NEXT)
  ld32(f,G,AST_KIND)
  cmp F,AST_IDENT
  ne 30f
  ld(F,G,AST_B)
  jz(F,30f)
  ld32(f,F,VAR_KIND)
  cmp F,VAR_ARGUMENTS
  ne 30f
  st(E,G,AST_C)
  mov E,R
  ld(A,A,AST_A)
  invoke(Lgen_check_body)
  jz(A,Lgen_check_fail)
  jump Lgen_check_next
30:
#endif
  // A receiver, lvalue or escaping reference needs the actual object.
  cmp B,AST_CALL
  eq 31f
  cmp B,AST_NEW
  ne 32f
31:
  ld(A,R,AST_A)
  jump 33f
32:
  cmp B,AST_UPDATE
  eq 321f
  cmp B,AST_ASSIGN
  ne Lgen_check_mask
321:
  ld(A,R,AST_B)
33:
  ld32(a,A,AST_KIND)
  cmp A,AST_IDENT
  ne Lgen_check_fail
Lgen_check_mask:
  cmp B,AST_DECLARE
  ne 34f
  // A lexical binding of a block, but not a function.
  ld(A,R,AST_A)
  jnz(A,Lgen_check_fail)
  jump Lgen_check_next
34:
  cmp B,AST_RETURN
  ne 35f
  // Saved arguments can move the frame. A tail call has to reuse it, so
  // its new kind fails below.
  ld(A,R,AST_A)
  jz(A,35f)
  keep(B,C)
  invoke(Lgen_mark_tail)
  take(B,C)
35:
  cmp B,AST_THROW
  hi Lgen_check_fail
  addr(A,Lgen_children)
  plus(A,B)
  byte(h,A,0)
  cmp H,255
  eq Lgen_check_fail
Lgen_check_children:
  mov G,R
  plus(G,AST_A)
61:
  jz(H,Lgen_check_next)
  mov A,H
  mask(A,1)
  jz(A,62f)
  ld(A,G,0)
  jz(A,62f)
  keep(G,H)
  invoke(Lgen_check_body)
  take(G,H)
  jz(A,Lgen_check_fail)
62:
  plus(G,8)
  shrq(H,1)
  jump 61b
Lgen_check_next:
  ld(R,R,AST_NEXT)
  jump Lgen_check_node
Lgen_check_success:
  imm(A,1)
  leave
Lgen_check_fail:
  imm(A,0)
  leave
// Child masks for AST_A through AST_D, 255 for unsupported syntax.
Lgen_children:
  .byte 255,0,0,0,0,0,0,0
  .byte 6,6,255,2,6,7,3,3
  .byte 1,3,255,1,255,255,1,0
  .byte 0,0,255,255,255,255,255,255
  .byte 255,1,1,7,15,3,3,1
  .byte 0,0,0,1
