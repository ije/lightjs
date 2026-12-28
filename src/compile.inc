// Compile the script at [S,SOURCE] to bytecode.
// In: [S,SOURCE] = source text
// Out: [S,SCRIPT_DESC] = function descriptor (FNDESC_*)
// Clobbers: A, B, C, D, E, F, G, H, T, P
// Preserves: K, J, S, R
Lcompile_script:
  entry
  // BigInt literals use the compact allocation cursor.
  mov A,S
  plus(A,STRINGS)
  ld(B,A,0)
  keep(A,B)
  keep(P,K)
  ld(A,S,SOURCE_COPY)
  keep(J,A)
  imm(A,0)
  st(A,S,ARENA)
  mov A,SP
  st(A,S,COMPILE_FAIL_SP)
  ld(A,S,HEAP)
  st(A,S,SAVED_HEAP)
  ld(A,S,NEXT_NAME)
  st(A,S,SAVED_NAME)
  ld(A,S,SLOTS)
  st(A,S,SAVED_SLOTS)
  imm(A,0)
  st(A,S,EVAL_SITE)
  st(A,S,EVAL_PENDING)
  st(A,S,EVAL_BLOCK)
  st(A,S,EVAL_TARGET)
  st(A,S,EVAL_VARS)
  mov A,S
  imm(B,SCRIPT_BYTES-POOL_SPACE-0x100000)
  ld(C,S,HEAP_START)
  jz(C,1f)
  imm(B,SCRIPT_BYTES-0x100000)
1:
  plus(A,B)
  st(A,S,COMPILE_HEAP_LIMIT)
#ifdef __aarch64__
  adr x9,Linterp_ops_size
  ldp w10,w11,[x9]
  cmp w10,w11
  eq 1f
  brk 2
1:
#endif
  ld(A,S,MODULE_CURRENT)
  jnz(A,1f)
  ld(A,S,MODULE_HOST)
  jz(A,1f)
  ld(B,A,80)
  jz(B,1f)
  // Compile the prelude in its own scope and keep its source for toString.
  ld(P,S,HEAP)
  mov D,P
  ld(H,S,COMPILE_HEAP_LIMIT)
  invoke(Lsource_part)
  cmp D,H
  hs Lcompile_limit
  put(a,D,0)
  plus(D,8)
  mask(D,-8)
  st(D,S,HEAP)
  st(P,S,SOURCE)
  invoke(Lcompile_functions)
  ld(A,S,SCRIPT_DESC)
  st(A,S,PRELUDE_DESC)
  ld(A,S,NEXT_NAME)
  st(A,S,PRELUDE_END)
  ld(A,SP,16)
  st(A,S,SOURCE)
  st(A,S,START)
  imm(A,0)
  st(A,S,SOURCE_COPY)
1:
  invoke(Lcompile_functions)
  ld(A,S,MODULE_HOST)
  jz(A,1f)
  imm(B,0)
  st(B,A,80)
1:
  // The source copy for Function.prototype.toString ends with the script.
  st(P,SP,16)
  take(J,B)
  take(P,K)
  plus(SP,16)
  leave

Lcompile_functions:
  entry
  imm(A,ARENA_SIZE)
  system(js_vm_arena)
  jz(A,Lcompile_limit)
  st(A,S,ARENA)
  mov J,A
  imm(B,NAME_SLOTS)
  invoke(Lcompile_arena_setup)
  mov A,S
  system(js_debug_source)
  ld(P,S,SOURCE)
  invoke(Lparse_program)
  invoke(Lgen_functions)
  ld(A,S,PARSE_FUNCTIONS)
  ld(P,A,FUNC_END)
  ld(A,S,ARENA)
  imm(B,ARENA_SIZE)
  system(js_vm_release)
  imm(A,0)
  st(A,S,ARENA)
  // Compile a literal eval once and share its bytecode across calls.
  ld(R,S,EVAL_PENDING)
  jz(R,2f)
1:
  ld(A,R,-8)
  mov B,R
  invoke(Lcompile_eval)
  ld(B,R,-8)
  jz(B,11f)
  st(A,R,0)
11:
  ld(R,R,-16)
  st(R,S,EVAL_PENDING)
  jnz(R,1b)
2:
  leave
