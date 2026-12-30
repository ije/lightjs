Literation_throw:
  mov E,SP
  keep(A,A)
  addr(A,Literation_rethrow)
  protect
  mov B,E
  invoke(Literation_close)
  take(B,C)
  st(B,S,HANDLER)
  plus(SP,32)
Literation_rethrow:
  take(A,B)
  jump Lraise

  js_text Literation_async,"async"
  js_text Literation_next_key,"next"
  js_text Literation_done_key,"done"
  js_text Literation_return_key,"return"
.p2align 2

// Record layout: cursor, cached next method, source or iterator, kind.
// The normal array and string paths do not allocate an iterator object.
// In: B = record (cursor, next method, source, kind)
// Out: the record is ready for Literation_next. Kind 0 steps an array, 1 a
//   string and 4 a typed array in place, when @@iterator is the built-in
//   method and `next` of its iterator prototype is untouched. The same goes
//   for ITERATION_ENTRIES: its cursor is the last entry of a Map or a Set and
//   its next method the kind of the iterator, as in the cell of a collection
//   iterator from byte 32 on. Kind 2 calls the cached next method. Literation_next reads the source each time, so
//   the array can change during the loop.
// Clobbers: A, B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Literation_open:
  entry
  mov R,B
  ld(C,R,16)
  imm(D,StrTag)
  cmp C,D
  hs 1f
  mov B,C
  imm(D,Tag)
  minus(C,D)
  cmp C,1
  ls Lthrow_iteration
  literal Tag+IteratorSymbol
  imm(C,At)
  invoke(Lbinary)
  ld(B,R,16)
  jump Literation_custom
1:
  imm(D,ArrTag)
  cmp C,D
  hs 2f
  mov A,C
  invoke(Lflatten)
  st(A,R,16)
  mov C,A
  untag C
  st(C,R,0)
  imm(A,1)
  st(A,R,24)
  ld(A,S,STRING_PROTO)
  cmp A,0
  eq 6f
  mov C,S
  plus(C,STRING_PROTO)
  jump 3f
2:
  imm(D,ErrorTag)
  cmp C,D
  hs 4f
  imm(A,0)
  st(A,R,24)
  untag C
  mov B,C
  ld(C,C,ARR_BACKING)
  cmp C,0
  ne 4f
  mov D,B
  minus(D,S)
  cmp D,SCRIPT_SIZE
  hs Literation_foreign
  ld(A,S,ARRAY_PROTO)
  cmp A,0
  eq 6f
  // Remember the descriptor of the method. Deletion and collection change
  // the epoch.
  ld(A,S,ITER_METHOD)
  ld(D,S,ITER_METHOD_EPOCH)
  ld(E,S,MEMBER_EPOCH)
  jz(A,21f)
  cmp D,E
  eq 22f
21:
  literal Tag+IteratorSymbol
  mov B,A
  mov C,S
  plus(C,ARRAY_PROTO)
  imm(D,ObjTag)
  bits(C,D)
  invoke(Lfind_property)
  mov A,S
  plus(A,ARRAY_PROTO)
  cmp A,E
  ne 23f
  jz(D,23f)
  mov A,D
  st(A,S,ITER_METHOD)
  ld(E,S,MEMBER_EPOCH)
  st(E,S,ITER_METHOD_EPOCH)
22:
  ld(E,A,PROP_VALUE)
  tagged D,ArrayValues
  cmp E,D
  ne 23f
  ld(C,S,ITER_ARRAY_PROTO)
  tagged D,NativeRef+ArrayNext
  invoke(Literation_untouched)
  eq 6f
23:
  mov C,S
  plus(C,ARRAY_PROTO)
3:
  imm(D,ObjTag)
  bits(C,D)
4:
Literation_lookup:
  imm(D,ObjTag)
  cmp C,D
  lo Lthrow_iteration
  literal Tag+IteratorSymbol
  mov B,C
  invoke(Lplace_read)
  mov D,A
  ne 3f
  imm(E,Tag)
  minus(D,E)
  jnz(D,4f)
3:
  literal Tag+IteratorSymbol
  mov B,A
  ld(A,R,16)
  invoke(Llookup_receiver)
4:
  ld(C,R,24)
  cmp C,5
  ne 4f
  imm(E,Tag)
  mov F,A
  minus(F,E)
  cmp F,1
  ls 6f
4:
  cmp D,0
  ne 5f
  jump Lthrow_iteration
5:
  ld(B,R,16)
