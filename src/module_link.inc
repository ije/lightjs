// Local named exports may precede their declarations. Names have one address
// per compilation, so a temporary table by address finds the declarations.
Lmodule_locals:
  entry
  ld(A,S,HEAP)
  keep(A,J)
  keep(P,K)
  imm(P,0)
  ld(R,S,MODULE_CURRENT)
  plus(R,MODREC_EXPORTS)
1:
  ld(R,R,0)
  jz(R,9f)
  ld(A,R,MODULE_ENTRY_DEP)
  jz(A,1b)
  ld(A,A,8)
  jnz(A,1b)
  st(A,R,MODULE_ENTRY_DEP)
  jnz(P,5f)
  // K is the last index of the table. At least half of it stays free.
  ld(B,S,NEXT_NAME)
  ld(C,S,MODULE_BASE)
  minus(B,C)
  shrq(B,4)
  imm(K,8)
2:
  cmp K,B
  hs 3f
  shlq(K,1)
  jump 2b
3:
  mov B,K
  shlq(B,3)
  minus(K,1)
  invoke(Lmodule_alloc)
  mov P,A
  ld(J,S,MODULE_BASE)
4:
  ld(A,S,NEXT_NAME)
  cmp J,A
  hs 5f
  ld(A,J,0)
  invoke(Lmodule_local)
  st(J,D,0)
  plus(J,40)
  jump 4b
5:
  ld(A,R,MODULE_ENTRY_FROM)
  invoke(Lmodule_local)
  jz(B,Lthrow_syntax_error)
  mov A,R
  invoke(Lmodule_slot)
  jump 1b
9:
  take(P,K)
  take(A,J)
  st(A,S,HEAP)
  leave

// In: A = name, P = table, K = its last index
// Out: B = symbol record or 0, D = its place in the table
// Clobbers: C, E
Lmodule_local:
  calendar_const E,0x9e3779b1
  product E,A
  shrq(E,16)
1:
  mask(E,K)
  mov D,E
  shlq(D,3)
  plus(D,P)
  ld(B,D,0)
  jz(B,2f)
  ld(C,B,0)
  plus(E,1)
  cmp C,A
  ne 1b
2:
  ret

// Find the slot of an import or an indirect export from the entries that
// its source module has so far.
// In: A = entry
// Out: A = slot, 0 if unknown or -1 if ambiguous
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lmodule_resolve:
  ld(C,A,MODULE_ENTRY_DEP)
  ld(B,C,MODULE_DEP_PHASE)
  ld(C,C,MODULE_DEP_TARGET)
  ld(A,A,MODULE_ENTRY_FROM)
  jz(A,2f)
  entry
  invoke(Lmodule_hash)
  invoke(Lmodule_find)
  imm(A,0)
  jz(B,1f)
  ld(A,B,MODULE_ENTRY_SLOT)
1:
  leave
2:
  mov A,C
  cmp B,0
  eq 5f
  cmp B,2
  eq 4f
  ld(B,A,MODREC_DEFER_NS)
  jnz(B,3f)
  imm(B,1)
  st(B,A,MODREC_DEFER_NS)
3:
  plus(A,MODREC_DEFER_NS)
  ret
4:
  plus(A,MODREC_VALUE)
  ret
5:
  plus(A,MODREC_NS)
  ret

// Resolve the exports of module A after the modules they come from. A star
// export adds the names of its target. An own export hides such a name, and
// two different slots make it ambiguous. J gets bit 0 if an entry changed and
// bit 1 if a module came up again before it was settled.
// In: A = module
// Clobbers: A, B, C, D, E, F, G, H, T
// Preserves: P, K, S, R
Lmodule_settle:
  ld(B,A,MODREC_LINK)
  cmp B,LINK_OPEN
  eq 1f
  hi 2f
  entry
  check_stack
  mov R,A
  imm(B,LINK_OPEN)
  st(B,R,MODREC_LINK)
  keep(R,P)
  ld(R,R,MODREC_EXPORTS)
  jump Lmodule_settle_named
1:
  bits(J,2)
2:
  ret
Lmodule_settle_next:
  ld(R,R,0)
