// Each DataView access uses the same conversions as a one-element typed array.
  js_text Lbuffer_immutable_key,"immutable"
  js_text Lbuffer_slice_immutable_key,"sliceToImmutable"
  js_text Lbuffer_transfer_immutable_key,"transferToImmutable"
Lbuffer_names:
  .byte 0,0
  .asciz "get buffer"
  .byte 1,0
  .asciz "get byteLength"
  .byte 2,0
  .asciz "get byteOffset"
  .byte 4,1
  .asciz "getBigInt64"
  .byte 5,1
  .asciz "getBigUint64"
  .byte 6,1
  .asciz "getInt8"
  .byte 7,1
  .asciz "getUint8"
  .byte 8,1
  .asciz "getFloat16"
  .byte 9,1
  .asciz "getInt16"
  .byte 10,1
  .asciz "getUint16"
  .byte 11,1
  .asciz "getInt32"
  .byte 12,1
  .asciz "getUint32"
  .byte 13,1
  .asciz "getFloat32"
  .byte 14,1
  .asciz "getFloat64"
  .byte 15,2
  .asciz "setBigInt64"
  .byte 16,2
  .asciz "setBigUint64"
  .byte 17,2
  .asciz "setInt8"
  .byte 18,2
  .asciz "setUint8"
  .byte 19,2
  .asciz "setFloat16"
  .byte 20,2
  .asciz "setInt16"
  .byte 21,2
  .asciz "setUint16"
  .byte 22,2
  .asciz "setInt32"
  .byte 23,2
  .asciz "setUint32"
  .byte 24,2
  .asciz "setFloat32"
  .byte 25,2
  .asciz "setFloat64"
  .byte 26,0
  .asciz "get byteLength"
  .byte 27,0
  .asciz "get maxByteLength"
  .byte 28,0
  .asciz "get resizable"
  .byte 29,0
  .asciz "get detached"
  .byte 30,2
  .asciz "slice"
  .byte 31,1
  .asciz "resize"
  .byte 32,0
Ltransfer_key:
  .asciz "transfer"
  .byte 33,0
  .asciz "transferToFixedLength"
  .byte 255
.p2align 2

Lbuffer_proto:
  entry
  cmp R,NativeRef+BufferMarker
  ne 1f
  literal Tag+BufferImmutable
  addr(B,Lbuffer_immutable_key)
  invoke(Ladd_property)
  imm(E,ACCESSOR+CONFIG)
  st(E,D,24)
  proto_method Lbuffer_slice_immutable_key,BufferSliceImmutable
  proto_method Lbuffer_transfer_immutable_key,BufferTransferImmutable
1:
  addr(G,Lbuffer_names)
1:
  byte(h,G,0)
  cmp H,255
  eq 5f
  plus(G,2)
  cmp R,NativeRef+BufferMarker
  eq 2f
  cmp H,26
  hs 5f
  cmp H,3
  lo 3f
  jump 4f
2:
  cmp H,26
  lo 6f
  cmp H,30
  hs 4f
3:
  tagged A,NativeRef+ViewMethods
  plus(A,H)
  plus(G,4)
  mov B,G
  invoke(Ladd_property)
  imm(E,ACCESSOR+CONFIG)
  st(E,D,24)
  jump 6f
4:
  tagged A,NativeRef+ViewMethods
  plus(A,H)
  mov B,G
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
  st(E,D,24)
6:
  invoke(Lskip_name)
  jump 1b
5:
  leave

Lview_method:
  minus(C,NativeRef)
Lbuffer_method:
  imm(E,ObjTag)
  cmp A,E
  lo Lthrow_buffer_receiver
  untag A
  ld(E,A,8)
  cmp C,BufferMethods
  hs Lbuffer_dispatch
  cmp E,ViewMarker
  ne Lthrow_view_receiver_raw
  cmp C,ViewMethods
  ne 1f
  ld(A,A,TYPED_BUFFER)
  jump Ldispatch_done
