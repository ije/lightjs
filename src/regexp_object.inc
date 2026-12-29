// Create a RegExp and read its pattern and flags.

Lregexp_proto:
  mov C,S
  plus(C,REGEXP_PROTO)
  ld(A,C,8)
  cmp A,0
  ne 3f
  entry
  mov R,C
  st(A,C,0)
  st(A,C,NONEXT)
  root_proto A,B
  st(A,C,PROTO)
  imm(A,1)
  st(A,C,8)
  regexp_alloc A,200,D,E
  st(A,S,REGEXP_STATE)
  imm(B,0)
  st(B,A,0)
  st(B,A,8)
  st(B,S,REGEXP_ITER_PROTO)
  proto_method Lconstructor_key,NativeRef+RegExpCtor
  proto_method Lregexp_compile_name,NativeRef+RegExpCompile
  proto_method Lregexp_exec_key,NativeRef+RegExpExec
  st(D,S,REGEXP_EXEC_SLOT)
  proto_method Lregexp_test_key,NativeRef+RegExpTest
  proto_method Lstring_key,NativeRef+RegExpText
  literal Tag+NativeRef+RegExpMatch
  tagged B,65536
  plus(B,6)
  invoke(Ladd_property)
  st(D,S,REGEXP_MATCH_SLOT)
  imm(E,CONFIG+WRITABLE)
  st(E,D,24)
  literal Tag+NativeRef+RegExpSearch
  plus(B,3)
  invoke(Ladd_property)
  st(D,S,REGEXP_SEARCH_SLOT)
  imm(E,CONFIG+WRITABLE)
  st(E,D,24)
  literal Tag+NativeRef+RegExpSplit
  plus(B,1)
  invoke(Ladd_property)
  imm(E,CONFIG+WRITABLE)
  st(E,D,24)
  literal Tag+NativeRef+RegExpReplace
  minus(B,2)
  invoke(Ladd_property)
  st(D,S,REGEXP_REPLACE_SLOT)
  imm(E,CONFIG+WRITABLE)
  st(E,D,24)
  literal Tag+NativeRef+RegExpAll
  minus(B,1)
  invoke(Ladd_property)
  imm(E,CONFIG+WRITABLE)
  st(E,D,24)
  addr(G,Lregexp_flag_names)
  imm(H,RegExpSource)
1:
  mov B,G
  cmp H,RegExpSource
  ne 2f
  addr(B,Lregexp_source_key)
  jump 4f
2:
  cmp H,RegExpFlags
  ne 5f
  addr(B,Lregexp_flags_key)
  jump 4f
5:
  invoke(Lskip_name)
4:
  literal Tag+NativeRef
  plus(A,H)
  invoke(Ladd_property)
  imm(E,ACCESSOR+CONFIG)
  st(E,D,24)
  plus(H,1)
  cmp H,RegExpMatch
  lo 1b
  mov C,R
  tag_object A,C
  leave
3:
  tag_object A,C
  ret

Lregexp_new:
  entry
  mov R,A
  invoke(Lregexp_proto)
  keep(A,R)
  imm(B,REGEXP_LAST+PROP_SIZE)
  invoke(Lallocate_object)
  take(D,R)
  st(D,C,PROTO)
  imm(D,RegExpCtor)
  st(D,C,8)
  st(R,C,32)
  imm(A,0)
  addr(B,Lregexp_last_key)
  mov D,C
  plus(D,REGEXP_LAST)
  invoke(Lproperty_fresh)
  imm(E,WRITABLE)
  st(E,D,24)
  st(D,C,40)
  tag_object A,C
  leave

Lregexp_read:
  entry
  ld(P,S,START)
  plus(P,1)
  // The counts of both strings go in front of their text.
  ld(R,S,HEAP)
  plus(R,STR_HEAD)
  mov D,R
  mov F,S
  plus(F,SCRIPT_SIZE)
  imm(G,0)
  imm(H,0)
1:
  byte(a,P,0)
  cmp A,0
  eq Lreject_regexp_end
  cmp A,10
  eq Lreject_regexp_end
  cmp A,13
  eq Lreject_regexp_end
  cmp A,226
  ne 2f
  mov A,P
  invoke(Lspace_utf8)
  cmp B,1
  eq Lreject_regexp_end
  byte(a,P,0)
2:
  plus(P,1)
  cmp H,0
  eq 3f
  imm(H,0)
  jump 4f
3:
  cmp A,92
  ne 5f
  imm(H,1)
5:
  cmp A,91
  ne 5f
  imm(G,1)
