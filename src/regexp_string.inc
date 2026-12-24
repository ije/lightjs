// String methods that take a pattern.

// Go to NO unless REG has the tag of a string. CLOBBERS D.
.macro regexp_text reg,no
  imm(D,StrTag)
  xorq(D,\reg)
  shrq(D,48)
  cmp D,0
  ne \no
.endm
// Go to NO unless the method slot SLOT has its built-in value. CLOBBERS E, F.
.macro regexp_builtin slot,method,no
  ld(E,\slot,16)
  tagged F,NativeRef
  plus(F,\method)
  cmp E,F
  ne \no
  ld(E,\slot,24)
  cmp E,WRITABLE+CONFIG
  ne \no
.endm

#ifdef __aarch64__
Lregexp_native_replace:
  entry
  mov R,STRING_METHOD_replace
#endif
// Consult the symbol method before constructing a regular expression.
Lregexp_string:
  keep(A,F)
  keep(E,H)
  // String arguments and a standard RegExp can go straight to the
  // matcher once both methods and all flag getters have been checked.
  mov D,R
  minus(D,STRING_METHOD_match)
  cmp D,STRING_METHOD_replace-STRING_METHOD_match
  hi 8f
  regexp_text A,8f
  cmp R,STRING_METHOD_replace
  ne 7f
  regexp_text H,8f
7:
  mov A,E
  invoke(Lregexp_plain_flags)
  cmp B,0
  eq 8f
  ld(D,B,40)
  ld(E,D,16)
  ld(F,D,24)
  cmp F,WRITABLE
  ne 8f
  imm(G,Tag)
  cmp E,G
  hs 8f
  ld(D,S,REGEXP_MATCH_SLOT)
  imm(C,RegExpMatch)
  cmp R,STRING_METHOD_match
  eq 7f
  ld(D,S,REGEXP_SEARCH_SLOT)
  imm(C,RegExpSearch)
  cmp R,STRING_METHOD_search
  eq 7f
  ld(D,S,REGEXP_REPLACE_SLOT)
  imm(C,RegExpReplace)
7:
  regexp_builtin D,C,8f
  ld(D,S,REGEXP_EXEC_SLOT)
  regexp_builtin D,RegExpExec,8f
  take(B,E)
  take(A,F)
  invoke(Lregexp_run)
  leave
8:
  ld(E,SP,0)
  ld(H,SP,8)
  ld(A,SP,16)
  ld(F,SP,24)
  imm(C,ArrTag)
  cmp E,C
  hs 1f
  mov A,E
  invoke(Lcallable)
  ne Lregexp_string_default
1:
  cmp R,STRING_METHOD_replaceAll
  lo 4f
  mov A,E
  invoke(Lregexp_is_regexp)
  ld(E,SP,0)
  cmp A,0
  eq 4f
  mov A,E
  addr(B,Lregexp_flags_key)
  invoke(Lregexp_get)
  mov C,A
  imm(B,Tag)
  minus(C,B)
  cmp C,1
  ls Lthrow_type_error
  imm(C,Template)
  invoke(Lunary)
  untag A
  ld(E,SP,0)
1:
  byte(b,A,0)
  cmp B,0
  eq Lthrow_type_error
  plus(A,1)
  cmp B,103
  ne 1b
4:
  mov C,E
  tagged B,65536
  cmp R,STRING_METHOD_matchAll
  ne 1f
  plus(B,7)
  jump 3f
1:
  cmp R,STRING_METHOD_split
  ne 1f
  plus(B,10)
  jump 3f
1:
  cmp R,STRING_METHOD_search
  ne 2f
  plus(B,9)
  jump 3f
2:
  cmp R,STRING_METHOD_replace
  lo 2f
  plus(B,8)
  jump 3f
2:
  plus(B,6)
