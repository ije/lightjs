Ltyped_sizes: .byte 2,1,8,8,1,1,1,2,2,4,4,4,8
  js_text Ltyped_width,"BYTES_PER_ELEMENT"
  js_text Ltyped_bytes,"byteLength"
  js_text Ltyped_offset,"byteOffset"
  js_text Ltyped_buffer,"buffer"
  js_text Ltyped_sub,"subarray"
  js_text Lbuffer_max,"maxByteLength"
.p2align 2

// Element size, in bytes, for a validated numeric constructor.
Ltyped_size:
  addr(B,Ltyped_sizes)
  plus(B,A)
  minus(B,Float16View)
  byte(a,B,0)
  ret

// The byte length and element count can be updated by another agent.
Ltyped_alloc:
  ld(D,S,HEAP)
  plus(D,7)
  mask(D,-8)
  st(D,S,HEAP)
  jump Lallocate_object

// Add view C to buffer B. A single view stays a plain strong link, so
// most typed arrays never reach the collector's list.
.macro add_view
  imm(E,-1)
  ld(D,B,TB_HEAD)
  cmp D,0
  negv 982f
  eq 981f
  st(E,D,TYPED_NEXT)
  xorq(D,E)
  st(D,B,TB_HEAD)
  ld(F,S,REALM_ROOT)
  ld(G,F,VIEW_BUFFERS)
  st(G,B,TB_LINK)
  mov G,B
  xorq(G,E)
  st(G,F,VIEW_BUFFERS)
982:
  st(D,C,TYPED_NEXT)
  xorq(E,C)
  st(E,B,TB_HEAD)
  jump 983f
981:
  st(D,C,TYPED_NEXT)
  st(C,B,TB_HEAD)
983:
.endm

// Add a view to the array of a private buffer that has another view already.
// In: B = raw buffer, C = raw view that is not on the list yet
// Out: nothing
// Clobbers: A, D, E, F, G
// Preserves: B, C, H, T, P, K, J, S, R
Lviews_add:
  ld(D,B,TB_VIEWS)
  jz(D,2f)
  ld(E,D,VIEWS_COUNT)
  ld(F,D,VIEWS_ROOM)
  cmp E,F
  hs 2f
1:
  mov F,E
  shlq(F,3)
  plus(F,D)
  st(C,F,VIEWS_START)
  plus(E,1)
  st(E,D,VIEWS_COUNT)
  ret
2:
  entry
  mov R,B
  keep(C,C)
  jnz(D,4f)
  imm(E,0)
  ld(A,R,TB_HEAD)
3:
  view_link A,G
  jz(A,4f)
  plus(E,1)
  ld(A,A,TYPED_NEXT)
  jump 3b
4:
  // The allocation can collect, which drops the old array and dead views.
  shlq(E,1)
  plus(E,2)
  mov F,E
  shlq(E,3)
  plus(E,VIEWS_START)
  imm(C,0)
  minus(C,E)
  invoke(Lweak_cell)
  st(F,C,VIEWS_ROOM)
  mov G,C
  plus(G,VIEWS_START)
  imm(E,0)
  ld(D,R,TB_VIEWS)
  jz(D,6f)
  ld(E,D,VIEWS_COUNT)
  mov F,E
  plus(D,VIEWS_START)
5:
  jz(F,8f)
  ld(A,D,0)
  st(A,G,0)
  plus(D,8)
  plus(G,8)
  minus(F,1)
  jump 5b
6:
  ld(A,R,TB_HEAD)
7:
  view_link A,F
  jz(A,8f)
  st(A,G,0)
  plus(G,8)
  plus(E,1)
  ld(A,A,TYPED_NEXT)
  jump 7b
8:
  mov D,C
  st(D,R,TB_VIEWS)
  take(C,A)
  mov B,R
  invoke(1b)
  leave

.macro tv_getter name,id
  literal Tag+NativeRef+\id
  addr(B,\name)
  invoke(Ladd_property)
  imm(E,ACCESSOR+CONFIG)
  st(E,D,24)
.endm

Ltyped_proto:
  entry
  keep(C,G)
  cmp R,NativeRef+SharedMarker
  eq 8f
  cmp R,NativeRef+BufferMarker
  lo 1f
8:
  literal Tag+IteratorSymbol+2
  mov B,A
  literal Tag+CollectionSpecies
  invoke(Ladd_property)
  imm(E,ACCESSOR+CONFIG)
  st(E,D,24)
