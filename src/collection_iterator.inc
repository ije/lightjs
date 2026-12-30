// Clear, forEach and iterators.

Lcollection_self:
  tag_object A,B
  jump Ldispatch_done

Lcollection_clear:
  imm(E,0)
  st(E,B,COLLECTION_SIZE)
  ld(F,B,COLLECTION_MASK)
  cmp F,0
  eq 3f
  // Give a large table back. The next entry gets a new one.
  cmp F,COLLECTION_KEEP
  lo 4f
  st(E,B,COLLECTION_MASK)
  st(E,B,COLLECTION_TABLE)
  jump 5f
4:
  ld(D,B,COLLECTION_TABLE)
1:
  st(E,D,0)
  plus(D,8)
  minus(F,1)
  cmp F,-1
  ne 1b
5:
  literal Tag+ArrayHole
  ld(D,B,COLLECTION_HEAD)
  st(E,B,COLLECTION_HEAD)
  plus(B,COLLECTION_HEAD)
  st(B,B,COLLECTION_TAIL-COLLECTION_HEAD)
2:
  cmp D,0
  eq 3f
  st(A,D,COLLECTION_KEY)
  st(B,D,COLLECTION_PREV)
  ld(D,D,COLLECTION_NEXT)
  jump 2b
3:
  imm(A,Tag)
  jump Ldispatch_done

Lcollection_each:
  cmp F,0
  eq Lthrow_no_callback_type
  ld(A,D,-16)
  invoke(Lcallable)
  ne Lthrow_callback
  imm(E,Tag)
  cmp F,1
  eq 1f
  ld(E,D,-32)
1:
  mov F,B
  plus(F,COLLECTION_HEAD)
  tag_object D,B
2:
  collection_step F,G,H
  cmp F,0
  eq 3f
  ld(G,F,COLLECTION_KEY)
  mov B,D
  untag B
  ld(B,B,8)
  mov H,G
  cmp B,SetCtor
  eq 1f
  ld(H,F,COLLECTION_VALUE)
1:
  keep(D,F)
  keep(A,E)
  keep(H,H)
  keep(G,G)
  keep(D,D)
  mov B,SP
  imm(A,3)
  invoke(Ldispatch)
  plus(SP,48)
  take(A,E)
  take(D,F)
  jump 2b
3:
  imm(A,Tag)
  jump Ldispatch_done

Lcollection_iterator:
  invoke(Lcollection_open)
  jump Ldispatch_done

// In: B = raw Map or Set, C = 6 for its values, 7 for entries, 9 for keys,
//   H = its kind
// Out: A = new iterator
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lcollection_open:
  entry
  // The iterator of a Set adds 16 to its kind.
  plus(C,16)
  mov D,S
  plus(D,SET_ITER_PROTO)
  addr(E,Lset_iter_tag)
  cmp H,SetCtor
  eq 1f
  minus(C,16)
  plus(D,8)
  addr(E,Lmap_iter_tag)
1:
  keep(B,C)
  ld(A,D,0)
  cmp A,0
  ne 2f
  keep(D,E)
  invoke(Lnew_object)
  take(D,E)
  st(A,D,0)
  keep(A,E)
  invoke(Literator_proto)
  st(A,C,PROTO)
  proto_method Literation_next_key,CollectionNext
  literal Tag+ToStringTagSymbol
  mov B,A
  ld(A,SP,8)
  key_value A
  invoke(Ladd_property)
  imm(E,CONFIG)
  st(E,D,24)
  take(A,E)
2:
  keep(A,A)
  imm(B,48)
  invoke(Lallocate_object)
  take(B,D)
  st(B,C,PROTO)
  take(D,E)
  plus(D,COLLECTION_HEAD)
  st(D,C,32)
  st(E,C,40)
  addr(D,Lcollection_next)
  st(D,C,8)
  leave

Lcollection_next:
  imm(B,ObjTag)
  cmp A,B
  lo Lthrow_collection_next
  untag A
  mov C,A
  ld(B,C,8)
  addr(D,Lcollection_next)
  cmp B,D
  ne Lthrow_collection_next_raw
  invoke(Lcollection_step)
  jump Lgenerator_result
// Advance iterator C. Return the value in A and done in B.
Lcollection_step:
  entry
  ld(D,C,32)
  cmp D,0
  eq 3f
  collection_step D,E,A
  cmp D,0
  eq 3f
  ld(E,D,COLLECTION_KEY)
  st(D,C,32)
  ld(F,C,40)
  mov A,E
  cmp F,9
  eq 2f
  cmp F,16
  hs 1f
  ld(A,D,COLLECTION_VALUE)
1:
  mask(F,15)
  cmp F,7
  ne 2f
  mov B,A
  mov A,E
  invoke(Larray_pair)
2:
  tagged B,2
  leave
3:
  st(D,C,32)
  imm(A,Tag)
  mov B,A
  plus(B,3)
  leave
