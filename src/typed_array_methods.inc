Ltyped_method:
  cmp C,TypedTag
  ne 1f
  imm(E,ObjTag)
  cmp A,E
  lo 2f
  untag A
  ld(E,A,8)
  cmp E,TypedMarker
  ne 2f
  ld(H,A,TYPED_KIND)
  plus(H,NativeRef)
  addr(G,Lbuiltins)
3:
  ld(A,G,0)
  mask(A,65535)
  plus(G,5)
  cmp A,H
  eq 4f
  cmp A,0
  eq 2f
  invoke(Lskip_name)
  jump 3b
4:
  imm(A,StrTag)
  bits(A,G)
  jump Ldispatch_done
2:
  imm(A,Tag)
  jump Ldispatch_done
1:
  mov E,A
  cmp C,BufferView
  ne 1f
  imm(E,Tag)
  cmp F,0
  eq 1f
  ld(E,D,-16)
1:
  imm(G,ObjTag)
  cmp E,G
  lo 2f
  untag E
  ld(G,E,8)
  cmp G,TypedMarker
  eq 3f
  cmp G,ViewMarker
  ne 2f
  cmp C,BufferView
  eq 3f
2:
  cmp C,BufferView
  ne Lthrow_not_typed
  literal Tag+2
  jump Ldispatch_done
3:
  cmp C,BufferView
  ne 3f
  literal Tag+3
  jump Ldispatch_done
3:
  cmp C,TypedSubarray
  eq Ltyped_subarray
  cmp C,TypedSet
  eq 3f
  cmp C,361
  lo 1f
  cmp C,364
  ls 2f
1:
  byte(g,E,TYPED_BAD)
  cmp G,0
  ne Lthrow_view_method
  cmp C,TypedMethods+5
  eq 3f
  cmp C,TypedMethods+7
  eq 3f
  cmp C,TypedMethods+8
  eq 3f
  cmp C,TypedMethods+31
  ne 2f
3:
  typed_immutable E,G
  ne Lthrow_immutable
2:
  cmp C,TypedSet
  eq Ltyped_set
  cmp C,361
  lo 5f
  cmp C,363
  ne 1f
  ld(A,E,TYPED_BUFFER)
  jump Ldispatch_done
1:
  byte(g,E,TYPED_BAD)
  imm(A,0)
  cmp G,0
  ne 4f
  ld(A,E,TYPED_OFFSET)
  cmp C,362
  eq 4f
  ld(A,E,TYPED_COUNT)
  cmp C,364
  eq 4f
  cmp C,361
  ne Lthrow_not_typed
  keep(A,A)
  ld(A,E,TYPED_KIND)
  invoke(Ltyped_size)
  take(B,C)
#ifdef __aarch64__
  mul A,A,B
#else
  imul A,B
#endif
4:
  array_method_number A
  jump Ldispatch_done
5:
  cmp C,TypedLocale
  ne 5f
  imm(C,ARRAY_METHOD_locale)
  invoke(Ltyped_array_methods)
  jump Ldispatch_done
5:
  plus(C,ArrayMethods-TypedMethods)
  cmp C,ARRAY_METHOD_toReversed
  eq Ltyped_changed_copy
  cmp C,ARRAY_METHOD_toSorted
  eq Ltyped_changed_copy
  keep(C,E)
  invoke(Ltyped_array_methods)
  take(C,E)
  cmp C,ARRAY_METHOD_filter
  eq Ltyped_species_copy
  cmp C,ARRAY_METHOD_with
  ne Ldispatch_done
  // Without a change of the length the result is a view already.
  imm(B,ObjTag)
  cmp A,B
  hs Ldispatch_done
  ld(C,E,TYPED_KIND)
  jump Ltyped_copy

