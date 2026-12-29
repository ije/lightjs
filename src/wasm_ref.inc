// Both JITs spill references before calling the shared runtime. R is the
// current height. RefImm holds a type or table index and a second immediate.
Lref_compile:
  st32(a,J,RefOpcode)
  imm(B,0)
  st(B,J,RefImm)
  st32(b,J,RefResult)
  cmp A,OpGC
  eq Lgc_op
  cmp A,OpRefNull
  lo Ltable_op
  cmp A,MiscTableInit
  hs Ltable_op
  plus(A,RtRefNull-OpRefNull)
  st32(a,J,RefOpcode)
  cmp A,RtRefNull
  ne 1f
  invoke(Lheap_type)
  jump Lref_result
1:
  cmp A,RtRefFunc
  ne 2f
  invoke(Lu32)
  ld32(b,J,Funcs)
  cmp A,B
  hs Lbad
  declared_bit
  byte(b,J,B)
  mask(B,C)
  cmp B,0
  eq Lbad
  mov B,A
  plus(B,1)
  st(B,J,RefImm)
  shlq(A,FuncShift)
  plus_at A,J,AtFuncs
  ld(A,A,0)
  minus(A,J)
  minus(A,VmTypes)
  shrq(A,5)
  jump Lnew_ref
2:
  cmp A,RtRefEq
  ne 3f
  imm(A,0x6d)
  invoke(Lref_pop)
  imm(A,0x6d)
  invoke(Lref_pop)
  jump Lref_bool
3:
  cmp A,RtRefAsNonNull
  hi Lbranch_null
  imm(A,0)
  invoke(Lref_pop)
  ld32(b,J,RefOpcode)
  cmp B,RtRefIsNull
  eq Lemit_is_null
  bits(A,128)
  jump Lref_result

Lref_pop:
  ld32(b,J,RefBase)
  cmp R,B
  hi 1f
  ld32(b,J,RefDead)
  cmp B,0
  eq Lbad
  imm(A,0)
  ret
1:
  minus(R,1)
  mov B,R
  shlq(B,2)
  plus(B,VmSlots)
  ld32(b,J,B)
  cmp B,V128
  ne 2f
  minus(R,1)
2:
  cmp A,0
  eq 3f
  entry
  invoke(Lmatch_type)
  mov A,B
  leave
3:
  mov A,B
  mask(B,127)
  cmp B,0x74
  hi Lbad
  ret
Lref_bool:
  imm(A,127)
Lref_result:
  ld32(b,J,RefStart)
  cmp B,0
  ne Lexpr_gc
  st32(a,J,RefResult)
  ld32(b,J,RefDead)
  cmp B,0
  ne Lref_emit
  ld32(b,J,RefOpcode)
  minus(B,RtAnyConvertExtern)
  cmp B,RtRefAsNonNull-RtAnyConvertExtern
  hi Lref_emit
  jump Lemit_simple
Lnew_ref:
  plus(A,1)
  shlq(A,8)
  bits(A,128)
  jump Lref_result

Lgc_op:
  invoke(Lu32)
  cmp A,30
  hi Lbad
  mov H,A
  plus(A,RtGcBase)
  st32(a,J,RefOpcode)
  cmp H,20
  hs Lcast_op
  cmp H,15
  ne 1f
  imm(A,0x6a)
  invoke(Lref_pop)
  st32(a,J,RefObject)
  imm(A,127)
  st32(a,J,RefResult)
  jump Lemit_access
1:
  invoke(Lu32)
  ld32(b,J,Types)
  cmp A,B
  hs Lbad
  st(A,J,RefImm)
  mov G,A
  shlq(G,5)
  plus(G,VmTypes)
  plus(G,J)
  shlq(A,3)
  plus_at A,J,AtTypeInfo
  byte(a,A,0)
  cmp H,6
  hs Larray_op
  cmp A,0x5f
  ne Lbad
  ld32(t,G,8)
  ld(G,G,0)
  cmp H,2
  hs Lstruct_field
1:
  cmp T,0
  eq Lgc_new
  minus(T,1)
  mov B,T
  shlq(B,2)
  ld32(a,G,B)
  invoke(Lunpack)
  cmp H,1
  ne 2f
  mask(A,128)
  cmp A,0
  ne Lbad
  jump 1b
2:
  invoke(Lref_pop)
  jump 1b
// The operands of a new object are checked. In code that runs, both compilers
// allocate small objects inline.
Lgc_new:
  ld32(a,J,RefImm)
  ld32(b,J,RefStart)
  ld32(c,J,RefDead)
  bits(B,C)
  cmp B,0
  ne Lnew_ref
  plus(A,1)
  shlq(A,8)
  bits(A,128)
  st32(a,J,RefResult)
  jump Lemit_new

Lstruct_field:
  invoke(Lu32)
  cmp A,T
  hs Lbad
  mov C,A
  mov D,A
1:
  cmp C,0
  eq 3f
  ld32(b,G,0)
  imm(E,0x7fffffff)
  mask(B,E)
  cmp B,V128
  ne 2f
  plus(D,1)
