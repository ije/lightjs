  js_text Lagent_key,"agent"
Lagent_names:
  .byte 0,1
  .asciz "start"
  .byte 1,2
  .asciz "broadcast"
  .byte 2,1
  .asciz "receiveBroadcast"
  .byte 3,1
  .asciz "report"
  .byte 4,0
  .asciz "getReport"
  .byte 5,0
  .asciz "leaving"
  .byte 6,1
  .asciz "sleep"
  .byte 7,0
  .asciz "monotonicNow"
  .byte 255
.p2align 2

Lagent_init:
  entry
  keep(C,C)
  invoke(Lnew_object)
  addr(G,Lagent_names)
1:
  byte(h,G,0)
  cmp H,255
  eq 2f
  plus(G,2)
  tagged A,AgentStart
  plus(A,H)
  mov B,G
  invoke(Ladd_property)
  invoke(Lskip_name)
  jump 1b
2:
  tag_object A,C
  take(C,B)
  addr(B,Lagent_key)
  invoke(Ladd_property)
  imm(E,WRITABLE+CONFIG)
  st(E,D,24)
  leave

Lagent_method:
  imm(A,Tag)
  cmp F,0
  eq 1f
  ld(A,D,-16)
1:
  cmp C,AgentStart
  ne 2f
  invoke(Lto_text)
  mov B,A
  mov A,S
  system(js_agent_start)
  jump Lagent_check
2:
  cmp C,AgentBroadcast
  ne 3f
  imm(B,ObjTag)
  cmp A,B
  lo Lthrow_type_error
  untag A
  ld(B,A,8)
  cmp B,SharedMarker
  ne Lthrow_type_error
  keep(A,A)
  imm(A,0)
  cmp F,2
  lo 1f
  ld(A,D,-32)
  invoke(Lto_number)
  invoke(Lto_int32)
  low32 A
  array_method_number A
1:
  // Other agents use the buffer until the run ends. The linear heap is a root.
  keep(A,A)
  imm(B,8)
  reserve KIND_UNKNOWN
  mov E,C
  take(C,D)
  take(B,D)
  st(B,E,0)
  mov A,S
  system(js_agent_broadcast)
  jump Lagent_check
3:
  cmp C,AgentReceive
  eq Lagent_receive
  cmp C,AgentReport
  ne 4f
  invoke(Lto_text)
  mov B,A
  mov A,S
  system(js_agent_report)
  jump Lagent_check
4:
  cmp C,AgentGet
  ne 5f
  mov A,S
  ld(B,S,HEAP)
  mov C,S
  plus(C,SCRIPT_SIZE)
  minus(C,B)
  keep(B,C)
  system(js_agent_get)
  take(B,C)
  cmp A,C
  hi Lthrow_limit
  cmp A,0
  ne 1f
  literal Tag+1
  jump Ldispatch_done
1:
  plus(A,B)
  st(A,S,HEAP)
  mov A,B
  text_value A
  jump Ldispatch_done
5:
  cmp C,AgentLeaving
  ne 6f
  mov A,S
  system(js_agent_leave)
  jump Lagent_done
6:
  cmp C,AgentSleep
  eq 7f
  system(js_monotonic_now)
  fpout(A)
  jump Ldispatch_done
7:
  invoke(Lto_number)
  argfp(A)
  mov A,S
  imm(B,0)
  imm(C,0)
  imm(D,0)
  imm(E,0)
  system(js_thread_wait)
Lagent_check:
  cmp A,0
  eq Lthrow_limit
Lagent_done:
  imm(A,Tag)
  jump Ldispatch_done

// Only the bytes are shared. The receiving agent owns its wrapper,
// prototype chain, properties and typed array views.
Lagent_receive:
  invoke(Lcallable)
  ne Lthrow_type_error
  imm(B,Tag)
  keep(A,B)
  keep(B,B)
  keep(B,B)
  mov B,SP
  mov A,S
  system(js_agent_receive)
  cmp A,0
  eq Lthrow_type_error
  invoke(Lshared_wrapper)
  st(A,SP,16)
  // The TB_NEXT list of the owner refers to this wrapper until the run ends.
  imm(B,8)
  reserve KIND_UNKNOWN
  st(A,C,0)
  mov B,SP
  imm(A,2)
  invoke(Ldispatch)
  jump Lagent_done
