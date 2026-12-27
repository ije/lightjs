// Call built-in methods. A native immediate selects the operation.

Lnative_call:
  cmp F,0
  ne 2f
  imm(E,Tag)
  keep(A,E)
  mov B,SP
  jump 3f
2:
  minus(F,1)
  ld(E,D,-16)
  st(A,D,-16)
  st(E,D,-8)
3:
  mov A,F
  jump Ltail_target

// Built-ins read flat strings. Flatten rope arguments and the receiver.
Lflat_call:
  entry
  keep(A,B)
  keep(D,E)
  // String.prototype.concat keeps ropes.
#ifdef __aarch64__
  add E,JS_TAG,StringMethods+16
#else
  imm(E,Tag+StringMethods+16)
#endif
  cmp C,E
  eq 2f
  // Call and apply flatten again for their target.
#ifdef __aarch64__
  add E,JS_TAG,NativeCall
  cmp C,E
  eq 2f
  add E,JS_TAG,NativeApply
#else
  imm(E,Tag+NativeCall)
  cmp C,E
  eq 2f
  imm(E,Tag+NativeApply)
#endif
  cmp C,E
  eq 2f
  // RegExp.prototype.exec and test can read the units of a rope.
  tagged E,NativeRef+RegExpExec
  cmp C,E
  eq 2f
  plus(E,RegExpTest-RegExpExec)
  cmp C,E
  eq 2f
  mov R,A
  // String methods flatten their receiver when they need to.
#ifdef __aarch64__
  add E,JS_TAG,StringMethods
#else
  imm(E,Tag+StringMethods)
#endif
  mov A,C
  minus(A,E)
  mov E,D
  cmp A,64
  lo 1f
  ld(A,E,8)
  invoke(Lflatten)
  st(A,E,8)
  // push and unshift store their arguments without reading their bytes.
  imm(A,Tag)
  minus(A,C)
  cmp A,-ArrayMethods
  eq 2f
  cmp A,-ArrayMethods-4
  eq 2f
1:
  cmp R,0
  eq 2f
  minus(E,16)
  ld(A,E,0)
  invoke(Lflatten)
  st(A,E,0)
  minus(R,1)
  jump 1b
2:
  take(D,E)
  take(A,B)
  leave
Lnative_method:
#ifdef __aarch64__
  // A rope always has bit 47 set. Check small calls in registers before
  // opening a frame to walk the arguments.
  cmp A,2
  hi 3f
  ldr E,[D,8]
  cbz A,4f
  ldur F,[D,-16]
  orr E,E,F
  cmp A,1
  eq 4f
  ldur F,[D,-32]
  orr E,E,F
4:
  tbz E,47,5f
3:
#endif
  invoke(Lflat_call)
5:
  imm(E,ObjTag)
  cmp C,E
  lo 1f
  untag C
  ld(E,C,8)
  cmp E,HostDDA
  ne 2f
  tagged A,1
  jump Ldispatch_done
2:
  cmp E,FnPrototype
  ne Lthrow_not_callable
  imm(A,Tag)
  jump Ldispatch_done
1:
  imm(E,Tag)
  minus(C,E)
  mov F,A
  ld(A,D,8)
  cmp C,NativeApply
  eq Lfunction_apply
  cmp C,NativeCall
  eq Lnative_call
  mov E,C
  minus(E,NativeRef+Abs)
  cmp E,Exp-Abs
  ls Lnative_math
  cmp C,NativeRef+Min
  eq Lnative_minmax
  cmp C,NativeRef+Max
  eq Lnative_minmax
  mov E,C
  minus(E,NativeRef+RegExpExec)
  cmp E,RegExpReplace-RegExpExec
  hi 1f
  minus(C,NativeRef)
  invoke(Lregexp_method)
  jump Ldispatch_done