5:
  cmp A,93
  ne 5f
  imm(G,0)
5:
  cmp A,47
  ne 4f
  cmp G,0
  eq 6f
4:
  cmp D,F
  hs Lthrow_limit
  put(a,D,0)
  plus(D,1)
  jump 1b
6:
  cmp D,F
  hs Lthrow_limit
  imm(A,0)
  put(a,D,0)
  plus(D,1+STR_HEAD)
  mov B,D
1:
  byte(a,P,0)
  mov C,A
  bits(C,32)
  minus(C,97)
  cmp C,25
  hi 2f
  cmp D,F
  hs Lthrow_limit
  put(a,D,0)
  plus(D,1)
  plus(P,1)
  jump 1b
2:
  cmp D,F
  hs Lthrow_limit
  imm(A,0)
  put(a,D,0)
  plus(D,1)
  st(D,S,HEAP)
  keep(D,D)
  mov A,B
  invoke(Ltext_seal)
  mov C,A
  keep(C,C)
  mov A,R
  invoke(Ltext_seal)
  take(B,C)
  take(D,C)
  imm(C,StrTag)
  bits(A,C)
  bits(B,C)
  leave

Lregexp_construct:
  mov D,R
  mov F,A
  imm(C,1)
  invoke(Lregexp_constructor)
  mov D,R
  leave
Lregexp_constructor:
  entry
  mov R,C
  imm(A,Tag)
  mov B,A
  cmp F,0
  eq 1f
  ld(A,D,-16)
  cmp F,2
  lo 1f
  ld(B,D,-32)
1:
  imm(C,ObjTag)
  cmp A,C
  lo Lregexp_compile_text
  keep(A,B)
  invoke(Lregexp_is_regexp)
  take(C,B)
  cmp A,0
  mov A,C
  eq Lregexp_copy_pattern
  cmp R,0
  ne 1f
  imm(D,Tag)
  cmp B,D
  ne 1f
  keep(A,B)
  string_key Lconstructor_key
  invoke(Llookup)
  tagged C,NativeRef+RegExpCtor
  cmp C,A
  take(A,B)
  ne 1f
  leave
1:
  regexp_is A,D,E,Lregexp_like_pattern
Lregexp_copy_pattern:
  regexp_is A,D,E,Lregexp_compile_text
  ld(D,D,32)
  imm(E,Tag)
  cmp B,E
  ne 3f
  mov A,D
  imm(D,1)
  jump Lregexp_allocate_pattern
3:
  ld(A,D,32)
  jump Lregexp_compile_text
Lregexp_like_pattern:
  keep(A,B)
  mov C,A
  string_key Lregexp_source_key
  invoke(Llookup)
  take(C,B)
  imm(E,Tag)
  cmp B,E
  ne Lregexp_compile_text
  keep(A,R)
  string_key Lregexp_flags_key
  invoke(Llookup)
  mov B,A
  take(A,R)
Lregexp_compile_text:
  imm(D,0)
Lregexp_allocate_pattern:
  // Snapshot internal pattern slots before prototype lookup. Explicit
  // flags and pattern objects are coerced only after that lookup.
  cmp R,1
  ls 1f
  keep(A,B)
  keep(D,R)
  tagged C,NativeRef+RegExpCtor
  mov E,R
  invoke(Ltarget_proto)
  mov R,A
  take(D,C)
  take(A,B)
1:
  cmp D,0
  ne 2f
  keep(B,R)
  invoke(Lregexp_optional_text)
  take(B,R)
  keep(A,R)
  mov A,B
  invoke(Lregexp_optional_text)
  mov B,A
  take(A,R)
  imm(C,0)
  invoke(Lregexp_compile)
2:
  invoke(Lregexp_new)
  cmp R,1
  ls 1f
  mov B,A
  untag B
  st(R,B,PROTO)
1:
  leave

Lregexp_is_regexp:
  entry
  mov R,A
  mov B,A
  literal Tag+IteratorSymbol+5
  imm(C,At)
  invoke(Lbinary)
  imm(B,Tag)
  cmp A,B
  ne 1f
  imm(A,0)
  regexp_is R,B,C,2f
  imm(A,1)
  leave
1:
  invoke(Lis_truthy)
2:
  leave

Lregexp_optional_text:
  imm(C,Tag)
  cmp A,C
  ne 1f
  addr(A,Lempty)
  imm(C,StrTag)
  bits(A,C)
  ret
1:
  imm(C,Template)
  jump Lunary