1:
  cmp C,ViewMethods+4
  hs 2f
  byte(e,A,TYPED_BAD)
  cmp E,0
  ne 3f
  cmp C,ViewMethods+1
  ne 1f
  ld(A,A,TYPED_COUNT)
  jump Lbuffer_number
1:
  ld(A,A,TYPED_OFFSET)
  jump Lbuffer_number
3:
  imm(A,0)
  jump Lbuffer_number
2:
  cmp C,ViewMethods+15
  lo 2f
  typed_immutable A,E
  ne Lthrow_detached
2:
  minus(SP,128)
  st(A,SP,80)
  st(C,SP,88)
  st(D,SP,96)
  st(F,SP,104)
  imm(A,0)
  cmp F,0
  eq 3f
  ld(A,D,-16)
  invoke(Lbuffer_index)
3:
  st(A,SP,112)
  ld(A,SP,88)
  minus(A,ViewMethods+4)
  cmp A,11
  lo 4f
  minus(A,11)
4:
  plus(A,BigIntView)
  cmp A,TypedMarker+2
  ne 4f
  imm(A,Float16View)
4:
  st(A,SP,TYPED_KIND)
  invoke(Ltyped_size)
  st(A,SP,120)
  mov E,SP
  plus(E,72)
  st(E,SP,TYPED_DATA)
  imm(E,1)
  st(E,SP,TYPED_COUNT)
  ld(C,SP,88)
  cmp C,ViewMethods+15
  lo 5f
  ld(F,SP,104)
  imm(A,Tag)
  cmp F,2
  lo 4f
  ld(D,SP,96)
  ld(A,D,-32)
4:
  mov C,SP
  imm(D,0)
  invoke(Ltyped_write)
5:
  ld(F,SP,104)
  ld(C,SP,88)
  ld(D,SP,96)
  imm(A,0)
  cmp C,ViewMethods+15
  lo 5f
  minus(D,16)
  cmp F,3
  lo 6f
5:
  cmp F,2
  lo 6f
  ld(A,D,-32)
  invoke(Lis_truthy)
6:
  ld(E,SP,80)
  byte(b,E,TYPED_BAD)
  cmp B,0
  ne Lthrow_detached
  ld(B,SP,112)
  ld(F,SP,120)
  mov C,B
  plus(C,F)
  ld(D,E,TYPED_COUNT)
  cmp C,D
  hi Lthrow_view_offset
  ld(C,E,TYPED_DATA)
  plus(C,B)
  ld(B,SP,TYPED_DATA)
  ld(G,SP,88)
  cmp G,ViewMethods+15
  lo 7f
  mov D,B
  mov B,C
  mov C,D
7:
  imm(D,1)
  cmp A,0
  ne 8f
  plus(C,F)
  minus(C,1)
  imm(D,-1)
8:
  byte(e,C,0)
  put(e,B,0)
  plus(C,D)
  plus(B,1)
  minus(F,1)
  cmp F,0
  ne 8b
  imm(A,Tag)
  cmp G,ViewMethods+15
  hs Ldispatch_done
  mov C,SP
  imm(D,0)
  invoke(Ltyped_load)
  mov A,E
  jump Ldispatch_done

Lbuffer_index:
  entry
  invoke(Lto_number)
  imm(B,0x4340000000000000)
  cmp A,B
  lo 1f
  imm(B,Inf)
  cmp A,B
  ls Lthrow_buffer_length
1:
  invoke(Larray_integer)
  cmp A,0
  negv Lthrow_buffer_length
  leave

// Branch if the cell of a buffer holds its bytes. A mapping pays off for a
// large buffer and for much unused capacity.
.macro if_inline max,size,tmp,where
  imm(\tmp,BUFFER_INLINE)
  cmp \max,\tmp
  hi 981f
  mov \tmp,\max
  minus(\tmp,\size)
  cmp \tmp,BUFFER_SLACK
  ls \where
981:
.endm

// A = current length, B = maximum, C = resizable flag. A stable data
// pointer lets indexed reads use the cached view address after resizing.
Lbuffer_create:
  imm(E,BufferMarker)
Lbuffer_make:
  imm(G,0)