1:
  mov E,C
  minus(E,CollectionMethods)
  cmp E,CollectionNext-CollectionMethods
  lo Lcollection_method
  mov E,C
  minus(E,NativeRef+ViewMethods)
  cmp E,BufferMethods-ViewMethods
  lo Lview_method
  cmp C,ArrayMethods
  lo 1f
  cmp C,StringMethods
  hs 2f
  invoke(Larray_methods)
  jump Ldispatch_done
2:
  cmp C,StringMethods+64
  hs 1f
  invoke(Lstring_methods)
  jump Ldispatch_done
1:
  cmp C,IntlLocale
  lo 1f
  cmp C,HostRealm
  eq Lhost_realm
  cmp C,HostScript
  eq Lhost_script
  cmp C,HostGC
  eq Lhost_gc
  cmp C,StructuredClone
  ne 2f
  invoke(Lstructured_clone)
  jump Ldispatch_done
2:
  cmp C,AsyncOp
  eq Lasync_op
  cmp C,HostCall
  eq Lhost_call
  cmp C,HostContext
  eq Lhost_context
  cmp C,HostIsProxy
  eq Lhost_is_proxy
  cmp C,HostClone
  eq Lhost_clone
  cmp C,HostDecode
  eq Lhost_decode
  cmp C,HostEncode
  eq Lhost_encode
  .irp id,HostStack,StackGet,StackSet
    cmp C,\id
    eq Lstack_native
  .endr
#ifdef LJS_TEST262
  cmp C,AgentClock
  hi Lthrow_not_callable
  cmp C,AgentStart
  hs Lagent_method
#endif
  cmp C,HostLast
  hi Lthrow_not_callable
  cmp C,DomException
  eq Lthrow_needs_new
  hi Ldom_get
  cmp C,SetTimeout
  hs Lhost_timer
  cmp C,IntlEnd
  hs Lthrow_not_callable
#ifndef LJS_NO_INTL
  invoke(Lintl_method)
  jump Ldispatch_done
#else
  jump Lthrow_not_callable
#endif
1:
  cmp C,TmDate
  lo 1f
  cmp C,TmEnd
  hs Lthrow_not_callable
  invoke(Ltemporal_method)
  jump Ldispatch_done
1:
  cmp C,NativeSymbolFor
  lo 8f
  cmp C,NativeDescription
  ls Lsymbol_methods
  cmp C,NativeBigText
  ls Lprimitive_methods
  cmp C,NativeIterator
  eq Ldispatch_done
  lo Lgenerator_method
  cmp C,NativeTypeThrow
  eq Lthrow_poison
  cmp C,CollectionNext
  eq Lcollection_next
  lo Lthrow_not_callable
  cmp C,CollectionSpecies
  eq Ldispatch_done
  cmp C,NativeDeref
  eq Lweak_deref
  cmp C,PromiseThen
  lo 1f
  cmp C,AsyncNext
  lo 2f
  cmp C,AsyncThrow
  hi 2f
  invoke(Lasync_request)
  jump Ldispatch_done
2:
  cmp C,PromiseAllSettledKeyed
  hi 8f
  invoke(Lpromise_method)
  jump Ldispatch_done
1:
  cmp C,NativeDateText
  lo 7f
  cmp C,NativeDateTime
  hi 8f
  imm(B,ObjTag)
  cmp A,B
  lo Lthrow_not_date
  mov B,A
  untag B
  ld(D,B,8)
  cmp D,DateCtor
  ne Lthrow_not_date
  cmp C,NativeDateText
  ne 1f
  invoke(Lto_text)
  imm(B,StrTag)
  bits(A,B)
  jump Ldispatch_done
1:
  ld(A,B,32)
  jump Ldispatch_done
7:
  cmp C,MapGroupBy
  hi 8f
  invoke(Lgroup_by)
  jump Ldispatch_done
8:
  cmp C,NativeObjectText
  eq Lobject_text_method
  cmp C,NativeBind
  eq Lfunction_bind
  cmp C,NativeRef
  hs Lglobal_call
  cmp C,Error
  eq 2f
  cmp C,TypeErr
  lo 1f
  cmp C,UriErr
  hi 1f