1:
  invoke(Lnew_object)
  keep(A,C)
  imm(A,Tag)
  plus(A,R)
  addr(B,Lconstructor_key)
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
  st(E,D,24)
  cmp R,NativeRef+TypedBase
  eq 3f
  cmp R,NativeRef+SharedMarker
  eq 1f
  cmp R,NativeRef+BufferMarker
  eq 1f
  cmp R,NativeRef+ViewMarker
  ne 2f
1:
  literal Tag+ToStringTagSymbol
  mov B,A
  ld(A,SP,24)
  key_value A
  invoke(Ladd_property)
  imm(E,CONFIG)
  st(E,D,24)
  cmp R,NativeRef+SharedMarker
  ne 1f
  addr(G,Lshared_names)
  invoke(Latomic_properties)
  jump 6f
1:
  invoke(Lbuffer_proto)
  jump 6f
2:
  mov A,R
  minus(A,NativeRef)
  invoke(Ltyped_size)
  array_method_number A
  addr(B,Ltyped_width)
  invoke(Ladd_property)
  imm(E,0)
  st(E,D,24)
  ld(C,SP,16)
  invoke(Ladd_property)
  imm(E,0)
  st(E,D,24)
  literal Tag+NativeRef+TypedBase
  ld(C,SP,16)
  st(A,C,PROTO)
  imm(A,TypedBase)
  invoke(Ltyped_prototype)
  ld(C,SP,8)
  st(A,C,PROTO)
  cmp R,NativeRef+Uint8View
  ne 6f
  proto_method Lbytes_from64,NativeRef+BytesSet64
  proto_method Lbytes_from16,NativeRef+BytesSetHex
  proto_method Lbytes_to64,NativeRef+BytesTo64
  proto_method Lbytes_to16,NativeRef+BytesToHex
  jump 6f
3:
  literal Tag+ToStringTagSymbol
  mov B,A
  literal Tag+NativeRef+TypedTag
  invoke(Ladd_property)
  imm(E,ACCESSOR+CONFIG)
  st(E,D,24)
  tv_getter Ltyped_bytes,361
  tv_getter Ltyped_offset,362
  tv_getter Ltyped_buffer,363
  tv_getter Llength_name,364
  literal Tag+IteratorSymbol
  mov B,A
  literal Tag+NativeRef+TypedMethods+34
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
  st(E,D,24)
  proto_method Lset_key,NativeRef+TypedSet
  proto_method Ltyped_sub,NativeRef+TypedSubarray
  addr(G,Larray_names)
7:
  byte(h,G,0)
  cmp H,255
  eq 6f
  plus(G,2)
  cmp H,1
  eq 5f
  cmp H,5
  lo 4f
  cmp H,24
  eq 4f
  cmp H,25
  eq 4f
  cmp H,28
  lo 5f
  cmp H,31
  lo 4f
5:
  tagged A,NativeRef+TypedMethods
  plus(A,H)
  cmp H,33
  ne 5f
  literal Tag+ARRAY_METHOD_toString
5:
  cmp H,37
  ne 5f
  literal Tag+NativeRef+TypedLocale
5:
  mov B,G
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
  st(E,D,24)
4:
  invoke(Lskip_name)
  jump 7b
6:
  take(A,B)
  take(C,G)
  leave

// In: A = constructor ID
// Out: A = its prototype object, which never changes
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Ltyped_prototype:
  mov B,A
  minus(B,Float16View)
  cmp B,TYPED_KINDS
  hs 2f
  shlq(B,3)
  plus(B,S)
  plus(B,CACHE_PAGE)
  ld(C,B,TYPED_PROTOS-CACHE_PAGE)
  jz(C,1f)
  mov A,C
  ret
1:
  entry
  mov R,B
  invoke(2f)
  st(A,R,TYPED_PROTOS-CACHE_PAGE)
  leave
2:
  tagged C,NativeRef
  plus(C,A)
  string_key Lproto_key
  jump Llookup

// A is the requested byte count.
Ltyped_buffer_new:
  mov B,A
  imm(C,0)
  jump Lbuffer_create

// Reserve a cell that is initialized before the next one.
// In: B = bytes, a multiple of eight up to POOL_SMALL_MAX
// Out: C = uninitialized cell
// Clobbers: B, D
// Preserves: A, E, F, G, H, T, P, K, J, S, R
Ltyped_cell:
  reserve_cell 1f
  ret
