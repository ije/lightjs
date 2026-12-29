// In: D = callee slot, F = argument count
// Out: A = clone of the first argument
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lstructured_clone:
  entry
  cmp F,0
  eq Lthrow_clone_missing
  ld(A,D,-16)
  cmp F,1
  ne 1f
  imm(B,ArrTag)
  cmp A,B
  hs 1f
  invoke(Lclone_value)
  leave
1:
  cmp F,1
  ne 1f
  keep(D,F)
  invoke(Lclone_plain)
  take(D,F)
  tagged B,ArrayHole
  cmp A,B
  ne 2f
  ld(A,D,-16)
  jump 1f
2:
  leave
1:
  keep(A,J)
  keep(D,F)
  collection_allocate
  imm(D,MapCtor)
  st(D,C,OBJ_KIND)
  collection_init
  mov J,C
  take(D,F)
  cmp F,2
  lo Lclone_root
  ld(A,D,-32)
  imm(B,Tag)
  mov C,A
  minus(C,B)
  cmp C,1
  ls Lclone_root
  imm(B,ArrTag)
  cmp A,B
  hs 1f
  invoke(Lcallable)
  ne Lthrow_options
1:
  mov C,A
  string_key Ltransfer_key
  invoke(Lprimitive_get)
  imm(B,Tag)
  cmp A,B
  eq Lclone_root
  invoke(Lis_object)
  lo Lthrow_options
  keep(A,A)
  imm(C,91)
  invoke(Lunary)
  mov B,A
  take(A,C)
  invoke(Lspread_append)
  untag A
  ld(B,A,ARR_ELEMENTS)
  ld(C,A,ARR_LENGTH)
  // Reserve the first entries of the identity map for transfers.
1:
  cmp C,0
  eq Lclone_root
  ld(R,B,0)
  plus(B,8)
  minus(C,1)
  keep(B,C)
  imm(D,ArrTag)
  cmp R,D
  hs 2f
  mov A,R
  invoke(Lcallable)
  ne Lthrow_transfer
  jump Lthrow_clone_error
2:
  imm(D,ObjTag)
  cmp R,D
  lo Lthrow_clone_error
  mov B,R
  untag B
  ld(D,B,OBJ_KIND)
  cmp D,BufferMarker
  ne Lthrow_clone_error
  ld(D,B,TB_FLAGS)
  cmp D,1
  hi Lthrow_clone_error
  invoke(Lclone_find)
  ne Lthrow_clone_error
  mov B,R
  untag B
  invoke(Lbuffer_mapped)
  jz(A,3f)
  // The clone gets the mapping at the end and has no bytes until then.
  mov D,R
  untag D
  ld(C,D,TB_FLAGS)
  imm(A,0)
  imm(B,8)
  invoke(Lbuffer_create)
  mov D,R
  untag D
  ld(D,D,TB_MAX)
  st(D,C,TB_MAX)
  jump 4f
3:
  invoke(Lclone_buffer_new)
4:
  // A getter can grow the source and return a view into the new bytes.
  // Allow the full capacity until Lbuffer_adjust sets the final bounds.
  ld(B,C,TB_MAX)
  st(B,C,TB_SIZE)
  invoke(Lclone_record)
  take(B,C)
  jump 1b

Lclone_root:
  ld(R,J,COLLECTION_SIZE)
  ld(A,SP,0)
  invoke(Lclone_value)
  cmp R,0
  eq 5f
  // Getters may have changed or detached a buffer. Check every source
  // before committing any transfer and move its final bytes.
  ld(B,J,COLLECTION_HEAD)
  keep(A,B)
  mov D,R
1:
  ld(C,B,COLLECTION_KEY)
  untag C
  ld(E,C,TB_FLAGS)
  cmp E,1
  hi Lthrow_clone_error
  ld(B,B,COLLECTION_NEXT)
  minus(D,1)
  jnz(D,1b)
2:
  ld(B,SP,8)
  ld(A,B,COLLECTION_KEY)
  ld(C,B,COLLECTION_VALUE)
  untag A
  untag C
  keep(A,C)
  ld(A,A,TB_SIZE)
  invoke(Lbuffer_adjust)
  ld(B,SP,0)
  invoke(Lbuffer_mapped)
  take(B,C)
  jz(A,3f)
  invoke(Lbuffer_adopt)
  jump 4f
