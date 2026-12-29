Ltyped_copy:
  mov D,SP
  keep(A,A)
  imm(F,1)
  invoke(Ltyped_create)
  jump Ldispatch_done

// With the default constructor, a part of a view differs from it only in its
// place and length. The arguments of `subarray` can have resized the buffer.
// In: R = raw view, F = first element, G = count
// Out: A = view of the part, or zero if the constructor has to make it
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Ltyped_part:
  entry
  keep(G,F)
  invoke(Ltyped_default_species)
  ne 9f
  ld(A,SP,0)
  ld(B,SP,8)
  plus(A,B)
  ld(B,R,TYPED_COUNT)
  cmp A,B
  hi 9f
  byte(b,R,TYPED_BAD)
  cmp B,0
  ne 9f
  ld(C,R,TYPED_BUFFER)
  untag C
  ld(A,C,8)
  cmp A,BufferMarker
  ne 9f
  ld(A,C,TB_HEAD)
  jz(A,9f)
  ld(A,C,TB_FLAGS)
  mask(A,2)
  cmp A,0
  ne 9f
  imm(B,TYPED_BYTES)
  invoke(Ltyped_cell)
  imm(D,0)
  st(D,C,OBJ_HEAD)
  st(D,C,NONEXT)
  ld(D,R,PROTO)
  st(D,C,PROTO)
  imm(D,TypedMarker)
  st(D,C,OBJ_KIND)
  ld(D,SP,0)
  st(D,C,TYPED_COUNT)
  st(D,C,TYPED_LIMIT)
  ld(A,R,TYPED_KIND)
  st(A,C,TYPED_KIND)
  invoke(Ltyped_size)
  ld(D,SP,8)
  product D,A
  ld(E,R,TYPED_OFFSET)
  plus(E,D)
  st(E,C,TYPED_OFFSET)
  ld(E,R,TYPED_DATA)
  plus(E,D)
  st(E,C,TYPED_DATA)
  ld(B,R,TYPED_BUFFER)
  st(B,C,TYPED_BUFFER)
  untag B
  ld(D,B,TB_FLAGS)
  mask(D,TB_IMMUTABLE)
  st(D,C,TYPED_FLAGS)
  invoke(Lviews_add)
  add_view
  tag_object A,C
  plus(SP,16)
  leave
9:
  imm(A,0)
  plus(SP,16)
  leave

Ltyped_subarray:
  ld(H,E,TYPED_COUNT)
  keep(E,H)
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
  ld(B,R,0)
  ld(C,B,TYPED_LIMIT)
  cmp C,-1
  ne 3f
  take(B,C)
  imm(A,Tag)
  jump 5f
3:
  take(B,C)
  cmp A,B
  hs 4f
  mov A,B
4:
  minus(A,B)
  mov G,A
  mov F,B
  keep(A,B)
  keep(R,R)
  ld(R,R,0)
  invoke(Ltyped_part)
  jz(A,Ltyped_subarray_other)
  take(R,B)
  mov SP,R
  plus(SP,16)
  mov R,SP
  jump Ldispatch_done
Ltyped_subarray_other:
  take(R,B)
  take(A,B)
  array_method_number A
5:
  keep(A,B)
  ld(E,R,0)
  ld(A,E,TYPED_KIND)
  invoke(Ltyped_size)
  take(H,B)
#ifdef __aarch64__
  mul A,A,B
#else
  imul A,B
#endif
  ld(E,R,0)
  ld(B,E,TYPED_OFFSET)
  plus(A,B)
  array_method_number A
  keep(A,H)
  invoke(Ltyped_species)
  take(A,H)
  ld(E,R,0)
  ld(B,E,TYPED_BUFFER)
  keep(C,C)
  mov D,SP
  keep(B,B)
  keep(A,A)
  imm(F,2)
  imm(B,Tag)
  cmp H,B
  eq 1f
  keep(H,H)
  imm(F,3)
1:
  imm(B,FnTag)
  cmp C,B
  hs 2f
  invoke(Ltyped_create)
  jump 3f
2:
  mov A,F
  mov B,SP
  invoke(Lconstruct)
3:
  ld(E,R,0)
  imm(B,0)
  invoke(Ltyped_result_check)
  mov SP,R
  plus(SP,16)
  mov R,SP
  jump Ldispatch_done

Ltyped_set:
  cmp F,0
  eq Lthrow_to_object
  ld(H,D,-16)
  keep(H,E)
  imm(A,0)
  cmp F,2
  lo 1f
  ld(A,D,-32)
  invoke(Larray_integer)
  cmp A,0
  negv Lthrow_set_offset
1:
  ld(E,SP,8)
  byte(b,E,TYPED_BAD)
  cmp B,0
  ne Lthrow_detached
  ld(B,E,TYPED_COUNT)
  keep(A,B)
  ld(A,SP,16)
  imm(E,Tag)
  mov G,A
  minus(G,E)
  cmp G,1
  ls Lthrow_to_object
  imm(B,ObjTag)
  cmp A,B
  lo 1f
  mov E,A
  untag E
  ld(B,E,8)
  cmp B,TypedMarker
  ne 1f
  byte(b,E,TYPED_BAD)
  cmp B,0
  ne Lthrow_detached
  ld(A,E,TYPED_COUNT)
  jump 4f