Lmodule_settle_named:
  jz(R,3f)
  ld(A,R,MODULE_ENTRY_SLOT)
  jnz(A,Lmodule_settle_next)
  ld(A,R,MODULE_ENTRY_DEP)
  ld(A,A,MODULE_DEP_TARGET)
  invoke(Lmodule_settle)
  mov A,R
  invoke(Lmodule_resolve)
  jz(A,Lmodule_settle_next)
  st(A,R,MODULE_ENTRY_SLOT)
  bits(J,1)
  jump Lmodule_settle_next
3:
  ld(R,SP,0)
  ld(P,R,MODREC_STARS)
Lmodule_settle_star:
  jz(P,9f)
  ld(A,P,MODULE_ENTRY_DEP)
  ld(A,A,MODULE_DEP_TARGET)
  ld(R,SP,0)
  cmp A,R
  eq 8f
  mov R,A
  invoke(Lmodule_settle)
  ld(R,R,MODREC_EXPORTS)
4:
  jz(R,8f)
  ld(A,R,MODULE_ENTRY_SLOT)
  jz(A,7f)
  ld(A,R,MODULE_ENTRY_NAME)
  addr(B,Ldefault_name)
5:
  byte(c,A,0)
  byte(d,B,0)
  cmp C,D
  ne 6f
  plus(A,1)
  plus(B,1)
  jnz(C,5b)
  jump 7f
6:
  ld(A,R,MODULE_ENTRY_NAME)
  ld(E,R,MODULE_ENTRY_HASH)
  ld(C,SP,0)
  invoke(Lmodule_find)
  jz(B,61f)
  // Only entries from stars have themselves as the dependency.
  ld(A,B,MODULE_ENTRY_DEP)
  cmp A,B
  ne 7f
  ld(A,B,MODULE_ENTRY_SLOT)
  cmp A,-1
  eq 7f
  ld(C,R,MODULE_ENTRY_SLOT)
  cmp A,C
  eq 7f
  imm(A,-1)
  st(A,B,MODULE_ENTRY_SLOT)
  bits(J,1)
  jump 7f
61:
  imm(B,64)
  invoke(Lmodule_alloc)
  ld(B,R,MODULE_ENTRY_NAME)
  st(B,A,MODULE_ENTRY_NAME)
  ld(B,R,MODULE_ENTRY_HASH)
  st(B,A,MODULE_ENTRY_HASH)
  ld(B,R,MODULE_ENTRY_SLOT)
  st(B,A,MODULE_ENTRY_SLOT)
  st(A,A,MODULE_ENTRY_DEP)
  ld(C,SP,0)
  keep(R,R)
  mov R,A
  invoke(Lmodule_insert)
  take(R,A)
  bits(J,1)
7:
  ld(R,R,0)
  jump 4b
8:
  ld(P,P,0)
  jump Lmodule_settle_star
9:
  take(R,P)
  imm(B,LINK_SETTLED)
  st(B,R,MODREC_LINK)
  leave

// Link the modules added since the last call.
Lmodule_link:
  entry
  keep(J,J)
  ld(R,S,MODULE_ROOT)
1:
  jz(R,Lmodule_link_done)
  ld(A,R,MODREC_LINK)
  cmp A,LINK_DONE
  ne 2f
  ld(R,R,0)
  jump 1b
2:
  keep(R,R)
  // Cycles can need several passes. New names only ever add entries or make
  // them ambiguous, so this ends.
3:
  imm(J,0)
4:
  mov A,R
  invoke(Lmodule_settle)
  ld(R,R,0)
  jnz(R,4b)
  ld(R,SP,0)
  cmp J,3
  ne 6f
  imm(A,0)
5:
  st(A,R,MODREC_LINK)
  ld(R,R,0)
  jnz(R,5b)
  ld(R,SP,0)
  jump 3b
6:
  imm(A,LINK_DONE)
  st(A,R,MODREC_LINK)
  mov A,R
  invoke(Lmodule_sort)
  keep(R,R)
  ld(R,R,MODREC_IMPORTS)
7:
  jz(R,8f)
  mov A,R
  invoke(Lmodule_resolve)
  jz(A,Lresolution)
  cmp A,-1
  eq Lresolution
  st(A,R,MODULE_ENTRY_SLOT)
  ld(R,R,0)
  jump 7b
8:
  take(R,A)
  ld(R,R,0)
  jnz(R,6b)
  take(R,A)
Lmodule_link_done:
  take(J,A)
  leave

