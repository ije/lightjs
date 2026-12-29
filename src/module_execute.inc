Lmodule_execute:
  entry
  check_stack
  mov R,A
  ld(A,R,MODREC_SEEN)
  cmp A,MODREC_FAILED
  eq Lmodule_rethrow
  cmp A,0
  ne Lreturn_value
  imm(A,MODREC_EVALUATING)
  st(A,R,MODREC_SEEN)
  addr(A,Lmodule_errored)
  protect
  ld(B,R,MODREC_DEPS)
1:
  cmp B,0
  eq 2f
  keep(B,B)
  ld(A,B,MODULE_DEP_TARGET)
  ld(C,B,MODULE_DEP_PHASE)
  cmp C,0
  eq 4f
  mov B,R
  invoke(Lmodule_defer)
  jump 5f
4:
  ld(C,A,MODREC_SEEN)
  cmp C,0
  ne 6f
  st(R,A,MODREC_PARENT)
  jump 7f
6:
  // An edge into an unfinished cycle joins the current DFS path to it.
  mov C,A
61:
  mov E,C
  ld(C,C,MODREC_CYCLE)
  jnz(C,61b)
  ld(C,E,MODREC_SEEN)
  cmp C,MODREC_EVALUATING
  ne 7f
  mov D,R
6:
  cmp D,E
  eq 7f
  cmp D,0
  eq 7f
  st(E,D,MODREC_CYCLE)
  ld(D,D,MODREC_PARENT)
  jump 6b
7:
  invoke(Lmodule_execute)
  ld(A,SP,0)
  ld(A,A,MODULE_DEP_TARGET)
  mov B,R
  invoke(Lmodule_require)
5:
  take(B,C)
  ld(B,B,0)
  jump 1b
2:
  ld(B,R,MODREC_PENDING)
  ld(C,R,MODREC_ASYNC)
  bits(C,B)
  jz(C,Lmodule_body)
  ld(C,S,MODULE_ORDER)
  plus(C,1)
  st(C,S,MODULE_ORDER)
  st(C,R,MODREC_ORDER)
  cmp B,0
  eq Lmodule_body
  imm(B,MODREC_WAIT_DEPS)
  st(B,R,MODREC_SEEN)
  jump Lmodule_return
Lmodule_body:
  ld(A,R,MODREC_BODY)
  jz(A,1f)
  // A module is a strict closure with undefined this. Async bodies use
  // the same suspension and rejection paths as an async function.
  invoke(Lclosure)
  imm(B,Tag)
  keep(A,B)
  mov B,SP
  imm(A,0)
  invoke(Ldispatch)
  plus(SP,16)
  ld(B,R,MODREC_ASYNC)
  jz(B,Lmodule_complete)
  imm(B,MODREC_WAIT_BODY)
  st(B,R,MODREC_SEEN)
  imm(B,ModuleMarker)
  st(B,R,MODREC_JOB_KIND)
  mov C,R
  plus(C,MODREC_PENDING)
  invoke(Lasync_attach)
  jump Lmodule_return
1:
  ld(B,R,MODREC_TYPE)
  cmp B,MOD_DEFER
  eq Lmodule_complete
  cmp B,MOD_BYTES
  eq 7f
  cmp B,MOD_JSON
  ne 6f
  invoke(Lmodule_json)
  jump 8f
6:
  ld(A,R,MODREC_SOURCE)
  imm(C,StrTag)
  bits(A,C)
  jump 8f
7:
  ld(A,R,MODREC_LENGTH)
  invoke(Llength_number_value)
  mov D,SP
  keep(A,A)
  imm(F,1)
  imm(C,Uint8View)
  invoke(Ltyped_create)
  st(A,SP,0)
  untag A
  ld(B,A,TYPED_BUFFER)
  untag B
  imm(C,TB_IMMUTABLE)
  st(C,B,TB_FLAGS)
  st(C,A,TYPED_FLAGS)
  ld(A,A,TYPED_DATA)
  ld(B,R,MODREC_SOURCE)
  ld(C,R,MODREC_LENGTH)
  system(memcpy)
  take(A,B)
8:
  st(A,R,MODREC_VALUE)
Lmodule_complete:
  invoke(Lmodule_evaluated)
Lmodule_return:
  take(B,C)
  st(B,S,HANDLER)
  plus(SP,32)
  leave
