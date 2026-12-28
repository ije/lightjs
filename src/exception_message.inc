// Messages of the errors that the engine raises.
//
// A site that throws branches to Lthrow_NAME, the stub of a row in
// exception_text.inc. Its return address selects the text, so the site needs no
// code of its own. The parser branches to Lreject_NAME in the same way.
//
// Two characters in a text stand for a value: the kind, and the register that
// had the value at the site. A, B, C and so on are the names in asm_*.inc.
#define TEXT_VALUE    1  // any value
#define TEXT_SUBJECT  2  // the expression that gave a value, see Lerror_subject
#define TEXT_OPERAND  3  // type and value, as V8 prints the argument of a built-in function
#define TEXT_KEY      4  // raw string or tagged symbol
#define TEXT_METHOD   5  // name of a function, or of a native one from its id without
                         // Tag, and without NativeRef for a lower-case letter
#define TEXT_INTEGER  6  // raw integer
#define TEXT_SOURCE   7  // source text of SYNTAX_AT, without a register
#define TEXT_TYPE     8  // result of typeof
#define TEXT_PART     9  // part of a text, by its letter
#define TEXT_KINDS    10
#define TEXT_CUT      200  // most bytes of one value
#define TEXT_ROOM     1024
#define TEXT_R        136
#define TEXT_SAVED    160  // the registers from A to T, eight bytes for each letter

.macro stub routine
#ifdef __aarch64__
  nop
#endif
  invoke(\routine)
.endm
.macro texts class
Lthrow_\class\()_texts:
.endm
.macro text name,string
Lthrow_\name:
#ifdef __aarch64__
  // A helper without a frame has its return address only here. See stack.c.
  str x30,[sp,-16]!
#endif
  invoke(Lthrow_text)
.endm
.macro reject name,string
Lreject_\name: stub Lreject_text
.endm
.macro named name,string
Lreject_\name: stub Lreject_named
.endm
.macro placed name,string
Lreject_\name: stub Lreject_placed
.endm
.macro regexp name,string
Lregexp_bad_\name: stub Lregexp_reject
.endm
Lthrow_stubs:
#include "exception_text.inc"
.purgem texts
.purgem text
.purgem reject
.purgem named
.purgem placed
.purgem regexp
.macro texts class
.endm
.macro text name,string
Ltext_\name: .asciz "\string"
.endm
.macro reject name,string
Ltext_\name: .asciz "\string"
.endm
.macro named name,string
Ltext_\name: .asciz "\string"
.endm
.macro placed name,string
Ltext_\name: .asciz "\string"
.endm
.macro regexp name,string
Ltext_bad_\name: .asciz "\11A\string"
.endm
Ltexts:
#include "exception_text.inc"
.p2align 2

Lthrow_syntax_error:
  // A shared helper can report an early error while compiling an eval.
  jump Lcompile_syntax_error
Lcall_overflow:
Lthrow_stack:
  // A helper of the compiler can fail too.
  ld(A,S,ARENA)
  jnz(A,Lcompile_deep)
  addr(P,Ltext_stack)
  jump Lraise_limit
Lthrow_limit:
  ld(A,S,ARENA)
  jnz(A,Lcompile_limit)
  addr(P,Ltext_memory)
  jump Lraise_limit

Lthrow_text:
  minus(SP,TEXT_SAVED)
  st(A,SP,0)
  st(B,SP,8)
  st(C,SP,16)
  st(D,SP,24)
  st(E,SP,32)
  st(F,SP,40)
  st(G,SP,48)
  st(H,SP,56)
  st(J,SP,72)
  st(K,SP,80)
  st(P,SP,120)
  st(R,SP,TEXT_R)
  st(T,SP,152)
#ifdef __aarch64__
  mov D,x30
#else
  mov D,[SP+TEXT_SAVED]
#endif
  stub_text D
  // The return address of the last stub of a class can be the next label.
  imm(P,TypeErr)
  addr(C,Lthrow_range_texts)
  cmp D,C
  ls 1f
  imm(P,RangeErr)
  addr(C,Lthrow_syntax_texts)
  cmp D,C
  ls 2f
  imm(P,SyntaxErr)
  addr(C,Lthrow_reference_texts)
  cmp D,C
  ls 2f
  imm(P,RefErr)
1:
  // Without a handler, the status of the run tells these two classes.
  ld(C,S,HANDLER)
  jnz(C,2f)
  entry_frame C,D,3f
2:
  mov B,SP
