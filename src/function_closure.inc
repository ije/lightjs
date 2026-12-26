// Function source text, closure creation and names.

Lfunction_source:
  ld(B,S,SOURCE)
#ifdef __aarch64__
  ldr D,[S,HEAP_START]
  cbnz D,3f
#endif
  mov D,S
  plus(D,STRINGS)
  cmp C,D
  lo 2f
  mov D,S
  plus(D,SCRIPT_SIZE)
  cmp C,D
  hs 2f
3:
  // The body of a lazy function comes from a copy of its source.
  ld(D,S,EVAL_SITE)
  jz(D,4f)
  ld(E,D,-16)
  cmp E,-5
  ne 4f
  ld(D,D,-40)
  minus(D,B)
  plus(C,D)
4:
  // Eval source is already owned by the script.
  imm(D,StrTag)
  bits(C,D)
  jump 1f
2:
  minus(C,B)
1:
  st(C,R,FN_START)
  st(B,S,SOURCE_COPY)
  ret

Lempty: .asciz ""
Larguments_name: .asciz "arguments"
Lcallee_name: .asciz "callee"
Largument_keys: .asciz "0","1","2","3","4","5","6","7","8","9"
Lname_key: .asciz "name"
.p2align 2

// A new closure lists only this entry. It matches no key and stands for the
// length, name and prototype until one of them is used.
.p2align 3
Lclosure_lazy: .quad 0,Tag|CellBase|(SymbolCell+PrivateBase),Tag,0,FIRST_OWN

// Each evaluation creates a distinct function sharing compiled code.
// In: A = raw function descriptor
// Out: A = tagged closure
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lclosure:
  imm(B,48)
  ld(E,A,FLAGS)
  mov F,E
  mask(E,IS_CLASS)
  mask(F,METHOD)
  jz(E,1f)
  imm(B,80+3*PROP_SIZE)
  jump 2f
1:
  jz(F,2f)
  imm(B,56)
2:
  entry
  invoke(Lreserve)
#ifdef __aarch64__
  take(R,x30)
#else
  pop R
#endif
  mov B,C
  imm(C,0)
  st(C,B,NONEXT)
  jz(E,1f)
  st(C,B,INSTANCE_LIST)
  st(C,B,STATIC_LIST)
  mov G,B
  plus(G,80)
  entry
  invoke(Lclosure_fill)
#ifdef __aarch64__
  take(R,x30)
#else
  pop R
#endif
  jump 3f
1:
  jz(F,2f)
  st(C,B,HOME_OBJECT)
2:
  addr(G,Lclosure_lazy)
3:
  st(G,B,OBJ_HEAD)
  mov C,S
  plus(C,FUNCTION_PROTO)
  imm(D,ObjTag)
  bits(C,D)
  st(C,B,PROTO)
  st(A,B,8)
  st(K,B,32)
  ld(C,A,FAST_ONE)
  st(C,B,40)
  ld(C,A,FLAGS)
  imm(A,FnTag)
  bits(A,B)
  mov D,C
  mask(D,ASYNC_GEN)
  cmp D,0
  ne Lasync_gen_function
  mov D,C
  mask(D,ASYNC_BODY)
  cmp D,0
  ne Lasync_function
  mask(C,GENERATOR)
  cmp C,0
  ne Lgenerator_function
  ret

// The function flags without a prototype object of the ordinary kind.
#define NO_PROTO LEXICAL+METHOD+GENERATOR+ASYNC_BODY+ASYNC_GEN

// In: A = function descriptor, B = raw closure, G = room for two properties,
//   or for three if the function has an ordinary prototype
// Out: G = list of the prototype, the name and the length
// Clobbers: C, D, E, F, T
// Preserves: A, B, H, P, K, J, S, R
Lclosure_fill:
  imm(C,0)
  st(C,G,PROP_NEXT)
  st(G,G,PROP_SIZE+PROP_NEXT)
  addr(D,Llength_name)
  st(D,G,PROP_KEY)
  addr(D,Lname_key)
  st(D,G,PROP_SIZE+PROP_KEY)
  imm(E,CONFIG)
  st(E,G,PROP_FLAGS)
  st(E,G,PROP_SIZE+PROP_FLAGS)
  imm(E,Tag)
  st(E,G,PROP_SETTER)
  st(E,G,PROP_SIZE+PROP_SETTER)
  ld(C,A,FN_NAME)
  addr(F,Lbound_name)
  cmp C,F
  ne 1f
  ld(D,A,BOUND_LENGTH)
  ld(C,A,BOUND_NAME)
  jump 2f
1:
  imm(F,StrTag)
  bits(C,F)
  formal_length D,A
#ifdef __aarch64__
  ucvtf d0,D
#else
  cvtsi2sd xmm0,D
#endif
  fpout(D)
2:
  st(D,G,PROP_VALUE)
  st(C,G,PROP_SIZE+PROP_VALUE)
  plus(G,PROP_SIZE)
  ld(E,A,FLAGS)
  calendar_const F,NO_PROTO
  mask(E,F)
  jz(E,1f)
  imm(E,FIRST_OWN)
  st(E,G,PROP_SETTER)
  ret
