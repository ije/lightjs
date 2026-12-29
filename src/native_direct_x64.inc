// Direct entries of built-in functions on x64, see native_direct.

// Operations on a number
Ldirect_math:
  cmp A,1
  jne Ldirect_slow
  mov A,[G-8]
  mov T,Tag
  cmp A,T
  jae Ldirect_slow
  sub C,NativeRef
  call Lmath_number
  jmp Ldirect_done

// Math.pow, min, max and imul of two numbers
Ldirect_math_pair:
  cmp A,2
  jne Ldirect_slow
  mov B,[G-8]
  mov A,[G-16]
  mov T,Tag
  cmp B,T
  jae Ldirect_slow
  cmp A,T
  jae Ldirect_slow
  sub C,NativeRef+Pow
  jz 5f
  movq xmm0,B
  movq xmm1,A
  cmp C,Imul-Pow
  je 3f
  sub C,Min-Pow
  ucomisd xmm0,xmm1
  jp 2f
  je 4f
  // C = 1 selects the larger number.
  seta al
  cmp al,wc
  je 1f
  movapd xmm0,xmm1
1:
  movq A,xmm0
  jmp Ldirect_done
2:
  mov A,NaNValue
  jmp Ldirect_done
4:
  // Equal numbers differ only in the sign of zero.
  test C,C
  jz 1f
  and A,B
  jmp Ldirect_done
1:
  or A,B
  jmp Ldirect_done
3:
  cvttsd2si A,xmm0
  cvttsd2si B,xmm1
  mov T,0x8000000000000000
  cmp A,T
  je Ldirect_slow
  cmp B,T
  je Ldirect_slow
  imul eax,esi
  movsxd A,eax
  to_double A
  jmp Ldirect_done
5:
  call 1f
  jmp Ldirect_done
1:
  entry
  jmp Lbinary_power

// Tests of a number
.macro direct_number_test label,limit
\label:
  cmp A,1
  jne Ldirect_slow
  mov A,[G-8]
  mov T,Tag
  cmp A,T
  jae Ldirect_slow
  add A,A
  mov B,0xffe0000000000000
  cmp A,B
  \limit Ldirect_true
  jmp Ldirect_false
.endm
  direct_number_test Ldirect_is_nan,ja
  direct_number_test Ldirect_is_finite,jb

// BigInt of an integral number or a BigInt
Ldirect_bigint:
  cmp A,1
  jne Ldirect_slow
  mov A,[G-8]
  mov T,Tag
  cmp A,T
  jae 1f
  movq xmm0,A
  cvttsd2si A,xmm0
  cvtsi2sd xmm1,A
  ucomisd xmm0,xmm1
  jne Ldirect_slow
  jp Ldirect_slow
  mov E,A
  sar E,63
  mov C,E
  call Lbigint_cell
  jmp Ldirect_done
1:
  big_test A,D
  jne Ldirect_slow
  jmp Ldirect_done

// Number of a number, or of a BigInt of 64 bits with a sign
Ldirect_number:
  cmp A,1
  jne Ldirect_slow
  mov A,[G-8]
  mov T,Tag
  cmp A,T
  jb Ldirect_done
  big_test A,D
  jne Ldirect_slow
  big_short E,F,A,Ldirect_slow
  mov D,E
  sar D,63
  cmp D,F
  jne Ldirect_slow
  cvtsi2sd xmm0,E
  movq A,xmm0
  jmp Ldirect_done

// BigInt.asIntN and BigInt.asUintN with 1 to 64 bits of a BigInt
Ldirect_bigint_bits:
  cmp A,2
  jne Ldirect_slow
  // Other values convert to INT64_MIN.
  movq xmm0,[G-8]
  cvttsd2si D,xmm0
  cvtsi2sd xmm1,D
  ucomisd xmm0,xmm1
  jne Ldirect_slow
  jp Ldirect_slow
  dec D
  cmp D,63
  ja Ldirect_slow
  xor D,63
  mov E,C
  mov A,[G-16]
  big_test A,F
  jne Ldirect_slow
  call Lbigint_wrap
  jmp Ldirect_done

// String.prototype.charCodeAt
Ldirect_char_code:
  cmp A,1
  jne Ldirect_slow
  mov B,[G+FRAME_THIS]
  mov H,B
  shr H,48
  cmp H,(StrTag>>48)&65535
  jne Ldirect_slow
  mov F,A
  mov A,B
  lea D,[G+8]
  call Lstring_methods
  jmp Ldirect_done

// Array()
Ldirect_new_array:
  test A,A
  jnz Ldirect_slow
  call 1f
  jmp Ldirect_done
1:
  entry
  jmp Ljit_empty

// push, pop and indexOf of a local array
Ldirect_array_none:
  test A,A
  jnz Ldirect_slow
  jmp Ldirect_array
Ldirect_array_one:
  cmp A,1
  jne Ldirect_slow
Ldirect_array:
  // Generic receivers may need string flattening by the dispatcher.
  mov B,ArrTag
  xor B,[G+FRAME_THIS]
  sub B,S
  cmp B,SCRIPT_SIZE
  jae Ldirect_slow
  mov F,A
  mov A,[G+FRAME_THIS]
  lea D,[G+8]
  call Larray_methods
  jmp Ldirect_done

// hasOwnProperty and Object.hasOwn with a string key and an object with a layout
Ldirect_own:
  cmp A,1
  jne Ldirect_slow
  mov C,[G+FRAME_THIS]
  mov B,[G-8]
  jmp 1f
Ldirect_has_own:
  cmp A,2
  jne Ldirect_slow
  mov C,[G-8]
  mov B,[G-16]
1:
  mov T,StrTag
  xor B,T
  mov T,B
  shr T,47
  jnz Ldirect_slow
  mov T,ObjTag
  xor C,T
  mov T,C
  sub T,S
  cmp T,SCRIPT_SIZE
  jae Ldirect_slow
  mov D,[C+OBJ_KIND]
  mov T,D
  shr T,48
  compare_shape T
  jne Ldirect_slow
  // The key can be an index in the slots.
  if_slots C,Ldirect_slow
  call Lshape_find
  test D,D
  jnz Ldirect_true
  jmp Ldirect_false