Literation_method:
  tagged C,NativeRef+IterString
  cmp A,C
  ne 5f
  ld(C,R,24)
  cmp C,1
  ne Literation_custom
  ld(C,S,ITER_STRING_PROTO)
  tagged D,NativeRef+IterStringNext
  invoke(Literation_untouched)
  eq 6f
  jump Literation_custom
5:
  ld(C,S,ITER_ARRAY_PROTO)
  tagged D,NativeRef+ArrayNext
  invoke(Literation_untouched)
  ne Literation_custom
  tagged C,ArrayValues
  cmp A,C
  ne 5f
  imm(C,ArrTag)
  cmp B,C
  lo 5f
  imm(C,ErrorTag)
  cmp B,C
  lo 6f
5:
  tagged C,NativeRef+TypedMethods+34
  cmp A,C
  ne 5f
  imm(C,ObjTag)
  cmp B,C
  lo 5f
  mov C,B
  untag C
  ld(C,C,8)
  cmp C,TypedMarker
  ne 5f
  imm(C,4)
  st(C,R,24)
  leave
5:
  // A Map with its entries or a Set with its values
  imm(C,ObjTag)
  cmp B,C
  lo Literation_custom
  mov C,B
  untag C
  ld(E,C,OBJ_KIND)
  imm(H,22)
  tagged D,CollectionMethods+6
  imm(F,SetCtor)
  ld(G,S,SET_ITER_PROTO)
  cmp A,D
  eq 5f
  imm(H,7)
  plus(D,17)
  imm(F,MapCtor)
  ld(G,S,MAP_ITER_PROTO)
  cmp A,D
  ne Literation_custom
5:
  cmp E,F
  ne Literation_custom
  mov E,C
  minus(E,S)
  cmp E,SCRIPT_SIZE
  hs Literation_custom
  mov T,C
  mov C,G
  tagged D,CollectionNext
  invoke(Literation_untouched)
  ne Literation_custom
  plus(T,COLLECTION_HEAD)
  st(T,R,0)
  st(H,R,8)
  imm(C,ITERATION_ENTRIES)
  st(C,R,24)
  leave
Literation_custom:
  // The method of built-in iterators returns its receiver.
  tagged C,NativeIterator
  cmp A,C
  ne 4f
  imm(C,ObjTag)
  cmp B,C
  lo 4f
  mov A,B
  jump 5f
4:
  invoke(Literation_begin)
5:
  st(A,R,16)
  invoke(Literation_known)
  mov B,A
  mov A,D
  eq 5f
  addr(A,Literation_next_key)
  imm(C,StrTag)
  bits(A,C)
  imm(C,At)
  invoke(Lbinary)
5:
  st(A,R,8)
  imm(A,2)
  st(A,R,24)
6:
  leave
// An array of another realm iterates with the prototypes of that realm.
// B is the raw array.
Literation_foreign:
  invoke(Lrealm_find)
  jz(E,Lthrow_realm)
  ld(A,E,ARRAY_PROTO)
  jz(A,6b)
  keep(E,E)
  literal Tag+IteratorSymbol
  mov B,A
  mov C,E
  plus(C,ARRAY_PROTO)
  imm(D,ObjTag)
  bits(C,D)
  invoke(Lfind_property)
  take(C,F)
  mov A,C
  plus(A,ARRAY_PROTO)
  cmp A,E
  ne 1f
  jz(D,1f)
  ld(E,D,PROP_VALUE)
  tagged D,ArrayValues
  cmp E,D
  ne 1f
  ld(C,C,ITER_ARRAY_PROTO)
  tagged D,NativeRef+ArrayNext
  invoke(Literation_untouched)
  eq 6b
1:
  ld(A,R,16)
  invoke(Lrealm_array_proto)
  mov C,A
  jump Literation_lookup

// Test if iteration of a plain array runs no script.
// Out: A = 1 if it does not, or 0
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Larray_untouched:
  entry
  ld(A,S,ARRAY_PROTO)
  jz(A,3f)
  // Remember the descriptor of the method. Deletion and collection change
  // the epoch.
  ld(A,S,ITER_METHOD)
  ld(D,S,ITER_METHOD_EPOCH)
  ld(E,S,MEMBER_EPOCH)
  jz(A,1f)
  cmp D,E
  eq 2f
1:
  literal Tag+IteratorSymbol
  mov B,A
  mov C,S
  plus(C,ARRAY_PROTO)
  imm(D,ObjTag)
  bits(C,D)
  invoke(Lfind_property)
  mov A,S
  plus(A,ARRAY_PROTO)
  cmp A,E
  ne 4f
  jz(D,4f)
  mov A,D
  st(A,S,ITER_METHOD)
  ld(E,S,MEMBER_EPOCH)
  st(E,S,ITER_METHOD_EPOCH)
