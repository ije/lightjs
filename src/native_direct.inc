// Direct entries of built-in functions. They read the arguments in the frame of the
// caller, and run no code of the script. For values that need more they go to
// Ldirect_slow, which makes the general call.
// In: C = id, frame of the callee and argument count in x11 and x10, or G and A on x64
// Out: go to Ldirect_done with the result in A
// Clobbers: A, B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R and on ARM64 x10, x11

#ifdef __aarch64__
.macro direct_count n
  cmp x10,\n
  ne Ldirect_slow
.endm
.macro direct_argument reg,n
  ldur \reg,[x11,-8*(\n+1)]
.endm
.macro direct_this reg
  ldr \reg,[x11,FRAME_THIS]
.endm
.macro direct_once where
  cmp x10,1
  eq \where
.endm
.macro direct_save
  interp_save
  keep(x10,x11)
.endm
.macro direct_restore
  take(x10,x11)
.endm
Ldirect_slow:
  b Linterp_call_slow
Ldirect_done:
  b Linterp_native_result
#else
.macro direct_count n
  cmp A,\n
  ne Ldirect_slow
.endm
.macro direct_argument reg,n
  mov \reg,[G-8*(\n+1)]
.endm
.macro direct_this reg
  mov \reg,[G+FRAME_THIS]
.endm
.macro direct_once where
  cmp A,1
  eq \where
.endm
.macro direct_save
.endm
.macro direct_restore
.endm
// Call the direct entry of the function C, which is below FnTag.
// In: A = argument count, G = frame of the callee
// Out: CF = 0 and A = result, or CF = 1 and A, C, G are unchanged
// Clobbers: B, D, E, F, H, T, and C and G for CF = 0
// Preserves: P, K, J, S, R
Lnative_try:
  mov B,Tag
  mov D,C
  sub C,B
  cmp C,NATIVE_COUNT
  jae 1f
  push D
  keep(A,G)
  addr(E,Lnative_direct)
  movsxd F,dword ptr [E+C*4]
  add E,F
  call E
  jc 2f
  // Keep CF = 0.
  lea SP,[SP+24]
  ret
2:
  take(A,G)
  pop D
1:
  mov C,D
  stc
  ret
Ldirect_slow:
  stc
  ret
Ldirect_done:
  clc
  ret
#endif

// Object.is
Ldirect_is:
  direct_count 2
  direct_argument A,0
  direct_argument B,1
  cmp A,B
  eq Ldirect_true
  mov D,A
  mov E,B
  shrq(D,48)
  shrq(E,48)
  cmp D,E
  ne 1f
  imm(F,StrTag>>48&65535)
  cmp D,F
  eq Ldirect_slow
1:
  big_test A,D
  eq Ldirect_slow
  // Only NaN has more than one value.
  shlq(A,1)
  shlq(B,1)
  imm(D,0xffe0000000000000)
  cmp A,D
  ls Ldirect_false
  cmp B,D
  ls Ldirect_false
  direct_argument A,0
  direct_argument B,1
  imm(D,Tag)
  cmp A,D
  hs Ldirect_false
  cmp B,D
  hs Ldirect_false
Ldirect_true:
  tagged A,3
  jump Ldirect_done
Ldirect_false:
  tagged A,2
  jump Ldirect_done

// Array.isArray
Ldirect_is_array:
  direct_count 1
  direct_argument A,0
  imm(B,ObjTag)
  cmp A,B
  hs 1f
  imm(B,ArrTag)
  cmp A,B
  lo Ldirect_false
  imm(B,ErrorTag)
  cmp A,B
  lo Ldirect_true
  jump Ldirect_false
1:
  // A proxy, or the prototype of arrays
  mov B,A
  untag B
  ld(B,B,OBJ_KIND)
  native_address C,Lproxy_marker
  cmp B,C
  eq Ldirect_slow
  mov B,S
  plus(B,ARRAY_PROTO)
  untag A
  cmp A,B
  eq Ldirect_true
  jump Ldirect_false

// Object.getOwnPropertyDescriptor of an object with a layout
Ldirect_descriptor:
  direct_count 2
  direct_argument C,0
  direct_argument B,1
  mov D,B
  shrq(D,48)
  imm(E,StrTag>>48&65535)
  cmp D,E
  ne Ldirect_slow
  if_rope B,Ldirect_slow
  imm(D,ObjTag)
  mov F,C
  xorq(F,D)
  mov D,F
  minus(D,S)
  cmp D,SCRIPT_SIZE
  hs Ldirect_slow
  ld(D,F,OBJ_KIND)
  mov E,D
  shrq(E,48)
  fold_attributes E
  compare_shape E
  ne Ldirect_slow
#ifdef __aarch64__
  interp_save
#endif
  invoke(1f)
  jump Ldirect_done
1:
  entry
  imm(R,Descriptor)
  jump Lattr_own

// WeakRef.prototype.deref
Ldirect_deref:
  direct_this A
  imm(B,ObjTag)
  cmp A,B
  lo Ldirect_slow
  untag A
  ld(B,A,OBJ_KIND)
  cmp B,WeakRefCtor
  ne Ldirect_slow
  ld(B,S,REALM_ROOT)
  ld(B,B,WEAK_EPOCH)
  st(B,A,40)
  ld(A,A,32)
  jump Ldirect_done