1:
  invoke(Larray_length)
4:
  ld(B,SP,0)
  plus(B,A)
  ld(E,SP,8)
  cmp B,E
  hi Lthrow_set_offset
  imm(B,0)
  keep(A,B)
  ld(A,SP,32)
  imm(B,ObjTag)
  cmp A,B
  lo 5f
  mov B,A
  untag B
  ld(C,B,8)
  cmp C,TypedMarker
  ne 2f
  ld(E,SP,40)
  ld(C,B,TYPED_KIND)
  ld(D,E,TYPED_KIND)
  cmp C,D
  ne 1f
  mov D,E
  mov E,B
  ld(A,SP,0)
  ld(B,SP,16)
  imm(C,0)
  imm(F,0)
  invoke(Ltyped_move)
  jump 3f
1:
  minus(C,BigIntView)
  minus(D,BigIntView)
  cmp C,1
  hi 1f
  cmp D,1
  hi Lthrow_mixed_bigint
  jump 4f
1:
  cmp D,1
  ls Lthrow_mixed_bigint
4:
  ld(B,B,TYPED_BUFFER)
  ld(C,SP,40)
  ld(C,C,TYPED_BUFFER)
  cmp B,C
  ne 1f
  mov E,A
  untag E
  imm(C,ARRAY_METHOD_slice)
  imm(F,0)
  invoke(Ltyped_array_methods)
  st(A,SP,32)
1:
  // Convert numbers in a loop. The elements that are left convert one by one.
  ld(E,SP,32)
  untag E
  ld(D,SP,40)
  ld(B,SP,16)
  ld(A,SP,0)
  invoke(Ltyped_convert_view)
  ld(B,SP,0)
  minus(B,A)
  st(B,SP,8)
  jump 2f
5:
  ld(G,SP,0)
  jz(G,3f)
  ld(C,SP,40)
  ld(F,C,TYPED_KIND)
  ld(E,SP,16)
  keep(A,F)
  mov A,F
  invoke(Ltyped_size)
  product E,A
  take(A,F)
  ld(C,SP,40)
  ld(C,C,TYPED_DATA)
  plus(E,C)
  imm(D,0)
  invoke(Ltyped_store_array)
  st(D,SP,8)
2:
  ld(A,SP,8)
  ld(B,SP,0)
  cmp A,B
  hs 3f
  ld(B,SP,32)
  array_method_number A
  imm(C,At)
  invoke(Lbinary)
  ld(C,SP,40)
  ld(D,SP,8)
  ld(B,SP,16)
  plus(D,B)
  invoke(Ltyped_write)
  ld(A,SP,8)
  plus(A,1)
  st(A,SP,8)
  jump 2b
3:
  imm(A,Tag)
  jump Ldispatch_done


// Convert the replacement before validating indices or reading elements.
Ltyped_value:
  ld(B,E,TYPED_KIND)
  minus(B,BigIntView)
  cmp B,1
  hi Lto_number
  entry
  invoke(Ltyped_big_raw)
  mov A,H
  leave

// Copy identical element representations without canonicalizing NaN bits.
// Slice copies forward even if its species constructor aliases the source.
// In: A = count, B, C = first element in the target and the source,
//   D, E = raw target and source, F = 1 to copy forward or 0
// Clobbers: A, B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Ltyped_move:
  entry
  ld(G,E,TYPED_KIND)
  addr(H,Ltyped_sizes)
  plus(H,G)
  minus(H,Float16View)
  byte(g,H,0)
1:
  cmp G,1
  eq 2f
  shrq(G,1)
  shlq(A,1)
  shlq(B,1)
  shlq(C,1)
  jump 1b
2:
  ld(D,D,TYPED_DATA)
  ld(E,E,TYPED_DATA)
  plus(D,B)
  plus(E,C)
  cmp F,0
  eq 3f
  // Only a target that starts inside the source needs the byte order.
  mov G,D
  minus(G,E)
  cmp G,A
  hs 3f
1:
  cmp A,0
  eq Lreturn_value
  byte(g,E,0)
  put(g,D,0)
  plus(E,1)
  plus(D,1)
  minus(A,1)
  jump 1b
3:
  cmp A,COPY_SHORT
  hi 4f
  invoke(Lcopy_short)
  leave
4:
  mov C,A
  mov A,D
  mov B,E
  system(memmove)
  leave

// Read all bytes before writing any, so that the ranges can overlap.
// In: A = count up to COPY_SHORT, D = target, E = source
// Clobbers: A, B, C, D, E, F, G
// Preserves: H, T, P, K, J, S, R
Lcopy_short:
  cmp A,8
  lo 2f
  ld(B,E,0)
  cmp A,16
  hi 1f
  plus(E,A)
  ld(C,E,-8)
  st(B,D,0)
  plus(D,A)
  st(C,D,-8)
  ret