Lmodule_errored:
  st(A,R,MODREC_ERROR)
  imm(A,MODREC_FAILED)
  st(A,R,MODREC_SEEN)
  imm(A,0)
  st(A,R,MODREC_ORDER)
Lmodule_rethrow:
  ld(A,R,MODREC_ERROR)
  jump Lraise

Lmodule_evaluated:
  imm(B,MODREC_EVALUATED)
  st(B,R,MODREC_SEEN)
  ld(C,R,MODREC_WAIT)
  imm(B,1)
  imm(A,Tag)
  jnz(C,Lpromise_settle)
  ret

// An async dependency holds its importer until its evaluation ends.
Lmodule_require:
  ld(C,A,MODREC_CYCLE)
  cmp C,0
  eq 2f
  entry
  invoke(Lmodule_cycle)
  invoke(Lmodule_require_one)
  leave
2:
Lmodule_require_one:
  ld(C,A,MODREC_SEEN)
  cmp C,MODREC_WAIT_DEPS
  lo 1f
  ld(C,B,MODREC_PENDING)
  plus(C,1)
  st(C,B,MODREC_PENDING)
  entry
  keep(A,B)
  imm(B,16)
  invoke(Lmodule_alloc)
  take(C,D)
  st(D,A,8)
  ld(D,C,MODREC_WAITERS)
  ld(E,C,MODREC_WAITERS_LAST)
  st(A,C,MODREC_WAITERS_LAST)
  jz(D,2f)
  st(A,E,0)
  leave
2:
  st(A,C,MODREC_WAITERS)
  leave
1:
  ret
// Importers outside a cycle observe the root's settled state, including
// rejection after an earlier member finished successfully.
Lmodule_cycle:
  mov C,A
1:
  ld(D,C,MODREC_CYCLE)
  cmp D,0
  eq 2f
  mov C,D
  jump 1b
2:
  ld(D,C,MODREC_SEEN)
  cmp D,MODREC_EVALUATING
  eq 3f
  mov A,C
  cmp D,MODREC_FAILED
  ne 3f
  ld(A,A,MODREC_ERROR)
  jump Lraise
3:
  ret
Lmodule_promise:
  ld(A,R,MODREC_WAIT)
  cmp A,0
  ne 1f
  entry
  invoke(Lpromise_new)
  st(A,R,MODREC_WAIT)
  leave
1:
  ret

// An async body settled. Run the importers that waited only for it in
// evaluation order. An importer always has a higher order than the module
// it waits for, so one sorted list also takes the importers it releases.
Lmodule_resume:
  entry
  mov R,C
  minus(R,MODREC_PENDING)
  cmp B,2
  eq Lmodule_rejected
  invoke(Lmodule_evaluated)
  imm(A,0)
  keep(A,A)
1:
  ld(B,R,MODREC_WAITERS)
2:
  jz(B,6f)
  ld(C,B,8)
  ld(B,B,0)
  // The failure of a cycle also stops its members.
  mov D,C
3:
  ld(E,D,MODREC_SEEN)
  cmp E,MODREC_FAILED
  eq 2b
  ld(D,D,MODREC_CYCLE)
  jnz(D,3b)
  ld(D,C,MODREC_PENDING)
  minus(D,1)
  st(D,C,MODREC_PENDING)
  jnz(D,2b)
  ld(F,C,MODREC_ORDER)
  mov E,SP
4:
  ld(D,E,0)
  jz(D,5f)
  ld(G,D,MODREC_ORDER)
  cmp F,G
  lo 5f
  mov E,D
  plus(E,MODREC_READY)
  jump 4b
5:
  st(D,C,MODREC_READY)
  st(C,E,0)
  jump 2b
6:
  ld(R,SP,0)
  jz(R,7f)
  ld(A,R,MODREC_READY)
  st(A,SP,0)
  ld(A,R,MODREC_SEEN)
  cmp A,MODREC_WAIT_DEPS
  ne 6b
  invoke(Lmodule_start)
  ld(A,R,MODREC_SEEN)
  cmp A,MODREC_EVALUATED
  eq 1b
  jump 6b
7:
  take(A,B)
  leave
Lmodule_start:
  entry
  addr(A,Lmodule_rejected)
  protect
  jump Lmodule_body