1:
  ld(D,S,HEAP)
  plus(D,7)
  mask(D,-8)
  st(D,S,HEAP)
  jump Lreserve

// Make a short view with its buffer for a length or a plain array of numbers.
// In: A = tagged constructor, B = its only argument
// Out: A = view, or zero if Ltyped_create has to make it
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Ltyped_short:
  tagged C,NativeRef+Float16View
  minus(A,C)
  cmp A,BufferMarker-Float16View
  hs 9f
  cmp A,ViewMarker-Float16View
  eq 9f
  imm(C,ArrTag)
  xorq(C,B)
  minus(C,S)
  cmp C,SCRIPT_SIZE
  lo Ltyped_short_array
  exact_integer G,B,C,9f
  entry
  invoke(Ltyped_short_new)
  leave
9:
  imm(A,0)
  ret
Ltyped_short_array:
  entry
  cmp A,TypedMarker-Float16View
  lo 8f
  ld(D,S,ITERATION_CHANGED)
  jnz(D,8f)
  plus(C,S)
  ld(D,C,ARR_BACKING)
  jnz(D,8f)
  ld(G,C,ARR_LENGTH)
  jz(G,8f)
  cmp G,TYPED_SHORT
  hi 8f
  mov R,C
  array_widen C
  invoke(Ltyped_short_new)
  jz(A,7f)
  mov C,A
  untag C
  ld(E,C,TYPED_DATA)
  ld(F,C,TYPED_KIND)
  ld(H,R,ARR_ELEMENTS)
  mov R,A
  imm(D,0)
  invoke(Ltyped_store_numbers)
  mov A,R
  cmp D,G
  eq 7f
8:
  imm(A,0)
7:
  leave

// In: A = kind from Float16View on, G = length
// Out: A = view of zeros, or zero if it is too long or a prototype is missing
// Clobbers: B, C, D, E, F, H, T
// Preserves: G, P, K, J, S, R
Ltyped_short_new:
  entry
  mov F,A
  mov D,A
  shlq(D,3)
  plus(D,S)
  plus(D,CACHE_PAGE)
  ld(T,D,TYPED_PROTOS-CACHE_PAGE)
  jz(T,8f)
  mov H,S
  plus(H,CACHE_PAGE)
  ld(H,H,TYPED_PROTOS-CACHE_PAGE+(BufferMarker-Float16View)*8)
  jz(H,8f)
  cmp G,TYPED_SHORT
  hi 8f
  plus(A,Float16View)
  invoke(Ltyped_size)
  mov E,A
  product A,G
  cmp A,TYPED_SHORT
  hi 8f
  mov B,A
  plus(B,TB_BYTES+7)
  mask(B,-8)
  mov R,B
  invoke(Ltyped_cell)
  imm(D,0)
  st(D,C,OBJ_HEAD)
  st(D,C,NONEXT)
  st(D,C,TB_HEAD)
  st(D,C,TB_VIEWS)
  st(D,C,TB_FLAGS)
  st(H,C,PROTO)
  st(A,C,TB_SIZE)
  st(A,C,TB_MAX)
  imm(B,BufferMarker)
  st(B,C,OBJ_KIND)
  mov H,C
  plus(H,TB_BYTES)
  st(H,C,TB_DATA)
  plus(R,C)
1:
  cmp H,R
  hs 2f
  st(D,H,0)
  plus(H,8)
  jump 1b
2:
  // The collector finds the buffer here if the next cell needs it to run.
  mov R,C
  imm(B,TYPED_BYTES)
  invoke(Ltyped_cell)
  imm(D,0)
  st(D,C,OBJ_HEAD)
  st(D,C,NONEXT)
  st(D,C,TYPED_OFFSET)
  st(D,C,TYPED_NEXT)
  st(D,C,TYPED_FLAGS)
  st(T,C,PROTO)
  st(E,C,TYPED_LIMIT)
  st(G,C,TYPED_COUNT)
  plus(F,Float16View)
  st(F,C,TYPED_KIND)
  imm(D,TypedMarker)
  st(D,C,OBJ_KIND)
  st(C,R,TB_HEAD)
  mov D,R
  plus(D,TB_BYTES)
  st(D,C,TYPED_DATA)
  tag_object D,R
  st(D,C,TYPED_BUFFER)
  tag_object A,C
  leave
