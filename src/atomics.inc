  js_text Latomics_key,"Atomics"
Lshared_names:
  .byte 1,0
  .asciz "get byteLength"
  .byte 2,0
  .asciz "get maxByteLength"
  .byte 3,0
  .asciz "get growable"
  .byte 4,1
  .asciz "grow"
  .byte 5,2
  .asciz "slice"
  .byte 255
Latomic_names:
  .byte 6,3
  .asciz "add"
  .byte 7,3
  .asciz "sub"
  .byte 8,3
  .asciz "and"
  .byte 9,3
  .asciz "or"
  .byte 10,3
  .asciz "xor"
  .byte 11,3
  .asciz "exchange"
  .byte 12,4
  .asciz "compareExchange"
  .byte 13,2
  .asciz "load"
  .byte 14,3
  .asciz "store"
  .byte 15,1
  .asciz "isLockFree"
  .byte 16,3
  .asciz "notify"
  .byte 17,4
  .asciz "wait"
  .byte 18,4
  .asciz "waitAsync"
  .byte 19,0
  .asciz "pause"
  .byte 255
.p2align 2

Latomic_object:
  entry
  invoke(Lnew_object)
  literal Tag+ToStringTagSymbol
  mov B,A
  addr(A,Latomics_key)
  imm(E,StrTag)
  bits(A,E)
  invoke(Ladd_property)
  imm(E,CONFIG)
  st(E,D,24)
  addr(G,Latomic_names)
  invoke(Latomic_properties)
  tag_object A,C
  leave

Latomic_properties:
  entry
1:
  byte(h,G,0)
  cmp H,255
  eq Lreturn_value
  plus(G,2)
  tagged A,NativeRef+SharedMarker
  plus(A,H)
  cmp H,3
  hi 2f
  plus(G,4)
  mov B,G
  invoke(Ladd_property)
  imm(E,ACCESSOR+CONFIG)
  jump 3f
2:
  mov B,G
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
3:
  st(E,D,24)
  invoke(Lskip_name)
  jump 1b

Latomic_method:
  cmp C,SharedMarker
  eq Lthrow_buffer_new
  cmp C,AtomicAdd
  hs Latomic_call
  imm(E,ObjTag)
  cmp A,E
  lo Lthrow_buffer_receiver
  untag A
  ld(E,A,8)
  cmp E,SharedMarker
  ne Lthrow_buffer_receiver_raw
  invoke(Lshared_follow)
  cmp C,SharedMarker+1
  ne 1f
  ld(A,A,TB_SIZE)
  jump Lbuffer_number
1:
  cmp C,SharedMarker+2
  ne 2f
  ld(A,A,TB_MAX)
  jump Lbuffer_number
2:
  cmp C,SharedMarker+5
  ne 3f
  invoke(Lbuffer_slice)
  jump Ldispatch_done
3:
  ld(E,A,TB_FLAGS)
  mask(E,1)
  cmp C,SharedMarker+3
  ne 4f
  tagged A,2
  plus(A,E)
  jump Ldispatch_done
4:
  cmp E,0
  eq Lthrow_not_growable
  keep(A,A)
  imm(A,Tag)
  cmp F,0
  eq 5f
  ld(A,D,-16)
5:
  invoke(Larray_integer)
  take(C,D)
  ld(B,C,TB_MAX)
  cmp A,B
  hi Lthrow_buffer_grow
  keep(A,C)
  ld(E,C,TB_FLAGS)
  cmp E,1
  ne 2f
  mov B,A
  ld(A,C,TB_DATA)
  system(js_shared_grow)
  cmp A,0
  eq Lthrow_buffer_grow
  take(A,C)
  mov A,C
  invoke(Lshared_follow)
  imm(A,Tag)
  jump Ldispatch_done
2:
  // The memory of Wasm grows through its own object.
  mov A,S
  system(js_shared_lock)
  take(A,C)
  ld(C,C,TB_OWNER)
  invoke(Lwasm_grow_shared)
  keep(A,A)
  mov A,S
  system(js_shared_unlock)
  take(A,B)
  cmp A,-1
  eq Lthrow_buffer_grow
  imm(A,Tag)
  jump Ldispatch_done

// Another script can grow the memory too. Give its size to all wrappers and views.
// In: A = raw shared buffer
// Clobbers: B, E, G, H, T
// Preserves: A, C, D, F, P, K, J, S, R
Lshared_follow:
  ld(E,A,TB_FLAGS)
  // Only a growable buffer changes.
  mask(E,1)
  jnz(E,1f)
  ret