Lbuffer_target:
  entry
  cmp A,B
  hi Lthrow_buffer_max
  mov R,A
  keep(B,C)
  keep(E,G)
  cmp G,0
  eq 1f
  mov C,G
  string_key Lproto_key
  invoke(Llookup)
  invoke(Lis_object)
  hs 2f
  ld(B,SP,8)
  if_proxy B,D,H,3f
  jump 4f
3:
  untag B
  ld(D,B,56)
  cmp D,0
  eq Lthrow_revoked_target
4:
  ld(E,SP,0)
1:
  mov A,E
  invoke(Ltyped_prototype)
2:
  keep(A,R)
  ld(B,SP,32)
  imm(E,BUFFER_MAX)
  cmp B,E
  hi Lthrow_buffer_failed
  if_inline B,R,E,1f
  invoke(Lwasm_collect)
  imm(B,0)
1:
  ld(E,SP,16)
  cmp E,SharedMarker
  ne 1f
  invoke(Lwasm_collect)
  // The owner, the next wrapper and the memory object of Wasm
  imm(B,24)
1:
  plus(B,TB_BYTES)
  invoke(Ltyped_alloc)
  take(B,R)
  st(B,C,PROTO)
  take(D,E)
  st(D,C,8)
  st(R,C,TB_SIZE)
  take(B,D)
  st(B,C,TB_MAX)
  st(D,C,TB_FLAGS)
  imm(D,0)
  st(D,C,TB_HEAD)
  st(D,C,TB_VIEWS)
  mov D,C
  ld(E,C,8)
  cmp E,SharedMarker
  ne 1f
  st(C,C,TB_OWNER)
  imm(E,0)
  st(E,C,TB_NEXT)
  st(E,C,TB_BYTES+16)
  plus(D,16)
  mov R,B
1:
  plus(D,TB_BYTES)
  st(D,C,TB_DATA)
  keep(A,C)
  ld(E,C,8)
  cmp E,SharedMarker
  eq 4f
  ld(G,C,TB_SIZE)
  if_inline B,G,E,3f
  // The first word of a mapping is the owner.
  mov D,B
  plus(B,16)
  imm(C,MAP_BUFFER)
  mov A,S
  system(js_wasm_alloc)
  cmp A,0
  eq Lthrow_buffer_failed
  mov B,A
  take(A,C)
  st(C,B,0)
  plus(B,16)
  st(B,C,TB_DATA)
  leave
3:
  mov A,D
  imm(B,0)
  mov C,R
  system(memset)
  take(A,C)
  leave
4:
  // Other scripts can use this memory, so it does not belong to the heap.
  mov A,S
  system(js_shared_alloc)
  cmp A,0
  eq Lthrow_buffer_failed
  mov B,A
  take(A,C)
  st(C,B,0)
  ld(B,B,8)
  st(B,C,TB_DATA)
  leave

// In: B = raw buffer
// Out: A = first word of its mapping, or zero
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lbuffer_mapped:
  entry
  mov A,S
  system(js_buffer_map)
  leave

// Give the mapping of one buffer to another, whose views then use it too.
// In: A = first word of the mapping, C = raw new owner
// Out: nothing
// Clobbers: A, B, C, D
// Preserves: E, F, G, H, T, P, K, J, S, R
Lbuffer_adopt:
  st(C,A,0)
  plus(A,16)
  st(A,C,TB_DATA)
  ld(C,C,TB_HEAD)
1:
  view_link C,D
  cmp C,0
  eq 2f
  ld(B,C,TYPED_OFFSET)
  plus(B,A)
  st(B,C,TYPED_DATA)
  ld(C,C,TYPED_NEXT)
  jump 1b
2:
  ret

// Move the bytes to a new buffer and detach the old one. A mapping moves as
// a whole, unless the result has a fixed length that differs. Memory of the host
// moves if nothing changes.
// In: A = new length, B = raw source, D = new maximum, E = resizable flag
// Out: A = tagged buffer, C = raw buffer
// Clobbers: B, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lbuffer_move:
  entry
  cmp A,D
  hi Lthrow_buffer_length
  mov R,B
  keep(D,E)
  keep(A,A)
  jnz(E,1f)
  ld(C,B,TB_SIZE)
  cmp A,C
  ne 2f
