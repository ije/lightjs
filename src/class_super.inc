// super property access.

Lsuper_base:
  entry
  mov R,K
1:
  ld(C,R,SELF)
  untag C
  ld(D,C,8)
  ld(E,D,FLAGS)
  mask(E,LEXICAL)
  cmp E,0
  eq 2f
  ld(R,R,PARENT)
  jump 1b
2:
Lsuper_home:
  ld(E,D,FLAGS)
  mask(E,IS_CLASS)
  cmp E,0
  eq 3f
  ld(B,R,RECEIVER)
  imm(D,Tag)
  cmp B,D
  eq Lthrow_reference_error
  imm(D,FnTag)
  bits(C,D)
  addr(B,Lproto_key)
  imm(D,StrTag)
  bits(B,D)
  invoke(Llookup)
  jump 4f
3:
  ld(A,C,HOME_OBJECT)
  cmp A,0
  eq Lthrow_reference_error
4:
  untag A
  ld(C,A,PROTO)
  ld(B,R,RECEIVER)
  leave

Lsuper_read:
  entry
  mov R,B
  ld(C,R,16)
  tagged D,1
  cmp C,D
  eq Lthrow_type_error
  ld(A,R,0)
  imm(B,2)
  invoke(Lto_primitive)
  st(A,R,0)
#ifdef __aarch64__
  // Plain data on the home object's prototype chain is cached like a
  // read that starts there.
  ldr B,[R,16]
  bl Lmember_read
  cbz B,1f
  leave
1:
#endif
  mov B,A
  ld(C,R,16)
  ld(A,R,24)
  invoke(Llookup_receiver)
  leave

Lsuper_set:
  entry
  tagged D,1
  cmp A,D
  eq Lthrow_type_error
  keep(E,E)
  invoke(Lsuper_put)
  take(E,F)
  tagged B,3
  imm(D,0)
  cmp A,B
  eq 1f
  imm(D,-1)
1:
  mov A,E
  leave
Lsuper_put:
  entry
  jump Lreflect_set