#ifndef __aarch64__
  and SP,-16
#endif
  invoke(Lerror_message)
  mov B,P
  invoke(Lmake_error)
  invoke(Ldebug_throw)
  imm(T,0)
  cmp P,TypeErr
  eq 1f
  cmp P,RefErr
  ne Lraise_status
  plus(T,1)
1:
  minus(T,5)
  jump Lraise_status
3:
  imm(A,-5)
  cmp P,TypeErr
  eq Lexit
  imm(A,-4)
  jump Lexit

// In: A = text, B = registers at the site, see TEXT_SAVED
// Out: A = raw message
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lerror_message:
  mov C,A
1:
  byte(d,C,0)
  jz(D,9f)
  plus(C,1)
  cmp D,TEXT_KINDS
  hs 1b
  entry
  keep(P,J)
  mov J,B
  mov R,A
  imm(D,0)
  st(D,S,ERROR_REST)
  minus(SP,TEXT_ROOM)
  mov P,SP
2:
  byte(c,R,0)
  plus(R,1)
  cmp C,TEXT_KINDS
  lo 3f
  put(c,P,0)
  plus(P,1)
  jump 2b
3:
  jz(C,4f)
  addr(D,2b)
#ifdef __aarch64__
  mov x30,D
#else
  push D
#endif
  cmp C,TEXT_SOURCE
  eq Ltext_source
  // The letter of the register follows.
  byte(b,R,0)
  plus(R,1)
  mask(B,31)
  minus(B,1)
  cmp C,TEXT_PART
  eq Ltext_part
  shlq(B,3)
  plus(B,J)
  ld(A,B,0)
  cmp C,TEXT_SUBJECT
  eq Lerror_subject
  lo Ltext_value
  cmp C,TEXT_KEY
  eq Ltext_key
  lo Ltext_operand
  cmp C,TEXT_METHOD
  eq Ltext_method
  cmp C,TEXT_TYPE
  eq Ltext_type
#ifdef __aarch64__
  scvtf d0,A
  fmov A,d0
#else
  to_double A
#endif
  jump Ltext_value
4:
  ld(D,S,ERROR_REST)
  st(C,S,ERROR_REST)
  mov R,D
  jnz(D,2b)
  put(c,P,0)
  mov C,P
  mov B,SP
  minus(C,B)
  plus(C,1)
  invoke(Lerror_copy)
  plus(SP,TEXT_ROOM)
  take(P,J)
  leave
9:
  ret

// Out: A = raw message of the last syntax error
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lsyntax_message:
  entry
  minus(SP,TEXT_SAVED)
  mov B,SP
  ld(A,S,SYNTAX_REQUEST)
  st(A,B,0)
  ld(A,S,SYNTAX_NAME)
  st(A,B,8)
  ld(A,S,SYNTAX_MESSAGE)
  invoke(Lerror_message)
  plus(SP,TEXT_SAVED)
  leave

// Move a message from the stack to the heap.
// In: B = text, C = its size with the NUL
// Out: A = raw string
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lerror_copy:
  ld(A,S,POOL_START)
  jnz(A,2f)
  // The first script failed to compile.
  entry
  mov A,S
  system(js_stack_keep)
  leave
2:
  entry
  mov R,B
  invoke(Lallocate_cell)
  mov D,C
1:
  byte(a,R,0)
  put(a,D,0)
  plus(R,1)
  plus(D,1)
  jnz(A,1b)
  mov A,C
  leave

// Print the source expression whose value a message is about, such as a.b in
// "a.b is not a function". Without one, V8 prints the type and the value.
// Lthrow_NAME of the interpreter and the JIT gets here with TEXT_SUBJECT. The
// built-in functions print their arguments with TEXT_OPERAND or TEXT_VALUE.
// In: A = the value, J = registers at the site (TEXT_SAVED), K = frame,
//   P = output
// Out: P after the text. Print with Ltext_add
// Clobbers: A, B, C, D, E, F, G, H, T
// Preserves: K, J, S, R
Lerror_subject:
  entry
  mov R,A
  // The value that is not iterable is in A.
  mov F,B
  minus(F,J)
  mov B,SP
  mov C,P
  imm(D,TEXT_CUT)
  imm(E,0)
  jnz(F,1f)
  imm(E,1)
1:
  tagged F,ArrayHole
  cmp A,F
  ne 1f
  imm(E,2)
1:
  mov A,S
  system(js_stack_subject)
  jz(A,2f)
  plus(P,A)
  leave
