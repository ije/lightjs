Lwasm_builtins_key: .asciz "builtins"
Lwasm_strings_key: .asciz "importedStringConstants"
Lwasm_js_string: .asciz "js-string"
.p2align 2
Lwasm_options:
  entry
  imm(E,0)
  imm(F,0)
  imm(B,Tag)
  cmp A,B
  eq 9f
  plus(B,1)
  cmp A,B
  eq 9f
  invoke(Lrequire_object)
  keep(A,E)
  mov R,SP
  mov C,A
  string_key Lwasm_builtins_key
  invoke(Llookup)
  imm(B,Tag)
  cmp A,B
  eq 3f
  keep(A,A)
  invoke(Lwasm_list_length)
  mov E,A
  imm(A,0)
1:
  cmp A,E
  eq 2f
  keep(A,E)
  invoke(Llength_number_value)
  ld(B,SP,16)
  imm(C,At)
  invoke(Lbinary)
  invoke(Lto_text)
  untag A
  addr(B,Lwasm_js_string)
  system(strcmp)
  mov C,A
  take(A,E)
  plus(A,1)
  cmp C,0
  ne 1b
  st(A,R,8)
  jump 1b
2:
  plus(SP,16)
3:
  ld(C,R,0)
  string_key Lwasm_strings_key
  invoke(Llookup)
  imm(B,Tag)
  imm(F,0)
  cmp A,B
  eq 4f
  plus(B,1)
  cmp A,B
  eq 4f
  invoke(Lto_text)
  untag A
  mov F,A
4:
  take(B,E)
9:
  leave

// These calls have already been type checked against the builtin signatures.
// [R,24] holds the builtin and [R,32] the heap top to return to.
Lwasm_string_builtin:
  st(C,R,24)
  addr(A,Lwasm_callback_throw)
  protect
  ld(B,S,HEAP)
  st(B,R,32)
  ld(D,R,8)
  ld(A,D,0)
  cmp C,3
  eq Lwasm_string_array
  cmp C,5
  eq Lwasm_string_char
  cmp C,6
  eq Lwasm_string_point
  cmp C,2
  ne 1f
  invoke(Lwasm_is_string)
  imm(A,0)
  ne Lwasm_string_result
  imm(A,1)
  jump Lwasm_string_result
1:
  cmp C,12
  ne 2f
  ld(B,D,8)
  cmp A,0
  eq 1f
  cmp B,0
  ne 2f
  mov B,A
1:
  imm(A,1)
  cmp B,0
  eq Lwasm_string_result
  mov A,B
  invoke(Lwasm_is_string)
  ne Lwasm_string_trap
  imm(A,0)
  jump Lwasm_string_result
2:
  invoke(Lwasm_is_string)
  ne Lwasm_string_trap
  cmp C,1
  eq Lwasm_string_done
  ld(A,A,8)
  cmp C,10
  eq Lwasm_string_pair
  cmp C,12
  hs Lwasm_string_pair
  invoke(Lwasm_string_data)
  ld(C,R,24)
  ld(D,R,8)
  cmp C,9
  ne 3f
  mov A,B
  jump Lwasm_string_rewind
3:
  cmp C,4
  eq Lwasm_string_into
  ld(E,D,8)
  low32 E
  cmp C,11
  eq Lwasm_string_slice
  cmp E,B
  hs Lwasm_string_trap
  jz(H,4f)
  plus(A,E)
  byte(a,A,0)
  jump Lwasm_string_rewind
4:
  minus(B,E)
  shlq(E,1)
  plus(A,E)
  read16(e,A)
  cmp C,8
  ne 5f
  cmp B,2
  lo 5f
  mov F,E
  imm(B,0xd800)
  minus(F,B)
  cmp F,1024
  hs 5f
  ld16(a,A,2)
  imm(B,0xdc00)
  minus(A,B)
  cmp A,1024
  hs 5f
  mov E,F
  shlq(E,10)
  plus(E,A)
  plus(E,65536)
5:
  mov A,E
  jump Lwasm_string_rewind

// Read a string without decoding it again on each call. Set the heap top to
// return to below any temporary units, but above a flattened string.
// In: A = string value
// Out: A = ASCII bytes or UTF-16 units, B = unit count, H = 1 for bytes or 0
// Clobbers: C, D, E, F, G, T
// Preserves: P, K, J, S, R
Lwasm_string_data:
  entry
  mov R,A
1:
  ld(B,S,HEAP)
  ld(C,SP,0)
  st(B,C,32)
  if_rope R,3f
  mov A,R
  imm(D,-2)
  invoke(Lstring_ascii)
  jz(A,2f)
  mov B,A
  mov A,R
  untag A
  jump 5f
2:
  mov A,R
  invoke(Lstring_shared)
  jump 6f
3:
  mov C,R
  rope_node C
  ld(C,C,0)
  jz(C,4f)
  mov A,R
  invoke(Lflatten)
  mov C,R
  rope_node C
  ld(C,C,0)
  jz(C,4f)
  mov R,A
  jump 1b
