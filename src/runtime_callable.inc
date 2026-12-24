// Test a tagged value without disturbing argument registers.
#if defined(__APPLE__) && defined(__x86_64__)
// Give the first text section a symbol for the relocatable link.
js_start:
#endif
// In: A = value
// Out: EQ if callable, NE if not
// Clobbers: T
// Preserves: A, B, C, D, E, F, G, H, P, K, J, S, R
Lcallable:
  imm(T,Tag)
  xorq(T,A)
  // Only native immediates need to search the built-in ID ranges.
  cmp T,HostLast
  hi 3f
  cmp T,NativeRef
  hs 4f
  cmp T,ArrayMethods
  hs 5f
  cmp T,Error
  eq 1f
  cmp T,Object
  eq 1f
  cmp T,ArrayCtor
  eq 1f
  cmp T,TypeErr
  lo 2f
  cmp T,UriErr
  ls 1f
  cmp T,NativeString
  lo 2f
  cmp T,NativeJoin
  ls 1f
  cmp T,NativeOwn
  lo 2f
  cmp T,NativeProto
  ls 1f
  jump 2f
5:
  cmp T,NativeTypeThrow
  ls 1f
  cmp T,CollectionMethods
  lo 2f
  cmp T,PromiseAllSettledKeyed
  ls 1f
  jump 2f
4:
  cmp T,NativeRef+BytesTo64+1
  lo 1f
  cmp T,DisposableCtor
  lo 2f
  cmp T,SyncIteratorStep
  eq 2f
  cmp T,WasmExports
  ls 1f
  cmp T,TmDate
  lo 2f
  cmp T,HostScript+1
  lo 1f
  cmp T,HostGC
  lo 2f
  jump 1f
3:
  imm(T,FnTag)
  cmp A,T
  hs 1f
  imm(T,ObjTag)
  cmp A,T
  lo 2f
  mov T,A
  untag T
  ld(T,T,8)
  cmp T,HostDDA
  eq 1f
  cmp T,FnPrototype
  ret
1:
  cmp T,T
  ret
2:
  imm(T,1)
  cmp T,0
  ret

// Test for an object. Built-in functions are immediates below ArrTag.
// In: A = value
// Out: HS if an object, LO if a primitive
// Clobbers: T
// Preserves: A, B, C, D, E, F, G, H, P, K, J, S, R
Lis_object:
  imm(T,ArrTag)
  cmp A,T
  hs 2f
  entry
  invoke(Lcallable)
  eq 1f
  imm(T,0)
  cmp T,1
1:
  leave
2:
  ret