2:
  mov A,R
  tagged B,ArrayHole
  cmp A,B
  addr(A,Lunnamed_text)
  eq Ltext_last
  mov A,R
  invoke(Ltext_operand)
  leave

// The type, then a string in quotes or another primitive.
Ltext_operand:
  entry
  mov R,A
  invoke(Ltext_type)
  imm(B,StrTag)
  cmp R,B
  lo 1f
  imm(B,ArrTag)
  cmp R,B
  hs 9f
  imm(B,0x2220)
  st16(b,P,0)
  plus(P,2)
  mov A,R
  invoke(Ltext_value)
  imm(B,34)
  put(b,P,0)
  plus(P,1)
  leave
1:
  tagged B,1
  cmp R,B
  eq 2f
  plus(B,2)
  cmp R,B
  hi 9f
  minus(B,3)
  cmp R,B
  eq 9f
2:
  imm(B,32)
  put(b,P,0)
  plus(P,1)
  mov A,R
  invoke(Ltext_value)
9:
  leave

// The result of typeof.
Ltext_type:
  entry
  invoke(Ltype_index)
  shlq(B,TYPE_NAME_SHIFT)
  addr(A,Ltype_names)
  plus(A,B)
  jump Ltext_last

// The name of a native method. A getter has the prefix elsewhere.
Ltext_method:
  imm(B,FnTag)
  cmp A,B
  hs Ltext_name
  byte(c,R,-1)
  mask(C,32)
  shlq(C,5)
  plus(A,C)
  tagged B,0
  plus(A,B)
  jump Ltext_name

// B = number of the part. It cannot have parts itself.
Ltext_part:
  st(R,S,ERROR_REST)
  addr(G,Ltext_parts)
1:
  mov R,G
  jz(B,2f)
  minus(B,1)
#ifdef __aarch64__
  stp x29,x30,[SP,-16]!
  bl Lskip_name
  ldp x29,x30,[SP],16
#else
  call Lskip_name
#endif
  jump 1b
2:
  ret
Ltext_parts:
  .asciz "Invalid regular expression: \7: "
  .asciz "' on proxy: trap returned "
  .asciz " called on incompatible receiver \1A"
  .asciz " for property '\1P'"
  .asciz " proxy target"
  .asciz " requires that 'this' be a "
  .asciz ".prototype."
  .asciz " is not "
  .asciz "Invalid "
  .asciz "Cannot "
  .asciz " must be "
  .asciz " property "
  .asciz " constructor"
  .asciz " function"
  .asciz " not "
  .asciz " the "
  .asciz "-configurable"
  .asciz "object"
  .asciz "argument"
  .asciz "nexpected "
  .asciz "extensible"
  .asciz " value"
  .asciz "ArrayBuffer"
  .asciz "typed array"
  .asciz " expression"
  .asciz " parameter"
.p2align 2

// The part of the source that a syntax error is about.
Ltext_source:
  ld(A,S,SYNTAX_TEXT)
  ld(B,S,SYNTAX_AT)
  ld(C,S,SYNTAX_END)
  cmp C,-1
  eq 1f
  minus(C,B)
  plus(A,B)
  jump Ltext_add
1:
  // K = state of the RegExp constructor
  entry
  imm(R,47)
  put(r,P,0)
  plus(P,1)
  ld(A,K,24)
  untag A
  invoke(Ltext_put)
  put(r,P,0)
  plus(P,1)
  ld(A,K,48)
  untag A
  jump Ltext_last

// The name of the function in A, or nothing.
Ltext_name:
  entry
  imm(B,FnTag)
  cmp A,B
  hs 1f
  invoke(Lcallable)
  ne 9f
  mov C,A
  invoke(Lnative_object)
  untag C
  ld(A,C,48)
  jz(A,9f)
  jump Ltext_last
1:
  mov R,A
  untag A
  ld(A,A,8)
  addr(B,Lproxy_marker)
  cmp A,B
  eq 9f
  mov B,S
  plus(B,REVOKER)
  cmp A,B
  eq 9f
  ld(A,A,FN_NAME)
  jz(A,2f)
  byte(b,A,0)
  jnz(B,Ltext_last)
2:
  // A class has its name in a property only.
  mov A,R
  addr(B,Lname_key)
  invoke(Ltext_field)
  imm(B,StrTag)
  cmp A,B
  lo 9f
  imm(B,ArrTag)
  cmp A,B
  hs 9f
  invoke(Ltext_value)
9:
  leave