1:
  invoke(Lbuffer_mapped)
  jz(A,2f)
  st(A,SP,8)
  imm(A,0)
  imm(B,8)
  ld(C,SP,24)
  invoke(Lbuffer_create)
  ld(D,R,TB_SIZE)
  st(D,C,TB_SIZE)
  ld(D,SP,16)
  st(D,C,TB_MAX)
  ld(D,SP,8)
  keep(A,C)
  mov A,D
  invoke(Lbuffer_adopt)
  ld(A,SP,16)
  ld(C,SP,8)
  invoke(Lbuffer_adjust)
  jump 4f
2:
  ld(E,SP,24)
  jnz(E,21f)
  ld(A,SP,0)
  ld(B,R,TB_SIZE)
  cmp A,B
  ne 21f
  // Memory of the host moves too, so its address stays.
  mov A,S
  mov B,R
  system(js_buffer_external)
  jz(A,21f)
  st(A,SP,8)
  imm(A,0)
  imm(B,8)
  imm(C,0)
  invoke(Lbuffer_create)
  ld(D,R,TB_SIZE)
  st(D,C,TB_SIZE)
  st(D,C,TB_MAX)
  ld(D,SP,8)
  st(C,D,0)
  st(D,C,TB_BYTES)
  ld(D,D,8)
  st(D,C,TB_DATA)
  keep(A,C)
  jump 4f
21:
  ld(A,SP,0)
  ld(B,SP,16)
  ld(C,SP,24)
  invoke(Lbuffer_create)
  keep(A,C)
  ld(A,C,TB_SIZE)
  ld(B,R,TB_SIZE)
  cmp A,B
  ls 3f
  mov A,B
3:
  mov D,A
  ld(A,C,TB_DATA)
  ld(B,R,TB_DATA)
  mov C,D
  system(memcpy)
4:
  mov C,R
  invoke(Lbuffer_detach)
  take(A,C)
  plus(SP,32)
  leave

// In: A = raw shared buffer
// Out: A = new wrapper over the same bytes
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lshared_wrapper:
  entry
  keep(A,A)
  imm(A,SharedMarker)
  invoke(Ltyped_prototype)
  keep(A,A)
  imm(B,TB_NEXT+8)
  invoke(Ltyped_alloc)
  take(D,E)
  st(D,C,PROTO)
  take(B,E)
  imm(D,SharedMarker)
  st(D,C,8)
  keep(A,C)
  keep(B,C)
  mov A,S
  system(js_shared_lock)
  take(B,C)
  ld(B,B,TB_OWNER)
  st(B,C,TB_OWNER)
  ld(D,B,TB_NEXT)
  st(D,C,TB_NEXT)
  st(C,B,TB_NEXT)
  ld(D,B,TB_SIZE)
  st(D,C,TB_SIZE)
  ld(D,B,TB_MAX)
  st(D,C,TB_MAX)
  ld(D,B,TB_FLAGS)
  st(D,C,TB_FLAGS)
  ld(D,B,TB_DATA)
  st(D,C,TB_DATA)
  imm(D,0)
  st(D,C,TB_HEAD)
  mov A,S
  system(js_shared_unlock)
  take(A,C)
  leave

// Give a growable shared buffer and its wrappers a length. The caller holds the
// lock of shared buffers.
// In: A = length, C = first buffer of the list
// Clobbers: A, B, C, D, E
Lshared_resize:
  entry
1:
  keep(A,C)
  invoke(Lbuffer_adjust)
  take(A,C)
  ld(C,C,TB_NEXT)
  jnz(C,1b)
  leave

