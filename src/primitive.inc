Lbigint_tag: .asciz "BigInt"
.p2align 2

// Lazily create the intrinsic prototype for each primitive type.
Lprimitive_proto:
  imm(B,StrTag)
  cmp A,B
  lo 1f
  imm(C,StringProto)
  jump Lunary
1:
  imm(B,Tag)
  cmp A,B
  lo Lnumber_proto
  minus(B,A)
  plus(B,1)
  cmp B,1
  ls Lthrow_to_object
  big_test A,B
  eq Lbigint_proto
  tagged B,3
  cmp A,B
  hi Lsymbol_proto
Lbool_proto:
  mov C,S
  plus(C,BOOL_PROTO)
  jump Lmake_proto
Lbigint_proto:
  mov C,S
  plus(C,BIG_PROTO)
  jump Lmake_proto
Lnumber_proto:
  mov C,S
  plus(C,NUMBER_PROTO)
Lmake_proto:
  ld(A,C,0)
  cmp A,0
  eq 1f
  ret
1:
  entry
  mov R,C
  imm(B,40)
  invoke(Lallocate_object)
  minus(R,S)
  cmp R,BIG_PROTO
  eq 2f
  imm(A,BoxTag)
  bits(A,C)
2:
  mov B,S
  plus(B,R)
  st(A,B,0)
  keep(A,R)
  cmp R,NUMBER_PROTO
  ne 3f
  imm(A,0)
  st(A,C,BOX_VALUE)
  proto_method Lconstructor_key,NativeRef+ToNumber
  proto_method Lvalue_key,NativeNumberValue
  proto_method Lstring_key,NativeNumberText
  proto_method Larray_locale_key,NativeNumberLocale
  proto_method Lfixed_key,NumberFixed
  proto_method Lexponential_key,NumberExponential
  proto_method Lprecision_key,NumberPrecision
  jump 5f
3:
  cmp R,BOOL_PROTO
  ne 4f
  literal Tag+2
  st(A,C,BOX_VALUE)
  proto_method Lconstructor_key,NativeRef+ToBool
  proto_method Lvalue_key,NativeBoolValue
  proto_method Lstring_key,NativeBoolText
  jump 5f
4:
  proto_method Lconstructor_key,NativeRef+Big
  proto_method Lvalue_key,NativeBigValue
  proto_method Lstring_key,NativeBigText
  proto_method Larray_locale_key,NativeBigLocale
  literal Tag+ToStringTagSymbol
  mov B,A
  addr(A,Lbigint_tag)
  imm(E,StrTag)
  bits(A,E)
  invoke(Ladd_property)
  imm(E,CONFIG)
  st(E,D,24)
5:
  take(A,R)
  leave

// Wrap a primitive. A string wrapper starts without descriptors.
// In: A = flat primitive, open entry frame
// Out: A = tagged wrapper, C = raw wrapper
// Clobbers: B, D, E, F, G, H, T
// Preserves: P, K, J, S
Lbox_primitive:
  keep(A,R)
  invoke(Lprimitive_proto)
  mov R,A
  imm(B,40)
  invoke(Lallocate_object)
  st(R,C,PROTO)
  take(A,R)
  st(A,C,BOX_VALUE)
  imm(B,StrTag)
  cmp A,B
  lo 1f
  imm(B,StringBox)
  st(B,C,OBJ_KIND)
1:
  imm(A,BoxTag)
  bits(A,C)
  leave

// Find the character or length that a key names in a string wrapper.
// In: B = number or tagged string, C = raw wrapper
// Out: D = index of a character, -2 for length, -1 for another key
// Clobbers: E, F, G, H, T
// Preserves: A, B, C, P, K, J, S, R
Lbox_index:
  entry
  keep(A,B)
  invoke(Larray_index)
  cmp D,0
  negv 2f
  keep(C,D)
  ld(A,C,BOX_VALUE)
  invoke(Larray_length)
  take(C,D)
  cmp D,A
  lo 2f
  imm(D,-1)
2:
  take(A,B)
  leave

// Search a string wrapper that has no descriptors. Only a hit creates them.
// In: B = normalized key, C = raw wrapper of kind StringBox
// Out: D = own property or zero
// Clobbers: E, F, G, H, T
// Preserves: A, B, C, P, K, J, S, R
Lbox_scan:
  entry
  imm(D,Tag)
  cmp B,D
  hs 1f
  keep(B,B)
  imm(D,StrTag)
  bits(B,D)
  invoke(Lbox_index)
  take(B,E)
  cmp D,-1
  ne 2f
1:
  imm(D,0)
  leave
2:
  invoke(Lbox_expand)
  invoke(Lscan_plain)
  leave

// Read a character or the length of a string wrapper without descriptors.
// In: B = key, C = tagged wrapper, F = raw wrapper of kind StringBox
// Frame: branch here with the frame of Llookup_receiver open.
Lbox_lookup:
  imm(D,Tag)
  cmp B,D
  lo 1f
  imm(D,StrTag)
  cmp B,D
  lo Llookup_normal
  imm(D,ArrTag)
  cmp B,D
  hs Llookup_normal