8:
  imm(A,0)
  leave

// Lconstruct enters with A = argc, R = callee slot, C = constructor.
Ltyped_construct:
  mov F,A
  mov D,R
  tagged E,NativeRef
  minus(C,E)
  invoke(Ltyped_create)
  mov D,R
  leave

// C is the constructor ID. F counts arguments below D.
Ltyped_create:
  imm(G,0)
Ltyped_create_target:
  entry
  check_stack
  keep(D,F)
  imm(A,Tag)
  cmp F,0
  eq 1f
  ld(A,D,-16)
1:
  imm(B,0)
  keep(A,G)
  keep(C,B)
  keep(B,B)
  mov R,SP
  cmp C,SharedMarker
  eq 8f
  cmp C,BufferMarker
  ne 1f
8:
  invoke(Lbuffer_index)
  ld(F,R,56)
  cmp F,2
  lo 2f
  ld(D,R,48)
  ld(B,D,-32)
  keep(A,D)
  mov A,B
  invoke(Lis_object)
  take(A,D)
  lo 2f
  st(A,R,0)
  addr(A,Lbuffer_max)
  key_value A
  imm(C,At)
  invoke(Lbinary)
  imm(B,Tag)
  cmp A,B
  eq 3f
  invoke(Lbuffer_index)
  mov B,A
  ld(A,R,0)
  imm(C,1)
  jump 4f
3:
  ld(A,R,0)
2:
  mov B,A
  imm(C,0)
4:
  ld(E,R,16)
  ld(G,R,40)
  invoke(Lbuffer_target)
  jump Ltyped_created
1:
  cmp C,ViewMarker
  ne 1f
  imm(B,ObjTag)
  cmp A,B
  lo Lthrow_view_argument
  mov B,A
  untag B
  ld(B,B,8)
  cmp B,SharedMarker
  eq 2f
  cmp B,BufferMarker
  ne Lthrow_view_argument
2:
  imm(B,1)
  st(B,R,24)
  jump Ltyped_view
1:
  mov A,C
  invoke(Ltyped_size)
  st(A,R,24)
  ld(A,R,32)
  invoke(Lis_object)
  hs 2f
  invoke(Larray_integer)
  imm(B,0)
  st(B,R,32)
  jump 3f
2:
  imm(B,ObjTag)
  cmp A,B
  lo 4f
  mov B,A
  untag B
  ld(C,B,8)
  cmp C,SharedMarker
  eq Ltyped_view
  cmp C,BufferMarker
  eq Ltyped_view
  cmp C,TypedMarker
  ne 4f
  byte(c,B,TYPED_BAD)
  cmp C,0
  ne Lthrow_detached
  ld(C,B,TYPED_KIND)
  ld(D,R,16)
  minus(C,BigIntView)
  minus(D,BigIntView)
  cmp C,1
  ls 5f
  cmp D,1
  ls Lthrow_mixed_bigint
  jump 2f
5:
  cmp D,1
  hi Lthrow_mixed_bigint
2:
  ld(A,B,TYPED_COUNT)
  jump 3f
4:
  invoke(Ltyped_prepare)
  st(A,R,32)
  mov A,B
3:
  st(A,R,0)
  ld(B,R,24)
#ifdef __aarch64__
  mul A,A,B
#else
  imul A,B
#endif
  invoke(Ltyped_buffer_new)
  st(A,R,8)
  jump Ltyped_init

// In: R = frame with the buffer at 8 and the byte offset at 40
// Out: B = bytes of the buffer from the offset on
// Clobbers: A, C
// Preserves: D, E, F, G, H, T, P, K, J, S, R
Ltyped_space:
  ld(B,R,8)
  untag B
  ld(C,B,TB_FLAGS)
  mask(C,2)
  cmp C,0
  ne Lthrow_detached
  ld(B,B,TB_SIZE)
  ld(A,R,40)
  cmp A,B
  hi Lthrow_view_start
  minus(B,A)
  ret

Ltyped_view:
  st(A,R,8)
  imm(A,0)
  st(A,R,32)
  ld(F,R,56)
  cmp F,2
  lo 1f
  ld(D,R,48)
  ld(A,D,-32)
  invoke(Lbuffer_index)
