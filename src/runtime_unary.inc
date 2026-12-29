// A template literal in generated code keeps a string as it is.
Lunary_code:
  cmp C,TOK_ADDEND
  hi Lunary
  cmp C,TOK_TEXT
  lo 1f
  tagged D,3
  cmp A,D
  ls 9f
  imm(D,StrTag)
  xorq(D,A)
  shrq(D,48)
  jz(D,9f)
  entry
  imm(B,0)
  cmp C,TOK_TEXT
  ne 2f
  imm(B,2)
2:
  invoke(Lto_primitive)
  invoke(Lis_symbol)
  eq Lthrow_symbol_string
  leave
1:
  cmp C,Template
  ne Lunary
  imm(D,StrTag)
  xorq(D,A)
  shrq(D,48)
  jnz(D,Lunary)
9:
  ret
// In: A = value, C = operator (engine.h)
// Out: A = result
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lunary:
  cmp C,TOK_SEAL
  ne 1f
  ld(B,S,APPEND_OPEN)
  cmp A,B
  ne 2f
  imm(B,0)
  st(B,S,APPEND_OPEN)
2:
  ret
1:
  entry
  mov R,C
  cmp R,Typeof
  eq Ltypeof
  cmp R,StringProto
  eq Lbuiltin_proto
  // Bit 47 marks string nodes and primitive cells.
#ifdef __aarch64__
  tbz A,47,21f
#else
  bt A,47
  jnc 21f
#endif
  big_test A,D
  ne 20f
  cmp R,ToNumeric
  eq Lunary_done
  cmp R,ToNumber
  eq Lbigint_unary
  cmp R,Inc
  eq Lbigint_unary
  cmp R,Dec
  eq Lbigint_unary
  cmp R,45
  eq Lbigint_unary
  cmp R,126
  eq Lbigint_unary
  cmp R,Big
  eq Lunary_done
  jump 21f
20:
  invoke(Lflatten)
21:
  cmp R,FromChar
  eq Lfrom_char
  cmp R,Template
  eq Ltemplate_value
  cmp R,ArrayCtor
  eq Lmake_array
  cmp R,91
  eq Lnew_array
  cmp R,ToString
  eq Lto_string
  cmp R,NativeSymbolFor
  eq Lsymbol_make
  cmp R,ParseFloat
  eq Lparse_float
  cmp R,IsInteger
  eq Linteger_test
  cmp R,IsSafeInteger
  eq Linteger_test
  cmp R,GetProto
  hs Lobject_unary
  cmp R,ToNumeric
  ne 1f
  imm(B,1)
  invoke(Lto_primitive)
  big_test A,B
  eq Lunary_done
  invoke(Lto_number)
  leave
1:
  cmp R,Big
  ne 1f
  imm(B,1)
  invoke(Lto_primitive)
  imm(B,Tag)
  mov C,A
  minus(C,B)
  cmp C,1
  ls Lthrow_to_bigint
  imm(B,StrTag)
  cmp A,B
  mov R,A
  lo 2f
  invoke(Lbigint_convert)
  imm(B,Tag)
  cmp A,B
  eq Lthrow_text_bigint
  jump Lunary_done
2:
  invoke(Lbigint_convert)
  imm(B,Tag)
  cmp A,B
  eq Lthrow_fraction_bigint
  cmp D,0
  ne Lthrow_fraction_bigint
  leave
1:
  cmp R,DateCtor
  ne 1f
  invoke(Lto_number)
  imm(B,40)
  keep(A,R)
  invoke(Lallocate_object)
  take(B,R)
  st(R,C,8)
  st(B,C,32)
  ld(B,S,DATE_PROTO)
  cmp B,0
  ne 2f
  keep(A,C)
  literal Tag+NativeRef+DateCtor
  mov C,A
  addr(B,Lproto_key)
  imm(D,StrTag)
  bits(B,D)
  invoke(Llookup)
  mov B,A
  take(A,C)
2:
  st(B,C,PROTO)
  leave
1:
  cmp R,FromPoint
  eq Lfrom_char
  cmp R,SymbolFn
  eq Lsymbol_make
  cmp R,Wrap
  ne 1f
  invoke(Lcallable)
  eq Lunary_done
  imm(B,ArrTag)
  cmp A,B
  hs Lunary_done
  imm(B,Tag)
  minus(B,A)
  cmp B,0
  eq 2f
  plus(B,1)
  cmp B,0
  ne 3f
2:
  imm(R,Object)
  jump 1f
3:
  imm(R,Box)
1:
  cmp R,Box
  eq Lbox_primitive
  cmp R,GlobalNaN
  ne 1f
  invoke(Lto_number)
  jump Lis_nan
1:
  cmp R,GlobalFinite
  ne 1f
  invoke(Lto_number)
  jump Lis_finite
