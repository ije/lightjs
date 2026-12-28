// Object.prototype.toString.

  js_text Larray_text,"[object Array]"
  js_text Largs_text,"[object Arguments]"
  js_text Lfn_text,"[object Function]"
  js_text Lnumber_text,"[object Number]"
  js_text Lstring_class_text,"[object String]"
  js_text Lbool_text,"[object Boolean]"
  js_text Lnull_text,"[object Null]"
  js_text Lundefined_text,"[object Undefined]"
  js_text Ldate_text,"[object Date]"
  js_text Lregexp_tag,"[object RegExp]"
  js_text Lerror_text,"[object Error]"
  js_text Lclass_open,"[object "
  js_text Lclass_close,"]"
.p2align 2
Lobject_text_method:
  imm(B,Tag)
  mov C,A
  minus(C,B)
  cmp C,1
  ls 1f
  // IsArray precedes the tag lookup, whose getter may revoke a proxy.
  keep(A,A)
  imm(C,ArrayIs)
  invoke(Lunary)
  st(A,SP,8)
  ld(B,SP,0)
  literal Tag+ToStringTagSymbol
  imm(C,At)
  invoke(Lbinary)
  take(B,C)
  imm(E,StrTag)
  cmp A,E
  lo 2f
  imm(E,ArrTag)
  cmp A,E
  hs 2f
  string_key Lclass_open
  imm(C,43)
  invoke(Lbinary)
  mov B,A
  addr(A,Lclass_close)
  imm(E,StrTag)
  bits(A,E)
  imm(C,43)
  invoke(Lbinary)
  jump Ldispatch_done
2:
  mov A,B
  tagged E,3
  cmp C,E
  addr(B,Larray_text)
  eq 9f
1:
  invoke(Lcallable)
  addr(B,Lfn_text)
  eq 9f
  imm(C,BoxTag)
  cmp A,C
  lo 1f
  untag A
  ld(A,A,BOX_VALUE)
1:
  imm(C,Tag)
  cmp A,C
  addr(B,Lnumber_text)
  lo 9f
  addr(B,Lundefined_text)
  eq 9f
  plus(C,1)
  cmp A,C
  addr(B,Lnull_text)
  eq 9f
  plus(C,2)
  cmp A,C
  addr(B,Lbool_text)
  ls 9f
  imm(C,StrTag)
  cmp A,C
  addr(B,Lobject_text)
  lo 9f
  imm(C,ArrTag)
  cmp A,C
  addr(B,Lstring_class_text)
  lo 9f
  imm(C,ErrorTag)
  cmp A,C
  hs 2f
  addr(B,Larray_text)
  jump 9f
2:
  imm(C,ObjTag)
  cmp A,C
  addr(B,Lerror_text)
  lo 9f
  untag A
  ld(C,A,8)
  cmp C,Arguments
  addr(B,Largs_text)
  eq 9f
  cmp C,ArrayProto
  addr(B,Larray_text)
  eq 9f
  cmp C,StringProto
  addr(B,Lstring_class_text)
  eq 9f
  cmp C,DateCtor
  addr(B,Ldate_text)
  eq 9f
  addr(B,Lerror_text)
  cmp C,AggregateCtor
  eq 9f
  cmp C,SuppressedCtor
  eq 9f
  cmp C,WasmCompileError
  eq 9f
  cmp C,WasmLinkError
  eq 9f
  cmp C,WasmRuntimeError
  eq 9f
  cmp C,Error
  eq 9f
  cmp C,TypeErr
  lo 1f
  cmp C,UriErr
  ls 9f
1:
  cmp C,RegExpCtor
  addr(B,Lregexp_tag)
  eq 9f
  addr(B,Lobject_text)
9:
  imm(A,StrTag)
  bits(A,B)
  jump Ldispatch_done