// Print a value like V8 does without calling user code.
// In: A = value, P = output
// Out: P after the text
// Clobbers: A, B, C, D, E, F, G, H, T
// Preserves: K, J, S, R
Ltext_value:
  entry
  mov R,A
  imm(B,Tag)
  cmp A,B
  lo 1f
  imm(B,StrTag)
  cmp A,B
  lo 2f
  imm(B,ArrTag)
  cmp A,B
  lo Ltext_string
  imm(B,ErrorTag)
  cmp A,B
  addr(A,Larray_text)
  lo Ltext_last
  imm(B,ObjTag)
  cmp R,B
  mov A,R
  lo 3f
  imm(B,BoxTag)
  cmp A,B
  lo Ltext_object
  imm(B,FnTag)
  cmp A,B
  lo Ltext_box
  // The source of a function.
  untag A
  ld(A,A,8)
  addr(B,Lproxy_marker)
  cmp A,B
  eq 11f
  mov B,S
  plus(B,REVOKER)
  cmp A,B
  eq 11f
  ld(C,A,FLAGS)
  mask(C,BOUND)
  jnz(C,11f)
  ld(C,A,FN_SIZE)
  jz(C,11f)
  ld(A,A,FN_START)
  imm(B,StrTag)
  cmp A,B
  hs 12f
  plus_at A,S,SOURCE_COPY
12:
  untag A
  invoke(Ltext_add)
  leave
11:
  addr(A,Lnative_source)
  jump Ltext_last
1:
  mov A,P
  mov B,R
  invoke(Lwrite_number)
  minus(A,1)
  mov P,A
  leave
2:
  invoke(Lis_symbol)
  eq Ltext_symbol
  if_private A,B,4f
  big_test A,B
  eq 3f
  invoke(Lcallable)
  ne 21f
  addr(A,Lnative_source)
  imm(C,9)
  invoke(Ltext_add)
  mov A,R
  invoke(Ltext_name)
  addr(A,Lnative_source+9)
  jump Ltext_last
21:
  // Some global objects are immediates too.
  tagged B,3
  cmp A,B
  addr(A,Lplain_text)
  hi Ltext_last
  mov A,R
3:
  invoke(Lto_text)
  jump Ltext_last
4:
  // The description of a private name.
  invoke(Lsymbol_description)
  invoke(Ltext_value)
  leave
Ltext_last:
  invoke(Ltext_put)
  leave
Lunnamed_text: .asciz "variable"
Lplain_text: .asciz "#<Object>"
Lplain_open: .asciz "#<"
Lplain_close: .asciz ">"
.p2align 2

Ltext_symbol:
  addr(A,Lsymbol_open)
  invoke(Ltext_put)
  mov A,R
  invoke(Lsymbol_description)
  imm(B,Tag)
  cmp A,B
  eq 1f
  invoke(Ltext_value)
1:
  addr(A,Lsymbol_close)
  jump Ltext_last

// A long rope starts with the text of its left part.
Ltext_string:
  if_rope A,1f
  untag A
  jump Ltext_last
1:
  mov B,A
  rope_node B
  ld32(c,B,STR_COUNTS)
  cmp C,0x10000
  lo 2f
  ld(C,B,STR_LEFT)
  cmp C,0
  gev 2f
  mov A,C
  if_rope C,1b
2:
  invoke(Lflatten)
  untag A
  jump Ltext_last

Lbox_types:
  .irp name,,Object,Boolean,Number,String,Function,Symbol,BigInt
    .asciz "\name"
    .balign 8
  .endr
Ltext_box:
  untag A
  ld(A,A,BOX_VALUE)
  invoke(Ltype_index)
  addr(A,Lbox_types)
  shlq(B,3)
  plus(A,B)
  mov R,A
  addr(A,Lclass_open)
  invoke(Ltext_put)
  mov A,R
  imm(C,8)
  invoke(Ltext_add)
  addr(A,Lclass_close)
  jump Ltext_last

// An error prints as in its toString. An object with the toString of
// Object.prototype has the name of its constructor.
Ltext_object:
  if_proxy A,B,C,3f
  addr(B,Lstring_key)
  invoke(Ltext_field)
  tagged B,NativeRef+ErrorString
  cmp A,B
  eq 4f
  tagged B,NativeObjectText
  cmp A,B
  ne 2f
  mov A,R
  addr(B,Lconstructor_key)
  invoke(Ltext_field)
  invoke(Lcallable)
  ne 2f
  keep(P,A)
  addr(A,Lplain_open)
  invoke(Ltext_put)
  ld(A,SP,8)
  keep(P,P)
  invoke(Ltext_name)
  take(A,B)
  cmp A,P
  take(B,A)
  addr(A,Lplain_close)
  ne Ltext_last
  mov P,B