Lmodule_rejected:
  invoke(Lmodule_reject)
  leave

// Fail a module and, depth first, its importers. The list of a failed module
// moves in front of the importers that remain.
// In: A = error, R = module
// Clobbers: A, B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lmodule_reject:
  entry
  imm(B,0)
  keep(A,B)
1:
  invoke(Lmodule_settled)
  eq 3f
  ld(A,SP,0)
  st(A,R,MODREC_ERROR)
  imm(B,MODREC_FAILED)
  st(B,R,MODREC_SEEN)
  ld(C,R,MODREC_WAIT)
  jz(C,2f)
  imm(B,2)
  invoke(Lpromise_settle)
2:
  ld(B,R,MODREC_WAITERS)
  jz(B,3f)
  ld(C,R,MODREC_WAITERS_LAST)
  ld(D,SP,8)
  st(D,C,0)
  st(B,SP,8)
  imm(B,0)
  st(B,R,MODREC_WAITERS)
3:
  ld(B,SP,8)
  jz(B,4f)
  ld(R,B,8)
  ld(B,B,0)
  st(B,SP,8)
  jump 1b
4:
  plus(SP,16)
  leave

// Members of a cycle that failed during its evaluation got the error of the
// root. A later end of their own changes nothing.
// In: R = module
// Out: equal if the module or its cycle has already failed that way
// Clobbers: B, C
// Preserves: all others
Lmodule_settled:
  ld(B,R,MODREC_SEEN)
  cmp B,MODREC_FAILED
  eq 2f
  mov B,R
1:
  mov C,B
  ld(B,C,MODREC_CYCLE)
  jnz(B,1b)
  ld(B,C,MODREC_SEEN)
  cmp B,MODREC_FAILED
  ne 2f
  // Only an asynchronous evaluation has an order.
  ld(B,C,MODREC_ORDER)
  cmp B,0
2:
  ret

// Import coercion is synchronous. Loading, linking and evaluation run as
// a queued job, with all errors delivered to the returned promise.
Ldynamic_import:
  entry
  keep(A,B)
  keep(C,C)
  invoke(Lpromise_new)
  mov R,A
  take(C,D)
  take(A,B)
  mov D,A
  mov F,B
  addr(A,Limport_reject)
  protect
  keep(F,C)
  mov A,D
  imm(C,Template)
  invoke(Lunary)
  untag A
  take(B,C)
  imm(D,Tag)
  cmp B,D
  eq 1f
  keep(A,C)
  mov A,B
  invoke(Lis_object)
  take(A,C)
  lo Lthrow_import_options
  keep(A,C)
  addr(A,Lwith_word)
  imm(C,StrTag)
  bits(A,C)
  imm(C,At)
  invoke(Lbinary)
  imm(B,Tag)
  cmp A,B
  eq 4f
  invoke(Lis_object)
  lo Lthrow_import_options
  keep(R,R)
  mov R,A
  imm(C,Keys)
  invoke(Lunary)
  untag A
  ld(B,A,0)
  ld(C,A,16)
2:
  cmp B,0
  eq 3f
  minus(B,1)
  ld(A,C,0)
  plus(C,8)
  keep(B,C)
  keep(A,A)
  mov B,R
  imm(C,At)
  invoke(Lbinary)
  take(B,C)
  imm(D,StrTag)
  cmp A,D
  lo Lthrow_import_value
  imm(D,ArrTag)
  cmp A,D
  hs Lthrow_import_value
  keep(A,A)
  addr(A,Limport_type_word)
  untag B
  system(strcmp)
  take(B,C)
  imm(C,MOD_UNSUPPORTED)
  jnz(A,6f)
  untag B
  invoke(Lmodule_type)
  imm(C,MOD_UNSUPPORTED)
  jz(A,6f)
  mov C,A
6:
  ld(A,SP,40)
  shlq(C,50)
  bits(A,C)
  st(A,SP,40)
  take(B,C)
  jump 2b
3:
  take(R,A)
4:
  take(A,C)
  mov D,C
  shrq(D,50)
  cmp D,MOD_UNSUPPORTED
  eq Lthrow_import_type