// Resize or detach the buffer and update the bounds of its live views.
Lbuffer_adjust:
  entry
  mov R,C
  ld(B,R,TB_SIZE)
  st(A,R,TB_SIZE)
  cmp A,B
  ls 1f
  ld(D,R,8)
  cmp D,SharedMarker
  eq 1f
  // New pages of a Wasm memory are zero.
  ld(D,R,TB_FLAGS)
  cmp D,TB_WASM
  hs 1f
  mov C,A
  minus(C,B)
  ld(A,R,TB_DATA)
  plus(A,B)
  imm(B,0)
  system(memset)
1:
  ld(C,R,TB_HEAD)
2:
  view_link C,D
  cmp C,0
  eq 7f
  ld(E,R,TB_FLAGS)
  mask(E,2)
  cmp E,0
  ne 6f
  ld(B,R,TB_SIZE)
  ld(D,C,TYPED_OFFSET)
  cmp B,D
  lo 6f
  minus(B,D)
  ld(D,C,TYPED_KIND)
  cmp D,ViewMarker
  eq 4f
  addr(E,Ltyped_sizes)
  plus(E,D)
  minus(E,Float16View)
  byte(e,E,0)
3:
  cmp E,1
  eq 4f
  shrq(E,1)
  shrq(B,1)
  jump 3b
4:
  ld(D,C,TYPED_LIMIT)
  cmp D,-1
  eq 5f
  cmp D,B
  hi 6f
  mov B,D
5:
  imm(D,0)
  put(d,C,TYPED_BAD)
  st(B,C,TYPED_COUNT)
  jump 8f
6:
  imm(D,1)
  put(d,C,TYPED_BAD)
  imm(D,0)
  st(D,C,TYPED_COUNT)
8:
  ld(C,C,TYPED_NEXT)
  jump 2b
7:
#ifdef __aarch64__
  ld(A,S,REALM_ROOT)
9:
  forget_memory A,B
  ld(A,A,REALM_NEXT)
  jnz(A,9b)
#endif
  leave

Lbuffer_dispatch:
  cmp E,BufferMarker
  ne Lthrow_buffer_receiver_raw
  ld(E,A,TB_FLAGS)
  cmp C,BufferImmutable
  ne 1f
  shrq(E,2)
  jump 4f
1:
  cmp C,BufferMethods
  ne 1f
  ld(A,A,TB_SIZE)
  jump Lbuffer_number
1:
  cmp C,BufferMethods+1
  ne 1f
  mask(E,2)
  cmp E,0
  ne 2f
  ld(A,A,TB_MAX)
  jump Lbuffer_number
2:
  imm(A,0)
Lbuffer_number:
  array_method_number A
  jump Ldispatch_done
1:
  cmp C,BufferMethods+3
  hi 2f
  cmp C,BufferMethods+2
  eq 1f
  shrq(E,1)
1:
4:
  mask(E,1)
  tagged A,2
  plus(A,E)
  jump Ldispatch_done
2:
  cmp C,BufferSliceImmutable
  eq 2f
  cmp C,BufferMethods+4
  ne 3f
2:
  mask(E,2)
  cmp E,0
  ne Lthrow_detached
  invoke(Lbuffer_slice)
  jump Ldispatch_done
3:
  keep(A,C)
  cmp C,BufferMethods+5
  ne 4f
  mask(E,1)
  cmp E,0
  eq Lthrow_not_resizable
  imm(A,Tag)
  cmp F,0
  eq 5f
  ld(A,D,-16)
  jump 5f
4:
  cmp F,0
  eq 4f
  ld(B,D,-16)
  imm(E,Tag)
  cmp B,E
  eq 4f
  mov A,B
  jump 5f
4:
  ld(A,A,TB_SIZE)
  jump 6f
5:
  invoke(Lbuffer_index)
6:
  ld(B,SP,0)
  ld(C,SP,8)
  ld(E,B,TB_FLAGS)
  cmp C,BufferMethods+5
  ne 7f
  cmp E,TB_WASM+1
  eq Lwasm_resize
7:
  cmp E,2
  hs Lthrow_detached
  ld(D,B,TB_MAX)
  cmp C,BufferMethods+5
  ne 7f
  cmp A,D
  hi Lthrow_buffer_resize
  mov C,B
  invoke(Lbuffer_adjust)
  imm(A,Tag)
  jump Ldispatch_done