1:
  st(A,R,40)
  ld(C,R,24)
  minus(C,1)
  mask(A,C)
  cmp A,0
  ne Lthrow_view_align
  imm(A,-1)
  st(A,R,0)
  ld(F,R,56)
  cmp F,3
  lo 1f
  ld(D,R,48)
  ld(A,D,-48)
  imm(C,Tag)
  cmp A,C
  eq 1f
  // A DataView has to fit the buffer from before this conversion too.
  imm(B,-1)
  ld(C,R,16)
  cmp C,ViewMarker
  ne 2f
  keep(A,A)
  invoke(Ltyped_space)
  take(A,C)
2:
  keep(B,B)
  invoke(Lbuffer_index)
  take(B,C)
  cmp A,B
  hi Lthrow_view_length
  st(A,R,0)
1:
  invoke(Ltyped_space)
  ld(C,R,24)
  minus(C,1)
  mask(C,B)
  mov E,C
  ld(C,R,24)
1:
  cmp C,1
  eq 2f
  shrq(B,1)
  shrq(C,1)
  jump 1b
2:
  ld(A,R,0)
  cmp A,-1
  eq 3f
  cmp A,B
  hi Lthrow_view_length
  jump Ltyped_init
3:
  ld(C,R,8)
  untag C
  ld(D,C,TB_FLAGS)
  mask(D,TB_WASM-1)
  cmp D,1
  ne 4f
  imm(A,-1)
  st(A,R,24)
  jump 5f
4:
  cmp E,0
  ne Lthrow_view_multiple
5:
  st(B,R,0)
Ltyped_init:
  ld(A,R,16)
  invoke(Ltyped_prototype)
  keep(A,A)
  imm(B,TYPED_BYTES)
  invoke(Ltyped_alloc)
  take(D,E)
  st(D,C,PROTO)
  imm(D,TypedMarker)
  ld(E,R,16)
  cmp E,ViewMarker
  ne 1f
  mov D,E
1:
  st(D,C,8)
  ld(D,R,16)
  st(D,C,TYPED_KIND)
  ld(D,R,0)
  st(D,C,TYPED_COUNT)
  ld(B,R,8)
  st(B,C,TYPED_BUFFER)
  untag B
  ld(E,R,24)
  cmp E,-1
  ne 1f
  mov D,E
1:
  st(D,C,TYPED_LIMIT)
  ld(D,B,TB_FLAGS)
  mask(D,TB_IMMUTABLE)
  st(D,C,TYPED_FLAGS)
  ld(E,B,TB_DATA)
  ld(D,R,40)
  st(D,C,TYPED_OFFSET)
  plus(E,D)
  st(E,C,TYPED_DATA)
  ld(E,B,8)
  cmp E,SharedMarker
  ne 2f
  ld(E,C,TYPED_LIMIT)
  cmp E,-1
  ne 3f
  // An agent may have grown the backing store during argument conversion.
  keep(A,C)
  keep(B,C)
  mov A,S
  system(js_shared_lock)
  ld(A,SP,8)
  ld(A,A,TYPED_KIND)
  cmp A,ViewMarker
  ne 1f
  imm(A,1)
  jump 4f
1:
  invoke(Ltyped_size)
4:
  take(B,C)
  ld(D,B,TB_SIZE)
  ld(E,C,TYPED_OFFSET)
  minus(D,E)
4:
  cmp A,1
  eq 5f
  shrq(A,1)
  shrq(D,1)
  jump 4b
5:
  st(D,C,TYPED_COUNT)
  add_view
  mov A,S
  system(js_shared_unlock)
  take(A,C)
  jump 3f
2:
  ld(D,B,TB_HEAD)
  jz(D,1f)
  keep(A,C)
  invoke(Lviews_add)
  take(A,C)
1:
  add_view
3:
  st(A,R,8)
  ld(B,R,32)
  cmp B,0
  eq Ltyped_created
  imm(D,0)
  ld(G,R,0)
  cmp G,0
  eq Ltyped_init_done
  ld(F,R,16)
  // A same-kind private view copies its bits, including NaN payloads.
  imm(H,ObjTag)
  cmp B,H
  lo 1f
  mov H,B
  untag H
  ld(A,H,8)
  cmp A,TypedMarker
  ne 1f
  ld(A,H,TYPED_KIND)
  cmp A,F
  ne Ltyped_copy_convert
  ld(A,H,TYPED_COUNT)
  cmp A,G
  lo Ltyped_copy_generic
  ld(A,H,TYPED_BUFFER)
  untag A
  ld(A,A,8)
  cmp A,BufferMarker
  ne Ltyped_copy_generic
  ld(A,C,TYPED_DATA)
  ld(B,H,TYPED_DATA)
  ld(C,R,24)
  product C,G
  system(memcpy)
  jump Ltyped_init_done