1:
  entry
  keep(A,C)
  keep(D,F)
  mov R,A
  mov A,S
  system(js_shared_lock)
  ld(C,R,TB_OWNER)
  ld(E,R,TB_FLAGS)
  cmp E,1
  ne 1f
  ld(A,R,TB_DATA)
  ld(A,A,SHARED_LENGTH)
  jump 2f
1:
  // The memory of Wasm has its own size.
  ld(A,C,TB_BYTES+16)
  untag A
  ld(A,A,WASM_POINTER)
  ld(A,A,MemRecord)
  ld32(a,A,Pages)
  shlq(A,16)
2:
  ld(B,C,TB_SIZE)
  cmp B,A
  hs 3f
  keep(A,C)
  invoke(Lbuffer_adjust)
  take(A,C)
3:
  ld(C,C,TB_NEXT)
  cmp C,0
  ne 2b
  mov A,S
  system(js_shared_unlock)
  take(D,F)
  take(A,C)
  leave

Latomic_call:
  imm(A,Tag)
  cmp F,0
  eq 1f
  ld(A,D,-16)
1:
  cmp C,AtomicLockFree
  ne 2f
  invoke(Larray_integer)
  mov B,A
  minus(B,1)
  cmp B,7
  hi 1f
  mask(B,A)
  cmp B,0
  ne 1f
  literal Tag+3
  jump Ldispatch_done
1:
  literal Tag+2
  jump Ldispatch_done
2:
  cmp C,AtomicPause
  ne 3f
  imm(B,Tag)
  cmp A,B
  eq 1f
  hs Lthrow_pause
  mov B,A
  shlq(B,1)
  imm(E,0xffe0000000000000)
  cmp B,E
  hs Lthrow_pause
  argfp(A)
#ifdef __aarch64__
  frintz d1,d0
  fcmp d0,d1
#else
  roundsd xmm1,xmm0,3
  ucomisd xmm0,xmm1
#endif
  ne Lthrow_pause
1:
#ifdef __aarch64__
  yield
#else
  pause
#endif
  imm(A,Tag)
  jump Ldispatch_done
3:
  imm(B,ObjTag)
  cmp A,B
  lo Lthrow_integer_view
  untag A
  ld(E,A,8)
  cmp E,TypedMarker
  ne Lthrow_integer_view_raw
  byte(e,A,TYPED_BAD)
  cmp E,0
  ne Lthrow_detached
  ld(E,A,TYPED_KIND)
  cmp C,AtomicNotify
  lo 4f
  cmp E,BigIntView
  eq 3f
  cmp E,TypedMarker+5
  ne Lthrow_wait_view_raw
3:
  cmp C,AtomicNotify
  eq 5f
  ld(B,A,TYPED_BUFFER)
  untag B
  ld(B,B,8)
  cmp B,SharedMarker
  ne Lthrow_shared_view_raw
  jump 5f
4:
  cmp E,TypedMarker+2
  eq Lthrow_integer_view_raw
  cmp E,BigIntView
  lo Lthrow_integer_view_raw
  cmp E,TypedMarker+6
  hi Lthrow_integer_view_raw
  cmp C,AtomicLoad
  eq 5f
  typed_immutable A,B
  ne Lthrow_immutable
5:
  ld(B,A,TYPED_COUNT)
  minus(SP,96)
  st(A,SP,0)
  st(E,SP,8)
  st(C,SP,16)
  st(F,SP,32)
  st(D,SP,40)
  st(B,SP,88)
  imm(A,0)
  cmp F,2
  lo 6f
  ld(A,D,-32)
  invoke(Larray_integer)
6:
  ld(B,SP,88)
  cmp A,B
  hs Lthrow_atomic_index
  st(A,SP,88)
  ld(A,SP,8)
  invoke(Ltyped_size)
  st(A,SP,48)
  ld(B,SP,88)
#ifdef __aarch64__
  mul B,B,A
#else
  imul B,A
#endif
  ld(C,SP,0)
  ld(C,C,TYPED_DATA)
  plus(C,B)
  st(C,SP,24)
  ld(C,SP,16)
  cmp C,AtomicLoad
  eq Latomic_access
  imm(A,Tag)
  ld(F,SP,32)
  cmp F,3
  lo 1f
  ld(D,SP,40)
  ld(A,D,-48)
