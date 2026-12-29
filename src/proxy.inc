// Ordinary proxies and callable proxies share the same header.
// The callable descriptor has no fast path. Slots 48 and 56 hold target and handler.
.p2align 3
Lproxy_marker:
  .zero 64
Lproxy_name: .asciz "proxy"
Lrevoke_name: .asciz "revoke"
.p2align 2

Lproxy_new:
  mov F,A
  mov D,R
  imm(C,ProxyCtor)
  invoke(Lproxy_create)
  mov D,R
  leave

Lproxy_create:
  entry
  cmp F,2
  lo Lthrow_proxy_object
  mov R,C
  ld(A,D,-16)
  ld(B,D,-32)
  imm(E,ArrTag)
  cmp B,E
  hs 1f
  keep(A,B)
  mov A,B
  invoke(Lcallable)
  take(A,B)
  ne Lthrow_proxy_object
1:
  invoke(Lcallable)
  imm(D,FnTag)
  eq 2f
  imm(D,ObjTag)
  cmp A,E
  lo Lthrow_proxy_object
2:
  keep(A,B)
  keep(D,D)
  invoke(Lis_ctor)
  imm(D,1)
  eq 3f
  imm(D,0)
3:
  st(D,SP,8)
  imm(B,64)
  invoke(Lallocate_object)
  take(A,D)
  st(D,C,PROXY_CTOR)
  take(E,F)
  addr(B,Lproxy_marker)
  st(B,C,8)
  imm(B,0)
  st(B,C,40)
  st(E,C,48)
  st(F,C,56)
  bits(A,C)
  cmp R,ProxyCtor
  eq 1f
  mov R,A
  invoke(Lnew_object)
  keep(A,C)
  mov A,R
  addr(B,Lproxy_name)
  invoke(Ladd_property)
  mov A,S
  plus(A,REVOKER)
  imm(B,0)
  st(B,A,ARITY)
  st(B,A,FRAME_SIZE)
  st(B,A,FAST_ONE)
  st(B,A,FN_SIZE)
  addr(B,Lempty)
  st(B,A,FN_NAME)
  imm(B,METHOD)
  st(B,A,FLAGS)
  invoke(Lclosure)
  st(R,B,32)
  ld(C,SP,8)
  addr(B,Lrevoke_name)
  invoke(Ladd_property)
  take(A,C)
1:
  leave

Lproxy_revoke:
  ld(C,B,32)
  untag C
  imm(A,0)
  st(A,C,48)
  st(A,C,56)
  imm(A,Tag)
  jump Ldispatch_done

Lproxy_index:
  mov G,B
  mov B,A
  mov A,G
  imm(C,RefGet)
  jump Lproxy_op

Lproxy_store:
  keep(A,B)
  mov E,A
  mov A,C
  mov G,C
  imm(C,RefSet)
  invoke(Lproxy_call)
Lproxy_set_result:
  tagged D,3
  cmp A,D
  eq 1f
  imm(D,-1)
1:
  take(A,B)
  leave

Lproxy_has:
  imm(C,RefHas)
  jump Lproxy_op
Lproxy_array:
  untag A
  ld(A,A,48)
  cmp A,0
  eq Lthrow_revoked_array
  jump Lis_array
Lproxy_delete:
  keep(A,B)
  mov C,A
  mov A,B
  mov B,C
  imm(C,RefDelete)
  invoke(Lproxy_call)
  // The trap can delete too.
  take(B,C)
  st(B,S,DELETE_KEY)
  st(C,S,DELETE_OBJECT)
  leave

// A = proxy, B = property key, E = value, G = receiver, C = Reflect operation.
Lproxy_call:
  entry

// Fall through to Lproxy_op.
#include "proxy_operation.inc"

Lproxy_forward:
  take(A,B)
  take(G,E)
  take(R,C)
  plus(SP,80)
  cmp R,RefDefine
  ne 1f
  drop_proto E,C,F
1:
  imm(F,4)
  jump Lreflect_operation

Lproxy_object_unary:
  cmp R,GetProto
  ne 1f
  imm(C,RefGetProto)
  jump Lproxy_op
1:
  cmp R,IsExtensible
  ne 1f
  imm(C,RefExtensible)
  jump Lproxy_op
1:
  cmp R,Prevent
  ne 1f
  mov R,A
  imm(C,RefPrevent)
  jump Lproxy_mutate
