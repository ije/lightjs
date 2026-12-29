// Preserve source spans used by later compilations after the caller releases
// the original input. B..C is a contiguous table of binding records.
Lown_symbols:
  ld(A,S,HEAP)
1:
  cmp B,C
  hs 5f
  ld(D,B,0)
  cmp D,S
  lo 2f
  mov E,S
  plus(E,SCRIPT_SIZE)
  cmp D,E
  lo 4f
2:
  // Rebase raw names when function source text is already retained.
  ld(E,S,SOURCE_COPY)
  cmp E,0
  eq 6f
  ld(F,S,SOURCE)
  cmp E,F
  eq 6f
  cmp D,F
  lo 6f
  cmp D,P
  hs 6f
  minus(D,F)
  plus(D,E)
  st(D,B,0)
  jump 4f
6:
  ld(E,B,8)
  mov F,A
  plus(F,E)
  mov G,S
  plus(G,SCRIPT_SIZE)
  cmp F,G
  hi Lthrow_limit
  st(A,B,0)
3:
  cmp A,F
  hs 4f
  byte(e,D,0)
  put(e,A,0)
  plus(A,1)
  plus(D,1)
  jump 3b
4:
  plus(B,40)
  jump 1b
5:
  st(A,S,HEAP)
  ret

// Find C..T in environment P. Return the record in A and bucket in B.
Leval_local:
  entry
  mov R,P
  shrq(R,3)
  mov D,R
  shrq(D,11)
  xorq(R,D)
  mov D,T
  minus(D,C)
  plus(R,D)
  mask(R,255)
  shlq(R,3)
  ld(B,S,EVAL_BINDINGS)
  plus(R,B)
  ld(B,R,0)
1:
  imm(A,0)
  cmp B,0
  eq 3f
  ld(D,B,32)
  cmp D,P
  ne 2f
  mov A,B
  plus(A,40)
  invoke(Lfind_span)
  cmp A,0
  ne 3f
2:
  ld(B,B,16)
  jump 1b
3:
  mov B,R
  leave

// Convert arguments in source order, before assembling the parameter list.
Lspecial_function_constructor:
  addr(B,Lgenerator_fn_prefix)
  cmp C,GenFnCtor
  eq 1f
  addr(B,Lasync_fn_prefix)
  cmp C,AsyncFnCtor
  eq 1f
  addr(B,Lasync_gen_fn_prefix)
  jump 1f
Lfunction_constructor:
  addr(B,Lfunction_prefix)
1:
  entry
  check_stack
  keep(B,B)
  mov R,SP
1:
  cmp A,0
  eq 2f
  check_stack
  minus(D,16)
  minus(A,1)
  keep(A,D)
  ld(A,D,0)
  imm(C,Template)
  invoke(Lunary)
  untag A
  take(B,D)
  keep(A,A)
  mov A,B
  jump 1b
2:
  ld(D,S,HEAP)
  mov H,S
  plus(H,SCRIPT_SIZE)
  ld(B,R,0)
  invoke(Lsource_part)
  mov E,R
  mov F,SP
  cmp E,F
  eq 4f
  minus(E,16)
  cmp E,F
  eq 4f
3:
  ld(B,E,0)
  invoke(Lsource_part)
  minus(E,16)
  cmp E,F
  eq 4f
  cmp D,H
  hs Lthrow_limit
  imm(A,44)
  put(a,D,0)
  plus(D,1)
  jump 3b
4:
  mov G,D
  plus(G,1)
  addr(B,Lfunction_middle)
  invoke(Lsource_part)
  cmp R,F
  eq 5f
  ld(B,F,0)
  invoke(Lsource_part)
5:
  addr(B,Lfunction_end)
  invoke(Lsource_part)
  cmp D,H
  hs Lthrow_limit
  imm(A,0)
  put(a,D,0)
  plus(D,1)
  mov SP,R
  plus(SP,16)
  ld(A,S,HEAP)
  st(D,S,HEAP)
  mov C,G
  minus(C,A)
  // Eval code can keep pooled text without another copy.
  invoke(Lpool_string)
  imm(B,-2)
  invoke(Lcompile_global_eval)
  leave

Lsource_part:
  byte(a,B,0)
  cmp A,0
  eq 1f
  cmp D,H
  hs Lthrow_limit
  put(a,D,0)
  plus(B,1)
  plus(D,1)
  jump Lsource_part
