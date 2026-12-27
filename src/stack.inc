// The stacks of errors: capture, text and the host primitive. See stack.c.

// Keep the running functions, but not their environments. See stack.c.
// In: C = raw error
// Clobbers: B, D, E, F, G, H, T
// Preserves: A, C, P, K, J, S, R
Lerror_frame:
  entry
  keep(A,C)
  imm(B,0)
  st(B,C,ERROR_FRAME)
  tagged C,Error
  string_key Lstack_limit_key
  invoke(Lfind_property)
  jz(D,1f)
  // A limit that is not a number turns the stacks off, as in V8.
  ld(A,D,PROP_FLAGS)
  mask(A,ACCESSOR)
  jnz(A,1f)
  ld(A,D,PROP_VALUE)
  imm(B,Tag)
  cmp A,B
  hs 1f
  invoke(Lstack_count)
  imm(D,0)
  invoke(Lstack_capture)
  ld(C,SP,8)
  st(A,C,ERROR_FRAME)
  ld(A,S,STACK_HOST)
  jz(A,1f)
  // It reads as a data property, see Lown_stack.
  tagged A,StackGet
  addr(B,Lstack_key)
  invoke(Ladd_property)
  imm(E,ACCESSOR+CONFIG)
  st(E,D,PROP_FLAGS)
  tagged A,StackSet
  st(A,D,PROP_SETTER)
1:
  take(A,C)
  leave

// In: A = limit as a number
// Out: B = number of frames
// Clobbers: C
// Preserves: A, D, E, F, G, H, T, P, K, J, S, R
Lstack_count:
#ifdef __aarch64__
  fmov d0,A
  fcvtzs B,d0
#else
  movq xmm0,A
  cvttsd2si B,xmm0
  // Infinity
  mov C,A
  shr C,52
  cmp C,0x43e
  mov C,STACK_LIMIT
  cmovae B,C
#endif
  cmp B,0
  negv 1f
  cmp B,STACK_LIMIT
  ls 2f
  imm(B,STACK_LIMIT)
  ret
1:
  imm(B,0)
2:
  ret

// In: B = number of frames, D = descriptor of a function to leave out with its
//     callees, or 0
// Out: A = raw stack record
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lstack_capture:
  entry
  mov C,SP
  mov A,S
  system(js_stack_capture)
  mov C,A
  invoke(Lallocate_cell)
  mov R,C
  mov A,C
  system(js_stack_copy)
  mov A,R
  leave

// The stack property. Reading the header runs no code of the script.
// In: A = raw error, C = its raw stack record or 0
// Out: A = string or undefined
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lstack_text:
  jz(C,Lreturn_no_stack)
  ld(B,C,STACK_TEXT)
  jz(B,1f)
  mov A,B
  ret
Lreturn_no_stack:
  imm(A,Tag)
  ret
1:
  entry
  keep(A,C)
  ld(D,S,STACK_HOST)
  tagged B,1
  cmp D,B
  ls 3f
  // The function of the host makes it. Until then it is undefined.
  imm(B,Tag)
  st(B,C,STACK_TEXT)
  mov E,A
  imm(A,ObjTag)
  bits(E,A)
  mov R,D
  keep(D,B)
  keep(E,E)
  mov A,C
  invoke(Lstack_sites)
  keep(A,A)
  imm(A,2)
  mov B,SP
  mov D,SP
  plus(D,32)
  invoke(Ldispatch)
  plus(SP,48)
  take(D,C)
  st(A,C,STACK_TEXT)
  leave
3:
  ld(R,A,DOM_NAME)
  ld(B,A,DOM_MESSAGE)
  ld(C,A,OBJ_KIND)
  cmp C,DomException
  eq 4f
  tag_object B,A
  mov C,B
  addr(B,Lname_key)
  addr(D,Lerror_type)
  invoke(Lstack_field)
  mov R,A
  ld(C,SP,0)
  tag_object A,C
  mov C,A
  addr(B,Lmessage_key)
  addr(D,Lempty)
  invoke(Lstack_field)
  jump 5f
4:
  mov A,B
  invoke(Lflatten)
5:
  mov B,A
  mov C,B
  untag C
  byte(c,C,0)
  jz(C,2f)
  mov C,R
  untag C
  byte(c,C,0)
  jz(C,21f)
  keep(A,A)
  mov B,R
  addr(A,Lerror_sep)
  imm(C,StrTag)
  bits(A,C)
  imm(C,43)
  invoke(Lbinary)
  mov B,A
  take(A,C)
  imm(C,43)
  invoke(Lbinary)
21:
  mov R,A
2:
  ld(B,SP,8)
  invoke(Lstack_lines)
  mov B,R
  imm(C,43)
  invoke(Lbinary)
  invoke(Lflatten)
  take(D,C)
  st(A,C,STACK_TEXT)
  leave

