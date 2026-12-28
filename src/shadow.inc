// Wrapped callables have no constructor or exposed target properties.
.p2align 3
Lshadow_descriptor: .quad 0,0,32,LEXICAL,0,0,0,0

// Give this realm its own form of a value from another one.
// In: A = value, D = realm that the value comes from
// Out: A = primitive or wrapped function
// Clobbers: B, C, D, E, F, G, H, T
Lshadow_wrap:
  entry
  imm(B,Tag)
  cmp A,B
  ls Lreturn_value
  invoke(Lcallable)
  eq 1f
  imm(B,ArrTag)
  cmp A,B
  hs Lthrow_shadow_value
  invoke(Lshadow_move)
  leave
1:
  keep(D,D)
  mov R,A
  addr(A,Lshadow_descriptor)
  invoke(Lclosure)
  mov C,A
  untag C
  st(R,C,32)
  invoke(Lclosure_expand)
  mov C,R
  mov R,A
  imm(D,0)
  addr(E,Lempty)
  invoke(Lfunction_labels)
  // The name is the newest property. The length follows.
  mov C,R
  untag C
  ld(C,C,OBJ_HEAD)
  ld(D,C,PROP_NEXT)
  st(B,D,PROP_VALUE)
  take(D,E)
  keep(C,C)
  invoke(Lshadow_move)
  take(C,D)
  st(A,C,PROP_VALUE)
  mov A,R
  leave

Lroot_failed:
  take(S,D)
  jump Lthrow_limit

// Set the flags to LO if address B is in the shadow realm D.
// Clobbers: C, T
Lshadow_owns:
  ld(C,D,REALM_ROOT)
  cmp C,D
  eq 1f
  mov C,B
  minus(C,D)
  imm(T,SCRIPT_MAPPING)
  cmp C,T
1:
  ret

// A pointer into a shadow realm keeps all of it alive. Move the bytes of a
// string or BigInt to the root realm. Symbols are always there.
// In: A = primitive, D = realm that it comes from
// Out: A = equal primitive without a pointer into D
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lshadow_move:
  entry
  mov R,A
  imm(B,StrTag)
  cmp A,B
  lo 5f
  imm(B,ArrTag)
  cmp A,B
  hs Lreturn_value
  if_rope A,1f
  mov B,A
  untag B
  invoke(Lshadow_owns)
  hs Lreturn_value
1:
  root_begin
  mov A,R
  invoke(Lflatten)
  mov P,A
  untag P
  mov B,P
  ld(D,SP,56)
  invoke(Lshadow_owns)
  hs 2f
  mov A,P
  system(strlen)
  mov J,A
  plus(J,1)
  mov C,J
  invoke(Lallocate_cell)
  mov K,C
  mov A,C
  mov B,P
  mov C,J
  system(memcpy)
  mov P,K
2:
  imm(A,StrTag)
  if_rope R,3f
  bits(A,P)
  jump 9f
3:
  rope_node R
  // The next move finds these bytes.
  st(P,R,STR_DATA)
  ld(B,R,STR_COUNTS)
  bits(A,P)
  // The byte count is too high if surrogates were joined.
  mov C,B
  shrq(C,63)
  jnz(C,9f)
  // A node caches its units, so each realm needs its own.
  imm(C,STR_NODE)
  invoke(Lallocate_cell)
  plus(C,STR_HEAD)
  imm(D,0)
  st(D,C,STR_LEFT)
  st(D,C,STR_RIGHT)
  st(B,C,STR_COUNTS)
  st(P,C,STR_DATA)
  imm(A,StrTag)
  imm(B,0x800000000000)
  bits(A,B)
  bits(A,C)
  jump 9f
5:
  big_test A,C
  ne Lreturn_value
  mov B,A
  cell_ptr B
  invoke(Lshadow_owns)
  hs Lreturn_value
  root_begin
  mov P,R
  cell_ptr P
  ld(J,P,0)
  plus(J,16)
  mov C,J
  invoke(Lvalue_cell)
  mov K,C
  mov A,C
  mov B,P
  mov C,J
  system(memcpy)
  literal Tag+CellBase
  plus(A,K)