2:
  invoke(Lerror_new)
  jump Ldispatch_done
1:
  cmp C,ArrayCtor
  ne 1f
  mov A,F
  invoke(Lunary)
  jump Ldispatch_done
1:
  cmp C,StringMethods+64
  hs Lthrow_not_callable
  cmp C,Object
  ne 1f
  imm(A,Tag)
  cmp F,0
  eq 2f
  ld(A,D,-16)
2:
  imm(C,Wrap)
  invoke(Lunary)
  jump Ldispatch_done
1:
  cmp C,NativeProto
  ne 1f
  mov B,A
  imm(A,Tag)
  cmp F,0
  eq 2f
  ld(A,D,-16)
2:
  imm(C,ArrTag)
  cmp A,C
  hs 3f
  invoke(Lcallable)
  ne 4f
3:
  imm(C,Tag)
  mov D,B
  minus(D,C)
  cmp D,1
  ls Lthrow_to_object
4:
  invoke(Lhas_proto)
  tagged B,2
  plus(A,B)
  jump Ldispatch_done
1:
  cmp C,NativeOwn
  eq 6f
  cmp C,NativeEnumerable
  ne 7f
6:
  mov B,A
  imm(A,Tag)
  cmp F,0
  eq 8f
  ld(A,D,-16)
8:
  imm(E,Tag)
  mov F,B
  minus(F,E)
  cmp F,1
  hi 8f
  imm(B,2)
  invoke(Lto_primitive)
  jump Lthrow_to_object
8:
  minus(C,NativeOwn)
  plus(C,HasOwn)
  cmp C,HasOwn
  eq 8f
  imm(C,Enumerable)
8:
  invoke(Lbinary)
  jump Ldispatch_done
7:
  cmp C,NativeString
  ne 6f
  invoke(Lcallable)
  ne Lthrow_this_function
  jump 1f
6:
  cmp C,NativeJoin
  ne 2f
  cmp F,0
  ne Lthrow_join
1:
  invoke(Lto_text)
  imm(B,StrTag)
  bits(A,B)
  jump Ldispatch_done
2:
  cmp C,NativeValue
  ne 3f
  invoke(Lobject_legacy)
  jump Ldispatch_done
3:
  cmp C,NativePush
  ne Lthrow_not_callable
  imm(B,ArrTag)
  cmp A,B
  lo Lthrow_receiver
  imm(B,ErrorTag)
  cmp A,B
  hs Lthrow_receiver
4:
  cmp F,0
  eq 5f
  minus(D,16)
  keep(D,F)
  mov B,A
  ld(A,D,0)
  imm(C,91)
  invoke(Lbinary)
  take(D,F)
  minus(F,1)
  jump 4b
5:
  untag A
  ld(A,A,0)
#ifdef __aarch64__
  ucvtf d0,A
#else
  cvtsi2sd xmm0,A
#endif
  fpout(A)
  jump Ldispatch_done

// The caller has already resolved the actual built-in, including aliases.
Lnative_math:
  minus(C,NativeRef)
  cmp F,0
  eq Lnative_argument
  ld(A,D,-16)
  imm(E,Tag)
  cmp A,E
  hs Lnative_unary
  invoke(Lmath_number)
  jump Ldispatch_done
Lnative_minmax:
  minus(C,NativeRef)
#ifdef __aarch64__
  cmp F,2
  ne Lnative_reduce
  ldr E,[D,-16]
  ldr G,[D,-32]
  cmp E,JS_TAG
  ccmp G,JS_TAG,2,LO
  hs Lnative_reduce
  fmov d0,E
  fmov d1,G
  fcmp d0,d1
  b.vs Lnative_reduce
  cmp C,Min
  ne 1f
  fmin d0,d0,d1
  b 2f
1:
  fmax d0,d0,d1
2:
  fmov A,d0
  b Ldispatch_done
#else
  jump Lnative_reduce
#endif