// Read a data property that has a string.
// In: B = raw key, C = tagged object, D = raw text if there is none
// Out: A = flat string
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lstack_field:
  entry
  mov R,D
  imm(D,StrTag)
  bits(B,D)
  bits(R,D)
  imm(D,ObjTag)
  cmp C,D
  lo 1f
  if_proxy C,F,G,1f
  invoke(Lfind_property)
  jz(D,1f)
  ld(A,D,PROP_FLAGS)
  mask(A,ACCESSOR)
  jnz(A,1f)
  ld(A,D,PROP_VALUE)
  imm(B,StrTag)
  cmp A,B
  lo 1f
  imm(B,ArrTag)
  cmp A,B
  hs 1f
  invoke(Lflatten)
  leave
1:
  mov A,R
  leave

// In: B = raw stack record
// Out: A = string with a line for each frame
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lstack_lines:
  entry
  keep(B,B)
  imm(C,0)
  imm(D,0)
  mov A,S
  system(js_stack_text)
  mov R,A
  mov B,A
  plus(B,1)
  // A smaller block would stay in the linear heap for good.
  cmp B,32
  hs 1f
  imm(B,32)
1:
  invoke(Lreserve)
  mov D,R
  plus(D,1)
  take(B,A)
  mov R,C
  mov A,S
  system(js_stack_text)
  imm(A,StrTag)
  bits(A,R)
  leave

// Find the error whose stack a value has or inherits.
// In: A = value
// Out: C = raw error or 0, D = its stack property or 0
// Clobbers: A, B, E, F, G, H, T
// Preserves: P, K, J, S, R
Lstack_owner:
  entry
9:
  imm(C,ObjTag)
  cmp A,C
  lo 2f
  mov C,A
  if_proxy C,F,G,1f
  string_key Lstack_key
  invoke(Lfind_property)
  jz(D,2f)
  ld(A,D,PROP_VALUE)
  tagged B,StackGet
  cmp A,B
  ne 2f
  mov C,E
  untag C
  leave
1:
  ld(A,F,48)
  jump 9b
2:
  imm(C,0)
  imm(D,0)
  leave

// Turn the own stack of an error into a data property.
// In: C = raw object, D = its property
// Clobbers: A, E, F, G, H, T
// Preserves: B, C, D, P, K, J, S, R
Lown_stack:
  ld(E,D,PROP_VALUE)
  tagged F,StackGet
  cmp E,F
  eq 1f
  ret
1:
  entry
  keep(B,C)
  keep(D,D)
  mov A,C
  ld(C,A,ERROR_FRAME)
  invoke(Lstack_text)
  ld(D,SP,0)
  invoke(Lstack_store)
  take(D,E)
  take(B,C)
  leave

// In: A = value, D = own stack of an error
// Clobbers: E, F
// Preserves: A, B, C, D, G, H, T, P, K, J, S, R
Lstack_store:
  st(A,D,PROP_VALUE)
  imm(E,Tag)
  st(E,D,PROP_SETTER)
  // Object.freeze has cleared CONFIG.
  ld(E,D,PROP_FLAGS)
  mask(E,CONFIG)
  jz(E,1f)
  bits(E,WRITABLE)
1:
  st(E,D,PROP_FLAGS)
  forget_descriptors E,F
  ret

// In: A = receiver, C = id, D = function, followed by F arguments
Lstack_native:
  cmp C,HostStack
  eq Lhost_stack
  cmp C,StackGet
  ne 1f
  invoke(Lstack_owner)
  mov A,C
  jz(C,Lstack_none)
  ld(C,A,ERROR_FRAME)
  invoke(Lstack_text)
  jump Ldispatch_done
1:
  // Set it. An object that inherits the property gets its own.
  jz(F,Lstack_none)
  ld(B,D,-16)
  keep(A,B)
  invoke(Lstack_owner)
  take(A,B)
  jz(C,2f)
  imm(E,ObjTag)
  bits(E,C)
  cmp A,E
  ne 2f
  ld(E,D,PROP_FLAGS)
  mask(E,CONFIG)
  jz(E,Lthrow_type_error)
  mov A,B
  invoke(Lstack_store)
  jump Lstack_none
2:
  mov C,A
  mov A,B
  string_key Lstack_key
  invoke(Lcreate_data_property)
Lstack_none:
  imm(A,Tag)
  jump Ldispatch_done

// __ljsStack, see lightjs.h.
// In: D = function, followed by F arguments
Lhost_stack:
  imm(A,Tag)
  imm(B,Tag)
  imm(C,Tag)
  jz(F,2f)
  ld(A,D,-16)
  cmp F,2
  lo 2f
  ld(B,D,-32)
  eq 2f
  ld(C,D,-48)
2:
  tagged E,1
  cmp A,E
  eq 1f
  invoke(Lcallable)
  ne 3f
1:
  st(A,S,STACK_HOST)
  mov D,SP
  literal Tag+Error
  mov C,A
  string_key Lproto_key
  invoke(Llookup)
  string_key Lstack_key
  mov D,SP
  keep(A,B)
  keep(B,A)
  imm(C,RefDelete)
  imm(F,2)
  invoke(Lreflect)
  jump Lstack_none
3:
  keep(A,C)
  mov A,B
  imm(B,Tag)
  cmp A,B
  lo 4f
  imm(A,0x4069000000000000)  // STACK_LIMIT
