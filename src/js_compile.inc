.globl ext(js_compile)
ext(js_compile):
  start_engine
  ld(P,S,SOURCE)
  mov A,S
  plus_far A,SYMBOLS
  st(A,S,NEXT_NAME)
  mov A,S
  plus(A,STRINGS)
  // The compact cursors live outside the header saved by dynamic eval.
  mov B,A
  plus(B,16)
  st(B,A,0)
  mov A,S
  plus_far A,COMPILED_START
  st(A,S,HEAP)
  invoke(Lresult_shape)
  invoke(Lcompile_script)
#ifdef __aarch64__
  adr A,Lappend_string
  str A,[S,APPEND_CALL]
  adr A,Lbinary
  str A,[S,BINARY]
  adr A,Lunary_code
  str A,[S,UNARY]
  adr A,Lset_index_value
  str A,[S,SET_INDEX]
  adr A,Linterp_dispatch
  str A,[S,RT_DISPATCH]
  adr A,Linterp_return
  str A,[S,RT_RETURN]
  adr A,Linterp_jit_call
  str A,[S,RT_CALL]
  adr A,Linterp_jit_forward
  str A,[S,RT_FORWARD]
  adr A,Linterp_jit_get
  str A,[S,RT_GET]
  adr A,Linterp_jit_set
  str A,[S,RT_SET]
  adr A,Linterp_get_mega
  str A,[S,RT_MEGA]
  adr A,Linterp_deopt
  str A,[S,RT_DEOPT]
  adr A,Linterp_loop_end
  str A,[S,RT_LEAVE]
  adr A,Linterp_stop
  str A,[S,RT_STOP]
  adr A,Linterp_jit_tail
  str A,[S,RT_TAIL]
  adr A,Linterp_deep
  str A,[S,RT_DEEP]
  adr A,Linterp_opt_tier
  str A,[S,RT_OPT]
  adr A,Linterp_blame
  str A,[S,RT_BLAME]
  adr A,Linterp_resume_inline
  str A,[S,RT_RESUME]
  adr A,Linterp_retire
  str A,[S,RT_RETIRE]
  adr A,Lopt_stub_alloc
  str A,[S,RT_ALLOC]
  adr A,Lopt_stub_replan
  str A,[S,RT_REPLAN]
#ifdef YOUNG_BYTES
  adr A,Lopt_stub_young_cell
  str A,[S,RT_YOUNG]
#endif
  adr A,Lopt_stub_grow
  str A,[S,RT_GROW]
  adr A,Larray_ints
  str A,[S,RT_INTS]
  adr A,Larray_doubles
  str A,[S,RT_DOUBLES]
  adr A,Larray_methods
  str A,[S,RT_ARRAY]
  adr A,Linterp_jit_enter
  str A,[S,RT_ENTER]
  adr A,Linterp_jit_new
  str A,[S,RT_THIS]
  adr A,Linterp_refresh_plan
  str A,[S,RT_PLAN]
  adr A,Linterp_instance
  str A,[S,RT_INSTANCE]
#elif !defined(LJS_VM_NOJIT)
  call Ljit_table_init
#endif
  jump Lcompile_modules

// A prelude can define configurable globals before the main script declares them.
Lscript_globals:
  entry
  imm(A,0)
  st(A,S,GLOBAL_END)
  ld(A,S,PRELUDE_END)
  ld(B,S,NEXT_NAME)
  imm(D,2)
  invoke(Lcheck_globals)
  ld(A,S,GLOBAL_THIS+8)
  cmp A,GlobalThis
  eq 1f
  ld(A,S,PRELUDE_END)
  ld(B,S,NEXT_NAME)
  invoke(Lexport_globals)
1:
  imm(A,Tag)
  st(A,S,COMPLETION)
  leave

Lcompile_modules:
  ld(A,S,MODULE_HOST)
  cmp A,0
  eq 1f
  ld(B,A,24)
  cmp B,0
  eq 2f
  invoke(Lcompile_host_module)
2:
  ld(A,S,MODULE_HOST)
  ld(B,S,MODULE_ROOT)
  st(B,A,32)
  ld(B,S,MODULE_LAST)
  st(B,A,40)
  ld(B,S,SLOTS)
  st(B,A,48)
1:
  ld(A,S,HEAP)
  // Nested functions share one source copy.
  ld(B,S,SOURCE_COPY)
  cmp B,0
  eq 3f
  st(A,S,SOURCE_COPY)
  mov C,P
  minus(C,B)
  mov R,A
  plus(R,C)
  mov D,S
  plus(D,SCRIPT_SIZE)
  cmp R,D
  hs Lthrow_limit
  system(memcpy)
  // The parser reads the token behind a waiting function.
  imm(B,0)
  put(b,R,0)
  mov A,R
  plus(A,1)
3:
  st(A,S,HEAP)
  mov B,S
  plus_far B,SYMBOLS
  ld(C,S,NEXT_NAME)
  invoke(Lown_symbols)
  mov D,A
  minus(D,S)
  imm(B,SCRIPT_BYTES-POOL_SPACE-NAME_AREA_BYTES)
  cmp D,B
  hs Lthrow_limit
  // The estimate for waiting functions is too high. Leave half of the
  // space for the linear heap.
  plus(A,7)
  mask(A,-8)
  minus(B,D)
  shrq(B,4)
  shlq(B,3)
  ld(C,S,LAZY_END)
  cmp C,B
  ls 4f
  mov C,B
4:
  st(A,S,LAZY_START)
  st(A,S,LAZY_NEXT)
  plus(A,C)
  // The pool and its tables start on a page.
  imm(C,PAGE_MAX-1)
  plus(A,C)
  mask(A,-PAGE_MAX)
  st(A,S,LAZY_END)
#ifdef __aarch64__
  str A,[S,NAME_AREA]
  add B,A,NAME_AREA_NEXT
  add C,B,24
  stp C,xzr,[B]
  add A,A,NAME_AREA_BYTES
  str A,[B,16]
#else
  lea B,[A+8]
  mov [A],B
#endif
  plus(A,FUSE_BYTES)
  st(A,S,HEAP_START)
  mov B,S
  plus(B,STRINGS)
  ld(A,B,0)
  st(A,B,8)
  jump Lok