3:
  ld(A,C,TB_DATA)
  ld(C,B,TB_SIZE)
  ld(B,B,TB_DATA)
  system(memcpy)
4:
  ld(B,SP,8)
  ld(C,B,COLLECTION_KEY)
  untag C
  ld(B,B,COLLECTION_NEXT)
  st(B,SP,8)
  invoke(Lbuffer_detach)
  minus(R,1)
  jnz(R,2b)
  take(A,B)
5:
  take(B,J)
  leave

// R is the tagged source. J is a private Map, independent of user methods.
Lclone_find:
  entry
  tagged A,CollectionMethods+24
  tag_object B,J
  keep(A,B)
  keep(R,R)
  mov B,SP
  imm(A,1)
  invoke(Ldispatch)
  plus(SP,32)
  imm(B,Tag)
  cmp A,B
  leave

Lclone_record:
  mov B,J
  mov E,R
  mov G,A
  jump Lcollection_put

// In: A = source value, J = identity map
// Out: A = cloned value
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lclone_value:
  tagged B,3
  cmp A,B
  ls 1f
  imm(B,StrTag)
  cmp A,B
  hs 2f
  big_test A,B
  ne Lthrow_clone_value
1:
  ret
2:
  imm(B,ArrTag)
  cmp A,B
  lo 1b
  imm(B,FnTag)
  cmp A,B
  hs Lthrow_clone_value
  entry
  check_stack 1
  mov R,A
  invoke(Lclone_find)
  ne Lclone_done
  mov B,R
  untag B
  imm(D,ErrorTag)
  cmp R,D
  lo Lclone_array_new
  imm(D,ObjTag)
  cmp R,D
  lo Lthrow_clone_error
  imm(D,BoxTag)
  cmp R,D
  hs Lclone_box
  ld(C,B,OBJ_KIND)
  cmp C,1
  ls Lclone_object
  // A class instance can retain its new.target in the kind word.
  imm(D,FnTag)
  cmp C,D
  hs Lclone_object
  tagged D,MathObject
  cmp C,D
  eq Lclone_object
  cmp C,MapCtor
  eq Lclone_collection
  cmp C,SetCtor
  eq Lclone_collection
  cmp C,DateCtor
  ne 1f
  ld(A,B,32)
  invoke(Lunary)
  jump Lclone_leaf
1:
  cmp C,RegExpCtor
  ne 1f
  ld(A,B,32)
  invoke(Lregexp_new)
  jump Lclone_leaf
1:
  cmp C,BufferMarker
  eq Lclone_buffer
  cmp C,SharedMarker
  ne 1f
  mov A,B
  invoke(Lshared_wrapper)
  jump Lclone_leaf
1:
  cmp C,TypedMarker
  eq Lclone_view
  cmp C,ViewMarker
  eq Lclone_view
  cmp C,WasmMemory
  ne 2f
  ld(A,B,WASM_POINTER)
  ld(D,A,MemShared)
  jnz(D,3f)
2:
  cmp C,WasmModule
  ne 1f
3:
  ld(A,B,WASM_POINTER)
  mov B,C
  invoke(Lwasm_wrap)
  jump Lclone_leaf
1:
  cmp C,DomException
  ne 1f
  ld(A,B,DOM_MESSAGE)
  ld(B,B,DOM_NAME)
  invoke(Ldom_new)
  jump Lclone_leaf
1:
  cmp C,Error
  eq Lclone_error
  cmp C,AggregateCtor
  eq Lclone_error
  cmp C,SuppressedCtor
  eq Lclone_error
  mov D,C
  minus(D,TypeErr)
  cmp D,UriErr-TypeErr
  ls Lclone_error
  mov D,C
  minus(D,WasmCompileError)
  cmp D,WasmRuntimeError-WasmCompileError
  ls Lclone_error
  cmp C,TmDate
  lo 1f
  cmp C,TmZoned
  hi 1f
  mov D,C
  mask(D,127)
  cmp D,0
  ne Lthrow_clone_error
  invoke(Ltemporal_new)
  keep(A,C)
  mov A,C
  plus(A,OBJ_HEADER)
  mov B,R
  untag B
  plus(B,OBJ_HEADER)
  imm(C,160-OBJ_HEADER)
  system(memcpy)
  take(A,C)
  jump Lclone_leaf