4:
  mov A,R
  invoke(Lstring_data)
  ld(C,S,HEAP)
  ld(D,SP,0)
  st(C,D,32)
  ne 6f
5:
  imm(H,1)
  leave
6:
  imm(H,0)
  leave

Lwasm_is_string:
  cmp A,0
  eq 2f
  mov B,A
  mask(B,1)
  cmp B,0
  ne 2f
  ld(B,A,0)
  cmp B,0x6e
  ne 2f
  ld(B,A,8)
  shrq(B,48)
  imm(E,0xfffa)
  cmp B,E
  ret
2:
  imm(B,1)
  cmp B,0
  ret

Lwasm_string_slice:
  ld(F,D,16)
  low32 F
  cmp E,F
  hi 2f
  cmp E,B
  hi 2f
  cmp F,B
  hs 1f
  mov B,F
1:
  minus(B,E)
  jz(H,1f)
  cmp B,STR_NODE_MIN
  lo 3f
  mov D,A
  plus(D,E)
  mov C,B
  plus(C,33)
  invoke(Lcopy_ascii)
  jump Lwasm_string_box
3:
  // Widen a short slice so that one encoder makes all other strings.
  mov D,A
  plus(D,E)
  minus(SP,STR_NODE_MIN*2)
  mov A,SP
  mov C,A
  mov E,B
4:
  jz(E,Lwasm_string_encode)
  byte(f,D,0)
  st16(f,C,0)
  plus(D,1)
  plus(C,2)
  minus(E,1)
  jump 4b
1:
  shlq(E,1)
  plus(A,E)
  jump Lwasm_string_encode
2:
  imm(B,0)
  jump Lwasm_string_encode

Lwasm_string_pair:
  keep(A,A)
  ld(A,D,8)
  invoke(Lwasm_is_string)
  ne Lwasm_string_trap
  ld(A,A,8)
  take(B,E)
  cmp C,10
  ne 1f
  imm(C,43)
  invoke(Lbinary)
  jump Lwasm_string_box
1:
  invoke(Lstring_compare)
  ld(B,R,24)
  cmp B,12
  ne Lwasm_string_result
  mov B,A
  imm(A,1)
  jz(B,Lwasm_string_result)
  imm(A,0)
  jump Lwasm_string_result

Lwasm_string_point:
  low32 A
  imm(B,0x110000)
  cmp A,B
  hs Lwasm_string_trap
  cmp A,65536
  lo Lwasm_string_char
  minus(A,65536)
  mov B,A
  shrq(A,10)
  mask(B,1023)
  imm(C,0xd800)
  plus(A,C)
  imm(C,0xdc00)
  plus(B,C)
  shlq(B,16)
  bits(A,B)
  imm(B,2)
  jump 1f
Lwasm_string_char:
  imm(B,1)
1:
  st(A,R,16)
  mov A,R
  plus(A,16)
  jump Lwasm_string_encode

Lwasm_string_array:
  cmp A,0
  eq Lwasm_string_trap
  ld(E,D,8)
  low32 E
  ld(B,D,16)
  low32 B
  cmp E,B
  hi Lwasm_string_trap
  ld32(c,A,GcLength)
  cmp B,C
  hi Lwasm_string_trap
  minus(B,E)
  // Keep the array alive while its units are encoded.
  keep(A,A)
  shlq(E,1)
  plus(A,E)
  plus(A,16)
  jump Lwasm_string_encode

Lwasm_string_into:
  ld(C,D,8)
  cmp C,0
  eq Lwasm_string_trap
  ld(E,D,16)
  low32 E
  ld32(f,C,GcLength)
  mov G,E
  plus(G,B)
  cmp G,F
  hi Lwasm_string_trap
  shlq(E,1)
  plus(C,E)
  mov D,A
  mov A,B
1:
  jz(B,Lwasm_string_rewind)
  jz(H,2f)
  byte(e,D,0)
  plus(D,1)
  jump 3f
2:
  read16(e,D)
  plus(D,2)
3:
  st16(e,C,16)
  plus(C,2)
  minus(B,1)
  jump 1b

Lwasm_string_encode:
  invoke(Lstring_value_text)
  ld(B,R,32)
  if_rope A,2f
  mov D,A
  untag D
  cmp D,B
  lo 2f
  // A text that the pool cannot hold moves down over the units.
  imm(A,StrTag)
  bits(A,B)
1:
  byte(c,D,0)
  put(c,B,0)
  plus(D,1)
  plus(B,1)
  jnz(C,1b)
2:
  st(B,S,HEAP)
Lwasm_string_box:
  invoke(Lwasm_external_box)
  jump Lwasm_string_result
Lwasm_string_rewind:
  ld(B,R,32)
  st(B,S,HEAP)
Lwasm_string_result:
  ld(B,R,8)
  st(A,B,0)
Lwasm_string_done:
  ld(B,R,-48)
  st(B,S,HANDLER)
  jump Lwasm_callback_done
Lwasm_string_trap:
  ld(B,R,-48)
  st(B,S,HANDLER)
  ld(B,R,32)
  st(B,S,HEAP)
  imm(A,-2)
  jump Lwasm_callback_restore