1:
  ret
  js_text Lfunction_prefix,"function anonymous("
  js_text Lgenerator_fn_prefix,"function* anonymous("
  js_text Lasync_fn_prefix,"async function anonymous("
  js_text Lasync_gen_fn_prefix,"async function* anonymous("
  js_text Lfunction_middle,"\n) {\n"
  js_text Lfunction_end,"\n}"
.p2align 2

Ldynamic_eval:
  imm(C,0)
  st(C,S,APPEND_OPEN)
  imm(C,StrTag)
  cmp A,C
  lo 1f
  imm(C,ArrTag)
  cmp A,C
  hs 1f
  flat_leaf
  untag A
  imm(C,0)
  jump Lcompile_indirect_eval
1:
  ret

// Check all declarations before installing the first binding. Script
// lexicals must not shadow a non-configurable property of the global object.
Lcheck_globals:
  entry
  mov R,A
  keep(B,D)
1:
  ld(A,SP,0)
  cmp R,A
  hs 5f
  ld(A,R,16)
  cmp A,Var
  eq 2f
  cmp A,Function
  eq 2f
  ld(A,SP,8)
  cmp A,2
  ne 4f
  invoke(Lglobal_entry)
  cmp D,0
  eq 4f
  ld(E,D,24)
  mask(E,CONFIG)
  cmp E,0
  ne 4f
  jump Lthrow_declared
2:
  invoke(Lglobal_entry)
  cmp D,0
  ne 3f
  sealed_object E,C
  ne Lthrow_not_definable
  jump 4f
3:
  ld(A,R,16)
  cmp A,Var
  eq 4f
  ld(E,D,24)
  mov F,E
  mask(F,CONFIG)
  cmp F,0
  ne 4f
  mask(E,ACCESSOR+WRITABLE+ENUMERABLE)
  cmp E,WRITABLE+ENUMERABLE
  ne Lthrow_redefine
4:
  plus(R,40)
  jump 1b
5:
  plus(SP,16)
  leave

// Use the free end of the heap as scratch until a new key is needed.
Lglobal_entry:
  entry
  mov C,S
  plus(C,GLOBAL_THIS)
  ld(A,C,8)
  cmp A,GlobalThis
  ne 3f
  invoke(Lglobal_init)
3:
  ld(B,S,HEAP)
  mov D,B
  ld(E,R,8)
  plus(E,B)
  mov F,S
  plus(F,SCRIPT_SIZE)
  cmp E,F
  hs Lthrow_limit
  ld(F,R,0)
4:
  cmp D,E
  hs 5f
  byte(g,F,0)
  put(g,D,0)
  plus(D,1)
  plus(F,1)
  jump 4b
5:
  imm(G,0)
  put(g,D,0)
  invoke(Lscan_own)
  leave

// Lazily expose global var and function slots as ordinary data properties.
// An alias stores the address of its slot in the unused setter field.
Lexport_globals:
  entry
  keep(P,R)
  mov R,A
  mov P,B
1:
  cmp R,P
  hs 8f
  ld(A,R,16)
  cmp A,Var
  eq 2f
  cmp A,Function
  ne 7f
2:
  invoke(Lglobal_entry)
  ld(G,R,24)
  plus(G,S)
  ld(A,G,0)
  cmp D,0
  ne 6f
  sealed_object E,C
  ne Lthrow_not_definable
  ld(E,R,8)
  plus(E,B)
  plus(E,1)
  st(E,S,HEAP)
  invoke(Ladd_property)
5:
  imm(E,WRITABLE+ENUMERABLE)
  jump 9f
6:
  ld(E,D,24)
  ld(H,R,16)
  cmp H,Function
  ne 6f
  mov H,E
  mask(H,CONFIG)
  cmp H,0
  ne 5b
6:
  mov H,E
  mask(H,ACCESSOR)
  cmp H,0
  ne 7f
  ld(H,D,16)
  imm(F,Tag)
  cmp A,F
  ne 9f
  st(H,G,0)
9:
  bits(E,GLOBAL_ALIAS)
  st(E,D,24)
  st(G,D,32)
7:
  plus(R,40)
  jump 1b
8:
  take(P,R)
  leave