1:
  cmp C,AtomicNotify
  eq Latomic_notify
  ld(B,SP,8)
  invoke(Latomic_value)
  st(A,SP,64)
  st(H,SP,80)
  ld(C,SP,16)
  cmp C,AtomicWait
  hs Latomic_wait
  cmp C,AtomicCompare
  ne Latomic_access
  imm(A,Tag)
  ld(F,SP,32)
  cmp F,4
  lo 2f
  ld(D,SP,40)
  ld(A,D,-64)
2:
  ld(B,SP,8)
  invoke(Latomic_value)
  st(A,SP,72)

// Conversion can detach a buffer or resize a view. Check it again.
Latomic_access:
  ld(B,SP,0)
  byte(g,B,TYPED_BAD)
  cmp G,0
  ne Lthrow_detached
  ld(G,B,TYPED_COUNT)
  ld(A,SP,88)
  cmp A,G
  hs Lthrow_atomic_index
  ld(B,SP,24)
  ld(C,SP,16)
  ld(D,SP,48)
  ld(E,SP,64)
  ld(F,SP,72)
  cmp D,8
  eq 3f
  low32 E
  cmp D,4
  eq 3f
  mask(E,65535)
  cmp D,2
  eq 3f
  mask(E,255)
3:
Latomic_retry:
#ifdef __aarch64__
  cmp D,8
  ne 1f
  ldaxr A,[B]
  jump 4f
1:
  cmp D,4
  ne 2f
  ldaxr wa,[B]
  jump 4f
2:
  cmp D,2
  ne 3f
  ldaxrh wa,[B]
  jump 4f
3:
  ldaxrb wa,[B]
#else
  cmp D,8
  ne 1f
  mov A,qword ptr [B]
  jump 4f
1:
  cmp D,4
  ne 2f
  mov eax,dword ptr [B]
  jump 4f
2:
  cmp D,2
  ne 3f
  movzx A,word ptr [B]
  jump 4f
3:
  movzx A,byte ptr [B]
#endif
4:
  cmp C,AtomicLoad
  eq Latomic_read
  mov G,E
  cmp C,AtomicExchange
  eq Latomic_commit
  cmp C,AtomicStore
  eq Latomic_commit
  cmp C,AtomicCompare
  ne 1f
  cmp E,A
  ne Latomic_read
  mov G,F
  jump Latomic_commit
1:
  cmp C,AtomicAdd
  ne 2f
  plus(G,A)
  jump Latomic_commit
2:
  cmp C,AtomicSub
  ne 3f
  mov G,A
  minus(G,E)
  jump Latomic_commit
3:
  cmp C,AtomicAnd
  ne 4f
  mask(G,A)
  jump Latomic_commit
4:
  cmp C,AtomicOr
  ne 5f
  bits(G,A)
  jump Latomic_commit
5:
  xorq(G,A)
Latomic_commit:
  cmp D,8
  ne 1f
#ifdef __aarch64__
  stlxr wh,G,[B]
#else
  lock cmpxchg qword ptr [B],G
#endif
  jump 4f
1:
  cmp D,4
  ne 2f
#ifdef __aarch64__
  stlxr wh,wg,[B]
#else
  lock cmpxchg dword ptr [B],r10d
#endif
  jump 4f
2:
  cmp D,2
  ne 3f
#ifdef __aarch64__
  stlxrh wh,wg,[B]
#else
  lock cmpxchg word ptr [B],r10w
#endif
  jump 4f
3:
#ifdef __aarch64__
  stlxrb wh,wg,[B]
#else
  lock cmpxchg byte ptr [B],wg
#endif
4:
#ifdef __aarch64__
  cmp H,0
#endif
  ne Latomic_retry
  cmp C,AtomicStore
  ne 1f
  ld(A,SP,80)
  jump Ldispatch_done
Latomic_read:
#ifdef __aarch64__
  clrex
#endif
1:
  // Reuse typed element sign extension and BigInt boxing on the snapshot.
  st(A,SP,0)
  ld(B,SP,8)
  st(B,SP,TYPED_KIND)
  mov C,SP
  st(C,SP,TYPED_DATA)
  imm(D,0)
  invoke(Ltyped_load)
  mov A,E
  jump Ldispatch_done

