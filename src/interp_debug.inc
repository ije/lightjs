// Debug code runs only in the interpreter. debug.c decides what a stop does.

// J = operand of OP_Debug.
Linterp_debug:
  ld(A,S,DEBUG_STATE)
  ld32(b,J,0)
  ld(C,A,DEBUG_FLAGS)
  plus(C,B)
  byte(c,C,0)
  ld32(d,A,DEBUG_ACTIVE)
  bits(C,D)
  jz(C,1f)
  entry_frame A,C,1f
  st(J,S,INTERP_PC)
  mov A,S
  mov C,K
  system(js_debug_stop)
1:
  plus(J,4)
  interp_next

// Tell the debugger about an exception. It can stop here.
// In: A = thrown value
// Out: A unchanged
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Ldebug_throw:
  ld(B,S,DEBUG_STATE)
  jz(B,2f)
  ld32(b,B,DEBUG_THROWS)
  jz(B,2f)
  entry
  keep(A,A)
  entry_frame C,D,1f
  mov B,A
  mov A,S
  system(js_debug_throw)
1:
  take(A,B)
  leave
2:
  ret