2:
  ld(E,A,PROP_VALUE)
  tagged D,ArrayValues
  cmp E,D
  ne 4f
3:
  ld(C,S,ITER_ARRAY_PROTO)
  tagged D,NativeRef+ArrayNext
  invoke(Literation_untouched)
  ne 4f
  imm(A,1)
  leave
4:
  imm(A,0)
  leave

// Test for an iterator of an array, a map or a set without changes by a script.
// In: A = tagged iterator
// Out: EQ with D = its next method, or NE
// Clobbers: C, E, F, G
// Preserves: A, B, H, T, P, K, J, S, R
Literation_known:
  imm(C,ObjTag)
  cmp A,C
  lo 3f
  mov G,A
  untag G
  mov E,G
  minus(E,S)
  cmp E,SCRIPT_SIZE
  hs 3f
  ld(E,G,OBJ_HEAD)
  jnz(E,3f)
  ld(E,G,OBJ_KIND)
  ld(G,G,PROTO)
  tagged D,NativeRef+ArrayNext
  ld(C,S,ITER_ARRAY_PROTO)
  cmp E,ArrayNext
  eq 1f
  addr(F,Lcollection_next)
  cmp E,F
  ne 3f
  tagged D,CollectionNext
  ld(C,S,SET_ITER_PROTO)
  cmp G,C
  eq Literation_untouched
  ld(C,S,MAP_ITER_PROTO)
1:
  cmp G,C
  eq Literation_untouched
  ret
3:
  cmp SP,0
  ret

// In: C = iterator prototype or zero, D = its built-in next method
// Out: EQ if no script changed the prototype or it does not exist yet
// Clobbers: C, E, F
// Preserves: A, B, D, G, H, T, P, K, J, S, R
Literation_untouched:
  cmp C,0
  eq 1f
  // Literator_child adds next, then the tag.
  untag C
  ld(C,C,OBJ_HEAD)
  cmp C,0
  eq 2f
  ld(C,C,PROP_NEXT)
  cmp C,0
  eq 2f
  ld(E,C,PROP_KEY)
  addr(F,Literation_next_key)
  cmp E,F
  ne 1f
  ld(E,C,PROP_VALUE)
  cmp E,D
  ne 1f
  ld(E,C,PROP_FLAGS)
  mask(E,ACCESSOR)
  cmp E,0
1:
  ret
2:
  cmp C,1
  ret

// In: C = raw object that gets property B or, if B is zero, a new prototype
// Out: the change is recorded if iterators of arrays, strings, maps or sets
//   inherit from the object and can find another `return` method
// Clobbers: D, E, F
// Preserves: A, B, C, G, H, T, P, K, J, S, R
Literation_inherit:
  entry
  tag_object D,C
  ld(E,S,REALM_ROOT)
1:
  mov F,E
  plus(F,OBJECT_PROTO)
  cmp F,C
  eq 2f
  ld(F,E,ITER_PROTO)
  cmp F,D
  eq 2f
.irp proto,ITER_ARRAY_PROTO,ITER_STRING_PROTO,SET_ITER_PROTO,MAP_ITER_PROTO
  ld(F,E,\proto)
  cmp F,D
  eq 2f
.endr
  ld(E,E,REALM_NEXT)
  jnz(E,1b)
  leave
2:
  jz(B,4f)
  mov D,B
  addr(E,Literation_return_key)
3:
  byte(f,D,0)
  byte(r,E,0)
  cmp F,R
  ne 5f
  plus(D,1)
  plus(E,1)
  jnz(R,3b)
4:
  invoke(Literation_changed)
5:
  leave

// Make array patterns of all realms follow the iteration protocol.
// Preserves: all registers
Literation_changed:
  entry
  keep(D,E)
  imm(E,1)
  ld(D,S,REALM_ROOT)
1:
  st(E,D,ITERATION_CHANGED)
  ld(D,D,REALM_NEXT)
  jnz(D,1b)
  take(D,E)
  leave

Literation_call:
  entry
  invoke(Literation_invoke)
  invoke(Lis_object)
  lo Lthrow_iterator_result
  leave
// Call an iterator method.
// In: A = method, B = source, R = record
Literation_begin:
  entry
  invoke(Lcallable)
  ne Lthrow_iteration_method
  invoke(Literation_invoke)
  invoke(Lis_object)
  lo Lthrow_iterator_type
  leave