// The stubs Lreject_NAME get here for a text of their own.
Lreject_text:
#ifdef __aarch64__
  stub_text x30
#else
  pop A
  stub_text A
#endif
// In: A = text, P = end of the source it is about, from TOK_START
Lreject_place:
  jump 1f
// Report a syntax error at the current token, with a text that fits its kind.
Lcompile_reject:
  imm(A,0)
1:
  ld(B,S,TOK_START)
  jnz(A,Lcompile_error_place)
  byte(c,B,0)
  addr(A,Ltext_end)
  jz(K,Lcompile_error_place)
  addr(A,Ltext_number_token)
  cmp K,TOK_NUMBER
  eq Lcompile_error_place
  addr(A,Ltext_string_token)
  cmp K,TOK_STRING
  eq Lcompile_error_place
  addr(A,Ltext_template)
  cmp C,96
  eq Lcompile_error_place
  addr(A,Ltext_reserved)
  cmp K,TOK_AWAIT
  eq Lcompile_error_place
  cmp K,TOK_UNSUPPORTED
  ne 2f
  cmp C,101 // enum
  eq Lcompile_error_place
  addr(A,Ltext_escaped)
  jump Lcompile_error_place
2:
  addr(A,Ltext_identifier)
  cmp K,TOK_PRIVATE
  eq Lcompile_error_place
  cmp K,TOK_NAME
  addr(A,Ltext_token)
  ne Lcompile_error_place
  ld(D,S,PARSE_FN)
  ld(D,D,FUNC_FLAGS)
  mask(D,FUNC_FLAG_STRICT)
  ld(C,S,TOK_VALUE)
  ld32(c,C,NAME_STRICT)
  addr(A,Ltext_identifier)
  jz(D,Lcompile_error_place)
  cmp C,3
  ne Lcompile_error_place
  addr(A,Ltext_strict_reserved)
// In: A = text, B = start and P = end of the source it is about
Lcompile_error_place:
  st(A,S,SYNTAX_MESSAGE)
  ld(C,S,SOURCE)
  st(C,S,SYNTAX_TEXT)
  minus(B,C)
  st(B,S,SYNTAX_AT)
  mov B,P
  minus(B,C)
  st(B,S,SYNTAX_END)
  imm(R,-1)
  jump Lcompile_abort
Lcompile_deep:
  addr(A,Ltext_stack)
  jump 1f
Lcompile_limit:
  addr(A,Ltext_memory)
1:
  st(A,S,SYNTAX_MESSAGE)
  imm(R,RangeErr)
Lcompile_abort:
  ld(A,S,COMPILE_LAZY)
  jnz(A,Lcompile_lazy_fail)
  ld(A,S,EVAL_SITE)
  jz(A,1f)
  ld(A,S,EVAL_PENDING)
  jz(A,Lcompile_eval_fail)
  cmp R,-1
  eq Lcompile_eval_early
  ld(B,S,COMPILE_FAIL_SP)
  ld(B,B,16)
  st(B,S,SOURCE)
  st(B,S,START)
  ld(C,A,-24)
  plus(B,C)
  st(B,S,TOK_START)
  imm(A,0)
  st(A,S,EVAL_SITE)
  st(A,S,EVAL_TARGET)
  st(A,S,EVAL_VARS)
1:
  imm(A,0)
  st(A,S,EVAL_PENDING)
#ifdef LJS_VM_DEBUG
  cmp R,-1
  eq 1f
  // Stop where the bytecode pipeline gave up.
#ifdef __aarch64__
  brk 3
#else
  ud2
#endif
1:
#endif
  ld(A,S,COMPILE_FAIL_SP)
  mov SP,A
  ld(A,S,MODULE_CURRENT)
  jnz(A,2f)
  ld(A,SP,16)
  ld(B,S,SOURCE)
  cmp A,B
  eq 1f
  st(A,S,TOK_START)
1:
  st(A,S,SOURCE)
  st(A,S,START)
  imm(A,0)
  st(A,S,PRELUDE_END)
  st(A,S,PRELUDE_DESC)
  st(A,S,SCRIPT_DESC)
2:
  // The heap is rewound, so forget the keys interned since the start.
  ld(B,S,SAVED_HEAP)
  ld(D,S,HEAP)
  .macro forget_keys table,slots
    mov C,S
    imm(E,\table)
    plus(C,E)
    imm(E,\slots)
