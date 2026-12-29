// Normalized value types keep the binary code in the low byte. Indexed heap
// types use (index + 1) << 8. Bit 7 marks a non-nullable reference.

// Check that A is a function type and replace it with the first index of the
// same type. Clobbers B and flags.
.macro check_func_type
  mov B,A
  shlq(B,3)
  plus_at B,J,AtTypeInfo
  byte(b,B,0)
  cmp B,0x60
  ne Lbad
  shlq(A,3)
  plus_at A,J,AtTypeIds
  ld32(a,A,TypeFirst)
.endm

Lnumeric:
  read(a)
  cmp A,V128
  hs 1f
  cmp A,0x63
  eq Lheap_type
  cmp A,0x64
  ne Labs_type
  entry
  invoke(Lheap_type)
  bits(A,128)
  leave
1:
  cmp A,127
  hi Lbad
  ret

Lheap_type:
  read(a)
  cmp A,64
  lo 2f
  cmp A,128
  lo Labs_type
  entry
  keep(B,C)
  keep(D,E)
  keep(F,F)
  imm(E,33)
  imm(F,1)
  invoke(Lleb)
  take(F,B)
  take(D,E)
  take(B,C)
#ifdef __aarch64__
  take(R,x30)
#else
  pop R
#endif
2:
  keep(B,C)
  ld32(b,J,TypeLimit)
  cmp A,B
  hs Lbad
  plus(A,1)
  shlq(A,8)
  take(B,C)
  ret
Labs_type:
  cmp A,0x69
  lo Lbad
  cmp A,0x74
  hi Lbad
  ret

Ltypes:
  st32(r,J,TypeGroups)
  mov S,J
  plus(S,VmTypes)
  ld(T,J,TypePool)
Ltype_group:
  ld32(a,J,TypeGroups)
  cmp A,0
  eq Lverify_types
  minus(A,1)
  st32(a,J,TypeGroups)
  imm(R,1)
  read(a)
  cmp A,0x4e
  ne 1f
  invoke(Lu32)
  mov R,A
  cmp R,0
  eq Ltype_group
  jump 2f
1:
  minus(P,1)
2:
  ld32(a,J,Types)
  st32(a,J,GroupStart)
  plus(A,R)
  imm32 B,MaxTypes
  cmp A,B
  hi Llimit
  st32(a,J,TypeLimit)
Lsubtype:
  ld32(g,J,Types)
  mov A,G
  plus(A,1)
  st32(a,J,Types)
  shlq(G,3)
  plus_at G,J,AtTypeInfo
  imm(A,1)
  put(a,G,1)
  read(a)
  cmp A,0x4f
  eq 1f
  cmp A,0x50
  ne 3f
  imm(A,0)
  put(a,G,1)
1:
  invoke(Lu32)
  cmp A,0
  eq 2f
  cmp A,1
  ne Lbad
  invoke(Lu32)
  plus(A,1)
  ld32(b,J,Types)
  cmp A,B
  hs Lbad
  st32(a,G,4)
  minus(A,1)
  shlq(A,3)
  plus_at A,J,AtTypeInfo
  byte(b,A,1)
  cmp B,0
  ne Lbad
  byte(b,A,2)
  plus(B,1)
  cmp B,MaxSubtyping
  hi Llimit
  put(b,G,2)
  byte(b,A,0)
  read(a)
  cmp A,B
  ne Lbad
  jump 3f
2:
  read(a)
3:
  put(a,G,0)
  cmp A,0x60
  eq Lfunction_type
  cmp A,0x5f
  eq 1f
  cmp A,0x5e
  ne Lbad
  imm(A,1)
  jump 2f
1:
  invoke(Lu32)
2:
  imm(B,MaxFields)
  cmp A,B
  hi Llimit
  mov G,A
  st(T,S,0)
  st32(a,S,8)
  st32(a,S,12)
  plus(S,32)
  cmp G,0
  eq Ltype_done
3:
  read(a)
  cmp A,0x77
  eq 4f
  cmp A,0x78
  eq 4f
  minus(P,1)
  invoke(Lnumeric)
4:
  cmp A,V128
  ne 5f
  ld32(b,S,-20)
  plus(B,1)
  st32(b,S,-20)
5:
  mov B,A
  minus(B,0x77)
  cmp B,127-0x77
  ls 6f
  mov B,A
  bits(B,128)
  cmp B,I31Ref|128
  eq 6f
  imm(B,1)
  st32(b,S,TypeTraced-32)
6:
  read(b)
  cmp B,1
  hi Lbad
  shlq(B,31)
  bits(A,B)
  st32(a,T,0)
  plus(T,4)
  minus(G,1)
  cmp G,0
  ne 3b
  jump Ltype_done

Lfunction_type:
  imm(H,2)
1:
  invoke(Lu32)
  cmp A,MaxSignature
  hi Llimit
  st(T,S,0)
  st32(a,S,8)
  mov G,A
  mov F,A
  cmp G,0
  eq 3f