2:
  // [object Tag]
  addr(A,Lclass_open)
  invoke(Ltext_put)
  mov A,R
  literal Tag+ToStringTagSymbol
  mov B,A
  mov A,R
  invoke(Ltext_field)
  imm(B,StrTag)
  cmp A,B
  lo 21f
  imm(B,ArrTag)
  cmp A,B
  hs 21f
  invoke(Ltext_value)
  addr(A,Lclass_close)
  jump Ltext_last
21:
  untag R
  ld(B,R,8)
  addr(A,Ldate_text+8)
  cmp B,DateCtor
  eq Ltext_last
  addr(A,Lregexp_tag+8)
  cmp B,RegExpCtor
  eq Ltext_last
  addr(A,Largs_text+8)
  cmp B,Arguments
  eq Ltext_last
  addr(A,Lobject_text+8)
  jump Ltext_last
3:
  addr(A,Lplain_text)
  jump Ltext_last
4:
  mov A,R
  addr(B,Lname_key)
  invoke(Ltext_field)
  imm(B,Tag)
  cmp A,B
  addr(B,Lerror_type)
  ne 41f
  imm(A,StrTag)
  bits(A,B)
41:
  invoke(Ltext_primitive)
  mov A,R
  addr(B,Lmessage_key)
  invoke(Ltext_field)
  imm(B,Tag)
  cmp A,B
  eq 9f
  imm(B,0x203a)
  st16(b,P,0)
  plus(P,2)
  mov R,P
  invoke(Ltext_primitive)
  // No separator before an empty message.
  cmp P,R
  ne 9f
  minus(P,2)
9:
  leave
// The fields of an error can refer to the error.
Ltext_primitive:
  imm(B,ArrTag)
  cmp A,B
  lo Ltext_value
  addr(A,Lplain_text)
  jump Ltext_put

// Read a data property without calling user code.
// In: A = value, B = raw string or tagged symbol
// Out: A = the property, or undefined
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Ltext_field:
  entry
  mov C,A
  invoke(Ltext_find)
  imm(A,Tag)
  cmp D,1
  ls 1f
  ld(B,D,PROP_FLAGS)
  mask(B,ACCESSOR)
  jnz(B,1f)
  ld(A,D,PROP_VALUE)
1:
  leave

// Find a property of an ordinary object and its prototypes.
// In: B = raw key or tagged key, C = object
// Out: D = property, 0 without one, or 1 if a proxy knows
// Clobbers: B, C, E, F, G, H, T
// Preserves: A, P, K, J, S, R
Ltext_find:
  entry
  mov R,C
1:
  imm(F,ObjTag)
  cmp C,F
  lo 9f
  if_proxy C,F,G,8f
  mov F,C
  untag F
  ld(F,F,OBJ_KIND)
  cmp F,DeferredMarker
  eq 8f
  imm(F,Tag)
  cmp B,F
  hs 2f
  imm(F,StrTag)
  bits(B,F)
2:
  invoke(Lfind_own)
  jnz(D,3f)
  ld(C,C,PROTO)
  jump 1b
8:
  imm(D,1)
  jump 3f
9:
  imm(D,0)
3:
  mov C,R
  leave

// A property key.
Ltext_key:
  imm(B,Tag)
  cmp A,B
  hs Ltext_value
// Print the raw string in A.
Ltext_put:
  imm(C,-1)
// Append to a message. Cut long text before a character.
// In: A = text, C = its size, unless a NUL comes first, P = output
// Out: P after the text
// Clobbers: A, B, C, D
// Preserves: E, F, G, H, T, K, J, S, R
Ltext_add:
  mov D,P
  plus(D,TEXT_CUT)
1:
  jz(C,9f)
  byte(b,A,0)
  jz(B,9f)
  cmp P,D
  hs 2f
  put(b,P,0)
  plus(P,1)
  plus(A,1)
  minus(C,1)
  jump 1b
2:
  mask(B,192)
  cmp B,128
  ne 3f
  minus(P,1)
  byte(b,P,0)
  jump 2b
3:
  imm(B,0x2e2e)
  st16(b,P,0)
  put(b,P,2)
  plus(P,3)
9:
  ret