// A is the low bits for storage. H is the unwrapped ToInteger or ToBigInt.
Latomic_value:
  entry
  cmp B,TypedMarker
  hs 1f
  invoke(Ltyped_big_raw)
  tagged B,3
  cmp H,B
  hi Lreturn_value
  array_method_number A
  invoke(Lbigint_convert)
  invoke(Ltyped_big_raw)
  leave
1:
  invoke(Lto_number)
  mov B,A
  shlq(B,1)
  imm(C,0xffe0000000000000)
  cmp B,C
  hi 2f
  argfp(A)
#ifdef __aarch64__
  frintz d0,d0
#else
  roundsd xmm0,xmm0,3
#endif
  fpout(H)
  mov B,H
  shlq(B,1)
  cmp B,0
  ne 3f
2:
  imm(H,0)
3:
  invoke(Lto_int32)
  leave

  js_text Latomic_ok,"ok"
  js_text Latomic_timeout,"timed-out"
  js_text Latomic_mismatch,"not-equal"
.p2align 2

Latomic_wait:
  imm(A,Inf)
  ld(F,SP,32)
  cmp F,4
  lo 2f
  ld(D,SP,40)
  ld(A,D,-64)
  invoke(Lto_number)
  mov B,A
  shlq(B,1)
  imm(C,0xffe0000000000000)
  cmp B,C
  ls 1f
  imm(A,Inf)
1:
  cmp A,0
  negv 3f
  jump 2f
3:
  imm(A,0)
2:
  st(A,SP,56)
  ld(C,SP,16)
  cmp C,AtomicWaitAsync
  ne 3f
  // While the waiter holds the async node, the node keeps the promise and
  // the buffer. New shared data cannot get the address of the waiter.
  invoke(Lpromise_new)
  keep(A,A)
  imm(B,32)
  reserve KIND_UNKNOWN
  take(A,E)
  st(A,C,16)
  ld(B,SP,0)
  ld(B,B,TYPED_BUFFER)
  st(B,C,24)
  st(C,SP,80)
  mov E,A
  st(E,SP,72)
  mov E,C
  jump 7f
3:
  ld(E,S,REALM_ROOT)
  ld(A,E,MAY_BLOCK)
  jnz(A,8f)
  ld(A,E,RUN_MODE)
  cmp A,RUN_POLL
  hs Lthrow_wait
8:
  ld(E,E,THREAD_NO_BLOCK)
  cmp E,0
  ne Lthrow_wait
4:
  st(E,SP,72)
7:
  ld(A,SP,56)
  argfp(A)
  mov A,S
  ld(B,SP,24)
  ld(C,SP,48)
  ld(D,SP,64)
  system(js_thread_wait)
  cmp A,0
  eq Lthrow_limit
  cmp A,4
  ne 5f
  ld(B,S,REALM_ROOT)
  st(A,B,HOST_PENDING)
  ld(C,SP,80)
  ld(D,B,ASYNC_ROOTS)
  st(D,C,0)
  imm(E,0)
  st(E,C,8)
  cmp D,0
  eq 7f
  st(C,D,8)
7:
  st(C,B,ASYNC_ROOTS)
  literal Tag+3
  jump 6f
5:
  invoke(Latomic_status)
  ld(E,SP,72)
  cmp E,0
  eq Ldispatch_done
  st(A,SP,72)
  literal Tag+2
6:
  st(A,SP,64)
  invoke(Lnew_object)
  addr(B,Literation_async)
  ld(A,SP,64)
  invoke(Ladd_property)
  addr(B,Ldata_key)
  ld(A,SP,72)
  invoke(Ladd_property)
  tag_object A,C
  jump Ldispatch_done

Latomic_status:
  addr(B,Latomic_ok)
  cmp A,1
  eq 1f
  addr(B,Latomic_timeout)
  cmp A,2
  eq 1f
  addr(B,Latomic_mismatch)
1:
  imm(A,StrTag)
  bits(A,B)
  ret

Latomic_notify:
  imm(B,Tag)
  imm(C,-1)
  cmp A,B
  eq 1f
  invoke(Larray_integer)
  imm(C,0)
  cmp A,0
  negv 1f
  mov C,A
1:
  ld(B,SP,0)
  ld(B,B,TYPED_BUFFER)
  untag B
  ld(B,B,8)
  imm(A,0)
  cmp B,SharedMarker
  ne Ldispatch_done
  mov A,S
  ld(B,SP,24)
  system(js_thread_notify)
  jump Lbuffer_number