// has of a collection and get of a map
Ldirect_collection:
  direct_count 1
  minus(C,CollectionMethods)
  direct_this B
  direct_argument E,0
  imm(A,ObjTag)
  cmp B,A
  lo Ldirect_slow
  untag B
  mov D,C
  shrq(D,4)
  mov F,D
  plus(D,SetCtor)
  ld(A,B,OBJ_KIND)
  cmp A,D
  ne Ldirect_slow
  mask(C,15)
  cmp C,1
  eq 1f
  cmp C,8
  ne Ldirect_slow
  mask(F,1)
  cmp F,0
  eq Ldirect_slow
1:
  imm(A,ArrTag)
  cmp E,A
  lo 6f
  literal Tag+2
  object_entry 5f
  plus(A,1)
  cmp C,8
  ne Ldirect_done
  ld(A,H,COLLECTION_VALUE)
  jump Ldirect_done
5:
  cmp C,8
  ne Ldirect_done
  imm(A,Tag)
  jump Ldirect_done
6:
  // The key can be a rope, whose text goes to the pool.
#ifdef __aarch64__
  interp_save
#endif
  invoke(2f)
  jump Ldirect_done
2:
  entry
  keep(K,D)
  mov R,SP
  jump Lcollection_key

// Untag a typed array whose buffer is alive.
.macro direct_typed view,tmp
  imm(\tmp,ObjTag)
  cmp \view,\tmp
  lo Ldirect_slow
  untag \view
  ld(\tmp,\view,OBJ_KIND)
  cmp \tmp,TypedMarker
  ne Ldirect_slow
.endm

// set of a typed array with a few elements of the same kind
Ldirect_typed_set:
  direct_this D
  direct_argument E,0
  imm(H,0)
  direct_once 1f
  direct_count 2
  direct_argument B,1
  exact_integer H,B,F,Ldirect_slow
1:
  direct_typed D,F
  direct_typed E,F
  ld(A,D,TYPED_KIND)
  ld(B,E,TYPED_KIND)
  cmp A,B
  ne Ldirect_slow
  // A lost buffer and an immutable target need the errors of the call.
  ld(B,D,TYPED_FLAGS)
  jnz(B,Ldirect_slow)
  byte(b,E,TYPED_BAD)
  jnz(B,Ldirect_slow)
  ld(T,E,TYPED_COUNT)
  ld(B,D,TYPED_COUNT)
  cmp H,B
  hi Ldirect_slow
  minus(B,H)
  cmp T,B
  hi Ldirect_slow
  cmp T,COPY_SHORT
  hi Ldirect_slow
  invoke(Ltyped_size)
  product T,A
  product H,A
  mov A,T
  cmp A,COPY_SHORT
  hi Ldirect_slow
  ld(D,D,TYPED_DATA)
  plus(D,H)
  ld(E,E,TYPED_DATA)
  invoke(Lcopy_short)
  imm(A,Tag)
  jump Ldirect_done

// Clamp the relative index REG to LEN.
.macro direct_relative reg,len
  cmp \reg,0
#ifdef __aarch64__
  b.ge 981f
#else
  jge 981f
#endif
  plus(\reg,\len)
  cmp \reg,\len
  ls 982f
  imm(\reg,0)
981:
  cmp \reg,\len
  ls 982f
  mov \reg,\len
982:
.endm

// slice and subarray of a typed array with the default constructor
Ldirect_typed_part:
  direct_this D
  direct_argument E,0
  imm(T,Tag)
  direct_once 1f
  direct_count 2
  direct_argument T,1
1:
  direct_typed D,B
  byte(b,D,TYPED_BAD)
  jnz(B,Ldirect_slow)
  exact_integer F,E,B,Ldirect_slow
  ld(H,D,TYPED_COUNT)
  mov G,H
  imm(B,Tag)
  cmp T,B
  eq 2f
  exact_integer G,T,B,Ldirect_slow
  direct_relative G,H
  jump 3f
2:
  // A part up to the end of a view that tracks its buffer does the same.
  ld(B,D,TYPED_LIMIT)
  cmp B,-1
  eq Ldirect_slow
3:
  direct_relative F,H
  cmp G,F
  hs 4f
  mov G,F
4:
  minus(G,F)
  direct_save
  keep(R,C)
  mov R,D
  cmp C,NativeRef+TypedSubarray
  ne 5f
  invoke(Ltyped_part)
  jump 6f
5:
  invoke(Ltyped_short_slice)
6:
  take(R,C)
  direct_restore
  jz(A,Ldirect_slow)
  jump Ldirect_done

// In: R = raw view, F = first element, G = count
// Out: A = copy of the part, or zero if it is long or not a plain copy
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Ltyped_short_slice:
  entry
  keep(G,F)
  invoke(Ltyped_default_species)
  imm(A,0)
  ne 1f
  ld(G,SP,0)
  ld(A,R,TYPED_KIND)
  minus(A,Float16View)
  invoke(Ltyped_short_new)
  jz(A,1f)
  ld(C,SP,8)
  st(A,SP,8)
  mov D,A
  untag D
  mov E,R
  ld(A,SP,0)
  imm(B,0)
  imm(F,0)
  invoke(Ltyped_move)
  ld(A,SP,8)
1:
  plus(SP,16)
  leave
