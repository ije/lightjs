// P opcode, K immediate, S instance, J module, R first operand.
Lref_runtime:
  enter_vm
  mov R,arg0
  mov P,B
  mov K,C
  mov S,D
  ld(J,S,Module)
  cmp P,RtTableGet
  hs Ltable_runtime
  cmp P,RtRefTest
  hs Lcast_runtime
  mov G,K
  shlq(G,32)
  shrq(G,32)
  shlq(G,5)
  plus(G,VmTypes)
  plus(G,J)
  mov H,K
  shrq(H,32)
  cmp P,RtStructNewDefault
  ls Lstruct_alloc
  ld(G,G,0)
  cmp P,RtStructSet
  hi 1f
  // Both JITs access fields and elements inline, except vectors.
  shrq(H,16)
  shlq(H,3)
  ld(C,R,0)
  cmp C,0
  eq Ltrap
  ld(E,R,8)
  ld(F,R,16)
  jump Lvector_access
1:
  ld32(g,G,0)
  imm(A,0x7fffffff)
  mask(G,A)
  cmp P,RtArrayNewElem
  ls Larray_alloc
  cmp P,RtArrayFill
  hs Larray_range
  ld32(h,R,8)
  ld(C,R,0)
  cmp C,0
  eq Ltrap
  ld32(b,C,GcLength)
  cmp H,B
  hs Ltrap
  shlq(H,4)
  ld(E,R,16)
  ld(F,R,24)
Lvector_access:
  plus(C,H)
  cmp P,RtStructSet
  eq 1f
  cmp P,RtArraySet
  eq 1f
  ld(A,C,16)
  ld(B,C,24)
  st(A,R,0)
  st(B,R,8)
  jump Lsuccess
1:
  st(E,C,16)
  st(F,C,24)
  jump Lsuccess

// Array elements take 1, 2, 4, 8 or 16 bytes, struct fields always 8 or 16.
// In: G = element type
// Out: D = log2 of the element size
Lelement_shift:
  imm(D,0)
  cmp G,0x78
  eq 1f
  imm(D,1)
  cmp G,0x77
  eq 1f
  imm(D,4)
  cmp G,V128
  eq 1f
  imm(D,2)
  cmp G,127
  eq 1f
  cmp G,125
  eq 1f
  imm(D,3)
1:
  ret

Lstruct_alloc:
  ld32(c,G,12)
  mov H,C
  imm(D,3)
  jump Lobject_alloc
Larray_alloc:
  invoke(Lelement_shift)
  ld32(c,R,8)
  cmp D,4
  ne 2f
  cmp P,RtArrayNew
  ne 2f
  ld32(c,R,16)
2:
  cmp P,RtArrayNewDefault
  ne 1f
  ld32(c,R,0)
1:
  cmp P,RtArrayNewFixed
  ne Lobject_alloc
  mov C,H
  cmp D,4
  ne Lobject_alloc
  plus(H,H)
// C = element count, D = log2 of the element size, H = operand slots of
// struct.new and array.new_fixed.
Lobject_alloc:
  imm(A,0x8000000)
  cmp C,A
  hi Ltrap
  keep(G,H)
  mov B,C
  shlq(B,ShiftCount)
  keep(C,D)
  keep(B,B)
  mov D,R
  plus(D,16)
  cmp P,RtStructNew
  eq 1f
  cmp P,RtArrayNewFixed
  ne 2f
1:
  mov D,H
  shlq(D,3)
  plus(D,R)
2:
  plus(B,GcOverhead+15)
  mask(B,-16)
  mov E,K
  mask(E,TypeIndexMask)
  shlq(E,5)
  plus(E,VmTypes)
  plus(E,J)
  ld32(e,E,TypeTraced)
  imm(C,0)
  cmp E,0
  ne 1f
  imm(C,GcLeaf)
1:
  invoke(Lgc_allocate)
  take(F,B)
  take(C,D)
  take(G,H)
  mov B,K
  mask(B,TypeIndexMask)
  mov E,S
  shlq(E,OwnerShift)
  bits(B,E)
  st(B,A,0)
  st32(c,A,GcLength)
  st32(c,A,GcOpen)
  cmp P,RtStructNewDefault
  eq Lgc_default
  cmp P,RtArrayNewDefault
  eq Lgc_default
  cmp P,RtArrayNewData
  hs Larray_from_segment
  cmp P,RtArrayNew
  ne 1f
  ld(E,R,0)
  ld(F,R,8)
  mov B,A
  plus(B,16)
  st(A,R,0)
  jump Lfill