Literation_invoke:
  entry
  invoke(Lcallable)
  ne Lthrow_callback
  keep(A,B)
  mov B,SP
  imm(A,0)
  invoke(Ldispatch)
  plus(SP,16)
  leave

// In: B = record from Literation_open
// Out: B = 1 and the value in A, or B = 0 at the end. C is then 1 if A is a
//   result object whose value was not read.
// Clobbers: C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Literation_next:
  entry
  mov R,B
  ld(A,R,24)
  jz(A,1f)
  cmp A,2
  eq Literation_object
  cmp A,1
  eq Literation_string
  cmp A,ITERATION_ENTRIES
  eq Literation_entries
  cmp A,4
  ne 1f
  ld(C,R,16)
  untag C
  byte(d,C,TYPED_BAD)
  cmp D,0
  ne Lthrow_detached
  ld(D,R,0)
  ld(E,C,TYPED_COUNT)
  cmp D,E
  hs Literation_done
  mov E,D
  plus(E,1)
  st(E,R,0)
  invoke(Ltyped_load)
  mov A,E
  jump Literation_yield
1:
  ld(B,R,16)
  mov C,B
  untag C
  ld(D,C,0)
  ld(A,R,0)
  cmp A,D
  lo 2f
  array_length D,C,E
  cmp A,D
  hs Literation_done
  mov E,A
  plus(E,1)
  st(E,R,0)
  jump 1f
2:
  mov E,A
  plus(E,1)
  st(E,R,0)
  ld(C,C,16)
  mov D,A
  shlq(D,3)
  plus(C,D)
  ld(C,C,0)
  tagged D,ArrayHole
  cmp C,D
  eq 1f
  array_value C
  mov A,C
  jump Literation_yield
1:
#ifdef __aarch64__
  ucvtf d0,A
#else
  cvtsi2sd xmm0,A
#endif
  fpout(A)
  imm(C,At)
  invoke(Lbinary)
  jump Literation_yield

Literation_string:
  ld(E,R,0)
  byte(c,E,0)
  cmp C,0
  eq Literation_done
  // The lead byte tells the length. Units below 256 have shared strings.
  mov A,C
  imm(B,1)
  cmp C,0x80
  lo 1f
  imm(B,2)
  cmp C,0xc4
  hs 2f
  byte(d,E,1)
  mask(A,3)
  shlq(A,6)
  mask(D,63)
  bits(A,D)
1:
  plus(E,B)
  st(E,R,0)
  addr(B,Lbyte_strings)
  shlq(A,CHAR_SHIFT)
  plus(A,B)
  imm(B,StrTag)
  bits(A,B)
  jump Literation_yield
2:
  cmp C,0xe0
  lo 3f
  imm(B,3)
  cmp C,0xf0
  lo 3f
  imm(B,4)
3:
  mov A,E
  plus(E,B)
  st(E,R,0)
  invoke(Ltext_piece)
  jump Literation_yield

Literation_entries:
  mov C,R
  minus(C,32)
  invoke(Lcollection_step)
  tagged C,3
  cmp B,C
  eq Literation_done
  jump Literation_yield

Literation_object:
  ld(A,R,8)
  ld(B,R,16)
  // Native steps return the value and the done flag in registers.
  mov C,B
  shrq(C,48)
  imm(D,0xfffd)
  cmp C,D
  ne 1f
  mov C,B
  untag C
  ld(D,C,8)
  tagged E,CollectionNext
  cmp A,E
  ne 2f
  addr(E,Lcollection_next)
  cmp D,E
  ne 1f
  invoke(Lcollection_step)
  jump 5f
2:
  tagged E,NativeRef+ArrayNext
  cmp A,E
  ne 3f
  cmp D,ArrayNext
  ne 1f
  mov A,B
  invoke(Larray_iterator_step)
  jump 5f
3:
  tagged E,NativeRef+IterNext
  cmp A,E
  ne 4f
  cmp D,IterNext
  ne 1f
  mov A,B
  imm(C,IterNext)
  invoke(Literator_resume)
  jump 5f
4:
  tagged E,NativeNext
  cmp A,E
  ne 1f
  addr(E,Lgenerator_name)
  cmp D,E
  ne 1f
  mov A,B
  imm(C,NativeNext)
  imm(F,0)
  invoke(Lgenerator_direct)
  cmp B,0
  eq Literation_check
5:
  tagged C,3
  cmp B,C
  eq Literation_done
  jump Literation_yield
1:
  invoke(Literation_call)
