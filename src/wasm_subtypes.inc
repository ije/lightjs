// Check declared subtyping after the entire recursive group is available.
Lverify_types:
  plus(T,7)
  mask(T,-8)
  st(T,J,TypePool)
  invoke(Lsuper_rows)
  ld32(r,J,Types)
1:
  cmp R,0
  eq Lsection_end
  minus(R,1)
  mov G,R
  shlq(G,3)
  plus_at G,J,AtTypeInfo
  ld32(h,G,4)
  cmp H,0
  eq 1b
  minus(H,1)
  shlq(H,5)
  plus(H,VmTypes)
  plus(H,J)
  mov S,R
  shlq(S,5)
  plus(S,VmTypes)
  plus(S,J)
  byte(g,G,0)
  invoke(Lverify_fields)
  cmp G,0x60
  ne 1b
  plus(H,16)
  plus(S,16)
  imm(G,0)
  invoke(Lverify_fields)
  jump 1b

// Fill the rows of AtSupers. A supertype comes before its subtypes.
// In: J = module
// Clobbers: A, B, C, D, E, F, G
Lsuper_rows:
  ld(C,J,AtSupers)
  ld(D,J,AtTypeInfo)
  ld(E,J,AtTypeIds)
  ld32(g,J,Types)
1:
  jz(G,4f)
  ld32(b,D,4)
  jz(B,2f)
  minus(B,1)
  shlq(B,SuperShift)
  plus_at B,J,AtSupers
  imm(F,SuperKind)
3:
  minus(F,4)
  ld32(a,B,F)
  mov T,C
  plus(T,F)
  st32(a,T,0)
  jnz(F,3b)
2:
  byte(b,D,2)
  cmp B,SuperDepth
  hs 2f
  shlq(B,2)
  plus(B,C)
  ld32(a,E,TypeId)
  st32(a,B,0)
2:
  byte(a,D,0)
  st32(a,C,SuperKind)
  plus(C,1<<SuperShift)
  plus(D,8)
  plus(E,8)
  minus(G,1)
  jump 1b
4:
  ret

// Select the code for a test of the type in RefImm.
// Out: A and RefForm = CAST_*, RefField and RefObject
// Clobbers: B, C
Lcast_form:
  ld(B,J,RefImm)
  imm(A,CAST_I31)
  cmp B,0x6c
  eq 3f
  imm(C,0x5f)
  cmp B,0x6b
  eq 1f
  imm(C,0x5e)
  cmp B,0x6a
  ne 2f
1:
  imm(A,CAST_OBJECT)
  imm(B,SuperKind)
  jump 4f
2:
  imm(A,CAST_RUNTIME)
  cmp B,256
  lo 3f
  shrq(B,8)
  minus(B,1)
  shlq(B,3)
  mov C,B
  plus_at B,J,AtTypeInfo
  plus_at C,J,AtTypeIds
  ld32(c,C,TypeId)
  st32(c,J,RefObject)
  byte(c,B,0)
  byte(b,B,2)
  cmp B,SuperDepth
  hs 3f
  shlq(B,2)
  imm(A,CAST_OBJECT)
  cmp C,0x60
  ne 5f
  imm(A,CAST_FUNC)
  jump 5f
4:
  st32(c,J,RefObject)
5:
  st32(b,J,RefField)
3:
  st32(a,J,RefForm)
  ret

Lverify_fields:
  entry
  ld32(c,H,8)
  ld32(d,S,8)
  cmp C,D
  hi Lbad
  eq 1f
  cmp G,0x5f
  ne Lbad
1:
  ld(E,H,0)
  ld(F,S,0)
  shlq(C,2)
2:
  cmp C,0
  eq 5f
  minus(C,4)
  ld32(a,E,C)
  ld32(b,F,C)
  cmp A,B
  eq 2b
  mov D,A
  bits(D,B)
  shrq(D,31)
  cmp D,0
  eq 4f
  mov D,A
  xorq(D,B)
  shrq(D,31)
  cmp D,0
  ne Lbad
  imm(D,0x7fffffff)
  mask(A,D)
  mask(B,D)
  keep(A,B)
  invoke(Lmatch_type)
  take(B,A)
  jump 3f
4:
  cmp G,0x60
  ne 3f
  mov D,A
  mov A,B
  mov B,D
3:
  invoke(Lmatch_type)
  jump 2b
5:
  leave

Lref_top:
  cmp A,256
  lo 1f
  shrq(A,8)
  minus(A,1)
  shlq(A,3)
  plus_at A,J,AtTypeInfo
  byte(a,A,0)
  cmp A,0x60
  eq 2f
  jump 3f