1:
    ld(A,C,0)
    cmp A,B
    lo 2f
    cmp A,D
    hs 2f
    imm(A,0)
    st(A,C,0)
2:
    plus(C,8)
    minus(E,1)
    jnz(E,1b)
  .endm
  forget_keys KEY_CACHE,KEY_SLOTS
#ifdef __aarch64__
  mov C,S
  plus_far C,KEY_MORE
  mov x9,KEY_MORE_FIRST
1:
  mov x10,x9
  mov F,0
2:
  ldr A,[C]
  cbz A,3f
  mov F,1
  cmp A,B
  ccmp A,D,2,HS
  hs 3f
  str xzr,[C]
3:
  add C,C,8
  subs x10,x10,1
  ne 2b
  // An empty part is the last one.
  cbz F,4f
  add x9,x9,x9
  cmp x9,KEY_MORE_SLOTS
  lo 1b
4:
#endif
  st(B,S,HEAP)
  ld(A,S,SAVED_NAME)
  st(A,S,NEXT_NAME)
  ld(A,S,SAVED_SLOTS)
  st(A,S,SLOTS)
  ld(A,S,ARENA)
  jz(A,1f)
  imm(B,ARENA_SIZE)
  system(js_vm_release)
1:
  imm(A,0)
  st(A,S,ARENA)
  take(J,B)
  st(B,S,SOURCE_COPY)
  take(P,K)
  take(B,C)
  st(C,B,0)
  ld(A,S,TOK_START)
  st(A,S,START)
  cmp R,-1
  eq Lreport_syntax_error
  jump Lthrow_limit

// In: R = length of the text
// Out: ARENA, J = place for the syntax tree
// Clobbers: A, B, C, D, E, F, G, H, T, K, R
// Preserves: P, S
Lcompile_arena:
  entry
  ld(B,S,REALM_ROOT)
  plus(B,CACHE_PAGE)
  ld(A,B,ARENA_CACHE-CACHE_PAGE)
  jz(A,1f)
  imm(C,0)
  st(C,B,ARENA_CACHE-CACHE_PAGE)
  jump 2f
1:
  imm(A,ARENA_SIZE)
  system(js_vm_arena)
  jz(A,Lcompile_limit)
2:
  st(A,S,ARENA)
  mov J,A
  // Reserve one slot per two source bytes, plus keywords and short
  // names. The table stays at most half full.
  plus(R,256)
  imm(B,512)
  imm(A,NAME_SLOTS)
3:
  cmp B,R
  hs 4f
  shlq(B,1)
  cmp B,A
  lo 3b
4:
  invoke(Lcompile_arena_setup)
  leave

// J = the new arena, B = name table capacity.
Lcompile_arena_setup:
  entry
  mov A,B
  minus(A,1)
  st32(a,S,NAME_MASK)
  mov A,B
  shrq(A,1)
  st32(a,S,NAME_LEFT)
  mov A,J
  imm(C,ARENA_SIZE-ARENA_SCRATCH-ARENA_WIDE-ARENA_RANGES)
  plus(A,C)
  st(A,S,ARENA_END)
  imm(C,ARENA_SCRATCH+ARENA_WIDE)
  plus(A,C)
  st(A,S,GEN_HANDLERS)
  mov A,J
  plus(A,2048)
  st(A,S,GEN_CONSTS)
  plus(J,ARENA_HEAD)
  st(J,S,PARSE_NAMES)
  shlq(B,3)
  plus(J,B)
  imm(A,0)
  st(A,S,PARSE_FN)
  st(A,S,PARSE_SCOPE)
  st(A,S,PARSE_NO_IN)
  st(A,S,PARSE_ARROWS)
  st(A,S,PARSE_COVER)
  st(A,S,PARSE_METHOD)
  st(A,S,PARSE_SKELETON)
  invoke(Llex_keywords)
  leave

// Restore the state of the script after an eval compilation.
.macro compile_eval_restore
  imm(A,0)
  st(A,S,ARENA)
  st(A,S,EVAL_BLOCK)
  st(A,S,EVAL_POS)
  st(A,S,EVAL_END)
  st(A,S,EVAL_TEXT)
  st(A,S,EVAL_TEXT_END)
  st(A,S,EVAL_SITE)
  st(A,S,EVAL_TARGET)
  st(A,S,EVAL_VARS)
  take(C,D)
  st(C,S,SOURCE)
  st(D,S,SCRIPT_DESC)
  take(J,C)
  st(C,S,SOURCE_COPY)