// Copy the view, then change the copy in place.
Ltyped_changed_copy:
  keep(C,F)
  keep(D,D)
  tag_object A,E
  ld(C,E,TYPED_KIND)
  mov D,SP
  keep(A,A)
  imm(F,1)
  invoke(Ltyped_create)
  plus(SP,16)
  take(D,B)
  take(C,F)
  mov E,A
  untag E
  minus(C,ARRAY_METHOD_toReversed-ARRAY_METHOD_reverse)
  cmp C,ARRAY_METHOD_reverse
  eq 1f
  imm(C,ARRAY_METHOD_sort)
1:
  invoke(Ltyped_array_methods)
  jump Ldispatch_done

Ltyped_species_copy:
  untag A
  ld(D,A,0)
  ld(B,A,16)
  keep(B,D)
  mov A,D
  invoke(Ltyped_species_new)
  imm(D,0)
  keep(A,C)
1:
  ld(E,SP,24)
  cmp D,E
  hs 2f
  ld(B,SP,16)
  ld(A,B,0)
  plus(B,8)
  st(B,SP,16)
  ld(C,SP,8)
  keep(D,D)
  invoke(Ltyped_write)
  take(D,E)
  plus(D,1)
  jump 1b
2:
  ld(A,SP,0)
  jump Ldispatch_done

// Construct before mapping or copying and validate the result's content type.
Ltyped_species_new:
  entry
  keep(A,E)
  invoke(Ltyped_species)
  ld(A,SP,0)
  jump 3f
Ltyped_result_new:
  entry
  imm(E,0)
  keep(A,E)
3:
  array_method_number A
  keep(C,C)
  keep(A,A)
  imm(B,FnTag)
  cmp C,B
  hs 1f
  mov D,SP
  plus(D,16)
  imm(F,1)
  invoke(Ltyped_create)
  jump 2f
1:
  imm(A,1)
  mov B,SP
  invoke(Lconstruct)
2:
  plus(SP,32)
  take(B,E)
  invoke(Ltyped_result_check)
  typed_immutable C,D
  ne Lthrow_immutable
  leave

Ltyped_result_check:
  imm(C,ObjTag)
  cmp A,C
  lo Lthrow_not_typed
  mov C,A
  untag C
  ld(D,C,8)
  cmp D,TypedMarker
  ne Lthrow_not_typed
  byte(d,C,TYPED_BAD)
  cmp D,0
  ne Lthrow_detached
  ld(D,C,TYPED_COUNT)
  cmp D,B
  lo Lthrow_species_short
  cmp E,0
  eq 2f
  ld(D,C,TYPED_KIND)
  ld(F,E,TYPED_KIND)
  minus(D,BigIntView)
  minus(F,BigIntView)
  cmp D,1
  hi 1f
  cmp F,1
  hi Lthrow_content_type
  ret
1:
  cmp F,1
  ls Lthrow_content_type
2:
  ret

// In: R = raw view
// Out: EQ if `constructor` and @@species select the built-in constructor of its kind
// Clobbers: A, B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Ltyped_default_species:
  entry
  ld(A,R,OBJ_HEAD)
  cmp A,0
  ne 9f
  mov G,S
  plus(G,CACHE_PAGE)
  ld(A,R,TYPED_KIND)
  tagged F,NativeRef
  plus(F,A)
  ld(A,G,TYPED_SPECIES-CACHE_PAGE+SPECIES_KEY)
  cmp A,F
  ne 1f
  ld(A,G,TYPED_SPECIES-CACHE_PAGE+SPECIES_EPOCH)
  ld(B,S,MEMBER_EPOCH)
  cmp A,B
  eq 2f
1:
  invoke(Ltyped_learn_species)
  ne 9f
  mov G,S
  plus(G,CACHE_PAGE)
  ld(F,G,TYPED_SPECIES-CACHE_PAGE+SPECIES_KEY)
