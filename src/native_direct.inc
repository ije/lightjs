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
  // An object is equal only to itself. Probe for it without a frame.
  imm(A,ArrTag)
  cmp E,A
  lo 6f
  literal Tag+2
  ld(H,B,COLLECTION_MASK)
  jz(H,5f)
  mov D,E
  .irp bits,32,16,8,3
    mov F,D
    shrq(F,\bits)
    xorq(D,F)
  .endr
  mask(H,D)
  shlq(H,3)
  ld(F,B,COLLECTION_TABLE)
  plus(H,F)
  ld(H,H,0)
  jz(H,5f)
3:
  ld(F,H,COLLECTION_KEY)
  cmp F,E
  eq 4f
  ld(H,H,COLLECTION_CHAIN)
  jnz(H,3b)
  jump 5f
4:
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