1:
  mov B,R
  cmp D,3
  lo Lpack
  mov C,F
  keep(A,A)
  plus(A,16)
  system(memcpy)
  take(A,B)
  jump Lref_value
Lpack:
  // The operands of array.new_fixed take a slot each.
  mov F,A
1:
  cmp C,0
  eq Lref_value
  ld(E,B,0)
  plus(B,8)
  cmp D,1
  hi 3f
  eq 2f
  put(e,F,16)
  plus(F,1)
  jump 4f
2:
  st16(e,F,16)
  plus(F,2)
  jump 4f
3:
  st32(e,F,16)
  plus(F,4)
4:
  minus(C,1)
  jump 1b
Lgc_default:
  st(A,R,0)
  plus(A,16)
  imm(B,0)
  mov C,F
  system(memset)
  jump Lsuccess

Larray_range:
  ld(B,R,0)
  cmp B,0
  eq Ltrap
  ld32(h,R,8)
  ld32(c,R,24)
  cmp P,RtArrayCopy
  eq 3f
  cmp P,RtArrayFill
  ne 1f
  cmp G,V128
  ne 1f
3:
  ld32(c,R,32)
1:
  ld32(e,B,GcLength)
  cmp H,E
  hi Ltrap
  minus(E,H)
  cmp C,E
  hi Ltrap
  // The array can get references to newer objects.
  mov A,G
  minus(A,0x77)
  cmp A,127-0x77
  ls 1f
  keep(B,C)
  mov C,B
  invoke(Lgc_remember)
  take(B,C)
1:
  invoke(Lelement_shift)
  shlq(H,ShiftCount)
  plus(B,H)
  plus(B,16)
  cmp P,RtArrayFill
  ne Larray_source
  ld(E,R,16)
  ld(F,R,24)
// Fill C elements of 2^D bytes at B with the value E, or E and F.
Lfill:
  cmp D,4
  eq 4f
  shlq(C,ShiftCount)
  // Repeat a small value to fill whole words, then store the last bytes.
  cmp D,2
  hi 3f
  eq 2f
  cmp D,1
  eq 1f
  mask(E,255)
  mov F,E
  shlq(F,8)
  bits(E,F)
1:
  shlq(E,48)
  shrq(E,48)
  mov F,E
  shlq(F,16)
  bits(E,F)
2:
  shlq(E,32)
  shrq(E,32)
  mov F,E
  shlq(F,32)
  bits(E,F)
3:
  cmp C,8
  lo 5f
  st(E,B,0)
  plus(B,8)
  minus(C,8)
  jump 3b
5:
  cmp C,0
  eq Lsuccess
  put(e,B,0)
  shrq(E,8)
  plus(B,1)
  minus(C,1)
  jump 5b
4:
  cmp C,0
  eq Lsuccess
  st(E,B,0)
  st(F,B,8)
  plus(B,16)
  minus(C,1)
  jump 4b
Larray_source:
  mov A,B
  cmp P,RtArrayCopy
  ne 1f
  ld(B,R,16)
  cmp B,0
  eq Ltrap
  ld32(h,R,24)
  ld32(e,B,GcLength)
  plus(B,16)
  jump Lcopy_elements
1:
  ld32(h,R,16)
  mov F,K
  shrq(F,32)
  cmp P,RtArrayInitElem
  eq Larray_elements
  jump Larray_data
Larray_from_segment:
  mov F,H
  ld32(h,R,0)
  st(A,R,0)
  plus(A,16)
  cmp P,RtArrayNewElem
  ne Larray_data
Larray_elements:
  shlq(F,5)
  plus_at F,S,AtElements
  ld(B,F,0)
  ld(E,F,8)
// Copy C elements of 2^D bytes from index H of the E elements at B to A.
Lcopy_elements:
  cmp H,E
  hi Ltrap
  minus(E,H)
  cmp C,E
  hi Ltrap
  shlq(H,ShiftCount)
  plus(B,H)
  shlq(C,ShiftCount)
  system(memmove)
  jump Lsuccess
Larray_data:
  // Elements have the layout of the segment, which H indexes by bytes.
  shlq(F,4)
  plus_at F,S,AtSegments
  ld(B,F,0)
  ld(E,F,8)
  cmp H,E
  hi Ltrap
  minus(E,H)
  plus(B,H)
  shlq(C,ShiftCount)
  cmp C,E
  hi Ltrap
  system(memcpy)
  jump Lsuccess