7:
  cmp C,BufferMethods+6
  eq 8f
  imm(E,0)
8:
  jnz(E,9f)
  mov D,A
9:
  invoke(Lbuffer_move)
  ld(D,SP,8)
  cmp D,BufferTransferImmutable
  ne Ldispatch_done
  imm(D,TB_IMMUTABLE)
  st(D,C,TB_FLAGS)
  jump Ldispatch_done

Lbuffer_detach:
  ld(A,C,TB_FLAGS)
  bits(A,2)
  st(A,C,TB_FLAGS)
  imm(A,0)
  st(A,C,TB_DATA)
  jump Lbuffer_adjust

Lbuffer_slice:
  entry
  keep(C,C)
  ld(B,A,TB_SIZE)
  keep(A,B)
  mov R,SP
  keep(D,F)
  imm(A,0)
  cmp F,0
  eq 1f
  ld(A,D,-16)
  invoke(Larray_relative)
1:
  take(D,F)
  keep(A,A)
  cmp F,2
  lo 2f
  ld(A,D,-32)
  imm(B,Tag)
  cmp A,B
  eq 2f
  invoke(Larray_relative)
  jump 3f
2:
  ld(A,R,8)
3:
  ld(B,SP,0)
  cmp A,B
  hs 4f
  mov A,B
4:
  minus(A,B)
  st(A,SP,8)
  ld(C,R,16)
  cmp C,BufferSliceImmutable
  ne 4f
  ld(C,R,0)
  ld(D,C,TB_FLAGS)
  mask(D,2)
  cmp D,0
  ne Lthrow_detached
  ld(D,C,TB_SIZE)
  plus(B,A)
  cmp B,D
  hi Lthrow_buffer_length
  mov B,A
  imm(C,TB_IMMUTABLE)
  invoke(Lbuffer_create)
  jump 8f
4:
  ld(C,R,0)
  imm(B,ObjTag)
  bits(C,B)
  string_key Lconstructor_key
  invoke(Llookup)
  imm(B,Tag)
  cmp A,B
  eq 7f
  imm(B,ArrTag)
  cmp A,B
  hs 1f
  invoke(Lcallable)
  ne Lthrow_species
1:
  mov B,A
  literal Tag+IteratorSymbol+2
  imm(C,At)
  invoke(Lbinary)
  imm(B,Tag)
  mov C,A
  minus(C,B)
  cmp C,1
  ls 7f
  mov C,A
  ld(A,SP,8)
  array_method_number A
  keep(C,C)
  keep(A,A)
  imm(A,1)
  mov B,SP
  invoke(Lconstruct)
  plus(SP,32)
  imm(B,ObjTag)
  cmp A,B
  lo Lthrow_species_buffer
  mov C,A
  untag C
  ld(B,R,0)
  cmp C,B
  eq Lthrow_species_buffer
  ld(E,C,8)
  ld(F,B,8)
  cmp E,F
  ne Lthrow_species_buffer
  ld(E,C,TB_FLAGS)
  mask(E,TB_IMMUTABLE+2)
  jnz(E,Lthrow_species_buffer)
  ld(E,C,TB_SIZE)
  ld(F,SP,8)
  cmp E,F
  lo Lthrow_species_buffer
  jump 8f
7:
  ld(E,R,0)
  ld(E,E,8)
  ld(A,SP,8)
  mov B,A
  imm(C,0)
  invoke(Lbuffer_make)
8:
  take(D,E)
  take(B,F)
  plus(SP,16)
  ld(F,B,TB_FLAGS)
  mask(F,2)
  cmp F,0
  ne Lthrow_detached
  ld(F,B,TB_SIZE)
  cmp D,F
  hs 6f
  minus(F,D)
  cmp E,F
  ls 5f
  mov E,F
5:
  keep(A,C)
  ld(A,C,TB_DATA)
  ld(B,B,TB_DATA)
  plus(B,D)
  mov C,E
  system(memcpy)
  take(A,C)
6:
  leave