1:
  keep(A,C)
  imm(B,48)
  invoke(Lzero_cell)
  mov D,A
  take(A,C)
  st(A,D,16)
  mov B,C
  shrq(B,48)
  st(B,D,40)
  untag C
  st(C,D,32)
  st(R,D,24)
  imm(A,3)
  st(A,D,8)
  invoke(Lenqueue_job)
  take(B,C)
  st(B,S,HANDLER)
  plus(SP,32)
  mov A,R
  leave
Limport_reject:
  imm(B,2)
  mov C,R
  invoke(Lpromise_settle)
  mov A,R
  leave

Limport_job:
  entry
  check_stack
  keep(P,K)
  keep(J,R)
  ld(A,S,COMPLETION)
  keep(A,A)
  ld(C,R,16)
  ld(R,R,24)
  addr(A,Limport_failed)
  protect
  ld(A,S,MODULE_HOST)
  cmp A,0
  eq Limport_ask
  ld(B,SP,72)
  ld(B,B,32)
  cmp B,0
  ne 1f
  ld(B,A,0)
  jump 2f
1:
  ld(B,B,MODREC_HOST)
2:
  system(js_module_load)
  cmp A,0
  eq Limport_ask
  ld(B,SP,72)
  ld(B,B,40)
  mov C,B
  mask(C,3)
  cmp C,1
  ne 1f
  ld(D,A,8)
  cmp D,0
  ne 6f
  imm(B,MOD_SOURCE)
  jump 7f
6:
  jump Lthrow_json_module
1:
  ld(D,A,8)
  cmp D,0
  eq Lthrow_import_source
  shrq(B,2)
7:
  keep(A,B)
  mov C,B
  ld(B,A,0)
  mov A,S
  system(js_module_find)
  mov J,A
  cmp A,0
  ne 3f
  take(A,B)
  cmp B,0
  eq 6f
  invoke(Lmodule_new)
  invoke(Lmodule_synthetic)
  jump 7f
6:
  invoke(Limport_compile)
7:
  mov J,A
  invoke(Lmodule_prepare)
  jump 4f
3:
  plus(SP,16)
4:
  mov P,S
  plus(P,GLOBALS)
  mov K,S
  plus(K,ROOT_ENV)
  ld(B,SP,72)
  ld(B,B,40)
  mask(B,3)
  cmp B,1
  ne 8f
  take(B,C)
  st(B,S,HANDLER)
  plus(SP,32)
  ld(A,J,MODREC_VALUE)
  mov C,R
  invoke(Lpromise_resolve)
  jump Limport_finished
8:
  cmp B,2
  ne 5f
  imm(B,MODREC_SIZE)
  invoke(Lzero_cell)
  imm(B,MOD_DEFER)
  st(B,A,MODREC_TYPE)
  keep(A,A)
  mov B,A
  mov A,J
  invoke(Lmodule_defer)
  ld(A,J,MODREC_DEFER_NS)
  cmp A,1
  hi 6f
  keep(R,R)
  mov R,J
  imm(B,DeferredMarker)
  invoke(Lmodule_namespace)
  take(R,B)
6:
  take(A,B)
  ld(C,A,MODREC_PENDING)
  cmp C,0
  ne Limport_wait
  take(B,C)
  st(B,S,HANDLER)
  plus(SP,32)
  ld(A,J,MODREC_DEFER_NS)
  mov C,R
  imm(B,1)
  invoke(Lpromise_settle)
  jump 1f
5:
  mov A,J
  invoke(Lmodule_execute)
  mov A,J
  invoke(Lmodule_cycle)
  ld(D,A,MODREC_SEEN)
  cmp D,MODREC_WAIT_DEPS
  hs Limport_wait
  take(B,C)
  st(B,S,HANDLER)
  plus(SP,32)
  ld(A,J,MODREC_NS)
  mov C,R
  invoke(Lpromise_resolve)
  jump 1f
Limport_wait:
  keep(R,R)
  mov R,A
  invoke(Lmodule_promise)
  mov A,R
  take(R,B)
  ld(C,SP,72)
  imm(B,DeferredMarker)
  st(B,C,8)
  st(J,C,32)
  imm(B,MODREC_WAIT_DEPS)
  ld(D,A,MODREC_TYPE)
  cmp D,MOD_DEFER
  ne 2f
  st(B,A,MODREC_SEEN)
2:
  ld(A,A,MODREC_WAIT)
  invoke(Lasync_attach)
  take(B,C)
  st(B,S,HANDLER)
  plus(SP,32)
  jump 1f