1:
  keep(B,C)
  mov C,F
  invoke(Lbox_index)
  ld(E,C,BOX_VALUE)
  take(B,C)
  cmp D,-1
  eq Llookup_normal
  mov A,B
  mov B,E
  invoke(Lbox_character)
  imm(D,1)
  leave
Lbox_character:
  entry
  jump Lstring_index

// Create the immutable length and enumerable UTF-16 index properties.
// Everything that lists or changes descriptors calls this first. The kind
// changes last, so an allocation failure leaves the wrapper as it was.
// In: C = raw wrapper of kind StringBox
// Out: its descriptors are linked and its kind is zero
// Clobbers: D, E, F, T
// Preserves: A, B, C, G, H, P, K, J, S, R
Lbox_expand:
  entry
  keep(A,B)
  keep(G,H)
  keep(P,K)
  mov R,C
  imm(A,0)
  st(A,R,OBJ_HEAD)
  ld(A,R,BOX_VALUE)
  invoke(Lstring_units)
  mov P,A
  mov K,B
  mov A,B
  invoke(Llength_number_value)
  mov C,R
  addr(B,Llength_name)
  invoke(Lproperty_append)
  imm(E,0)
  st(E,D,PROP_FLAGS)
  imm(A,0)
1:
  cmp A,K
  eq 2f
  keep(A,P)
  invoke(Llength_number_value)
  invoke(Lto_text)
  invoke(Lpool_string)
  keep(A,R)
  mov A,P
  imm(B,1)
  invoke(Lstring_text)
  take(B,C)
  invoke(Lproperty_append)
  imm(E,ENUMERABLE)
  st(E,D,PROP_FLAGS)
  take(A,P)
  plus(A,1)
  plus(P,2)
  jump 1b
2:
  imm(A,0)
  st(A,R,OBJ_KIND)
  // The decoded units were scratch. Release them if they still end the heap.
  ld(A,S,HEAP)
  cmp A,P
  ne 3f
  shlq(K,1)
  minus(P,K)
  st(P,S,HEAP)
3:
  mov C,R
  take(P,K)
  take(G,H)
  take(A,B)
  leave

Llength_number_value:
#ifdef __aarch64__
  ucvtf d0,A
#else
  cvtsi2sd xmm0,A
#endif
  fpout(A)
  ret

Lprimitive_methods:
  imm(B,BoxTag)
  cmp A,B
  lo 1f
  imm(B,FnTag)
  cmp A,B
  hs Lthrow_primitive_receiver
  untag A
  ld(A,A,BOX_VALUE)
1:
  cmp C,NumberFixed
  lo 1f
  imm(B,Tag)
  cmp A,B
  hs Lthrow_primitive_receiver
  invoke(Ldecimal_method)
  jump Ldispatch_done
1:
  mov E,C
  cmp E,NativeNumberLocale
  lo 1f
  imm(E,NativeNumberValue)
  eq 2f
  imm(E,NativeBigValue)
  jump 2f
1:
  cmp E,NativeNumberText
  lo 2f
  minus(E,3)
2:
  cmp E,NativeBoolValue
  ne 3f
  tagged B,2
  mov H,A
  minus(H,B)
  cmp H,1
  hi Lthrow_primitive_receiver
  cmp C,NativeBoolText
  ne Ldispatch_done
  jump 6f
3:
  cmp E,NativeNumberValue
  ne 4f
  imm(B,Tag)
  cmp A,B
  hs Lthrow_primitive_receiver
  jump 5f
4:
  big_test A,B
  ne Lthrow_primitive_receiver
5:
  cmp C,NativeNumberLocale
  lo 5f
#ifndef LJS_NO_INTL
  invoke(Lintl_number_local)
  jump Ldispatch_done
#else
  imm(F,0)
#endif
5:
  cmp C,NativeNumberText
  lo Ldispatch_done
  cmp F,0
  eq 6f
  ld(B,D,-16)
  imm(E,Tag)
  cmp B,E
  eq 6f
  keep(A,R)
  mov A,B
  mov R,C
  invoke(Lstring_integer)
  mov F,A
  take(A,R)
  cmp F,2
  lo Lthrow_radix
  cmp F,36
  hi Lthrow_radix
  cmp F,10
  eq 6f
  big_test A,B
  eq 7f
  invoke(Lradix_text)
  jump Ldispatch_done
6:
  invoke(Lpool_text)
  jump Ldispatch_done
7:
  invoke(Lbigint_radix)
  imm(B,StrTag)
  bits(A,B)
  jump Ldispatch_done

// Format the number in A in radix F like V8. Fraction digits stop once
// they identify the value. Integer digits past its precision are zero.
Lradix_text:
  entry
  mov H,A
  shlq(A,1)
  mov C,A
  shrq(C,53)
  cmp C,2047
  eq 10f
  shrq(A,1)
  cmp A,0
  ne 1f
  imm(H,0)