1:
  cmp R,Name
  eq Lthrow_reference_error
  cmp R,Throw
  eq Lraise
  cmp R,Const
  eq Lthrow_constant
  cmp R,Delete
  eq Lthrow_undeleted
  cmp R,ArrayOf
  eq Lmake_array
  cmp R,ArrayIs
  eq Lis_array
  cmp R,Object
  ne 1f
  invoke(Lnew_fields)
  leave
1:
  cmp R,Void
  eq Lreturn_undefined
  cmp R,IsNaN
  eq Lis_nan
  cmp R,IsFinite
  eq Lis_finite
  cmp R,ToBool
  eq Lboolean
  cmp R,33
  eq Lboolean
  cmp R,Assert
  eq Lboolean
  imm(B,Tag)
  cmp A,B
  lo 1f
  imm(B,1)
  invoke(Lto_primitive)
1:
  big_test A,B
  eq Lbigint_unary
  invoke(Lto_number)
  cmp R,43
  eq Lunary_done
  cmp R,ToNumber
  eq Lunary_done
  cmp R,45
  ne 1f
  imm(B,0x8000000000000000)
  xorq(A,B)
Lunary_done:
  leave
1:
  cmp R,Inc
  eq Lunary_step
  cmp R,Dec
  eq Lunary_step
  cmp R,126
  ne 2f
  invoke(Lto_int32)
#ifdef __aarch64__
  mvn w0,w0
  scvtf d0,w0
#else
  not eax
  cvtsi2sd xmm0,eax
#endif
  fpout(A)
  leave
// A = number, R = Inc or Dec
Lunary_step:
  imm(B,One)
  cmp R,Inc
  eq 3f
  imm(B,MinusOne)
3:
#ifdef __aarch64__
  fmov d0,A
  fmov d1,B
  fadd d0,d0,d1
#else
  movq xmm0,A
  movq xmm1,B
  addsd xmm0,xmm1
#endif
  fpout(A)
  leave
Lmath_number:
  entry
  mov R,C
2:
  argfp(A)
  cmp R,MathBase
  hs Lmath_unary
  cmp R,Abs
  ne 3f
  shlq(A,1)
  shrq(A,1)
  leave
3:
  cmp R,Sqrt
  ne 4f
#ifdef __aarch64__
  fsqrt d0,d0
#else
  sqrtsd xmm0,xmm0
#endif
  fpout(A)
  leave
4:
  cmp R,Floor
  ne 5f
#ifdef __aarch64__
  frintm d0,d0
#else
  roundsd xmm0,xmm0,1
#endif
  jump Lfloat_result
5:
  cmp R,Ceil
  ne 6f
#ifdef __aarch64__
  frintp d0,d0
#else
  roundsd xmm0,xmm0,2
#endif
  jump Lfloat_result
6:
  cmp R,Trunc
  ne 7f
#ifdef __aarch64__
  frintz d0,d0
#else
  roundsd xmm0,xmm0,3
#endif
  jump Lfloat_result
7:
  cmp R,Round
  ne 8f
#ifdef __aarch64__
  frintm d1,d0
  fsub d2,d0,d1
  fmov d3,0.5
  fcmp d2,d3
  frintp d0,d0
  fcsel d0,d0,d1,ge
#else
  roundsd xmm1,xmm0,1
  movapd xmm2,xmm0
  subsd xmm2,xmm1
  imm(A,0x3fe0000000000000)
  movq xmm3,A
  ucomisd xmm2,xmm3
  jb 1f
  roundsd xmm1,xmm0,2
1:
  movapd xmm0,xmm1
#endif
  jump Lfloat_result
8:
  cmp R,Sin
  ne 9f
  system(sin)
  jump Lfloat_result
9:
  cmp R,Cos
  ne 1f
  system(cos)
  jump Lfloat_result
1:
  cmp R,Log
  ne 2f
  system(log)
  jump Lfloat_result
2:
  cmp R,Exp
  ne Lthrow_type_error
  system(exp)
Lfloat_result:
  fpout(A)
  leave

Lprint_arguments:
  entry
  keep(P,K)
  mov R,A
  mov P,A
  shlq(P,4)
  plus(P,B)
  ld(K,S,HEAP)
  cmp R,0
  ne 1f
  addr(A,Lempty)
  jump 2f
1:
5:
  minus(P,16)
  ld(A,P,0)
  imm(B,Inf)
  cmp A,B
  ls 1f
  // Only a number is sure to leave no text in use.
  invoke(Lto_text)
  ld(K,S,HEAP)
  jump 4f
1:
  invoke(Lto_text)
4:
  minus(R,1)
  imm(B,0)
  cmp R,0
  ne 3f
2:
  imm(B,1)
3:
  mov C,S
  system(js_print)
  st(K,S,HEAP)
  cmp R,0
  ne 5b
  take(P,K)
Lreturn_undefined:
  imm(A,Tag)
  leave
