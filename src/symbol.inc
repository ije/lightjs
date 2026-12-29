  js_text Lsymbol_open,"Symbol("
  js_text Lsymbol_close,")"
  js_text Lsymbol_tag,"Symbol"
  js_text Ldescription_key,"description"
Lwell_known:
  .asciz "Symbol.toPrimitive", "Symbol.iterator", "Symbol.toStringTag"
  .asciz "Symbol.species", "Symbol.hasInstance", "Symbol.asyncIterator"
  .asciz "Symbol.match", "Symbol.matchAll", "Symbol.replace", "Symbol.search"
  .asciz "Symbol.split", "Symbol.isConcatSpreadable", "Symbol.unscopables"
  .asciz "Symbol.dispose", "Symbol.asyncDispose"
.p2align 2

// Unique symbols point to a cell. Well-known symbols have fixed IDs.
// In: A = value
// Out: EQ if a symbol, NE if not
// Clobbers: T
// Preserves: A, B, C, D, E, F, G, H, P, K, J, S, R
Lis_symbol:
  imm(T,Tag)
  xorq(T,A)
  cmp T,Primitive
  eq 1f
  minus(T,65536)
  minus(T,1)
  cmp T,14
  lo 2f
  // Clear the expected cell bits, then gather any that remain at the top.
  imm(T,Tag)
  xorq(T,A)
  xorq(T,SymbolCell)
#ifdef __aarch64__
  eor T,T,CellBase
  ror T,T,2
#else
  btc T,47
  ror T,2
#endif
  shrq(T,45)
  cmp T,0
1:
  ret
2:
  cmp T,T
  ret

Lsymbol_make:
  imm(B,Tag)
  cmp A,B
  ne 1f
  cmp R,SymbolFn
  eq 2f
1:
  imm(B,2)
  invoke(Lto_primitive)
  invoke(Lis_symbol)
  eq Lthrow_symbol_string
  invoke(Lprimitive_text)
  imm(B,StrTag)
  bits(A,B)
  mov D,S
  invoke(Lshadow_move)
2:
  // A symbol can cross realms and has an identity. It lives in the root realm.
  mov C,A
  root_begin
  mov A,C
  cmp R,SymbolFn
  eq 4f
  // The registry is a plain object from text to symbol.
  ld(C,S,SYMBOL_REGISTRY)
  jnz(C,3f)
  keep(A,A)
  invoke(Lnew_object)
  take(A,B)
  st(C,S,SYMBOL_REGISTRY)
3:
  mov B,A
  untag B
  invoke(Lscan_plain)
  jz(D,4f)
  ld(A,D,PROP_VALUE)
  jump 5f
4:
  // The second word is nonzero for a registered symbol.
  keep(B,C)
  imm(C,32)
  invoke(Lvalue_cell)
  st(A,C,0)
  imm(B,0)
  st(B,C,SYMBOL_BRAND)
  st(B,C,SYMBOL_KEY)
  mov B,R
  minus(B,SymbolFn)
  st(B,C,8)
  literal Tag+CellBase+SymbolCell
  plus(A,C)
  take(B,C)
  cmp R,SymbolFn
  eq 5f
  invoke(Ladd_property)
5:
  root_end
  leave

// In: A = symbol
// Out: NE if Symbol.for created it, EQ if it is unique or well known
// Clobbers: A, D
Lsymbol_registered:
  untag A
  imm(D,CellBase)
  cmp A,D
  lo 1f
  cell_ptr A
  ld(D,A,8)
  cmp D,0
  ret
1:
  cmp A,A
  ret

Lsymbol_description:
  untag A
  imm(B,CellBase)
  cmp A,B
  lo 1f
  cell_ptr A
  ld(A,A,0)
  ret
1:
  addr(B,Lwell_known)
  cmp A,Primitive
  eq 4f
  minus(A,65536)
2:
  byte(c,B,0)
  plus(B,1)
  cmp C,0
  ne 2b
  minus(A,1)
  cmp A,0
  ne 2b
4:
  mov A,B
  jump Lkey_value

Lsymbol_string:
  entry
  invoke(Lsymbol_description)
  imm(B,Tag)
  cmp A,B
  ne 1f
  addr(A,Lempty)
  imm(B,StrTag)
  bits(A,B)
1:
  string_key Lsymbol_open
  imm(C,43)
  invoke(Lbinary)
  mov B,A
  addr(A,Lsymbol_close)
  imm(C,StrTag)
  bits(A,C)
  jump Lconcat

Lsymbol_methods:
  cmp C,NativeSymbolKey
  hi 3f
  imm(A,Tag)
  cmp F,0
  eq 1f
  ld(A,D,-16)
1:
  cmp C,NativeSymbolFor
  ne 2f
  invoke(Lunary)
  jump Ldispatch_done
2:
  invoke(Lis_symbol)
  ne Lthrow_not_symbol
  mov E,A
  invoke(Lsymbol_registered)
  imm(A,Tag)
  eq Ldispatch_done
  mov A,E
  invoke(Lsymbol_description)
  jump Ldispatch_done
3:
  imm(B,BoxTag)
  cmp A,B
  lo 1f
  imm(B,FnTag)
  cmp A,B
  hs Lthrow_this_symbol
  untag A
  ld(A,A,BOX_VALUE)
1:
  invoke(Lis_symbol)
  ne Lthrow_this_symbol
  cmp C,NativeSymbolText
  ne 2f
  invoke(Lsymbol_string)
  jump Ldispatch_done
2:
  cmp C,NativeDescription
  ne Ldispatch_done
  invoke(Lsymbol_description)
  jump Ldispatch_done

Lsymbol_proto:
  entry
  mov C,S
  plus(C,SYMBOL_PROTO)
  ld(A,C,8)
  cmp A,0
  ne 1f
  st(A,C,0)
  st(A,C,NONEXT)
  imm(A,SymbolFn)
  st(A,C,8)
  root_proto A,B
  st(A,C,PROTO)
  proto_method Lconstructor_key,NativeRef+SymbolFn
  proto_method Lstring_key,NativeSymbolText
  proto_method Lvalue_key,NativeSymbolValue
  literal Tag+NativeDescription
  addr(B,Ldescription_key)
  invoke(Ladd_property)
  imm(E,ACCESSOR+CONFIG)
  st(E,D,24)
  literal Tag+Primitive
  mov B,A
  literal Tag+NativeSymbolPrimitive
  invoke(Ladd_property)
  imm(E,CONFIG)
  st(E,D,24)
  literal Tag+ToStringTagSymbol
  mov B,A
  addr(A,Lsymbol_tag)
  imm(E,StrTag)
  bits(A,E)
  invoke(Ladd_property)
  imm(E,CONFIG)
  st(E,D,24)
1:
  tag_object A,C
  leave

Lsymbol_constants:
  entry
  addr(G,Lwell_known)
  literal Tag+Primitive
  mov H,A
1:
  mov B,G
  plus(B,7)
  mov A,H
  invoke(Ladd_property)
  imm(E,0)
  st(E,D,24)
  invoke(Lskip_name)
  literal Tag+Primitive
  cmp H,A
  ne 2f
  literal Tag+IteratorSymbol
  mov H,A
  jump 1b
2:
  plus(H,1)
  literal Tag+IteratorSymbol+14
  cmp H,A
  lo 1b
  leave
