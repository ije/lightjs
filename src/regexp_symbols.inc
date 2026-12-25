Lregexp_iter_tag: .asciz "RegExp String Iterator"
Lregexp_sticky: .asciz "y"
.p2align 2

Lregexp_check_object:
  imm(T,ArrTag)
  cmp A,T
  hs 1f
  entry
  invoke(Lcallable)
  ne Lthrow_type_error
  leave
1:
  ret

// Use ordinary Get for user-visible operations, including proxy traps.
Lregexp_get:
  mov C,A
  imm(A,StrTag)
  bits(A,B)
  mov B,C
  imm(C,At)
  jump Lbinary

Lregexp_read_index:
  entry
  addr(B,Lregexp_last_key)
  invoke(Lregexp_get)
  invoke(Lto_number)
  imm(T,0x7ff0000000000000)
  cmp A,T
  hi 1f
  imm(T,0x4340)
  shlq(T,48)
  cmp A,T
  lo 2f
  imm(A,1)
  shlq(A,53)
  minus(A,1)
  leave
1:
  imm(A,0)
  leave
2:
  invoke(Ldate_integer)
  leave

Lregexp_write_index:
#ifdef __aarch64__
  regexp_is C,D,E,1f
  ldr D,[D,40]
  ldr E,[D,24]
  tst E,WRITABLE
  eq Lthrow_type_error
  str A,[D,16]
  ret
1:
#endif
  entry
  string_key Lregexp_last_key
  invoke(Lset_index_value)
  cmp D,-1
  eq Lthrow_type_error
  leave

// RegExpExec takes the receiver in A and the subject in B.
Lregexp_exec_callback:
  entry
  keep(A,B)
  addr(B,Lregexp_exec_key)
  invoke(Lregexp_get)
  take(B,E)
  invoke(Lregexp_exec_with)
  leave
Lregexp_exec_with:
  entry
  tagged C,NativeRef+RegExpExec
  cmp A,C
  eq 1f
  invoke(Lcallable)
  ne 1f
  keep(A,B)
  keep(E,E)
  mov B,SP
  imm(A,1)
  invoke(Ldispatch)
  plus(SP,32)
  tagged B,1
  cmp A,B
  eq 2f
  invoke(Lregexp_check_object)
2:
  leave
1:
  regexp_is B,C,D,Lthrow_type_error
  mov A,E
  imm(C,RegExpExec)
  invoke(Lregexp_run)
  leave

Lregexp_result_text:
  entry
  mov B,A
  imm(A,0)
  imm(C,At)
  invoke(Lbinary)
  imm(C,Template)
  invoke(Lunary)
  leave

// A zero-length match must still consume a full code point in u/v mode.
Lregexp_advance_empty:
  entry
  mov R,A
  keep(B,C)
  invoke(Lregexp_read_index)
  take(B,C)
  mask(C,REGEXP_U+REGEXP_V)
  plus(A,1)
  cmp C,0
  eq 1f
  keep(A,R)
  mov A,B
  invoke(Lstring_shared)
  release_units A,D
  take(C,R)
  mov D,A
  mov A,C
  invoke(Lregexp_advance_point)
1:
  invoke(Ldate_number)
  mov C,R
  invoke(Lregexp_write_index)
  leave
Lregexp_advance_point:
  cmp A,B
  hs 1f
  mov C,A
  shlq(C,1)
  plus(D,C)
  regexp_pair 1f
  plus(A,1)
1:
  ret

Lregexp_species:
  entry
  addr(B,Lconstructor_key)
  invoke(Lregexp_get)
  imm(B,Tag)
  cmp A,B
  eq 1f
  invoke(Lregexp_check_object)
  mov B,A
  literal Tag+IteratorSymbol+2
  imm(C,At)
  invoke(Lbinary)
  imm(B,Tag)
  mov D,A
  minus(D,B)
  cmp D,1
  ls 1f
  invoke(Lrequire_ctor)
  leave
1:
  literal Tag+NativeRef+RegExpCtor
  leave

// In: A = value
// Out: B = regular expression and C = its flags if every flag getter still
// has its built-in meaning, else B = 0
// Clobbers: D, E, F, G
// Preserves: A, H, T, P, K, J, S, R
Lregexp_plain_flags:
  // The flag getters have no setters. Deletion or redefinition on the
  // prototype invalidates the slots. Reload writable methods at use.
  imm(B,ObjTag)
  xorq(B,A)
  mov C,B
  minus(C,S)
  cmp C,SCRIPT_SIZE
  hs 5f
  ld(D,B,OBJ_KIND)
  cmp D,RegExpCtor
  ne 5f
  ld(C,B,OBJ_HEAD)
  ld(D,B,40)
  cmp C,D
  ne 5f
  mov F,S
  plus(F,REGEXP_PROTO)
  tag_object G,F
  ld(E,B,PROTO)
  cmp E,G
  ne 5f
  ld(D,S,REGEXP_EXEC_SLOT)
  jz(D,5f)
  ld(D,S,REALM_ROOT)
  cmp D,S
  ne 5f
  ld(D,S,REALM_NEXT)
  jnz(D,5f)
  ld(C,B,32)
  ld(C,C,8)
  ret