Lto_string:
  invoke(Lis_symbol)
  ne 1f
  invoke(Lsymbol_string)
  leave
1:
  imm(B,2)
  invoke(Lto_primitive)
  invoke(Lis_symbol)
  eq Lthrow_symbol_string
  jump Lbox_text
// Convert a primitive that is not a symbol to a collected string.
// In: A = primitive other than a symbol
// Out: A = tagged string
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lpool_text:
  entry
Lbox_text:
  // Only a number is always formatted into a new linear allocation.
  imm(B,Tag)
  cmp A,B
  hs 1f
  keep(A,A)
  mov A,SP
  imm(B,1)
  imm(C,JOIN_NEW)
  invoke(Ljoin_values)
  plus(SP,16)
  leave
// B is where the scratch used to build the string starts.
Lreturn_pooled_scratch:
  ld(C,S,HEAP)
  minus(C,A)
  invoke(Lpool_string)
  cmp A,B
  hs 91f
  st(B,S,HEAP)
91:
  mov B,C
  jump Lbox_result
Lreturn_pooled_string:
  invoke(Lpool_string)
  jump Lreturn_string
// The completed result can carry a header once no caller needs the bytes.
Lreturn_pooled_result:
  ld(B,S,HEAP)
  minus(B,A)
  invoke(Lpool_string)
Lbox_result:
  cmp B,STR_NODE_MIN
  ls Lreturn_string
  imm(C,0)
  keep(A,C)
  minus(B,1)
  invoke(Lstring_edges)
  jump Lnode_result
1:
  invoke(Lto_text)
Lreturn_string:
  imm(B,StrTag)
  bits(A,B)
Lreturn_value:
  leave
Ltypeof:
  invoke(Ltype_index)
  shlq(B,TYPE_NAME_SHIFT)
  addr(A,Ltype_names)
  plus(A,B)
  jump Lreturn_string

// In: A = value
// Out: B = TYPE_*
// Clobbers: T
// Preserves: A, C, D, E, F, G, H, P, K, J, S, R
Ltype_index:
  imm(B,Tag)
  cmp A,B
  lo 3f
  eq 2f
  entry
  mov B,A
  shrq(B,48)
  imm(T,(StrTag>>48)&65535)
  cmp B,T
  eq 4f
  imm(T,(ObjTag>>48)&65535)
  cmp B,T
  ne 1f
  mov B,A
  untag B
  ld(B,B,OBJ_KIND)
  cmp B,HostDDA
  eq 5f
1:
  invoke(Lcallable)
  eq 6f
  big_test A,B
  eq 7f
  tagged B,1
  cmp A,B
  eq 8f
  imm(B,ArrTag)
  cmp A,B
  hs 8f
  tagged B,Primitive
  cmp A,B
  hs 9f
  imm(B,TYPE_BOOLEAN)
  leave
2:
  imm(B,TYPE_UNDEFINED)
  ret
3:
  imm(B,TYPE_NUMBER)
  ret
4:
  imm(B,TYPE_STRING)
  leave
5:
  imm(B,TYPE_UNDEFINED)
  leave
6:
  imm(B,TYPE_FUNCTION)
  leave
7:
  imm(B,TYPE_BIGINT)
  leave
8:
  imm(B,TYPE_OBJECT)
  leave
9:
  imm(B,TYPE_SYMBOL)
  leave
Lis_nan:
  imm(B,Tag)
  cmp A,B
  hs Lreturn_false
  shlq(A,1)
  imm(B,0xffe0000000000000)
  cmp A,B
  hi Lreturn_true
  jump Lreturn_false
Lis_finite:
  shlq(A,1)
  imm(B,0xffe0000000000000)
  cmp A,B
  lo Lreturn_true
  jump Lreturn_false
Lboolean:
  invoke(Lis_truthy)
  cmp R,Assert
  ne 1f
  cmp A,0
  eq Ltrap
  jump Lreturn_undefined
1:
  cmp R,33
  ne 2f
  xorq(A,1)
2:
  cmp A,0
  eq Lreturn_false
Lreturn_true:
  tagged A,3
  leave
Lreturn_false:
  tagged A,2
  leave

// Fixed slots in the order of TYPE_*. Every typeof returns one of them.
.macro type_name text
  .asciz "\text"
  .balign 1<<TYPE_NAME_SHIFT
.endm
.p2align TYPE_NAME_SHIFT
Ltype_names:
Lundefined: type_name undefined
Lobject_type: type_name object
Lbool_type: type_name boolean
Lnumber_type: type_name number
Lstring_type: type_name string
Lfunction_type: type_name function
Lsymbol_type: type_name symbol
Lbigint_type: type_name bigint

Linfinity_text: .asciz "Infinity"
Lnull: .asciz "null"
Ltrue: .asciz "true"
Lfalse: .asciz "false"
Lobject_text: .asciz "[object Object]"
Llength_name: .asciz "length"
.p2align 2