2:
  invoke(Lnumeric)
  st32(a,T,0)
  plus(T,4)
  cmp A,V128
  ne 4f
  plus(F,1)
4:
  minus(G,1)
  cmp G,0
  ne 2b
3:
  st32(f,S,12)
  plus(S,16)
  minus(H,1)
  cmp H,0
  ne 1b
Ltype_done:
  minus(R,1)
  cmp R,0
  ne Lsubtype
  keep(P,K)
  keep(S,S)
  ld32(k,J,GroupStart)
  mov P,K
  mov S,K
  shlq(S,5)
  plus(S,VmTypes)
  plus(S,J)
  plus(T,7)
  mask(T,-8)
  mov R,T
  plus(T,40)

// Intern the entire recursion group. Within the group use relative indices,
// outside it use the identity of the referenced type in an earlier group.
Lgroup_type:
  mov A,P
  shlq(A,3)
  plus_at A,J,AtTypeInfo
  ld32(b,A,0)
  ld32(a,A,4)
  ld32(g,S,8)
  ld32(h,S,24)
  mov C,H
  shlq(C,32)
  bits(B,C)
  plus(H,G)
  shlq(G,16)
  bits(B,G)
  st(B,T,0)
  plus(T,8)
  shlq(A,8)
  invoke(Lgroup_key)
  ld(G,S,0)
1:
  cmp H,0
  eq 2f
  ld32(a,G,0)
  invoke(Lgroup_key)
  plus(G,4)
  minus(H,1)
  jump 1b
2:
  plus(P,1)
  plus(S,32)
  ld32(a,J,Types)
  cmp P,A
  lo Lgroup_type
  minus(P,K)
  mov A,P
  st32(a,R,32)
  mov S,K
  shlq(S,3)
  plus_at S,J,AtTypeIds
  mov H,T
  minus(H,R)
  st32(h,R,36)
  imm(F,0)
  imm(C,32)
1:
  ld(A,R,C)
  mov B,F
  shlq(F,5)
  plus(F,B)
  xorq(F,A)
  mov B,F
  shrq(B,16)
  xorq(F,B)
  plus(C,8)
  cmp C,H
  lo 1b
  mask(F,65535)
  shlq(F,3)
  plus(F,TypeBuckets)
  // Search the script's shared table, then groups new in this module.
  ld(G,J,TypeRoot)
Lgroup_lookup:
  ld(E,G,F)
1:
  cmp E,0
  eq 4f
  ld32(a,E,36)
  cmp A,H
  ne 3f
  imm(C,32)
2:
  ld(A,R,C)
  ld(B,E,C)
  cmp A,B
  ne 3f
  plus(C,8)
  cmp C,H
  lo 2b
  ld(D,E,8)
  mov T,R
  // The group remembers its first index in the module that used it last.
  mov R,E
  ld32(g,R,28)
  cmp G,K
  hs 5f
  mov A,G
  shlq(A,3)
  plus_at A,J,AtTypeIds
  ld32(a,A,TypeId)
  cmp A,D
  eq Lgroup_ids
  ne 5f
3:
  ld(E,E,0)
  jump 1b
4:
  mov A,J
  imm(B,TypeBuckets-(NewTypeBuckets))
  minus(A,B)
  cmp G,A
  mov G,A
  ne Lgroup_lookup
  ld(A,G,F)
  st(A,R,0)
  st(R,G,F)
  // Tags reserve the ids below 16. Keys use the low three bits.
  ld(G,J,TypeRoot)
  ld(D,G,TypeSerial)
  mov A,P
  shlq(A,3)
  plus(A,D)
  st(A,G,TypeSerial)
  plus(D,16)
  st(D,R,8)
  st32(f,R,24)
  ld(A,J,TypeNew)
  st(A,R,16)
  st(R,J,TypeNew)
5:
  mov G,K
  st32(g,R,28)
Lgroup_ids:
  st32(d,S,TypeId)
  st32(g,S,TypeFirst)
  plus(D,8)
  plus(G,1)
  plus(S,8)
  minus(P,1)
  cmp P,0
  ne Lgroup_ids
  take(S,A)
  take(P,K)
  jump Ltype_group

Lgroup_key:
  mov B,A
  imm(C,0x7fffffff)
  mask(B,C)
  shrq(B,8)
  cmp B,0
  eq 2f
  cmp B,K
  hi 1f
  minus(B,1)
  shlq(B,3)
  plus_at B,J,AtTypeIds
  ld32(b,B,TypeId)
  mov C,A
  shrq(C,31)
  bits(B,C)
  shrq(A,6)
  mask(A,2)
  bits(A,B)
  jump 3f
1:
  mov B,K
  shlq(B,8)
  minus(A,B)
2:
  shlq(A,3)
  bits(A,4)
3:
  st(A,T,0)
  plus(T,8)
  ret

#include "wasm_subtypes.inc"