1:
  cmp C,ArrayProto
  eq Lclone_array_new
  cmp C,StringProto
  ne 1f
  addr(A,Lempty)
  imm(B,StrTag)
  bits(A,B)
  jump Lclone_wrap
1:
  inline_size B,D,1f
  jump Lclone_object
1:
  shrq(C,48)
  fold_attributes C
  minus(C,SHAPE_KIND)
  cmp C,OUTLINE_KIND-SHAPE_KIND
  hi Lthrow_clone_error
  jump Lclone_object

Lclone_box:
  ld(A,B,BOX_VALUE)
  invoke(Lclone_value)
Lclone_wrap:
  imm(C,Box)
  invoke(Lunary)
Lclone_leaf:
  invoke(Lclone_record)
Lclone_done:
  leave

Lclone_array_new:
  mov A,R
  invoke(Larray_length)
  invoke(Larray_new)
  // Dense primitives cannot run getters. Avoid making a string per index.
  imm(B,ErrorTag)
  cmp R,B
  hs Lclone_properties
  mov B,R
  untag B
  ld(D,B,ARR_BACKING)
  cmp D,0
  ne Lclone_properties
  ld(D,B,ARR_LENGTH)
  ld(B,B,ARR_ELEMENTS)
  mov C,A
  untag C
  ld(E,C,ARR_LENGTH)
  cmp E,D
  ne Lclone_properties
  ld(C,C,ARR_ELEMENTS)
  tagged G,3
  imm(H,StrTag)
  imm(T,ArrTag)
1:
  cmp D,0
  eq Lclone_leaf
  ld(E,B,0)
  array_value E
  cmp E,G
  ls 2f
  cmp E,H
  lo Lclone_properties
  cmp E,T
  hs Lclone_properties
2:
  st(E,C,0)
  plus(B,8)
  plus(C,8)
  minus(D,1)
  jump 1b
Lclone_object:
  invoke(Lnew_fields)
Lclone_properties:
  invoke(Lclone_record)
  keep(A,R)
  mov A,R
  imm(C,Keys)
  invoke(Lunary)
  untag A
  ld(B,A,ARR_ELEMENTS)
  ld(D,A,ARR_LENGTH)
  // Snapshot enumerable keys, then skip any removed by earlier getters.
1:
  cmp D,0
  eq 6f
  ld(A,B,0)
  plus(B,8)
  minus(D,1)
  keep(B,D)
  keep(A,A)
  mov B,R
  imm(C,0)
  invoke(Lattr_read)
  cmp D,0
  negv 5f
  ne 2f
  ld(A,SP,0)
  mov B,R
  imm(C,HasOwn)
  invoke(Lbinary)
  tagged B,3
  cmp A,B
  ne 5f
  ld(A,SP,0)
  mov B,R
  imm(C,At)
  invoke(Lbinary)
2:
  invoke(Lclone_value)
  ld(B,SP,0)
  ld(C,SP,32)
  imm(D,ObjTag)
  cmp C,D
  hs 4f
  invoke(Larray_index)
  mov E,C
  untag E
  ld(F,E,ARR_LENGTH)
  cmp D,F
  hs 3f
  ld(E,E,ARR_ELEMENTS)
  shlq(D,3)
  plus(D,E)
  st(A,D,0)
  jump 5f
3:
  ld(B,SP,0)
  invoke(Larray_backing)
  invoke(Lput_property)
  imm(E,WRITABLE+ENUMERABLE+CONFIG)
  st(E,D,PROP_FLAGS)
  jump 5f
4:
  invoke(Lput_data)
5:
  plus(SP,16)
  take(B,D)
  jump 1b
6:
  take(A,R)
  leave

Lclone_collection:
  tagged A,NativeRef
  plus(A,C)
  keep(A,A)
  mov B,SP
  imm(A,0)
  invoke(Lconstruct)
  plus(SP,16)
  invoke(Lclone_record)
  keep(A,R)
  mov B,R
  untag B
  ld(D,B,COLLECTION_SIZE)
  cmp D,0
  eq 3f
  ld(B,B,COLLECTION_HEAD)
  // A getter inside an entry can mutate the rest of the collection.
  shlq(D,4)
  record_cell E,D
  mov F,E
  mov C,R
  untag C
  ld(C,C,8)