2:
  plus(G,4)
  minus(C,1)
  jump 1b
3:
  shlq(D,16)
  bits(D,A)
  st32(d,J,RefImm+4)
  ld32(g,G,0)
  minus(H,2)
  jump Lfield
Larray_op:
  cmp A,0x5e
  ne Lbad
  ld(G,G,0)
  ld32(g,G,0)
  cmp H,11
  lo Larray_new
  cmp H,16
  hs Larray_bulk
  minus(H,11)
Lfield:
  cmp H,3
  ne 1f
  mov A,G
  shrq(A,31)
  cmp A,0
  eq Lbad
  mov A,G
  invoke(Lunpack)
  invoke(Lref_pop)
  jump 4f
1:
  mov A,G
  invoke(Lunpack)
  imm(B,0x7fffffff)
  mask(G,B)
  cmp G,0x77
  eq 2f
  cmp G,0x78
  eq 2f
  cmp H,0
  ne Lbad
  jump 3f
2:
  cmp H,0
  eq Lbad
3:
  st32(a,J,RefResult)
4:
  ld32(a,J,RefOpcode)
  cmp A,RtArrayGet
  lo 5f
  imm(A,127)
  invoke(Lref_pop)
5:
  invoke(Lobject_operand)
  st32(a,J,RefObject)
  imm(A,0x7fffffff)
  mask(G,A)
  st32(g,J,RefField)
  cmp G,V128
  eq Lref_emit
  jump Lemit_access
Lobject_operand:
  ld32(a,J,RefImm)
  plus(A,1)
  shlq(A,8)
  jump Lref_pop
Lunpack:
  imm(B,0x7fffffff)
  mask(A,B)
  cmp A,0x77
  eq 1f
  cmp A,0x78
  ne 2f
1:
  imm(A,127)
2:
  ret

Larray_new:
  cmp H,8
  hi Larray_segment
  eq 2f
  imm(A,127)
  invoke(Lref_pop)
  mov A,G
  invoke(Lunpack)
  cmp H,7
  ne 1f
  mask(A,128)
  cmp A,0
  ne Lbad
  jump Lgc_new
1:
  invoke(Lref_pop)
  jump Lgc_new
2:
  invoke(Lu32)
  imm(B,MaxFields)
  cmp A,B
  hi Llimit
  st32(a,J,RefImm+4)
  mov T,A
3:
  cmp T,0
  eq Lgc_new
  mov A,G
  invoke(Lunpack)
  invoke(Lref_pop)
  minus(T,1)
  jump 3b

Larray_bulk:
  mov A,G
  shrq(A,31)
  cmp A,0
  eq Lbad
  cmp H,18
  hs Larray_segment
  imm(A,127)
  invoke(Lref_pop)
  cmp H,16
  ne 1f
  mov A,G
  invoke(Lunpack)
  invoke(Lref_pop)
  jump 2f
1:
  invoke(Lu32)
  ld32(b,J,Types)
  cmp A,B
  hs Lbad
  st32(a,J,RefImm+4)
  mov T,A
  shlq(A,3)
  plus_at A,J,AtTypeInfo
  byte(a,A,0)
  cmp A,0x5e
  ne Lbad
  mov B,T
  shlq(B,5)
  plus(B,VmTypes)
  ld(B,J,B)
  ld32(b,B,0)
  imm(A,0x7fffffff)
  mask(B,A)
  mask(G,A)
  mov A,G
  invoke(Lmatch_type)
  imm(A,127)
  invoke(Lref_pop)
  mov A,T
  plus(A,1)
  shlq(A,8)
  invoke(Lref_pop)
2:
  imm(A,127)
  invoke(Lref_pop)
  invoke(Lobject_operand)
  jump Lref_emit
Larray_segment:
  invoke(Lu32)
  st32(a,J,RefImm+4)
  imm(B,0x7fffffff)
  mask(G,B)
  cmp H,10
  eq 1f
  cmp H,19
  eq 1f
  ld32(b,J,DataCount)
  plus(A,1)
  cmp A,B
  hs Lbad
  cmp G,0x77
  lo Lbad
  cmp G,128
  hs Lbad
  jump 2f
1:
  ld32(b,J,Elements)
  cmp A,B
  hs Lbad
  shlq(A,5)
  plus_at A,J,AtElements
  ld32(b,A,12)
  mov A,G
  invoke(Lmatch_type)
2:
  imm(A,127)
  invoke(Lref_pop)
  imm(A,127)
  invoke(Lref_pop)
  cmp H,11
  lo Lgc_new
  imm(A,127)
  invoke(Lref_pop)
  invoke(Lobject_operand)
  jump Lref_emit

Lcast_op:
  cmp H,24
  hs 2f
  invoke(Lheap_type)
  st(A,J,RefImm)
  mov G,A
  invoke(Lref_top)
  invoke(Lref_pop)
  invoke(Lcast_form)
  cmp H,22
  hs 5f
  cmp A,CAST_RUNTIME
  eq Lref_bool
  jump Lemit_test
5:
  mov A,G
  cmp H,23
  eq 1f
  bits(A,128)