Literation_check:
  mov R,A
  mov B,R
  addr(A,Literation_done_key)
  imm(C,StrTag)
  bits(A,C)
  imm(C,At)
  invoke(Lbinary)
  invoke(Lis_truthy)
  jz(A,1f)
  mov A,R
  imm(B,0)
  imm(C,1)
  leave
1:
  mov B,R
  addr(A,Ldata_key)
  imm(C,StrTag)
  bits(A,C)
  imm(C,At)
  invoke(Lbinary)
Literation_yield:
  imm(B,1)
  leave
Literation_done:
  imm(B,0)
  imm(C,0)
  leave

// The finally token 1 means the body threw. In that case a failure in
// return must not replace the exception saved in the bytecode frame.
Linterp_iterator_close:
  imm(A,One)
  cmp R,A
  ne Literation_close
  entry
  mov R,B
  addr(A,1f)
  protect
  mov B,R
  invoke(Literation_return)
  take(B,C)
  st(B,S,HANDLER)
  plus(SP,32)
1:
  leave

Literation_close:
  entry
  invoke(Literation_return)
  cmp B,0
  eq Lreturn_value
  invoke(Lis_object)
  lo Lthrow_iterator_result
  imm(B,0)
  leave

// B indicates whether return was called. Async iterators validate after await.
Literation_return:
  entry
  ld(A,B,24)
  cmp A,5
  eq 2f
  cmp A,2
  eq 2f
  cmp A,3
  eq 1f
  // A fast iterator may acquire an inherited return during the loop.
  // Build its receiver with the current cursor only for such a method.
  ld(C,S,ITERATION_CHANGED)
  jz(C,1f)
  mov R,B
  cmp A,ITERATION_ENTRIES
  eq Literation_entries_return
  mov E,S
  jnz(A,3f)
  // An iterator that did not start has no source to close.
  ld(B,R,16)
  jz(B,1f)
  untag B
  invoke(Lrealm_find)
  jz(E,Lthrow_realm)
3:
  ld(C,E,ITER_PROTO)
  jnz(C,4f)
  ld(C,E,OBJECT_PROTO)
  ld(D,E,INITIAL_PROTO_HEAD)
  cmp C,D
  eq 1f
  imm(D,ObjTag)
  mov C,E
  plus(C,OBJECT_PROTO)
  bits(C,D)
4:
  ld(A,R,24)
  ld(D,E,ITER_ARRAY_PROTO)
  cmp A,1
  ne 5f
  ld(D,E,ITER_STRING_PROTO)
5:
  cmp D,0
  eq 5f
  mov C,D
5:
  mov B,C
  addr(A,Literation_return_key)
  invoke(Lplace_read)
  ne 6f
  imm(D,Tag)
  cmp A,D
  eq 1f
  jump 5f
6:
  string_key Literation_return_key
  invoke(Lfind_property)
  cmp D,0
  ne 5f
  // A proxy in the chain comes back with its tag.
  imm(D,ObjTag)
  cmp E,D
  lo 1f
5:
  ld(A,R,24)
  cmp A,1
  tagged A,ArrayValues
  ne 5f
  tagged A,NativeRef+IterString
  jump 6f
5:
  // The iterator of a foreign array belongs to the realm of the array.
  ld(B,R,16)
  untag B
  mov D,B
  minus(D,S)
  cmp D,SCRIPT_SIZE
  lo 6f
  invoke(Lrealm_value)
6:
  ld(B,R,16)
  invoke(Literation_call)
  mov C,A
  untag C
  ld(D,R,0)
  ld(E,R,24)
  cmp E,1
  eq 6f
  plus(C,8)
6:
  st(D,C,32)
  mov R,A
  jump Literation_return_lookup
Literation_entries_return:
  ld(B,R,16)
  untag B
  ld(H,B,OBJ_KIND)
  ld(C,R,8)
  mask(C,15)
  invoke(Lcollection_open)
  mov C,A
  untag C
  ld(D,R,0)
  st(D,C,32)
  mov R,A
  jump Literation_return_lookup
2:
  ld(R,B,16)
  ld(C,S,ITERATION_CHANGED)
  jnz(C,Literation_return_lookup)
  mov A,R
  invoke(Literation_known)
  eq 1f
Literation_return_lookup:
  mov B,R
  addr(A,Literation_return_key)
  imm(C,StrTag)
  bits(A,C)
  imm(C,At)
  invoke(Lbinary)
  imm(B,Tag)
  mov C,A
  minus(C,B)
  cmp C,1
  ls 1f
  mov B,R
  invoke(Literation_invoke)
  imm(B,1)
  leave
1:
  imm(B,0)
  leave