3:
  mov A,B
  mov B,C
  imm(C,At)
  invoke(Lbinary)
  imm(B,Tag)
  mov C,A
  minus(C,B)
  cmp R,STRING_METHOD_startsWith
  lo 1f
  cmp R,STRING_METHOD_includes
  hi 1f
  cmp C,0
  ne 2f
  ld(A,SP,0)
  regexp_is A,B,C,Lregexp_string_default
  jump Lthrow_type_error
2:
  invoke(Lis_truthy)
  cmp A,0
  ne Lthrow_type_error
  jump Lregexp_string_default
1:
  cmp C,1
  ls Lregexp_string_default
  invoke(Lcallable)
  ne Lthrow_type_error
  take(E,H)
  take(B,F)
  keep(A,E)
  keep(B,B)
  imm(A,1)
  cmp R,STRING_METHOD_matchAll
  eq 2f
  cmp R,STRING_METHOD_split
  eq 1f
  cmp R,STRING_METHOD_replace
  lo 2f
1:
  keep(H,H)
  imm(A,2)
2:
  mov B,SP
  invoke(Ldispatch)
  mov SP,D
  plus(SP,16)
  leave
Lregexp_string_default:
  cmp R,STRING_METHOD_includes
  hi 1f
  ld(A,SP,0)
  jump Lstring_needle
1:
  ld(A,SP,16)
  imm(C,Template)
  invoke(Lunary)
  st(A,SP,16)
  ld(H,SP,8)
  cmp R,STRING_METHOD_split
  eq Lstring_separator
  cmp R,STRING_METHOD_replace
  eq Lregexp_replace_string
  cmp R,STRING_METHOD_replaceAll
  eq Lregexp_replace_string
  take(E,H)
  mov A,E
  invoke(Lregexp_optional_text)
  string_key Lregexp_global
  cmp R,STRING_METHOD_matchAll
  eq 1f
  string_key Lempty
1:
  imm(C,0)
  invoke(Lregexp_compile)
  invoke(Lregexp_new)
  keep(A,R)
  mov B,A
  literal Tag+IteratorSymbol+6
  cmp R,STRING_METHOD_matchAll
  eq 1f
  minus(A,1)
  cmp R,STRING_METHOD_match
  eq 1f
  plus(A,3)
1:
  imm(C,At)
  invoke(Lbinary)
  invoke(Lcallable)
  ne Lthrow_type_error
  take(B,R)
  take(C,R)
  keep(A,B)
  keep(C,C)
  mov B,SP
  imm(A,1)
  invoke(Ldispatch)
  plus(SP,32)
  leave

Lregexp_test_method:
  invoke(Lis_object)
  lo Lthrow_type_error
  keep(A,R)
  imm(A,Tag)
  cmp F,0
  eq 1f
  ld(A,D,-16)
1:
  // Flat text needs no conversion.
  imm(B,StrTag)
  xorq(B,A)
  shrq(B,47)
  cmp B,0
  eq 1f
  imm(C,Template)
  invoke(Lunary)
1:
  st(A,SP,8)
  // Skip the lookup while exec is the built-in method.
  ld(A,SP,0)
  invoke(Lregexp_plain_flags)
  cmp B,0
  eq 1f
  ld(D,S,REGEXP_EXEC_SLOT)
  regexp_builtin D,RegExpExec,1f
  take(B,E)
  jump 3f
1:
  ld(C,SP,0)
  string_key Lregexp_exec_key
  invoke(Lprimitive_get)
  take(B,E)
  tagged C,NativeRef+RegExpExec
  cmp A,C
  eq 2f
  invoke(Lcallable)
  ne 2f
  keep(A,B)
  keep(E,E)
  mov B,SP
  imm(A,1)
  invoke(Ldispatch)
  plus(SP,32)
  tagged B,1
  cmp A,B
  eq Lreturn_false
  invoke(Lis_object)
  lo Lthrow_type_error
  jump Lreturn_true
2:
  regexp_is B,C,D,Lthrow_type_error
3:
  mov A,E
  imm(C,RegExpTest)
  invoke(Lregexp_run)
  leave