2:
  // Scripts can change all of these without a new epoch.
  ld(A,R,PROTO)
  ld(B,G,TYPED_SPECIES-CACHE_PAGE+SPECIES_PROTO)
  cmp A,B
  ne 9f
  ld(C,G,TYPED_SPECIES-CACHE_PAGE+SPECIES_NATIVE)
  ld(A,C,OBJ_HEAD)
  ld(B,G,TYPED_SPECIES-CACHE_PAGE+SPECIES_HEAD)
  cmp A,B
  ne 9f
  ld(A,C,PROTO)
  tagged B,NativeRef+TypedBase
  cmp A,B
  ne 9f
  ld(D,G,TYPED_SPECIES-CACHE_PAGE+SPECIES_CTOR)
  ld(A,D,PROP_VALUE)
  cmp A,F
  ne 9f
  ld(A,D,PROP_FLAGS)
  cmp A,WRITABLE+CONFIG
  ne 9f
  ld(E,G,TYPED_SPECIES-CACHE_PAGE+SPECIES_GETTER)
  ld(A,E,PROP_FLAGS)
  cmp A,ACCESSOR+CONFIG
  ne 9f
  ld(A,E,PROP_VALUE)
  tagged B,CollectionSpecies
  cmp A,B
9:
  leave

// In: F = tagged constructor of typed arrays
// Out: EQ if TYPED_SPECIES describes it
// Clobbers: A, B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Ltyped_learn_species:
  entry
  mov R,S
  plus(R,CACHE_PAGE)
  plus(R,TYPED_SPECIES-CACHE_PAGE)
  imm(A,0)
  st(A,R,SPECIES_KEY)
  keep(F,F)
  mov C,F
  invoke(Lnative_object)
  untag C
  tagged B,IteratorSymbol+2
  invoke(Lscan_own)
  cmp D,0
  ne 9f
  st(C,R,SPECIES_NATIVE)
  ld(A,C,OBJ_HEAD)
  st(A,R,SPECIES_HEAD)
  tagged C,NativeRef+TypedBase
  invoke(Lnative_object)
  untag C
  tagged B,IteratorSymbol+2
  invoke(Lscan_own)
  jz(D,8f)
  st(D,R,SPECIES_GETTER)
  ld(A,SP,0)
  tagged B,NativeRef
  minus(A,B)
  invoke(Ltyped_prototype)
  st(A,R,SPECIES_PROTO)
  mov C,A
  untag C
  addr(B,Lconstructor_key)
  invoke(Lscan_own)
  jz(D,8f)
  invoke(Lnote_property)
  st(D,R,SPECIES_CTOR)
  ld(A,S,MEMBER_EPOCH)
  st(A,R,SPECIES_EPOCH)
  ld(A,SP,0)
  st(A,R,SPECIES_KEY)
  cmp S,S
  jump 9f
8:
  cmp S,0
9:
  take(F,C)
  leave

// Return the selected built-in ID or a user constructor.
Ltyped_species:
  entry
  mov R,E
  invoke(Ltyped_default_species)
  eq 3f
  tag_object C,R
  string_key Lconstructor_key
  invoke(Llookup)
  imm(B,Tag)
  cmp A,B
  eq 3f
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
  ls 3f
  imm(B,FnTag)
  cmp A,B
  lo 2f
  mov C,A
  leave
2:
  minus(C,NativeRef)
  cmp C,Float16View
  lo Lthrow_species
  cmp C,ViewMarker
  eq Lthrow_species
  cmp C,BufferMarker
  hs Lthrow_species
  leave
3:
  ld(C,R,TYPED_KIND)
  leave

// Iterable inputs are collected before construction. Array-like inputs
// expose length first and their element getters run only after construction.
Ltyped_prepare:
  entry
  mov R,A
  mov B,A
  literal Tag+IteratorSymbol
  imm(C,At)
  invoke(Lbinary)
  mov C,A
  imm(B,Tag)
  minus(C,B)
  cmp C,1
  ls 3f
  mov B,R
  tagged C,ArrayValues
  cmp A,C
  ne 1f
  imm(C,ArrTag)
  cmp B,C
  lo 1f
  imm(C,ErrorTag)
  cmp B,C
  hs 1f
  ld(C,S,ITER_ARRAY_PROTO)
  tagged D,NativeRef+ArrayNext
  invoke(Literation_untouched)
  ne 1f
  // Snapshot a dense source without allocating a succession of larger arrays.
  mov C,B
  untag C
  array_widen C
  ld(D,C,24)
  cmp D,0
  ne 4f
  ld(D,C,0)
  ld(E,C,16)
  tagged F,ArrayHole