9:
  root_end
  leave

// Charge B bytes to the pools of this realm and the root realm. Collect the
// ones that are over their budget.
// Clobbers: A, B, C, D, E, F, G, H, T
Lshadow_charge:
  entry
  keep(S,K)
  mov R,B
1:
  ld(A,S,POOL_USED)
  plus(A,R)
  st(A,S,POOL_USED)
  ld(B,S,POOL_BUDGET)
  cmp A,B
  lo 2f
  invoke(Lcollect)
2:
  ld(A,S,REALM_ROOT)
  cmp A,S
  mov S,A
  ne 1b
  take(S,K)
  leave

Lshadow_new:
  imm(A,0)
  st(A,C,32)
  keep(C,R)
  imm(B,REALM_CHARGE)
  invoke(Lshadow_charge)
  mov A,S
  imm(B,1)
  system(js_new_realm)
  cmp A,0
  ne 1f
  // Dead realms can hold the address space.
  imm(B,1)
  shlq(B,40)
  invoke(Lshadow_charge)
  mov A,S
  imm(B,1)
  system(js_new_realm)
1:
  take(C,R)
  cmp A,0
  eq Lthrow_limit
  st(A,C,32)
  tag_object E,C
  jump Lcollection_finish

Lshadow_method:
  imm(B,ObjTag)
  cmp A,B
  lo Lthrow_shadow_receiver
  untag A
  ld(B,A,8)
  cmp B,ShadowCtor
  ne Lthrow_shadow_receiver
  ld(E,A,32)
  cmp C,ShadowImport
  eq 1f
  cmp F,0
  eq Lthrow_shadow_value
  ld(A,D,-16)
  imm(B,StrTag)
  cmp A,B
  lo Lthrow_shadow_value
  imm(B,ArrTag)
  cmp A,B
  hs Lthrow_shadow_value
  keep(E,E)
  mov D,S
  invoke(Lshadow_move)
  take(C,D)
  imm(D,0)
  invoke(Lshadow_run)
  jump Ldispatch_done
1:
  keep(E,D)
  imm(A,Tag)
  mov B,A
  cmp F,0
  eq 2f
  ld(A,D,-16)
  cmp F,2
  lo 2f
  ld(B,D,-32)
2:
  keep(B,B)
  imm(C,Template)
  invoke(Lunary)
  mov D,S
  invoke(Lshadow_move)
  st(A,SP,8)
  ld(A,SP,0)
  imm(C,StrTag)
  cmp A,C
  lo Lthrow_shadow_value
  imm(C,ArrTag)
  cmp A,C
  hs Lthrow_shadow_value
  mov D,S
  invoke(Lshadow_move)
  st(A,SP,0)
  invoke(Lpromise_new)
  keep(A,A)
  imm(B,48)
  invoke(Lzero_cell)
  mov D,A
  take(A,B)
  take(B,C)
  take(E,H)
  st(C,D,16)
  st(B,D,24)
  st(E,D,32)
  st(A,D,40)
  imm(B,JOB_SHADOW_IMPORT)
  st(B,D,JOB_STATE)
  invoke(Lenqueue_job)
  jump Ldispatch_done

Lshadow_import_job:
  entry
  addr(A,Lshadow_reject)
  protect
  ld(A,R,16)
  ld(C,R,32)
  imm(D,-1)
  invoke(Lshadow_run)
  // Reuse this job as the reaction target in the caller's realm.
  mov C,R
  invoke(Lasync_attach)
  take(B,C)
  st(B,S,HANDLER)
  plus(SP,32)
  leave

Lshadow_import_resume:
  entry
  mov R,C
  mov E,A
  mov D,B
  addr(A,Lshadow_reject)
  protect
  cmp D,2
  eq Lthrow_shadow_value
  mov A,E
  ld(B,R,24)
  ld(C,R,32)
  imm(D,1)
  invoke(Lshadow_run)
  take(B,C)
  st(B,S,HANDLER)
  plus(SP,32)
  ld(C,R,40)
  invoke(Lpromise_resolve)
  leave