1:
  cmp R,Keys
  hs 1f
  jump Lproxy_integrity
1:
  imm(C,RefKeys)
  cmp R,DefineMany
  eq Lproxy_op
  keep(A,R)
  invoke(Lproxy_call)
  mov R,SP
  // The key list is a fresh array. Filter it in place in trap order.
  keep(A,A)
  untag A
  ld(D,A,0)
  ld(E,A,16)
  mov F,E
1:
  cmp D,0
  eq 5f
  ld(A,E,0)
  plus(E,8)
  minus(D,1)
  ld(C,R,8)
  imm(B,StrTag)
  cmp C,OwnSymbols
  ne 2f
  cmp A,B
  hs 1b
  jump 4f
2:
  cmp A,B
  lo 1b
  cmp C,Keys
  ne 4f
  keep(D,E)
  keep(A,F)
  ld(B,R,0)
  imm(C,Enumerable)
  invoke(Lbinary)
  tagged B,3
  cmp A,B
  take(A,F)
  take(D,E)
  ne 1b
4:
  st(A,F,0)
  plus(F,8)
  jump 1b
5:
  take(A,B)
  untag B
  ld(C,B,16)
  minus(F,C)
  shrq(F,3)
  st(F,B,0)
  plus(SP,16)
  leave

Lproxy_setproto:
  mov R,B
  mov B,A
  mov A,R
  imm(C,RefSetProto)
  jump Lproxy_mutate
Lproxy_define:
  mov E,A
  mov A,C
  imm(C,RefDefine)
Lproxy_mutate:
  keep(C,B)
  invoke(Lproxy_call)
  take(C,D)
  tagged B,3
  cmp A,B
  ne Lthrow_proxy_mutate
  mov A,R
  leave

Lproxy_own:
  mov A,C
  imm(C,RefDescriptor)
  cmp R,Descriptor
  eq Lproxy_op
  invoke(Lproxy_call)
  imm(B,Tag)
  cmp A,B
  eq Lreturn_false
  cmp R,HasOwn
  eq Lreturn_true
  mov C,A
  string_key Lenumerable_key
  invoke(Llookup)
  jump Lboolean

// Integrity operations on proxies must invoke traps in key order.
Lproxy_integrity:
  keep(A,R)
  imm(C,RefPrevent)
  cmp R,IsSealed
  lo 1f
  imm(C,RefExtensible)
1:
  invoke(Lproxy_call)
  tagged B,3
  cmp R,IsSealed
  hs 2f
  cmp A,B
  ne Lthrow_proxy_prevent
  jump 3f
2:
  cmp A,B
  eq 8f
3:
  ld(A,SP,0)
  imm(C,RefKeys)
  invoke(Lproxy_call)
  untag A
  ld(B,A,16)
  ld(D,A,0)
  shlq(D,3)
  plus(D,B)
4:
  cmp B,D
  hs 9f
  keep(B,D)
  ld(B,B,0)
  cmp R,Seal
  eq 5f
  ld(A,SP,16)
  imm(C,RefDescriptor)
  invoke(Lproxy_call)
  imm(B,Tag)
  cmp A,B
  eq 7f
  drop_proto A,B,C
  invoke(Lread_descriptor)
  cmp R,Freeze
  eq 5f
  imm(B,CONFIG)
  cmp R,IsFrozen
  ne 3f
  bits(B,WRITABLE)
3:
  mask(B,C)
  cmp B,0
  eq 7f
  plus(SP,16)
  jump 8f
5:
  keep(C,C)
  invoke(Lnew_object)
  literal Tag+2
  addr(B,Lconfig_key)
  invoke(Ladd_property)
  take(D,E)
  cmp R,Seal
  eq 6f
  mask(D,ACCESSOR)
  cmp D,0
  ne 6f
  addr(B,Lwritable_key)
  invoke(Ladd_property)
6:
  tag_object E,C
  drop_proto E,A,B
  ld(A,SP,16)
  ld(B,SP,0)
  ld(B,B,0)
  imm(C,RefDefine)
  invoke(Lproxy_call)
  tagged B,3
  cmp A,B
  ne Lthrow_proxy_freeze
7:
  take(B,D)
  plus(B,8)
  jump 4b
8:
  plus(SP,16)
  jump Lreturn_false
9:
  take(A,R)
  cmp R,IsSealed
  hs Lreturn_true
  leave

#include "proxy_receiver.inc"