1:
  mask(A,127)
  cmp A,0x70
  eq 2f
  cmp A,0x73
  eq 2f
  cmp A,0x6f
  eq 4f
  cmp A,0x72
  eq 4f
  cmp A,0x69
  eq 5f
  cmp A,0x74
  eq 5f
3:
  imm(A,0x6e)
  ret
2:
  imm(A,0x70)
  ret
4:
  imm(A,0x6f)
  ret
5:
  imm(A,0x69)
  ret

// B is the actual type and A the required type. Preserve live compiler state.
Lmatch_type:
  // 128 is the non-null bottom reference in unreachable code.
  cmp B,128
  ne 1f
  mov B,A
  mask(B,127)
  cmp B,0x74
  hi Lbad
  imm(B,128)
  jump 9f
1:
  cmp B,0
  eq 9f
  cmp A,B
  eq 9f
  entry
  keep(A,B)
  invoke(Lsubtype_test)
  cmp A,0
  eq Lbad
  take(A,B)
#ifdef __aarch64__
  mov A,B
#endif
  leave
9:
#ifdef __aarch64__
  mov A,B
#endif
  ret

// Compare normalized types across instances, in both directions for mutable
// imports. Plain JS values have no owner and only use abstract types.
wasm_entry js_wasm_matches
  enter_vm
  mov J,arg0
  cmp J,0
  eq 1f
  ld(J,J,Module)
1:
  cmp D,0
  eq 2f
  ld(D,D,Module)
2:
  mov A,C
  cmp E,0
  eq 3f
  keep(A,B)
  invoke(Lforeign_subtype)
  cmp A,0
  eq Lreturn
  take(B,A)
  mov C,J
  mov J,D
  mov D,C
3:
  invoke(Lforeign_subtype)
  leave_vm

Lsubtype_test:
  keep(C,D)
  mov D,J
  jump Ltest_type
// D owns the actual type. J owns the expected type.
Lforeign_subtype:
  keep(C,D)
Ltest_type:
  keep(E,F)
  mov C,A
  mask(C,128)
  mov E,B
  mask(E,128)
  cmp E,C
  lo Lno_subtype
  imm(C,-129)
  mask(A,C)
  mask(B,C)
  cmp A,256
  lo 1f
  mov F,A
  shrq(F,5)
  minus(F,8)
  plus_at F,J,AtTypeIds
  ld32(f,F,TypeId)
  jump 2f
1:
  imm(F,0)
2:
  cmp B,256
  lo 3f
1:
  mov C,B
  shrq(C,5)
  minus(C,8)
  plus_at C,D,AtTypeIds
  ld32(e,C,TypeId)
  cmp E,F
  eq 8f
  ld(E,D,AtTypeIds)
  minus(C,E)
  plus_at C,D,AtTypeInfo
  ld32(e,C,4)
  cmp E,0
  eq 2f
  mov B,E
  shlq(B,8)
  jump 1b
2:
  byte(b,C,0)
  cmp B,0x60
  ne 2f
  imm(B,0x70)
  jump 3f
2:
  plus(B,12)
3:
  cmp A,B
  eq 8f
  cmp B,0x71
  eq 6f
  cmp B,0x74
  ne 9f
  cmp A,0x69
  eq 8f
  jump Lno_subtype
9:
  cmp B,0x73
  ne 4f
  cmp A,0x70
  eq 8f
  cmp A,256
  lo Lno_subtype
  shrq(A,5)
  minus(A,8)
  plus_at A,J,AtTypeInfo
  byte(a,A,0)
  cmp A,0x60
  ne Lno_subtype
  jump 8f
4:
  cmp B,0x72
  ne 5f
  cmp A,0x6f
  eq 8f
  jump Lno_subtype
5:
  cmp B,0x6a
  lo Lno_subtype
  cmp B,0x6d
  hi Lno_subtype
  cmp A,0x6e
  eq 8f
  cmp A,0x6d
  ne Lno_subtype
  jump 8f
6:
  cmp A,256
  lo 7f
  shrq(A,5)
  minus(A,8)
  plus_at A,J,AtTypeInfo
  byte(a,A,0)
  cmp A,0x60
  eq Lno_subtype
  jump 8f
7:
  cmp A,0x6a
  lo Lno_subtype
  cmp A,0x6e
  hi Lno_subtype
8:
  imm(A,1)
  take(E,F)
  take(C,D)
  ret
Lno_subtype:
  imm(A,0)
  take(E,F)
  take(C,D)
  ret