1:
  mov A,B
  imm(H,ObjTag)
  cmp A,H
  hs 3f
  ld(E,C,TYPED_DATA)
  invoke(Ltyped_store_array)
  jump Ltyped_copy_generic
3:
  untag B
  ld(E,C,TYPED_DATA)
  object_slots H,B,Ltyped_copy_generic
  ld(C,H,SLOTS_BASE)
  jnz(C,Ltyped_copy_generic)
  ld(C,H,ARR_LENGTH)
  cmp C,G
  lo Ltyped_copy_generic
  ld(H,H,ARR_ELEMENTS)
  invoke(Ltyped_store_numbers)
  jump Ltyped_copy_generic
Ltyped_copy_convert:
  ld(A,H,TYPED_COUNT)
  cmp A,G
  lo Ltyped_copy_generic
  mov E,H
  mov D,C
  imm(B,0)
  mov A,G
  invoke(Ltyped_convert_view)
  ld(D,R,0)
  minus(D,A)
Ltyped_copy_generic:
1:
  ld(E,R,0)
  cmp D,E
  hs Ltyped_init_done
  st(D,R,40)
  mov A,D
  array_method_number A
  ld(B,R,32)
  imm(C,At)
  invoke(Lbinary)
  ld(C,R,8)
  untag C
  ld(D,R,40)
  invoke(Ltyped_write)
  ld(D,R,40)
  plus(D,1)
  jump 1b
Ltyped_init_done:
  ld(A,R,8)
Ltyped_created:
  plus(SP,64)
  leave

// Store the leading numbers of a plain array in a view.
// In: A = value below ObjTag, D = 0, E = first byte to write, F = kind,
//     G = count, not zero
// Out: D = number of elements stored
// Clobbers: A, B, C, E, H, T
// Preserves: F, G, P, K, J, S, R
Ltyped_store_array:
  imm(H,ArrTag)
  cmp A,H
  lo 3f
  imm(H,ErrorTag)
  cmp A,H
  hs 3f
  untag A
  ld(C,A,24)
  cmp C,0
  ne 3f
  ld(H,A,0)
  cmp H,G
  lo 3f
  ld(H,A,16)
// Convert a numeric prefix. Stop at the first getter, hole or value
// requiring coercion, since it can change the rest of the source.
// In: H = values, D = 0, E = first byte to write, F = kind, G = count
// Out: D = number of elements stored
// Clobbers: A, B, E, H, T
// Preserves: C, F, G, P, K, J, S, R
Ltyped_store_numbers:
  cmp F,TypedMarker
  lo 3f
  cmp F,TypedMarker+2
  eq 3f
4:
  ld(A,H,0)
  plus(H,8)
  array_value A
  mov B,A
  shlq(B,1)
  imm(T,0x87c0000000000000)
  cmp B,T
  hs 3f
  argfp(A)
  cmp F,TypedMarker+7
  hs 8f
#ifdef __aarch64__
  fcvtzs A,d0
#else
  cvttsd2si A,xmm0
#endif
  cmp F,TypedMarker+3
  hs 6f
  put(a,E,0)
  plus(E,1)
  jump 9f
6:
  cmp F,TypedMarker+5
  hs 7f
#ifdef __aarch64__
  strh wa,[E]
#else
  mov word ptr [E],ax
#endif
  plus(E,2)
  jump 9f
8:
  eq 8f
  st(A,E,0)
  plus(E,8)
  jump 9f
8:
#ifdef __aarch64__
  fcvt s0,d0
  fmov wa,s0
#else
  cvtsd2ss xmm0,xmm0
  movd eax,xmm0
#endif
7:
#ifdef __aarch64__
  str wa,[E]
#else
  mov dword ptr [E],eax
#endif
  plus(E,4)
9:
  plus(D,1)
  cmp D,G
  lo 4b
3:
  ret

#include "typed_array_elements.inc"
#include "typed_array_methods.inc"
#include "typed_array_copy.inc"
#include "typed_array_native.inc"
