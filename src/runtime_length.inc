// Dense arrays have a length, capacity and pointer to the current element buffer.
Lnew_array:
  imm(A,0)
  jump Lmake_array
// In: A = receiver
// Out: A = its length property
// Clobbers: B, C
// Preserves: D, E, F, G, H, T, P, K, J, S
// Frame: branch here with an entry frame open. The exit restores R.
Lget_length:
  mov B,A
  shrq(B,48)
  imm(C,StrTag>>48&65535)
  cmp B,C
  ne 1f
#ifdef __aarch64__
  take(R,x30)
#else
  pop R
#endif
// In: A = tagged string
// Out: A = number of its units, also in d0 on ARM64
// Clobbers: B on x64
Lstring_length:
#ifdef LJS_TEXT_CHECK
  if_rope A,2f
  entry
  untag A
  ld(B,A,STR_COUNTS)
  invoke(Ltext_audit)
#ifdef __aarch64__
  take(R,x30)
#else
  pop R
#endif
2:
#endif
  rope_node A
#ifdef __aarch64__
  ldur A,[A,STR_COUNTS]
  ubfx A,A,32,29
  ucvtf d0,A
  fmov A,d0
#else
  mov eax,[A+STR_COUNTS+4]
  and eax,0x1fffffff
  cvtsi2sd xmm0,A
  movq A,xmm0
#endif
  ret
1:
  imm(C,ArrTag>>48&65535)
  cmp B,C
  ne Lthrow_read_length
  untag A
  array_length A,A,C
  number_value A
  leave