// Sort the exports of module A by name and leave out ambiguous names from
// stars. Merge lists of 1, 2, 4... entries as they fill up.
// Clobbers: A, B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
#define SORT_LISTS 32
Lmodule_sort:
  entry
  mov R,A
  keep(P,J)
  imm(B,SORT_LISTS/2)
  imm(A,0)
1:
  keep(A,A)
  minus(B,1)
  jnz(B,1b)
  ld(P,R,MODREC_EXPORTS)
2:
  jz(P,6f)
  mov A,P
  ld(P,P,0)
  ld(B,A,MODULE_ENTRY_SLOT)
  jz(B,Lresolution)
  cmp B,-1
  ne 3f
  ld(B,A,MODULE_ENTRY_DEP)
  cmp A,B
  ne Lresolution
  jump 2b
3:
  imm(B,0)
  st(B,A,0)
  mov J,SP
4:
  ld(B,J,0)
  jz(B,5f)
  invoke(Lmodule_merge)
  imm(B,0)
  st(B,J,0)
  plus(J,8)
  jump 4b
5:
  st(A,J,0)
  jump 2b
6:
  imm(A,0)
  imm(J,SORT_LISTS/2)
7:
  take(B,P)
  invoke(Lmodule_merge)
  mov B,P
  invoke(Lmodule_merge)
  minus(J,1)
  jnz(J,7b)
  st(A,R,MODREC_EXPORTS)
  take(P,J)
  leave

// Merge the sorted export lists A and B into A.
Lmodule_merge:
  jz(B,1f)
  jz(A,2f)
  entry
  imm(C,0)
  keep(C,C)
  keep(A,B)
  mov R,SP
  plus(R,16)
3:
  ld(A,SP,0)
  ld(B,SP,8)
  ld(A,A,MODULE_ENTRY_NAME)
  ld(B,B,MODULE_ENTRY_NAME)
  invoke(Lstring_compare)
  mov D,SP
  cmp A,0
  negv 4f
  jump 5f
4:
  plus(D,8)
5:
  ld(C,D,0)
  st(C,R,0)
  mov R,C
  ld(C,C,0)
  st(C,D,0)
  jnz(C,3b)
  // One list is empty. The rest of the other one follows.
  take(A,B)
  bits(A,B)
  st(A,R,0)
  take(A,B)
  leave
2:
  mov A,B
1:
  ret

// Recreate namespaces on each run and install all aliases before executing
// a dependency. This keeps cyclic imports live through reassignment.
Lmodule_run:
  mov A,R
  invoke(Lmodule_prepare)
  invoke(Lmodule_execute)
  ld(B,R,MODREC_SEEN)
  cmp B,MODREC_WAIT_DEPS
  lo Lrun_jobs
  entry_frame B,C,1f
  jump Lpending
1:
  invoke(Ldrain_jobs)
Lmodule_check:
  ld(B,R,MODREC_SEEN)
  cmp B,MODREC_WAIT_DEPS
  hs Lrun_event
  cmp B,MODREC_FAILED
  ne 1f
  ld(A,R,MODREC_ERROR)
  jump Lraise
1:
  cmp B,MODREC_EVALUATED
  ne Lthrow_limit
  ld(A,S,COMPLETION)
  jump Lrun_jobs
Lmodule_prepare:
  entry
  mov R,A
  keep(R,R)
1:
  imm(A,0)
  st(A,R,MODREC_SEEN)
  st(A,R,MODREC_WAIT)
  st(A,R,MODREC_PENDING)
  st(A,R,MODREC_PARENT)
  st(A,R,MODREC_CYCLE)
  st(A,R,MODREC_WAITERS)
  ld(B,R,MODREC_TYPE)
  cmp B,MOD_SOURCE
  ne 8f
  ld(A,S,MODULE_SOURCE_PROTO)
  cmp A,0
  ne 7f
  literal Tag+AbstractModuleCtor
  mov C,A
  string_key Lproto_key
  invoke(Llookup)
  keep(A,A)
  invoke(Lnew_object)
  take(B,D)
  st(B,C,PROTO)
  st(A,S,MODULE_SOURCE_PROTO)
7:
  keep(A,A)
  invoke(Lnew_object)
  take(B,D)
  st(B,C,PROTO)
  st(A,R,MODREC_VALUE)
8:
  keep(R,K)
  mov K,S
  plus(K,ROOT_ENV)
  ld(R,R,MODULE_HOISTS)
