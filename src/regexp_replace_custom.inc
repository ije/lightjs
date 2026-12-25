// Replace through a user-visible exec.

// Collect results before coercing captures or calling a replacement.
// A custom exec can mutate earlier results, so keep the objects themselves.
Lregexp_custom_replace:
  imm(A,0)
  st(A,R,40)
  mov A,R
  plus(A,40)
  st(A,R,48)
1:
  ld(A,R,0)
  ld(B,R,8)
  invoke(Lregexp_exec_callback)
  tagged B,1
  cmp A,B
  eq 2f
  regexp_alloc C,16,D,E
  ld(D,R,48)
  st(C,D,0)
  st(C,R,48)
  imm(D,0)
  st(D,C,0)
  st(A,C,8)
  ld(B,R,16)
  mask(B,REGEXP_G)
  cmp B,0
  eq 2f
  invoke(Lregexp_result_text)
  untag A
  byte(b,A,0)
  cmp B,0
  ne 1b
  ld(A,R,0)
  ld(B,R,8)
  ld(C,R,16)
  invoke(Lregexp_advance_empty)
  jump 1b
2:
  ld(A,R,8)
  ld(B,R,40)
  cmp B,0
  eq Lregexp_symbol_out
  st(A,R,64)
  invoke(Lstring_units)
  invoke(Lpool_string)
  st(A,R,80)
  shlq(B,1)
  plus(B,A)
  st(B,R,88)
  st(A,R,56)
  addr(A,Lempty)
  imm(B,StrTag)
  bits(A,B)
  st(A,R,8)
Lregexp_custom_result:
  ld(B,R,40)
  cmp B,0
  eq Lregexp_custom_tail
  ld(A,B,8)
  ld(B,B,0)
  st(B,R,40)
  st(A,R,136)
  addr(B,Llength_name)
  invoke(Lregexp_get)
  invoke(Lstring_integer)
  cmp A,0
  negv 1f
  cmp A,0
  eq 1f
  minus(A,1)
  jump 2f
1:
  imm(A,0)
2:
  st(A,R,72)
  ld(A,R,32)
  imm(B,Tag)
  keep(A,B)
  ld(A,R,136)
  invoke(Lregexp_result_text)
  keep(A,A)
  mov D,SP
  st(D,R,120)
  // Only the length is needed.
  invoke(Lstring_units)
  st(A,S,HEAP)
  st(B,R,112)
  ld(A,R,136)
  addr(B,Lregexp_index_key)
  invoke(Lregexp_get)
  invoke(Lstring_integer)
  cmp A,0
  negv 2f
  jump 1f
2:
  imm(A,0)
1:
  ld(B,R,80)
  shlq(A,1)
  plus(A,B)
  ld(C,R,88)
  cmp A,C
  ls 1f
  mov A,C
1:
  st(A,R,104)
  ld(B,R,112)
  shlq(B,1)
  plus(B,A)
  // A custom match can end after the input, which skips the later ones there.
  st(B,R,112)
  imm(A,1)
1:
  ld(B,R,72)
  cmp A,B
  hi 3f
  check_stack fail=Lthrow_limit
  st(A,R,128)
  regexp_number A
  ld(B,R,136)
  imm(C,At)
  invoke(Lbinary)
  imm(B,Tag)
  cmp A,B
  eq 2f
  imm(C,Template)
  invoke(Lunary)
2:
  keep(A,A)
  ld(A,R,128)
  plus(A,1)
  jump 1b
3:
  ld(A,R,136)
  addr(B,Lregexp_groups_key)
  invoke(Lregexp_get)
  st(A,R,96)
  ld(A,R,56)
  ld(B,R,104)
  invoke(Lregexp_join_slice)
  ld(A,R,32)
  invoke(Lcallable)
  eq Lregexp_custom_call
  ld(B,R,96)
  tagged C,1
  cmp B,C
  eq Lthrow_type_error
  untag A
  mov E,A
  mov F,A
  jump Lregexp_repl_scan

Lregexp_custom_call:
  ld(A,R,104)
  ld(B,R,80)
  minus(A,B)
  shrq(A,1)
  regexp_number A
  keep(A,A)
  ld(A,R,64)
  keep(A,A)
  ld(A,R,72)
  plus(A,3)
  ld(B,R,96)
  imm(C,Tag)
  cmp B,C
  eq 1f
  keep(B,B)
  plus(A,1)
1:
  mov B,SP
  invoke(Ldispatch)
  imm(C,Template)
  invoke(Lunary)
  invoke(Lregexp_join_piece)
Lregexp_custom_replaced:
  mov SP,R
  ld(A,R,104)
  ld(B,R,56)
  cmp A,B
  lo Lregexp_custom_result
  ld(A,R,112)
  st(A,R,56)
  jump Lregexp_custom_result

Lregexp_custom_tail:
  ld(A,R,56)
  ld(B,R,88)
  st(B,R,104)
  invoke(Lregexp_join_slice)
  // Seal the result before it is visible.
  imm(A,0)
  st(A,S,APPEND_OPEN)
  ld(A,R,8)
  jump Lregexp_symbol_out