Lshadow_reject:
  ld(C,R,40)
  imm(B,2)
  invoke(Lpromise_settle)
  leave

// Box native immediates in their own realm before crossing the boundary.
Lshadow_call:
  ld(B,B,32)
  keep(B,A)
  ld(A,D,8)
  invoke(Lrealm_box)
  ld(D,R,8)
  st(A,D,8)
  ld(B,SP,8)
1:
  cmp B,0
  eq 2f
  minus(D,16)
  minus(B,1)
  keep(B,D)
  ld(A,D,0)
  invoke(Lrealm_box)
  take(B,D)
  st(A,D,0)
  jump 1b
2:
  ld(B,SP,0)
  untag B
  invoke(Lrealm_find)
  cmp E,0
  eq Lthrow_shadow_value
  mov C,E
  take(A,D)
  plus(D,2)
  ld(B,R,8)
  invoke(Lshadow_run)
  jump Ldispatch_done

// C is the destination realm. D selects import (-1), evaluate (0),
// export lookup (1), or a call (2 + argc).
Lshadow_run:
  entry
  check_stack
  keep(S,D)
  keep(P,K)
  keep(A,B)
  mov S,C
  ld(E,S,HANDLER)
  keep(E,E)
  mov P,S
  plus(P,GLOBALS)
  mov K,S
  plus(K,ROOT_ENV)
  addr(A,Lshadow_failed)
  protect
  mov R,SP
  ld(A,R,64)
  cmp D,0
  ne 1f
  untag A
  imm(B,-4)
  imm(C,0)
  invoke(Lcompile_global_eval)
  jump 6f
1:
  cmp D,-1
  ne 1f
  imm(B,Tag)
  imm(C,0)
  invoke(Ldynamic_import)
  jump 6f
1:
  cmp D,1
  ne 2f
  mov C,A
  ld(B,R,72)
  invoke(Llookup)
  cmp D,0
  eq Lthrow_shadow_export
  jump 6f
2:
  ld(B,R,72)
  ld(A,B,8)
  ld(D,R,96)
  invoke(Lshadow_wrap)
  ld(B,R,64)
  keep(B,A)
  ld(B,R,72)
  ld(D,R,104)
  minus(D,2)
3:
  cmp D,0
  eq 4f
  check_stack
  minus(B,16)
  minus(D,1)
  keep(B,D)
  ld(A,B,0)
  ld(D,R,96)
  invoke(Lshadow_wrap)
  take(B,D)
  keep(A,A)
  jump 3b
4:
  mov B,SP
  ld(A,R,104)
  minus(A,2)
  invoke(Ldispatch)
  mov SP,R
6:
  invoke(Lrealm_box)
  plus(SP,48)
  imm(F,0)
  jump 7f
Lshadow_failed:
  imm(F,1)
7:
  take(B,C)
  st(B,S,HANDLER)
  plus(SP,16)
  take(P,K)
  mov E,S
  take(S,D)
  cmp F,0
  eq 8f
  tagged B,ShadowSyntax
  cmp A,B
  ne Lthrow_shadow_value
  .irp slot,SYNTAX_TEXT,SYNTAX_AT,SYNTAX_END,SYNTAX_MESSAGE,SYNTAX_NAME,SYNTAX_REQUEST
    ld(A,E,\slot)
    st(A,S,\slot)
  .endr
  jump Lraise_syntax
8:
  cmp D,-1
  eq Lreturn_value
  mov R,A
  addr(A,Lshadow_wrap_failed)
  protect
  mov A,R
  mov D,E
  invoke(Lshadow_wrap)
  take(B,C)
  st(B,S,HANDLER)
  plus(SP,32)
  leave
Lshadow_wrap_failed:
  jump Lthrow_shadow_value