5:
  cmp D,0
  eq 6f
  ld(G,E,0)
  cmp G,F
  eq 4f
  plus(E,8)
  minus(D,1)
  jump 5b
6:
  ld(A,C,0)
  ld(B,C,16)
  keep(B,A)
  invoke(Larray_new)
  mov R,A
  untag A
  ld(A,A,16)
  take(B,C)
  shlq(C,3)
  system(memcpy)
  jump 3f
4:
  imm(C,0)
  keep(B,C)
  keep(C,C)
  jump 2f
1:
  invoke(Literation_begin)
  minus(SP,32)
  mov B,SP
  invoke(Literator_record)
2:
  mov B,SP
  invoke(Ldestructure_collect)
  plus(SP,32)
  mov R,A
3:
  mov A,R
  invoke(Larray_length)
  mov B,A
  mov A,R
  leave

Ltyped_static:
  imm(E,FnTag)
  cmp A,E
  lo 1f
  keep(D,F)
  invoke(Lrequire_ctor)
  take(D,F)
  jump 2f
1:
  tagged E,NativeRef
  minus(A,E)
  cmp A,TypedBase
  eq 2f
  cmp A,ViewMarker
  eq Lthrow_typed_constructor
  cmp A,Float16View
  lo Lthrow_typed_constructor
  cmp A,BufferMarker
  hs Lthrow_typed_constructor
2:
  keep(A,C)
  cmp C,TypedOf
  ne 3f
  mov A,F
  imm(C,ArrayOf)
  invoke(Lunary)
  mov B,A
  untag B
  ld(B,B,0)
  imm(E,Tag)
  keep(E,E)
  jump 6f
3:
  cmp F,0
  eq Lthrow_no_iterable
  imm(A,Tag)
  mov B,A
  cmp F,2
  lo 5f
  ld(A,D,-32)
  cmp A,B
  eq 5f
  invoke(Lcallable)
  ne Lthrow_value_callback
  cmp F,3
  lo 5f
  ld(B,D,-48)
5:
  keep(A,B)
  ld(A,D,-16)
  invoke(Ltyped_prepare)
6:
  keep(A,B)
  ld(C,SP,32)
  cmp C,TypedBase
  eq Lthrow_typed_constructor
  mov A,B
  invoke(Ltyped_result_new)
  keep(A,C)
  // Without a callback, numbers of a plain array need no calls.
  imm(D,0)
  ld(G,SP,24)
  jz(G,9f)
  ld(A,SP,32)
  imm(B,Tag)
  cmp A,B
  ne 7f
  ld(A,SP,16)
  ld(E,C,TYPED_DATA)
  ld(F,C,TYPED_KIND)
  invoke(Ltyped_store_array)
7:
  ld(E,SP,24)
  cmp D,E
  hs 9f
  st(D,SP,48)
  mov A,D
  array_method_number A
  ld(B,SP,16)
  imm(C,At)
  invoke(Lbinary)
  ld(B,SP,32)
  imm(C,Tag)
  cmp B,C
  eq 8f
  ld(C,SP,40)
  ld(D,SP,48)
  array_method_number D
  keep(B,C)
  keep(A,A)
  keep(D,D)
  mov B,SP
  imm(A,2)
  invoke(Ldispatch)
  plus(SP,48)
8:
  ld(C,SP,8)
  ld(D,SP,48)
  invoke(Ltyped_write)
  ld(D,SP,48)
  plus(D,1)
  jump 7b
9:
  ld(A,SP,0)
  jump Ldispatch_done