5:
  imm(B,0)
  ret

Lregexp_symbol:
  invoke(Lregexp_check_object)
  minus(SP,160)
  check_stack fail=Lthrow_limit
  st(R,SP,24)
  mov R,SP
  st(A,R,0)
  imm(A,Tag)
  mov B,A
  cmp F,0
  eq 1f
  ld(A,D,-16)
  cmp F,2
  lo 1f
  ld(B,D,-32)
1:
  st(B,R,32)
  imm(C,Template)
  invoke(Lunary)
  st(A,R,8)
  ld(A,R,0)
  ld(B,R,24)
  cmp B,RegExpSearch
  eq Lregexp_search
  cmp B,RegExpReplace
  ne 3f
  ld(A,R,32)
  invoke(Lcallable)
  eq 4f
  imm(C,Template)
  invoke(Lunary)
  st(A,R,32)
4:
  ld(A,R,0)
  jump 1f
3:
  cmp B,RegExpSplit
  eq 2f
  cmp B,RegExpAll
  ne 1f
2:
  invoke(Lregexp_species)
  st(A,R,40)
#ifdef __aarch64__
  // With the built-in species and exec, the split iterator can use the
  // original program. It keeps its own cursor and never writes lastIndex.
  add B,JS_TAG,NativeRef+RegExpCtor
  ldr C,[R,24]
  mov D,RegExpSplit
  cmp A,B
  ccmp C,D,0,EQ
  ne Lregexp_clone
  ldr A,[R]
  bl Lregexp_plain_flags
  cbz B,Lregexp_clone
  ldr D,[S,REGEXP_EXEC_SLOT]
  ldp E,F,[D,16]
  add G,JS_TAG,NativeRef+RegExpExec
  cmp E,G
  ccmp F,WRITABLE+CONFIG,0,EQ
  ne Lregexp_clone
  ldr E,[R,32]
  cmp E,JS_TAG
  hi Lregexp_clone
  mov E,0xffffffff
#ifdef __ARM_FEATURE_JCVT
  eq 2f
  ldr d0,[R,32]
  fjcvtzs we,d0
2:
#else
  ne Lregexp_clone
#endif
  ldp B,A,[R]
  mov C,RegExpSplit
  bl Lregexp_run
  b Lregexp_symbol_out
Lregexp_clone:
#endif
  ld(A,R,0)
  jump 5f
1:
#ifdef __aarch64__
  bl Lregexp_plain_flags
  cbnz B,3f
#endif
5:
  addr(B,Lregexp_flags_key)
  invoke(Lregexp_get)
  imm(C,Template)
  invoke(Lunary)
  st(A,R,56)
  untag A
  imm(C,0)
1:
  byte(b,A,0)
  cmp B,0
  eq 3f
  plus(A,1)
  cmp B,103
  ne 2f
  bits(C,REGEXP_G)
2:
  cmp B,117
  ne 2f
  bits(C,REGEXP_U)
2:
  cmp B,118
  ne 2f
  bits(C,REGEXP_V)
2:
  cmp B,121
  ne 1b
  bits(C,REGEXP_Y)
  jump 1b
3:
  st(C,R,16)
  ld(D,R,24)
  cmp D,RegExpAll
  eq Lregexp_all
  cmp D,RegExpSplit
  eq Lregexp_split_flags
  mask(C,REGEXP_G)
  cmp C,0
  eq 1f
  ld(C,R,0)
  imm(A,0)
  invoke(Lregexp_write_index)
1:
  ld(B,R,0)
  regexp_is B,C,D,2f
  ld(C,C,32)
  ld(C,C,8)
  ld(D,R,16)
  xorq(C,D)
  imm(T,REGEXP_G+REGEXP_U+REGEXP_V)
  mask(C,T)
  cmp C,0
  ne 2f
  ld(C,R,0)
  string_key Lregexp_exec_key
  invoke(Lfind_property)
  cmp D,0
  eq 2f
  ld(B,D,24)
  mask(B,ACCESSOR)
  cmp B,0
  ne 2f
  ld(B,D,16)
  literal Tag+NativeRef+RegExpExec
  cmp A,B
  ne 2f
  ld(A,R,32)
  ld(C,R,24)
  cmp C,RegExpReplace
  ne 1f
  invoke(Lcallable)
  eq Lregexp_custom_replace
1:
  ld(A,R,8)
  ld(B,R,0)
  ld(E,R,32)
  invoke(Lregexp_run)
  jump Lregexp_symbol_out