8:
  cmp R,0
  eq 9f
  ld(A,R,16)
  invoke(Lclosure)
  ld(B,R,8)
  st(A,B,0)
  ld(R,R,0)
  jump 8b
9:
  take(R,K)
  invoke(Lnew_object)
  st(A,R,MODREC_META)
  literal Tag+1
  st(A,C,PROTO)
  keep(C,C)
  ld(A,R,MODREC_HOST)
  ld(A,A,0)
  invoke(Lhost_text)
  take(C,D)
  addr(B,Limport_url_key)
  invoke(Ladd_property)
  imm(B,ModuleMarker)
  invoke(Lmodule_namespace)
  ld(A,R,MODREC_DEFER_NS)
  cmp A,0
  eq 5f
  imm(B,DeferredMarker)
  invoke(Lmodule_namespace)
5:
  // A later dynamic import may be the first deferred consumer of an
  // already instantiated module. Do not reset any of its live bindings.
  ld(B,R,MODREC_DEPS)
2:
  cmp B,0
  eq 4f
  ld(C,B,MODULE_DEP_PHASE)
  cmp C,0
  eq 3f
  ld(C,B,MODULE_DEP_TARGET)
  ld(A,C,MODREC_DEFER_NS)
  cmp A,1
  ne 3f
  ld(A,C,MODREC_NS)
  cmp A,0
  eq 3f
  keep(B,R)
  mov R,C
  imm(B,DeferredMarker)
  invoke(Lmodule_namespace)
  take(B,R)
3:
  ld(B,B,0)
  jump 2b
4:
  ld(B,R,MODREC_IMPORTS)
6:
  cmp B,0
  eq 7f
  ld(C,B,MODULE_ENTRY_LOCAL)
  ld(D,B,MODULE_ENTRY_SLOT)
  st(D,C,0)
  ld(B,B,0)
  jump 6b
7:
  ld(R,R,0)
  cmp R,0
  ne 1b
  take(A,B)
  leave

// Ordinary and deferred namespaces have distinct identities, but alias
// the same export slots. A deferred namespace never exposes a then export.
Lmodule_namespace:
  entry
  keep(B,B)
  imm(B,40)
  invoke(Lallocate_object)
  ld(D,SP,0)
  st(D,C,8)
  st(R,C,32)
  cmp D,ModuleMarker
  eq 1f
  st(A,R,MODREC_DEFER_NS)
  jump 2f
1:
  st(A,R,MODREC_NS)
2:
  literal Tag+1
  st(A,C,PROTO)
  keep(R,C)
  ld(R,R,MODREC_EXPORTS)
2:
  cmp R,0
  eq 5f
  ld(B,R,MODULE_ENTRY_NAME)
  cmp B,0
  eq 5f
  ld(G,R,MODULE_ENTRY_SLOT)
  ld(E,SP,16)
  cmp E,ModuleMarker
  eq 6f
  addr(A,Lthen_key)
  keep(B,G)
  system(strcmp)
  take(B,G)
  cmp A,0
  eq 7f
  jump 4f
6:
  ld(E,R,MODULE_ENTRY_KIND)
  cmp E,Let
  eq 3f
  cmp E,Const
  ne 4f
3:
  literal Tag+ArrayHole
  st(A,G,0)
4:
  ld(A,G,0)
  ld(C,SP,8)
  invoke(Ladd_property)
  imm(E,MODULE_ALIAS+GLOBAL_ALIAS+ENUMERABLE+WRITABLE)
  st(E,D,24)
  st(G,D,32)
7:
  ld(R,R,0)
  jump 2b
5:
  ld(C,SP,8)
  addr(A,Lmodule_tag)
  ld(D,SP,16)
  cmp D,ModuleMarker
  eq 6f
  addr(A,Ldeferred_tag)
6:
  imm(B,StrTag)
  bits(A,B)
  keep(A,C)
  literal Tag+ToStringTagSymbol
  mov B,A
  take(A,C)
  invoke(Ladd_property)
  imm(E,0)
  st(E,D,24)
  imm(E,1)
  st(E,C,NONEXT)
  take(R,C)
  plus(SP,16)
  leave
Lmodule_tag: .asciz "Module"
Ldeferred_tag: .asciz "Deferred Module"
.p2align 2