1:
  entry
  keep(A,B)
  st(G,G,PROP_SIZE+PROP_NEXT)
  plus(G,PROP_SIZE)
  invoke(Lnew_object)
  // The function can belong to another realm.
  ld(B,SP,8)
  invoke(Lrealm_find)
  jz(E,1f)
  plus(E,OBJECT_PROTO)
  tag_object F,E
  st(F,C,PROTO)
1:
  st(A,G,PROP_VALUE)
  addr(E,Lproto_key)
  st(E,G,PROP_KEY)
  imm(E,WRITABLE)
  st(E,G,PROP_FLAGS)
  imm(E,FIRST_OWN)
  st(E,G,PROP_SETTER)
  imm(A,FnTag)
  bits(A,B)
  addr(B,Lconstructor_key)
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
  st(E,D,PROP_FLAGS)
  take(A,B)
  leave

// Replace the entry that stands for the first properties of a closure.
// In: C = raw object
// Out: its list holds all own properties
// Clobbers: D, E, F, T
// Preserves: A, B, C, G, H, P, K, J, S, R
Lclosure_expand:
  addr(F,Lclosure_lazy)
  mov D,C
1:
  ld(E,D,PROP_NEXT)
  jz(E,3f)
  cmp E,F
  eq 2f
  mov D,E
  jump 1b
3:
  ret
2:
  entry
  mov R,D
  keep(A,B)
  keep(C,C)
  keep(G,H)
  ld(A,C,8)
  imm(B,2*PROP_SIZE)
  ld(E,A,FLAGS)
  calendar_const F,NO_PROTO
  mask(E,F)
  jnz(E,1f)
  plus(B,PROP_SIZE)
1:
  invoke(Lreserve)
  mov G,C
  ld(B,SP,16)
  invoke(Lclosure_fill)
  st(G,R,PROP_NEXT)
  take(G,H)
  take(C,A)
  take(A,B)
  leave

Lsymbol_iterator_name: .asciz "Symbol.iterator"
Lsymbol_primitive_name: .asciz "Symbol.toPrimitive"
Lsymbol_tag_name: .asciz "Symbol.toStringTag"
.p2align 2

// Computed keys may change on every evaluation. Name the fresh closure,
// leaving the shared function descriptor untouched.
Lkey_name:
  entry
  imm(C,FnTag)
  cmp A,C
  lo Lthrow_value_callback
  untag A
  mov C,A
  invoke(Lclosure_expand)
  mov A,C
  addr(D,Lname_key)
1:
  ld(A,A,PROP_NEXT)
  jz(A,9f)
  ld(C,A,PROP_KEY)
  cmp C,D
  ne 1b
  ld(C,A,PROP_FLAGS)
  cmp C,CONFIG
  ne 9f
  mov C,A
  imm(G,0)
  imm(D,Tag)
  cmp B,D
  lo 2f
  cell_test B,D,3
  ne 5f
  cell_ptr B
  ld(B,B,0)
  untag B
  jump 2f
5:
  imm(D,Tag)
  minus(B,D)
  imm(G,1)
  addr(A,Lsymbol_primitive_name)
  cmp B,Primitive
  eq 1f
  addr(A,Lsymbol_iterator_name)
  imm(D,65536)
  plus(D,IteratorSymbol-65536)
  cmp B,D
  eq 1f
  addr(A,Lsymbol_tag_name)
  plus(D,ToStringTagSymbol-IteratorSymbol)
  cmp B,D
  eq 1f
  imm(D,CellBase)
  cmp B,D
  lo 3f
  cell_ptr B
  ld(A,B,0)
  imm(D,Tag)
  cmp A,D
  eq 3f
  keep(C,G)
  invoke(Lto_text)
  take(C,G)
1:
  mov B,A
  jump 4f
3:
  addr(B,Lempty)
  imm(G,0)
2:
  cmp R,OwnNamed
  eq 8f
4:
  ld(D,S,HEAP)
  mov E,D
  mov F,S
  plus(F,SCRIPT_SIZE)
  minus(F,6)
  cmp D,F
  hi Lthrow_limit
  cmp R,OwnNamed
  eq 5f
  imm(A,103)
  cmp R,OwnGet
  eq 6f
  imm(A,115)
6:
  put(a,E,0)
  imm(A,101)
  put(a,E,1)
  imm(A,116)
  put(a,E,2)
  imm(A,32)
  put(a,E,3)
  plus(E,4)
5:
  cmp G,0
  eq 6f
  imm(A,91)
  put(a,E,0)
  plus(E,1)
6:
  byte(a,B,0)
  cmp A,0
  eq 7f
  cmp E,F
  hs Lthrow_limit
  put(a,E,0)
  plus(E,1)
  plus(B,1)
  jump 6b
7:
  cmp G,0
  eq 7f
  imm(A,93)
  put(a,E,0)
  plus(E,1)
7:
  imm(A,0)
  put(a,E,0)
  plus(E,1)
  st(E,S,HEAP)
  mov A,D
  invoke(Lpool_string)
  mov B,A
8:
  imm(A,StrTag)
  bits(B,A)
  st(B,C,16)
9:
  leave