2:
  ld(C,R,24)
  cmp C,RegExpReplace
  eq Lregexp_custom_replace
  ld(A,R,0)
  ld(B,R,8)
  invoke(Lregexp_exec_callback)
  ld(C,R,16)
  mask(C,REGEXP_G)
  cmp C,0
  eq Lregexp_symbol_out
  tagged C,1
  st(C,R,48)
Lregexp_match_append:
  tagged B,1
  cmp A,B
  ne 1f
  ld(A,R,48)
  jump Lregexp_symbol_out
1:
  invoke(Lregexp_result_text)
  st(A,R,64)
  ld(B,R,48)
  imm(C,ArrTag)
  cmp B,C
  hs 2f
  imm(C,91)
  invoke(Lunary)
  st(A,R,48)
  mov B,A
  ld(A,R,64)
2:
  imm(C,91)
  invoke(Lbinary)
  ld(A,R,64)
  untag A
  byte(b,A,0)
  cmp B,0
  ne 1f
  ld(A,R,0)
  ld(B,R,8)
  ld(C,R,16)
  invoke(Lregexp_advance_empty)
1:
  ld(A,R,0)
  ld(B,R,8)
  invoke(Lregexp_exec_callback)
  jump Lregexp_match_append

Lregexp_search:
  addr(B,Lregexp_last_key)
  invoke(Lregexp_get)
  st(A,R,64)
  cmp A,0
  eq 1f
  imm(A,0)
  ld(C,R,0)
  invoke(Lregexp_write_index)
1:
  ld(A,R,0)
  ld(B,R,8)
  invoke(Lregexp_exec_callback)
  st(A,R,48)
  ld(A,R,0)
  addr(B,Lregexp_last_key)
  invoke(Lregexp_get)
  ld(B,R,64)
  cmp A,B
  eq 2f
  mov A,B
  ld(C,R,0)
  invoke(Lregexp_write_index)
2:
  ld(A,R,48)
  tagged B,1
  cmp A,B
  ne 3f
  imm(A,0xbff0000000000000)
  jump Lregexp_symbol_out
3:
  addr(B,Lregexp_index_key)
  invoke(Lregexp_get)
  jump Lregexp_symbol_out

Lregexp_split_flags:
  mask(C,REGEXP_Y)
  cmp C,0
  ne Lregexp_all
  ld(B,R,56)
  addr(A,Lregexp_sticky)
  imm(C,StrTag)
  bits(A,C)
  imm(C,43)
  invoke(Lbinary)
  st(A,R,56)
Lregexp_all:
  ld(A,R,40)
  ld(B,R,0)
  ld(C,R,56)
  keep(A,A)
  keep(B,B)
  keep(C,C)
  mov B,SP
  imm(A,2)
  invoke(Lconstruct)
  plus(SP,48)
  st(A,R,48)
  ld(B,R,24)
  cmp B,RegExpSplit
  eq Lregexp_split_limit
  ld(A,R,0)
  invoke(Lregexp_read_index)
  invoke(Ldate_number)
  ld(C,R,48)
  invoke(Lregexp_write_index)
  ld(A,S,REGEXP_ITER_PROTO)
  cmp A,0
  ne 1f
  invoke(Lnew_object)
  st(A,S,REGEXP_ITER_PROTO)
  invoke(Literator_proto)
  st(A,C,PROTO)
  proto_method Literation_next_key,NativeRef+RegExpNext
  addr(A,Lregexp_iter_tag)
  invoke(Ltemporal_tag)
1:
  imm(B,64)
  invoke(Lallocate_object)
  ld(B,S,REGEXP_ITER_PROTO)
  st(B,C,PROTO)
  imm(B,RegExpNext)
  st(B,C,8)
  ld(B,R,48)
  st(B,C,32)
  ld(B,R,8)
  st(B,C,40)
  ld(B,R,16)
  st(B,C,48)
  imm(B,0)
  st(B,C,56)
Lregexp_symbol_out:
  mov SP,R
  plus(SP,160)
  leave

Lregexp_iter_next:
  entry
  mov R,A
  shrq(A,48)
  imm(B,0xfffd)
  cmp A,B
  ne Lthrow_type_error
  untag R
  ld(B,R,8)
  cmp B,RegExpNext
  ne Lthrow_type_error
  ld(A,R,56)
  cmp A,0
  ne 3f
  ld(A,R,32)
  ld(B,R,40)
  invoke(Lregexp_exec_callback)
  tagged B,1
  cmp A,B
  eq 3f
  ld(C,R,48)
  mask(C,REGEXP_G)
  cmp C,0
  ne 1f
  imm(B,1)
  st(B,R,56)
  jump 2f