Limport_failed:
  imm(B,2)
  mov C,R
  invoke(Lpromise_settle)
1:
Limport_finished:
  take(A,B)
  st(A,S,COMPLETION)
  take(J,C)
  take(P,K)
  leave

// The loader has no such module. The function __ljsImport of the realm gives the
// value, or a promise of it, for (specifier, referrer, type).
Limport_missing:
  ld(A,SP,72)
  ld(A,A,16)
  jump Lthrow_import_absent
Limport_ask:
  ld(B,SP,72)
  ld(B,B,40)
  mask(B,3)
  jnz(B,Limport_missing)
  addr(A,Limport_ask_key)
  imm(C,StrTag)
  bits(A,C)
  mov B,S
  plus(B,GLOBAL_THIS)
  imm(C,ObjTag)
  bits(B,C)
  imm(C,At)
  invoke(Lbinary)
  invoke(Lcallable)
  ne Limport_missing
  imm(B,Tag)
  keep(A,B)
  ld(B,SP,88)
  ld(A,B,16)
  imm(C,StrTag)
  bits(A,C)
  keep(A,A)
  ld(B,SP,104)
  imm(A,Tag)
  ld(C,S,MODULE_HOST)
  jz(C,2f)
  ld(B,B,32)
  ld(C,C,0)
  jz(B,1f)
  ld(C,B,MODREC_HOST)
1:
  ld(A,C,0)
  invoke(Lhost_text)
2:
  keep(A,A)
  ld(B,SP,120)
  ld(B,B,40)
  shrq(B,2)
  imm(A,Tag)
  jz(B,3f)
  addr(A,Limport_text_word)
  cmp B,MOD_TEXT
  eq 1f
  addr(A,Limport_json_word)
  cmp B,MOD_JSON
  eq 1f
  addr(A,Limport_bytes_word)
1:
  imm(C,StrTag)
  bits(A,C)
3:
  keep(A,A)
  mov B,SP
  imm(A,3)
  invoke(Ldispatch)
  plus(SP,64)
  take(B,C)
  st(B,S,HANDLER)
  plus(SP,32)
  mov C,R
  invoke(Lpromise_resolve)
  jump Limport_finished
// In: A = text of the host
// Out: A = its copy as a string
// Clobbers: B, C, D, E, F, G, H, T
Lhost_text:
  entry
  mov R,A
  system(strlen)
  mov B,A
  plus(B,1)
  keep(B,B)
  invoke(Lreserve)
  mov A,C
  mov B,R
  take(C,D)
  system(memcpy)
  imm(C,StrTag)
  bits(A,C)
  leave
Limport_url_key: .asciz "url"
Limport_ask_key: .asciz "__ljsImport"
.p2align 2

Limport_resume:
  ld(D,C,32)
  ld(E,C,40)
  ld(C,C,24)
  cmp B,2
  eq Lpromise_settle
  mask(E,3)
  cmp E,2
  ne 1f
  ld(A,D,MODREC_DEFER_NS)
  jump Lpromise_settle
1:
  ld(A,D,MODREC_NS)
  jump Lpromise_resolve

// Deferred imports evaluate async dependencies eagerly. Namespace reads
// evaluate the remaining synchronous dependencies on first use.
Lmodule_defer:
  entry
  check_stack
  mov R,A
  ld(C,R,MODREC_ASYNC)
  cmp C,0
  eq 1f
  keep(B,R)
  invoke(Lmodule_execute)
  take(B,A)
  invoke(Lmodule_require)
  leave
1:
  ld(C,R,MODREC_SEEN)
  cmp C,MODREC_EVALUATED
  eq 1f
  cmp C,0
  ne Lreturn_value
1:
  // Restore the visit mark even when an async dependency rethrows.
  keep(B,C)
  addr(A,Lmodule_defer_failed)
  protect
  imm(B,MODREC_VISITING)
  st(B,R,MODREC_SEEN)
  ld(B,R,MODREC_DEPS)
1:
  cmp B,0
  eq 2f
  ld(A,B,MODULE_DEP_TARGET)
  mov C,B
  ld(B,SP,48)
  keep(C,C)
  invoke(Lmodule_defer)
  take(B,C)
  ld(B,B,0)
  jump 1b
