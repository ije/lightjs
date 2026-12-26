// Proxies met on a prototype chain, and proxy calls.

Lproxy_set_receiver:
  imm(D,Tag)
  cmp B,D
  hs 1f
  imm(D,StrTag)
  bits(B,D)
1:
  keep(A,B)
  mov A,R
  imm(C,RefDescriptor)
  invoke(Lproxy_call)
  imm(B,Tag)
  cmp A,B
  eq 1f
  drop_proto A,B,C
  mov C,A
  string_key Lwritable_key
  invoke(Llookup)
  invoke(Lis_truthy)
  cmp A,0
  ne 1f
  plus(SP,16)
  jump Lreturn_false
1:
  keep(A,A)
  invoke(Lnew_object)
  ld(A,SP,16)
  addr(B,Ldata_key)
  invoke(Ladd_property)
  take(A,B)
  cmp A,1
  eq 2f
  literal Tag+3
  addr(B,Lconfig_key)
  invoke(Ladd_property)
  addr(B,Lenumerable_key)
  invoke(Ladd_property)
  addr(B,Lwritable_key)
  invoke(Ladd_property)
2:
  take(A,B)
  tag_object E,C
  drop_proto E,C,D
  mov A,R
  imm(C,RefDefine)
  jump Lproxy_op

// Lfind_property returns a tagged owner when the prototype is a proxy.
Lproxy_inherited:
  mov E,C
  mov C,R
  imm(F,Tag)
  cmp B,F
  hs 1f
  imm(F,StrTag)
  bits(B,F)
1:
  leave
Lproxy_has_chain:
  mov A,E
  jump Lproxy_has
Lproxy_get_direct:
  mov E,C
Lproxy_get_chain:
  mov G,R
  mov A,E
  imm(C,RefGet)
  invoke(Lproxy_call)
  imm(D,1)
  leave
Lproxy_set_chain:
  keep(A,B)
  invoke(Lproxy_set_inherited)
  jump Lproxy_set_result
Lproxy_set_inherited:
  entry
Lproxy_reflect_chain:
  mov G,R
  mov C,E
  mov E,A
  mov A,C
  imm(C,RefSet)
  // Each proxy on the chain takes stack, so that a cycle ends.
  invoke(Lproxy_call)
  leave

Lproxy_function:
  ld(C,B,56)
  cmp C,0
  eq Lthrow_proxy_call_revoked
  ld(E,B,48)
  keep(A,H)
  keep(E,C)
  addr(A,Lapply_key)
  cmp H,0
  ne 1f
  mov A,E
  invoke(Lrequire_ctor)
  addr(A,Lproxy_construct)
1:
  imm(B,StrTag)
  bits(A,B)
  mov B,C
  imm(C,At)
  invoke(Lbinary)
  ld(D,R,8)
  imm(B,Tag)
  mov C,A
  minus(C,B)
  cmp C,1
  hi 1f
  take(E,C)
  take(A,H)
  st(E,D,0)
  mov B,A
  shlq(B,4)
  minus(D,B)
  mov B,D
  cmp H,0
  eq 2f
  invoke(Ldispatch)
  jump Ldispatch_done
2:
  imm(C,FnTag)
  cmp E,C
  hs 2f
  invoke(Linvoke_ctor)
  jump Ldispatch_done
2:
  ld(D,R,8)
  ld(E,D,8)
  untag E
  ld(E,E,8)
  invoke(Lconstruct_target)
  jump Ldispatch_done
1:
  invoke(Lcallable)
  ne Lthrow_proxy_call_trap
  take(E,C)
  take(F,H)
  keep(H,H)
  keep(A,C)
  keep(E,E)
  mov B,F
  shlq(B,4)
  minus(D,B)
  mov B,D
  mov A,F
  imm(C,ArrayOf)
  invoke(Lunary)
  ld(D,R,8)
  ld(B,D,8)
  ld(H,R,-8)
  cmp H,0
  eq 2f
  keep(B,B)
  keep(A,A)
  jump 3f
2:
  untag B
  ld(B,B,8)
  keep(A,A)
  keep(B,B)
3:
  mov B,SP
  imm(A,3)
  invoke(Ldispatch)
  ld(H,R,-8)
  cmp H,0
  ne Ldispatch_done
  invoke(Lis_object)
  lo Lthrow_proxy_construct
  jump Ldispatch_done
Lproxy_construct: .asciz "construct"
.p2align 2