1:
  keep(A,R)
  invoke(Lregexp_result_text)
  untag A
  byte(b,A,0)
  cmp B,0
  ne 1f
  ld(A,R,32)
  ld(B,R,40)
  ld(C,R,48)
  invoke(Lregexp_advance_empty)
1:
  take(A,R)
2:
  tagged B,2
  leave
3:
  imm(A,1)
  st(A,R,56)
  imm(A,Tag)
  mov B,A
  plus(B,3)
  leave

Lregexp_split_limit:
  ld(A,R,32)
  imm(C,Tag)
  cmp A,C
  ne 1f
  imm(A,0xffffffff)
  jump 2f
1:
  invoke(Lto_number)
  invoke(Lto_int32)
  low32 A
2:
  st(A,R,32)
  cmp A,0
  eq Lregexp_split_generic
  // Bulk splitting is safe for a fresh builtin matcher with a data exec.
  ld(B,R,40)
  literal Tag+NativeRef+RegExpCtor
  cmp A,B
  ne Lregexp_split_generic
  ld(C,R,48)
  regexp_is C,A,B,Lregexp_split_generic
  string_key Lregexp_exec_key
  invoke(Lfind_property)
  cmp D,0
  eq Lregexp_split_generic
  ld(B,D,24)
  mask(B,ACCESSOR)
  cmp B,0
  ne Lregexp_split_generic
  ld(B,D,16)
  literal Tag+NativeRef+RegExpExec
  cmp A,B
  ne Lregexp_split_generic
  ld(A,R,8)
  ld(B,R,48)
  ld(E,R,32)
  imm(C,RegExpSplit)
  invoke(Lregexp_run)
  jump Lregexp_symbol_out

Lregexp_split_generic:
  imm(C,91)
  invoke(Lunary)
  st(A,R,56)
  ld(B,R,32)
  cmp B,0
  eq Lregexp_symbol_out
  ld(A,R,8)
  invoke(Lstring_units)
  st(A,R,80)
  st(B,R,88)
  imm(A,0)
  st(A,R,0)
  st(A,R,40)
  cmp B,0
  ne Lregexp_split_step
  ld(A,R,48)
  ld(B,R,8)
  invoke(Lregexp_exec_callback)
  tagged B,1
  cmp A,B
  ne Lregexp_split_return
  jump Lregexp_split_tail

Lregexp_split_step:
  ld(A,R,40)
  ld(B,R,88)
  cmp A,B
  hs Lregexp_split_tail
  invoke(Ldate_number)
  ld(C,R,48)
  invoke(Lregexp_write_index)
  ld(A,R,48)
  ld(B,R,8)
  invoke(Lregexp_exec_callback)
  tagged B,1
  cmp A,B
  eq Lregexp_split_advance
  st(A,R,64)
  ld(A,R,48)
  invoke(Lregexp_read_index)
  ld(B,R,88)
  cmp A,B
  ls 1f
  mov A,B
1:
  ld(B,R,0)
  cmp A,B
  eq Lregexp_split_advance
  st(A,R,72)
  ld(B,R,40)
  invoke(Lregexp_split_slice)
  cmp A,0
  eq Lregexp_split_return
  ld(A,R,72)
  st(A,R,0)
  st(A,R,40)
  ld(A,R,64)
  addr(B,Llength_name)
  invoke(Lregexp_get)
  invoke(Lstring_integer)
  cmp A,0
  negv Lregexp_split_step
  st(A,R,96)
  imm(A,1)
1:
  ld(B,R,96)
  cmp A,B
  hs Lregexp_split_step
  st(A,R,104)
  regexp_number A
  ld(B,R,64)
  imm(C,At)
  invoke(Lbinary)
  invoke(Lregexp_split_add)
  cmp A,0
  eq Lregexp_split_return
  ld(A,R,104)
  plus(A,1)
  jump 1b

Lregexp_split_advance:
  ld(A,R,40)
  plus(A,1)
  ld(B,R,16)
  mask(B,REGEXP_U+REGEXP_V)
  cmp B,0
  eq 1f
  ld(B,R,88)
  ld(D,R,80)
  invoke(Lregexp_advance_point)
1:
  st(A,R,40)
  jump Lregexp_split_step
Lregexp_split_tail:
  ld(B,R,88)
  invoke(Lregexp_split_slice)
Lregexp_split_return:
  ld(A,R,56)
  jump Lregexp_symbol_out

Lregexp_split_slice:
  entry
  ld(A,R,80)
  ld(D,R,0)
  minus(B,D)
  shlq(D,1)
  plus(A,D)
  invoke(Lstring_text)
  invoke(Lregexp_split_add)
  leave
Lregexp_split_add:
  entry
  ld(B,R,56)
  imm(C,91)
  invoke(Lbinary)
  ld(A,R,32)
  minus(A,1)
  st(A,R,32)
  leave