.endm

#include "parser_errors.inc"
#include "compile_global.inc"
#include "compile_lazy.inc"
#include "compile_eval.inc"

// A syntax error found by a runtime helper while compiling.
Lcompile_syntax_error:
  ld(B,S,ARENA)
  jnz(B,Lreject_illegal)
  st(B,S,SYNTAX_TEXT)
  addr(A,Ltext_illegal)
  st(A,S,SYNTAX_MESSAGE)
  jump Lreport_syntax_error

// Throw the last syntax error.
Lraise_syntax:
  invoke(Lsyntax_message)
  imm(B,SyntaxErr)
  invoke(Lmake_error)
  invoke(Lstack_syntax)
  jump Lraise

// A = bytes, a multiple of 8. Returns cleared compile heap memory in A.
Lgen_heap:
  ld(D,S,EVAL_BLOCK)
  jnz(D,Lgen_eval_heap)
  mov C,A
  ld(A,S,HEAP)
  plus(A,7)
  mask(A,-8)
  mov B,A
  plus(B,C)
  ld(D,S,COMPILE_HEAP_LIMIT)
  cmp B,D
  hs Lcompile_limit
  st(B,S,HEAP)
  imm(D,0)
  mov E,A
1:
  st(D,E,0)
  plus(E,8)
  cmp E,B
  lo 1b
  ret

// Keep a cell that only the syntax tree refers to. The collector doesn't
// scan the arena. Cells of a compiled script are in the linear heap.
// In: A = tagged or raw cell
// Out: A unchanged
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lgen_keep:
  ld(B,S,EVAL_BLOCK)
  jz(B,1f)
  entry
  keep(A,A)
  imm(A,8)
  invoke(Lgen_heap)
  mov B,A
  take(A,C)
  st(A,B,0)
  leave
1:
  ret

// In: C = bytes
// Out: C = cleared cell, B = its end
// Clobbers: D, E
Lgen_block:
  entry
  mov B,C
  invoke(Lallocate_cell)
  plus(B,C)
  // If the pool is full, the linear heap may still hold old run data.
  ld(D,S,POOL_START)
  cmp C,D
  lo 1f
  ld(D,S,POOL_MARK)
  cmp C,D
  lo 3f
1:
  mov D,C
  imm(E,0)
2:
  st(E,D,0)
  plus(D,8)
  cmp D,B
  lo 2b
3:
  leave

// Link a compilation's closure blocks both ways. A frame or JIT slot can
// keep any one of them alive, and unaligned bytecode operands are missed
// by the collector's aligned scan.
Lgen_eval_heap:
  ld(B,S,EVAL_POS)
  mov C,B
  plus(C,A)
  ld(D,S,EVAL_END)
  cmp C,D
  hi 1f
  st(C,S,EVAL_POS)
  mov A,B
  ret
1:
  entry
  mov C,A
  plus(C,24)
  ld(B,S,EVAL_BLOCK)
  cmp B,-1
  eq 11f
  cmp C,EVAL_SHARED
  ls 12f
  // Larger code gets a cell before the current block, which stays in use.
  invoke(Lgen_block)
  ld(D,S,EVAL_BLOCK)
  ld(E,D,0)
  st(E,C,0)
  st(D,C,8)
  st(C,D,0)
  jz(E,10f)
  st(C,E,8)
10:
  mov A,C
  plus(A,16)
  leave
11:
  cmp C,4096
  hs 2f
  // A short expression and its descriptor usually fit in 512 bytes.
  cmp C,128
  hi 12f
  imm(C,512)
  jump 2f
12:
  imm(C,4096)
2:
  invoke(Lgen_block)
  // The collector would take the address behind the block for the next cell.
  minus(B,8)
  st(B,S,EVAL_END)
  ld(D,S,EVAL_BLOCK)
  st(C,S,EVAL_BLOCK)
  cmp D,-1
  eq 3f
  st(C,D,8)
  st(D,C,0)
3:
  plus(C,16)
  plus(A,C)
  st(A,S,EVAL_POS)
  mov A,C
  leave