1:
  cmp B,0
  eq 2f
  ld(G,B,COLLECTION_KEY)
  st(G,F,0)
  cmp C,SetCtor
  eq 11f
  ld(G,B,COLLECTION_VALUE)
11:
  st(G,F,8)
  plus(F,16)
  ld(B,B,COLLECTION_NEXT)
  jump 1b
2:
  cmp E,F
  eq 3f
  keep(E,F)
  ld(A,E,0)
  invoke(Lclone_value)
  ld(E,SP,0)
  keep(A,A)
  ld(A,E,8)
  invoke(Lclone_value)
  take(E,G)
  mov G,A
  ld(B,SP,16)
  untag B
  invoke(Lcollection_put)
  take(E,F)
  plus(E,16)
  jump 2b
3:
  take(A,R)
  leave

Lclone_buffer_new:
  mov B,R
  untag B
  ld(C,B,TB_FLAGS)
  mov D,C
  mask(D,2)
  cmp D,0
  ne Lthrow_clone_error
  mask(C,TB_WASM-1)
  ld(A,B,TB_SIZE)
  ld(B,B,TB_MAX)
  jump Lbuffer_create

Lclone_buffer:
  invoke(Lclone_buffer_new)
  keep(A,C)
  ld(A,C,TB_DATA)
  mov B,R
  untag B
  ld(C,B,TB_SIZE)
  ld(B,B,TB_DATA)
  system(memcpy)
  take(A,C)
  jump Lclone_leaf

Lclone_view:
  byte(d,B,TYPED_BAD)
  cmp D,0
  ne Lthrow_clone_error
  ld(A,B,TYPED_BUFFER)
  invoke(Lclone_value)
  mov D,SP
  keep(A,A)
  mov B,R
  untag B
  ld(A,B,TYPED_OFFSET)
  invoke(Llength_number_value)
  keep(A,A)
  ld(A,B,TYPED_LIMIT)
  ld(C,B,TYPED_KIND)
  imm(F,2)
  cmp A,-1
  eq 1f
  invoke(Llength_number_value)
  keep(A,A)
  imm(F,3)
1:
  keep(D,F)
  invoke(Ltyped_create)
  take(D,F)
  mov SP,D
  jump Lclone_leaf

Lclone_error:
  mov C,R
  string_key Lname_key
  invoke(Llookup)
  invoke(Lflatten)
  imm(C,Error)
  imm(B,StrTag)
  xorq(B,A)
  mov D,B
  shrq(D,48)
  cmp D,0
  ne 3f
  imm(C,TypeErr)
1:
  keep(B,C)
  mov B,C
  invoke(Lerror_name)
  ld(B,SP,0)
  system(strcmp)
  take(B,C)
  low32 A
  cmp A,0
  eq 3f
  plus(C,1)
  cmp C,UriErr
  ls 1b
  imm(C,Error)
3:
  imm(F,0)
  invoke(Lerror_new)
  mov B,R
  untag B
  ld(D,B,32)
  st(D,C,32)
  invoke(Lclone_record)
  keep(A,R)
  mov C,R
  string_key Lmessage_key
  invoke(Lfind_own)
  cmp D,0
  eq 4f
  ld(E,D,PROP_FLAGS)
  mask(E,ACCESSOR)
  cmp E,0
  ne 4f
  ld(A,D,PROP_VALUE)
  invoke(Lerror_string)
  ld(C,SP,0)
  untag C
  addr(B,Lmessage_key)
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
  st(E,D,PROP_FLAGS)
4:
  mov C,R
  string_key Lcause_key
  invoke(Lfind_own)
  cmp D,0
  eq 5f
  ld(E,D,PROP_FLAGS)
  mask(E,ACCESSOR)
  cmp E,0
  ne 5f
  ld(A,D,PROP_VALUE)
  invoke(Lclone_value)
  ld(C,SP,0)
  untag C
  addr(B,Lcause_key)
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
  st(E,D,PROP_FLAGS)
5:
  take(A,R)
  leave