1:
  ld(C,E,8)
  plus(E,A)
  ld(F,E,-16)
  ld(G,E,-8)
  st(B,D,0)
  st(C,D,8)
  plus(D,A)
  st(F,D,-16)
  st(G,D,-8)
  ret
2:
  imm(B,0)
  mov C,A
  plus(E,A)
3:
  jz(C,4f)
  minus(E,1)
  byte(f,E,0)
  shlq(B,8)
  bits(B,F)
  minus(C,1)
  jump 3b
4:
  jz(A,5f)
  put(b,D,0)
  shrq(B,8)
  plus(D,1)
  minus(A,1)
  jump 4b
5:
  ret

// Extract the low 64 bits of a signed or unsigned BigInt.
Ltyped_big_raw:
  entry
  imm(B,1)
  invoke(Lto_primitive)
  big_test A,B
  eq 2f
  imm(B,StrTag)
  cmp A,B
  hs 1f
  tagged B,2
  minus(A,B)
  cmp A,1
  hi Lthrow_to_bigint_lost
  tagged H,2
  plus(H,A)
  leave
1:
  invoke(Lbigint_convert)
  imm(B,Tag)
  cmp A,B
  ne 2f
  jump Lthrow_string_bigint
2:
  mov H,A
  invoke(Lbig_low)
  leave
// In: A = BigInt
// Out: A = its low 64 bits
// Clobbers: B
Lbig_low:
  cell_ptr A
  ld(B,A,16)
  ld(A,A,24)
  shlq(A,32)
  bits(A,B)
  ret

Ltyped_big_load:
  shlq(D,3)
  plus(E,D)
  ld(E,E,0)
// In: E = 64 bits, F = BigIntView or BigUintView
// Out: E = BigInt
Lbig_value:
  // Repeated atomic reads of small counters must not consume the heap.
  cmp E,15
  hi 4f
  mov D,E
  shlq(D,5)
  plus(D,4096)
  plus(D,SMALL_BIGINT-4096)
  ld(A,S,REALM_ROOT)
  plus(A,D)
  ld(F,A,16)
  cmp E,F
  eq 1f
  imm(F,8)
  st(F,A,0)
  st(E,A,16)
1:
  mov D,A
  literal Tag+CellBase
  mov E,A
  plus(E,D)
  ret
4:
  imm(G,0)
  cmp F,BigIntView
  ne 1f
  mov G,E
  shrq(G,63)
  imm(F,0)
  minus(F,G)
  low32 F
  mov G,F
1:
  mov H,E
  shrq(H,32)
  low32 E
  imm(F,16)
  cmp H,G
  ne 2f
  minus(F,8)
  cmp E,G
  ne 2f
  minus(F,8)
2:
  entry
  imm(C,BIG_CELL_MIN)
  invoke(Lvalue_cell)
  mov T,C
  st(F,T,0)
  st(G,T,8)
  st(E,T,16)
  st(H,T,24)
  literal Tag+CellBase
  mov E,A
  plus(E,T)
  leave

// Round directly from binary64 so halfway values do not round twice.
Ltyped_half_pack:
  mov B,A
  shrq(B,48)
  mask(B,32768)
  mov C,A
  shrq(C,52)
  mask(C,2047)
  cmp C,998
  lo 6f
  cmp C,1039
  hs 5f
  shlq(A,12)
  shrq(A,12)
  imm(E,0x10000000000000)
  bits(A,E)
  imm(D,42)
  cmp C,1009
  lo 1f
  minus(C,1009)
  shlq(C,10)
  plus(B,C)
  jump 2f
1:
  plus(D,1009)
  minus(D,C)
2:
  mov E,A
  imm(F,1)
#ifdef __aarch64__
  lsr E,E,D
  lsl F,F,D
#else
  shr E,cl
  shl F,cl
#endif
  mask(E,1)
  shrq(F,1)
  minus(F,1)
  plus(A,E)
  plus(A,F)
#ifdef __aarch64__
  lsr A,A,D
#else
  shr A,cl
#endif
  plus(A,B)
  ret
5:
  cmp C,2047
  ne 5f
  shlq(A,12)
  cmp A,0
  eq 5f
  imm(A,0x7e00)
  ret
5:
  imm(A,0x7c00)
  bits(B,A)
6:
  mov A,B
  ret

Ltyped_half_load:
  shlq(D,1)
  plus(E,D)
#ifdef __aarch64__
  ldrh we,[E]
#else
  movzx E,word ptr [E]
#endif
Lhalf_unpack:
  mov F,E
  shrq(F,15)
  shlq(F,63)
  mov G,E
  shrq(G,10)
  mask(G,31)
  mask(E,1023)
  cmp G,31
  eq 4f
  cmp G,0
  ne 2f
  cmp E,0
  eq 3f
  imm(G,1)
1:
  shlq(E,1)
  minus(G,1)
  cmp E,1024
  lo 1b
  minus(E,1024)
2:
  plus(G,1008)
3:
  shlq(G,52)
  shlq(E,42)
  bits(E,G)
  bits(E,F)
  ret
4:
  cmp E,0
  eq 5f
  imm(E,NaNValue)
  ret
5:
  imm(E,Inf)
  bits(E,F)
  ret