2:
  take(B,C)
  st(B,S,HANDLER)
  plus(SP,32)
  take(B,C)
  st(C,R,MODREC_SEEN)
  leave
Lmodule_defer_failed:
  take(B,C)
  st(C,R,MODREC_SEEN)
  jump Lraise

// Check the whole graph before starting any synchronous evaluation.
Lmodule_ready:
  ld(B,A,MODREC_SEEN)
  cmp B,MODREC_WAIT_DEPS
  hs 4f
  cmp B,MODREC_EVALUATING
  eq 4f
  cmp B,0
  ne 3f
  ld(B,A,MODREC_ASYNC)
  cmp B,0
  ne 4f
  entry
  check_stack
  mov R,A
  imm(B,MODREC_VISITING)
  st(B,R,MODREC_SEEN)
  ld(B,R,MODREC_DEPS)
1:
  imm(A,1)
  cmp B,0
  eq 2f
  keep(B,B)
  ld(A,B,MODULE_DEP_TARGET)
  invoke(Lmodule_ready)
  take(B,C)
  ld(B,B,0)
  cmp A,0
  ne 1b
2:
  imm(B,0)
  st(B,R,MODREC_SEEN)
  leave
3:
  imm(A,1)
  ret
4:
  imm(A,0)
  ret

Lmodule_access:
  imm(D,Tag)
  cmp B,D
  hs 3f
  entry
  keep(A,B)
  keep(C,C)
  ld(R,C,32)
  ld(D,R,MODREC_SEEN)
  cmp D,MODREC_EVALUATED
  eq 2f
  cmp B,0
  eq 1f
  addr(A,Lthen_key)
  system(strcmp)
  cmp A,0
  eq 2f
1:
  mov A,R
  invoke(Lmodule_ready)
  cmp A,0
  eq Lthrow_import_failed
  keep(P,K)
  ld(B,S,COMPLETION)
  keep(B,B)
  mov P,S
  plus(P,GLOBALS)
  mov K,S
  plus(K,ROOT_ENV)
  mov A,R
  invoke(Lmodule_execute)
  take(A,B)
  st(A,S,COMPLETION)
  take(P,K)
2:
  take(C,D)
  take(A,B)
  leave
3:
  ret

// Preserve the live runtime header while appending a graph to this run.
Limport_compile:
  entry
  mov R,A
  minus(SP,HEADER_BYTES)
  check_stack
  mov A,SP
  mov B,S
  imm(C,HEADER_BYTES)
  system(memcpy)
  mov A,S
  mov B,R
  system(js_import_code)
  ld(B,SP,MODULE_LAST)
  jz(A,4f)
  imm(R,0)
  cmp A,-3
  eq 2f
  imm(R,-1)
  ld(C,S,MODULE_CURRENT)
  cmp C,-1
  ne 2f
  imm(R,-5)
  jump 2f
4:
  ld(A,S,HEAP)
  st(A,SP,HEAP)
  ld(A,S,MODULE_ROOT)
  st(A,SP,MODULE_ROOT)
  mov R,A
  cmp B,0
  eq 1f
  ld(R,B,0)
1:
  ld(A,S,MODULE_LAST)
  st(A,SP,MODULE_LAST)
  ld(A,S,SLOTS)
  ld(B,SP,SLOTS)
  st(A,SP,SLOTS)
  mov D,S
  plus(D,GLOBALS)
  plus(B,D)
  plus(A,D)
  imm(C,Tag)
1:
  cmp B,A
  hs 3f
  plus(B,8)
  st(C,B,0)
  jump 1b
2:
  cmp B,0
  eq 3f
  imm(A,0)
  st(A,B,0)
3:
  .irp slot,SYNTAX_TEXT,SYNTAX_AT,SYNTAX_END,SYNTAX_MESSAGE,SYNTAX_NAME,SYNTAX_REQUEST
    ld(A,S,\slot)
    st(A,SP,\slot)
  .endr
  mov B,SP
  mov A,S
  imm(C,HEADER_BYTES)
  system(memcpy)
  plus(SP,HEADER_BYTES)
  cmp R,0
  eq Lthrow_limit
  cmp R,-5
  eq Lthrow_import_failed
  cmp R,-1
  eq Lraise_syntax
4:
  mov A,R
  leave