1:
  ld(B,S,HEAP)
  mov C,S
  plus(C,SCRIPT_SIZE)
  minus(C,2200)
  cmp B,C
  hs Lthrow_limit
  mov E,B
  plus(E,1100)
  mov D,E
  mov C,A
  plus(C,1)
#ifdef __aarch64__
  fmov d4,A
  frintz d0,d4
  fsub d1,d4,d0
  fmov d2,C
  fsub d2,d2,d4
  fmov d5,0.5
  fmul d2,d2,d5
  mov C,1
  fmov d5,C
  fmax d2,d2,d5
  scvtf d3,F
  fcmp d1,d2
  b.lt 5f
#else
  movq xmm4,A
  roundsd xmm0,xmm4,3
  movapd xmm1,xmm4
  subsd xmm1,xmm0
  movq xmm2,C
  subsd xmm2,xmm4
  mov C,0x3fe0000000000000
  movq xmm5,C
  mulsd xmm2,xmm5
  mov C,1
  movq xmm5,C
  maxsd xmm2,xmm5
  cvtsi2sd xmm3,F
  ucomisd xmm1,xmm2
  jb 5f
#endif
  imm(C,46)
  put(c,D,0)
  plus(D,1)
1:
#ifdef __aarch64__
  fmul d1,d1,d3
  fmul d2,d2,d3
  fcvtzs G,d1
  scvtf d4,G
  fsub d1,d1,d4
#else
  mulsd xmm1,xmm3
  mulsd xmm2,xmm3
  cvttsd2si G,xmm1
  cvtsi2sd xmm4,G
  subsd xmm1,xmm4
#endif
  mov C,G
  invoke(Lradix_digit)
  put(c,D,0)
  plus(D,1)
#ifdef __aarch64__
  fmov d4,0.5
  fcmp d1,d4
  b.gt 2f
  ne 4f
  tbz G,0,4f
2:
  fadd d4,d1,d2
  fmov d5,1.0
  fcmp d4,d5
  b.le 4f
#else
  mov C,0x3fe0000000000000
  movq xmm4,C
  ucomisd xmm1,xmm4
  ja 2f
  jne 4f
  test G,1
  jz 4f
2:
  movapd xmm4,xmm1
  addsd xmm4,xmm2
  mov C,0x3ff0000000000000
  movq xmm5,C
  ucomisd xmm4,xmm5
  jbe 4f
#endif
3:
  minus(D,1)
  cmp D,E
  ne 2f
#ifdef __aarch64__
  fmov d4,1.0
  fadd d0,d0,d4
#else
  mov C,0x3ff0000000000000
  movq xmm4,C
  addsd xmm0,xmm4
#endif
  jump 5f
2:
  byte(c,D,0)
  minus(C,48)
  cmp C,9
  ls 2f
  minus(C,39)
2:
  plus(C,1)
  cmp C,F
  hs 3b
  invoke(Lradix_digit)
  put(c,D,0)
  plus(D,1)
  jump 5f
4:
#ifdef __aarch64__
  fcmp d1,d2
  b.ge 1b
#else
  ucomisd xmm1,xmm2
  jae 1b
#endif
5:
  imm(C,0)
  put(c,D,0)
  plus(D,1)
6:
#ifdef __aarch64__
  fdiv d4,d0,d3
  fmov C,d4
#else
  movapd xmm4,xmm0
  divsd xmm4,xmm3
  movq C,xmm4
#endif
  shrq(C,52)
  cmp C,1075
  ls 7f
#ifdef __aarch64__
  fmov d0,d4
#else
  movapd xmm0,xmm4
#endif
  imm(C,48)
  minus(E,1)
  put(c,E,0)
  jump 6b
7:
#ifdef __aarch64__
  fcvtzu C,d0
  udiv G,C,F
  msub C,G,F,C
  frintz d5,d0
  fsub d5,d0,d5
  scvtf d4,C
  fadd d4,d4,d5
  fsub d0,d0,d4
  fdiv d0,d0,d3
#else
  cvttsd2si A,xmm0
  xor edx,edx
  div F
  roundsd xmm5,xmm0,3
  movapd xmm6,xmm0
  subsd xmm6,xmm5
  cvtsi2sd xmm4,C
  addsd xmm4,xmm6
  subsd xmm0,xmm4
  divsd xmm0,xmm3
#endif
  invoke(Lradix_digit)
  minus(E,1)
  put(c,E,0)
#ifdef __aarch64__
  fcmp d0,0.0
  b.gt 7b
#else
  xorpd xmm4,xmm4
  ucomisd xmm0,xmm4
  ja 7b
#endif
  cmp H,0
  negv 8f
  jump 9f
8:
  imm(C,45)
  minus(E,1)
  put(c,E,0)
9:
  st(D,S,HEAP)
  mov A,E
  jump Lreturn_pooled_scratch
10:
  mov A,H
  jump Lbox_text
Lradix_digit:
  cmp C,10
  lo 1f
  plus(C,39)
1:
  plus(C,48)
  ret