1:
  st32(a,J,RefResult)
  ld32(a,J,RefForm)
  cmp A,CAST_RUNTIME
  eq Lref_emit
  jump Lemit_cast
2:
  cmp H,26
  lo Lbranch_cast
  cmp H,28
  lo 3f
  ne 4f
  imm(A,127)
  invoke(Lref_pop)
  imm(A,0xec)
  jump Lref_result
4:
  imm(A,0x6c)
  invoke(Lref_pop)
  jump Lref_bool
3:
  imm(A,0x6f)
  cmp H,26
  eq 5f
  imm(A,0x6e)
5:
  invoke(Lref_pop)
  cmp A,0
  ne 6f
  imm(A,128)
6:
  mask(A,128)
  plus(A,0x6e)
  cmp H,26
  eq Lref_result
  plus(A,1)
  jump Lref_result

Lbranch_null:
  invoke(Lu32)
  st32(a,J,RefDepth)
  imm(A,0)
  invoke(Lref_pop)
  imm(B,CAST_NULL)
  st32(b,J,RefForm)
  bits(A,128)
  imm(B,0)
  ld32(c,J,RefOpcode)
  cmp C,RtBrOnNull
  eq Lbranch_ref
  mov B,A
  imm(A,0)
  jump Lbranch_ref

Lbranch_cast:
  read(g)
  cmp G,3
  hi Lbad
  invoke(Lu32)
  st32(a,J,RefDepth)
  invoke(Lheap_type)
  mov T,A
  mov B,G
  mask(B,1)
  cmp B,0
  ne 1f
  bits(T,128)
1:
  invoke(Lheap_type)
  st(A,J,RefImm)
  mov B,G
  shrq(B,1)
  mov G,A
  cmp B,0
  ne 2f
  bits(G,128)
2:
  mov A,H
  minus(A,24)
  shlq(A,1)
  plus(A,RtBrOnCast)
  plus(A,B)
  st32(a,J,RefOpcode)
  invoke(Lcast_form)
  mov A,T
  mov B,G
  invoke(Lmatch_type)
  mov A,T
  invoke(Lref_pop)
  mov A,G
  mask(A,128)
  cmp A,0
  ne 3f
  bits(T,128)
3:
  mov A,T
  mov B,G
  cmp H,24
  eq Lbranch_ref
  mov A,G
  mov B,T
Lbranch_ref:
  st32(a,J,RefResult)
  st32(b,J,RefTaken)
  jump Lemit_ref_branch

Ltable_op:
  cmp A,OpTableGet
  ne 1f
  imm(H,RtTableGet)
  jump 2f
1:
  cmp A,OpTableSet
  ne 1f
  imm(H,RtTableSet)
  jump 2f
1:
  mov H,A
  plus(H,RtTableInit-MiscTableInit)
2:
  st32(h,J,RefOpcode)
  cmp H,RtTableInit
  lo 3f
  cmp H,RtElemDrop
  hi 3f
  invoke(Lu32)
  ld32(b,J,Elements)
  cmp A,B
  hs Lbad
  st32(a,J,RefImm+4)
  cmp H,RtElemDrop
  eq Lref_emit
3:
  invoke(Lu32)
  ld32(b,J,Tables)
  cmp A,B
  hs Lbad
  st32(a,J,RefImm)
  shlq(A,6)
  plus_at A,J,AtTables
  ld(G,A,TableType)
  byte(b,A,Table64)
  imm(T,127)
  minus(T,B)
  cmp H,RtTableSize
  eq Ltable_size
  cmp H,RtTableGet
  ne 4f
  mov A,T
  invoke(Lref_pop)
  st32(g,J,RefResult)
  mov A,T
  jump Lemit_table_get
4:
  cmp H,RtTableSet
  eq 6f
  cmp H,RtTableCopy
  eq Ltable_copy
  mov A,T
  cmp H,RtTableInit
  ne 5f
  ld32(b,J,RefImm+4)
  shlq(B,5)
  plus_at B,J,AtElements
  ld32(b,B,12)
  mov A,G
  invoke(Lmatch_type)
  imm(A,127)
  invoke(Lref_pop)
  imm(A,127)
  invoke(Lref_pop)
  jump Ltable_index
5:
  invoke(Lref_pop)
6:
  mov A,G
  invoke(Lref_pop)
  cmp H,RtTableGrow
  ne Ltable_index
Ltable_size:
  mov A,T
  jump Lref_result
Ltable_copy:
  invoke(Lu32)
  ld32(b,J,Tables)
  cmp A,B
  hs Lbad
  st32(a,J,RefImm+4)
  shlq(A,6)
  plus_at A,J,AtTables
  ld(B,A,TableType)
  byte(c,A,Table64)
  mov A,G
  invoke(Lmatch_type)
  imm(G,127)
  minus(G,C)
  mov A,G
  cmp G,T
  hs 1f
  mov A,T
1:
  invoke(Lref_pop)
  mov A,G
  invoke(Lref_pop)
Ltable_index:
  mov A,T
  invoke(Lref_pop)
  jump Lref_emit