4:
  invoke(Lstack_count)
  take(A,C)
  imm(D,Tag)
  cmp A,D
  eq 5f
  mov D,B
  invoke(Lerror_object)
  ne Lstack_none
  mov B,D
  ld(A,A,ERROR_FRAME)
  jnz(A,7f)
  jump Lstack_none
5:
  // The current stack, from the caller of the function C on.
  imm(D,FnTag)
  cmp C,D
  lo 6f
  untag C
  ld(D,C,8)
  jump 61f
6:
  imm(D,0)
61:
  keep(B,B)
  invoke(Lstack_capture)
  take(B,D)
7:
  invoke(Lstack_sites_limit)
  jump Ldispatch_done

// In: A = raw stack record, B = largest number of frames
// Out: A = array of [name, file, line, column, flags]
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
#define SITE_PLACE 48  // room for struct place
Lstack_sites:
  imm(B,STACK_LIMIT)
Lstack_sites_limit:
  entry
  keep(P,K)
  mov R,A
  ld(C,R,0)
  cmp B,C
  ls 1f
  mov B,C
1:
  invoke(Lstack_array)
  mov P,C
  minus(SP,SITE_PLACE)
  imm(K,0)
2:
  ld(A,P,ARR_LENGTH)
  cmp K,A
  hs 4f
  mov D,SP
  mov C,K
  mov B,R
  mov A,S
  system(js_stack_place)
  imm(B,5)
  invoke(Lstack_array)
  mov D,K
  shlq(D,3)
  ld(E,P,ARR_ELEMENTS)
  plus(D,E)
  st(A,D,0)
  ld(E,C,ARR_ELEMENTS)
  ld(A,SP,0)
  imm(D,StrTag)
  bits(A,D)
  st(A,E,0)
  keep(E,E)
  ld(A,SP,24)
  invoke(Lstack_file)
  imm(D,StrTag)
  bits(A,D)
  ld(E,SP,0)
  st(A,E,8)
  take(E,D)
  .irp field,16,24,32
    ld(A,SP,\field)
    invoke(Llength_number_value)
    st(A,E,\field)
  .endr
  plus(K,1)
  jump 2b
4:
  plus(SP,SITE_PLACE)
  tag_array A,P
  take(P,K)
  leave

// In: B = length, up to STACK_LIMIT
// Out: A = array with undefined, C = its address
// Clobbers: D, E
// Preserves: B, F, G, H, T, P, K, J, S, R
Lstack_array:
  entry
  mov C,B
  shlq(C,3)
  plus(C,ARR_HEADER+8)
  invoke(Lallocate_cell)
  mov D,C
  plus(D,ARR_HEADER)
  st(D,C,ARR_ELEMENTS)
  st(B,C,ARR_LENGTH)
  st(B,C,ARR_CAPACITY)
  imm(E,0)
  st(E,C,ARR_BACKING)
  mov E,B
  imm(A,Tag)
1:
  jz(E,2f)
  minus(E,1)
  st(A,D,0)
  plus(D,8)
  jump 1b
2:
  tag_array A,C
  leave

// The name of a source can go away.
// In: A = C string outside of the heap
// Out: A = raw copy
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lstack_file:
  entry
  mov R,A
  system(strlen)
  plus(A,1)
  keep(A,A)
  mov B,A
  // A smaller block would stay in the linear heap for good.
  cmp B,32
  hs 1f
  imm(B,32)
1:
  invoke(Lreserve)
  mov A,C
  take(C,D)
  mov B,R
  system(memcpy)
  leave

// Give a new SyntaxError the place in its source as the first frame.
// In: A = tagged error
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: A, P, K, J, S, R
Lstack_syntax:
  entry
  keep(A,A)
  minus(SP,SITE_PLACE)
  mov B,SP
  mov A,S
  system(js_stack_syntax)
  jz(A,3f)
  ld(R,SP,SITE_PLACE)
  untag R
  ld(R,R,ERROR_FRAME)
  jz(R,3f)
  ld(A,SP,8)
  invoke(Lstack_file)
  st(A,SP,8)
  ld(C,R,0)
  shlq(C,4)
  plus(C,STACK_PAIRS+32)
  invoke(Lallocate_cell)
  ld(A,SP,8)
  plus(A,1)
  st(A,C,STACK_PAIRS)
  ld(A,SP,24)
  st(A,C,STACK_PAIRS+8)
  ld(D,SP,SITE_PLACE)
  untag D
  st(C,D,ERROR_FRAME)
  ld(D,R,0)
  mov A,D
  plus(A,1)
  st(A,C,0)
  imm(A,0)
  st(A,C,STACK_TEXT)
  // One pair more than the count
  shlq(D,1)
  plus(D,2)
1:
  ld(A,R,STACK_PAIRS)
  st(A,C,STACK_PAIRS+16)
  plus(R,8)
  plus(C,8)
  minus(D,1)
  jnz(D,1b)
3:
  plus(SP,SITE_PLACE)
  take(A,B)
  leave
