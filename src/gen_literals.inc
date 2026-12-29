// Evaluate top to bottom. The runtime applies the function/receiver
// pairs from the nearest decorator out.
Lgen_decorators:
  entry
  mov R,A
1:
  invoke(Lgen_temp)
  mov B,A
  mov A,R
  invoke(Lgen_callee)
  invoke(Lgen_temp)
  mov B,A
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  ld(R,R,AST_NEXT)
  jnz(R,1b)
  leave

// Decorate the class or a member whose value is in the accumulator.
// B = class register, C = kind, D = first decorator register, E = the
// register after the last one.
Lgen_decorate:
  minus(E,D)
  // Five bits for the member kind and eleven for the pair count.
  cmp E,4094
  hi Lcompile_limit
  shlq(E,4)
  bits(C,E)
// B = class register, C = member kind, D = key register.
Lgen_member:
  entry
  imm(A,OP_ClassMember)
  invoke(Lgen_op_reg)
  imm(A,-1)
  minus(A,D)
  st16(a,J,0)
  st16(c,J,2)
  plus(J,4)
  leave

// Decorators run after all keys were evaluated: first on methods and
// accessors, then on fields, and in both groups on static members first.
// In: A = member list with evaluated keys, B = class register
Lgen_decorate_members:
  entry
  keep(A,B)
  imm(B,0)
  keep(B,B)
1:
  ld(R,SP,16)
2:
  jz(R,4f)
  // D = decorators, then the registers of the key and the value.
  ld(D,R,AST_D)
  jz(D,3f)
  ld(C,R,AST_C)
  imm(B,1)
  cmp C,8
  lo 21f
  imm(B,0)
21:
  mov E,C
  mask(E,7)
  cmp E,3
  ne 22f
  plus(B,2)
22:
  ld(E,SP,0)
  cmp B,E
  ne 3f
  ld(B,R,AST_A)
  imm(A,OP_Ldar)
  invoke(Lgen_op_reg)
  ld(B,SP,24)
  plus(B,2)
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  ld(B,R,AST_A)
  plus(B,1)
  imm(A,OP_Ldar)
  invoke(Lgen_op_reg)
  ld(B,SP,24)
  ld(E,R,AST_A)
  invoke(Lgen_decorate)
  ld(B,R,AST_A)
  plus(B,1)
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
3:
  ld(R,R,AST_NEXT)
  jump 2b
4:
  ld(B,SP,0)
  plus(B,1)
  st(B,SP,0)
  cmp B,4
  ne 1b
  take(B,C)
  // Then define all members in source order.
  ld(R,SP,0)
5:
  jz(R,6f)
  ld(B,R,AST_A)
  plus(B,1)
  imm(A,OP_Ldar)
  invoke(Lgen_op_reg)
  ld(B,SP,8)
  ld(C,R,AST_C)
  ld(D,R,AST_A)
  invoke(Lgen_member)
  ld(R,R,AST_NEXT)
  jump 5b
6:
  take(A,B)
  leave

// Keep the constructor, prototype and member key in consecutive registers.
Lgen_class:
  ld(A,S,PARSE_FN)
  ld(B,A,FUNC_FLAGS)
  keep(A,B)
  ld(A,S,GEN_TEMP)
  keep(A,R)
  invoke(Lgen_temp)
  invoke(Lgen_temp)
  invoke(Lgen_temp)
  ld(A,R,AST_CLASS_DECORATORS)
  jz(A,9f)
  invoke(Lgen_decorators)
9:
  ld(A,SP,16)
  ld(B,SP,24)
  mov C,B
  mask(C,FUNC_FLAG_STRICT)
  jnz(C,10f)
  bits(B,FUNC_FLAG_CLASS_CONTEXT)
  bits(B,FUNC_FLAG_STRICT)
  st(B,A,FUNC_FLAGS)
10:
  ld(A,R,AST_CLASS_PRIVATE)
  imm(B,0)
  invoke(Lgen_iteration)
  ld(A,R,AST_C)
  jz(A,1f)
  imm(B,3)
  invoke(Lgen_iteration)
  tagged A,ArrayHole
  invoke(Lgen_load_const)
  ld(A,R,AST_C)
  invoke(Lgen_store_var)
1:
  ld(A,R,AST_A)
  invoke(Lgen_closure)
  ld(B,SP,0)
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  gen_op OP_ClassStart
  plus(B,1)
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  ld(A,R,AST_CLASS_HERITAGE)
  jz(A,11f)
  invoke(Lgen_expr)
  ld(B,R,AST_CLASS_HERITAGE)
  gen_at B
  ld(B,SP,0)
  mov D,B
  plus(D,1)
  imm(C,16)
  invoke(Lgen_member)
11:
  // One fresh symbol per private name, shared by every instance.
  keep(R,R)
  ld(R,R,AST_CLASS_PRIVATE)
12:
  jz(R,13f)
  ld(A,R,VAR_NAME)
  ld(A,A,NAME_KEY)
  imm(B,StrTag)
  bits(A,B)
  invoke(Lgen_load_const)
  gen_op OP_PrivateBrand
  mov A,R
  invoke(Lgen_store_var)
  ld(R,R,VAR_NEXT)
  jump 12b
13:
  take(R,A)
  ld(A,R,AST_B)
  keep(A,A)
  ld(R,R,AST_B)
  // Any decorated member delays the definition of all of them.
14:
  jz(A,15f)
  ld(B,A,AST_D)
  jnz(B,15f)
  ld(A,A,AST_NEXT)
  jump 14b
15:
  st(A,SP,8)
2:
  jz(R,6f)
  ld(A,R,AST_D)
  jz(A,21f)
  ld(B,S,GEN_TEMP)
  st(B,R,AST_D)
  invoke(Lgen_decorators)
21:
  ld(A,R,AST_A)
  ld32(b,R,AST_KIND)
  cmp B,AST_COMPUTED
  ne 3f
  invoke(Lgen_expr)
  gen_at R
  ld(B,SP,16)
  imm(A,OP_KeyPrimitive)
  invoke(Lgen_op_reg)
  jump 4f
3:
  invoke(Lgen_load_const)
4:
  ld(B,SP,16)
  plus(B,2)
  ld(D,SP,8)
  jz(D,41f)
  invoke(Lgen_temp)
  st(A,R,AST_A)
  mov B,A
41:
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  ld(A,R,AST_B)
  invoke(Lgen_expr)
  ld(D,SP,8)
  jz(D,42f)
  invoke(Lgen_temp)
  mov B,A
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  jump 5f
42:
  ld(B,SP,16)
  mov D,B
  plus(D,2)
  ld(C,R,AST_C)
  invoke(Lgen_member)
5:
  ld(R,R,AST_NEXT)
  jump 2b
6:
  take(A,D)
  ld(B,SP,0)
  jz(D,61f)
  invoke(Lgen_decorate_members)
61:
  ld(B,SP,0)
  ld(R,SP,8)
  imm(A,OP_Ldar)
  invoke(Lgen_op_reg)
  // The inner name and the static elements see the replaced class.
  ld(A,R,AST_CLASS_DECORATORS)
  jz(A,63f)
  mov D,B
  plus(D,3)
  mov E,D
62:
  plus(E,2)
  ld(A,A,AST_NEXT)
  jnz(A,62b)
  imm(C,16)
  invoke(Lgen_decorate)
63:
  ld(A,R,AST_C)
  jz(A,7f)
  invoke(Lgen_store_var)
7:
  gen_at R
  ld(B,SP,0)
  imm(A,OP_ClassFinish)
  invoke(Lgen_op_reg)
  take(A,B)
  st(A,S,GEN_TEMP)
  take(A,B)
  invoke(Lgen_restore_flags)
  leave

// In: A = text of a literal
// Out: A = constant
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lgen_string:
#ifdef __aarch64__
  // Eval code can have a text before the same name. The caches of layouts
  // know only the address of the name.
  and B,A,0xffffffffffff
  ldr C,[S,HEAP_START]
  cbz C,1f
  cmp B,C
  lo 1f
  keep(A,x30)
  bl Lfind_name
  take(A,x30)
  cbz D,1f
  mov A,StrTag
  orr A,A,D
1:
#endif
  // One character shares its text with those of the runtime.
  mov B,A
  untag B
  ld(C,B,STR_COUNTS)
  shrq(C,32)
  cmp C,1
  ne 1f
  byte(c,B,0)
  cmp C,196
  hs 1f
  byte(d,B,1)
  jz(D,2f)
  mask(C,3)
  shlq(C,6)
  mask(D,63)
  bits(C,D)
2:
  addr(A,Lbyte_strings)
  shlq(C,CHAR_SHIFT)
  plus(A,C)
  imm(B,StrTag)
  bits(A,B)
1:
  ret

// Encode literal arrays in a single constant. A child array points to
// another payload, so every execution still creates a fresh object.
Lgen_array_payload:
  entry
  check_stack 0,Lcompile_limit
  mov R,A
  ld(A,R,AST_B)
  cmp A,0
  negv 9f
  shlq(A,3)
  plus(A,16)
  invoke(Lgen_heap)
  addr(B,Lclone_array)
  st(B,A,0)
  ld(B,R,AST_B)
  st(B,A,8)
  mov D,A
  plus(D,16)
  ld(R,R,AST_A)
1:
  jz(R,8f)
  ld32(b,R,AST_KIND)
  cmp B,AST_STRING
  hi 2f
  ld(B,R,AST_A)
  ne 11f
  keep(A,D)
  mov A,B
  invoke(Lgen_string)
  mov B,A
  take(A,D)
11:
  st(B,D,0)
  plus(D,8)
  ld(R,R,AST_NEXT)
  jump 1b
2:
  cmp B,AST_ARRAY
  ne 3f
  ld(B,R,AST_B)
  cmp B,1
  ne 21f
  ld(B,R,AST_A)
  ld32(b,B,AST_KIND)
  cmp B,AST_ARRAY
  eq 9f
21:
  keep(A,D)
  mov A,R
  invoke(Lgen_array_payload)
  mov B,A
  take(A,D)
  jz(B,9f)
  addr(C,Larray_clone_tree)
  st(C,A,0)
  imm(C,ArrTag)
  bits(B,C)
  jump 11b
3:
  cmp B,AST_HOLE
  ne 4f
  tagged B,ArrayHole
  jump 11b
4:
  cmp B,AST_NULL
  ne 5f
  tagged B,1
  jump 11b
5:
  cmp B,AST_TRUE
  ne 6f
  tagged B,3
  jump 11b
6:
  cmp B,AST_FALSE
  ne 9f
  tagged B,2
  jump 11b
9:
  imm(A,0)
8:
  leave

Lgen_array:
  // Emit a run of singleton arrays in one instruction.
  imm(C,0)
1:
  ld(A,R,AST_B)
  cmp A,1
  ne 2f
  ld(A,R,AST_A)
  ld32(b,A,AST_KIND)
  cmp B,AST_ARRAY
  ne 2f
  mov R,A
  plus(C,1)
  jump 1b
2:
  jz(C,3f)
  keep(C,C)
  mov A,R
  invoke(Lgen_expr)
  gen_op OP_WrapArray
  take(A,B)
  st32(a,J,0)
  plus(J,4)
  leave
3:
  ld(B,S,HEAP)
  keep(B,B)
  imm(A,0)
  ld(C,S,GEN_NCONSTS)
  imm(D,SHORT_CONSTS)
  cmp C,D
  hs 4f
  mov A,R
  invoke(Lgen_array_payload)
4:
  take(B,C)
  jz(A,1f)
  invoke(Lgen_const)
  imm(A,OP_CloneArray)
  invoke(Lgen_op_u16)
  leave
1:
  // Discard partial payloads. Expressions must run in source order.
  ld(C,S,EVAL_BLOCK)
  jnz(C,11f)
  st(B,S,HEAP)
11:
  ld(A,S,GEN_TEMP)
  keep(A,A)
  ld(B,R,AST_B)
  cmp B,0
  negv 2f
  // A suspended frame keeps its registers. Append a long list instead.
  cmp B,64
  ls 12f
  ld(C,S,PARSE_FN)
  ld(C,C,FUNC_FLAGS)
  imm(D,FUNC_FLAG_GENERATOR+FUNC_FLAG_ASYNC)
  mask(C,D)
  jnz(C,2f)
12:
  plus(B,A)
  cmp B,MAX_REGISTERS
  lo 3f
2:
  ld(A,R,AST_A)
  invoke(Lgen_spread_array)
  take(A,B)
  st(A,S,GEN_TEMP)
  leave
3:
  take(A,B)
  ld(A,R,AST_A)
  ld(B,R,AST_B)
  invoke(Lgen_exact_array)
  leave

// Build an array from expressions and holes that first go to registers.
// In: A = first element, B = number of elements, all without spread
// Clobbers: A, B, C, D, E, F, G, H, T
// Preserves: P, K, S, R, GEN_TEMP
Lgen_exact_array:
  entry
  mov R,A
  ld(A,S,GEN_TEMP)
  keep(A,B)
1:
  jz(R,4f)
  ld32(b,R,AST_KIND)
  cmp B,AST_HOLE
  ne 2f
  tagged A,ArrayHole
  invoke(Lgen_load_const)
  jump 3f
2:
  mov A,R
  invoke(Lgen_expr)
3:
  invoke(Lgen_temp)
  mov B,A
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  ld(R,R,AST_NEXT)
  jump 1b
4:
  ld(B,SP,0)
  imm(A,OP_Array)
  invoke(Lgen_op_reg)
  take(A,B)
  st(A,S,GEN_TEMP)
  st16(b,J,0)
  plus(J,2)
  leave

// Name the functions of a literal now, so that they are plain data
// properties. A method that can read super still needs its home object.
// In: R = AST_OBJECT
// Clobbers: A, B, C, D, E
// Preserves: F, G, H, T, P, K, J, S, R
Lgen_literal_names:
  ld(A,R,AST_A)
1:
  jz(A,9f)
  ld(B,A,AST_C)
  cmp B,OwnNamed
  ne 2f
  ld32(b,A,AST_KIND)
  cmp B,AST_COMPUTED
  eq 2f
  ld(D,A,AST_A)
  mov B,D
  shrq(B,48)
  imm(C,StrTag>>48&65535)
  cmp B,C
  ne 2f
  ld(B,A,AST_B)
  ld32(c,B,AST_KIND)
  cmp C,AST_FUNCTION
  ne 2f
  ld(B,B,AST_A)
  ld(C,B,FUNC_FLAGS)
  mov E,C
  mask(E,FUNC_FLAG_METHOD)
  jz(E,11f)
  imm32 E,(FUNC_FLAG_SUPER+FUNC_FLAG_SUPER_ARROW)
  mask(C,E)
  jnz(C,2f)
11:
  untag D
  st(D,A,AST_D)
  mov C,A
  plus(C,AST_D)
  st(C,B,FUNC_NAME)
  imm(C,0)
  st(C,A,AST_C)
2:
  ld(A,A,AST_NEXT)
  jump 1b
9:
  ret

// Count the leading plain data properties with distinct names. They can become
// the fields of a layout.
// In: A = first property or 0
// Out: E = count, at most LITERAL_FIELDS, D = next property or 0
// Clobbers: B, C, F, G, H
// Preserves: A, T, P, K, J, S, R
#define LITERAL_FIELDS 16
// Stores with a cache after each spread. A cache takes far more room.
#define FIELD_STORES 16
Lgen_count_names:
  imm(E,0)
  mov D,A
1:
  jz(D,5f)
  cmp E,LITERAL_FIELDS
  hs 5f
  // A pattern has -1 for a name with a default.
  ld(C,D,AST_C)
  plus(C,1)
  cmp C,1
  hi 5f
  ld(B,D,AST_A)
  mov G,B
  shrq(G,48)
  imm(H,StrTag>>48&65535)
  cmp G,H
  ne 5f
  untag B
  // A name that starts with a digit can be an index.
  byte(b,B,0)
  minus(B,48)
  cmp B,10
  lo 5f
  mov F,A
2:
  cmp F,D
  eq 4f
  ld(G,F,AST_A)
  ld(H,D,AST_A)
  untag G
  untag H
3:
  byte(b,G,0)
  byte(c,H,0)
  cmp B,C
  ne 31f
  plus(G,1)
  plus(H,1)
  jnz(B,3b)
  jump 5f
31:
  ld(F,F,AST_NEXT)
  jump 2b
4:
  plus(E,1)
  ld(D,D,AST_NEXT)
  jump 1b
5:
  ret

// Make a layout of the names of properties: 0, the bytes of the names, the
// names.
// In: A = first property, E = count
// Out: A = record, B = bytes of the names
// Clobbers: C, D, E, F, G, H
// Preserves: T, P, K, J, S, R
Lgen_name_record:
  entry
  keep(A,E)
  mov A,E
  shlq(A,3)
  plus(A,16)
  invoke(Lgen_heap)
  take(D,E)
  mov B,E
  shlq(B,3)
  st(B,A,8)
  mov F,A
  plus(F,16)
1:
  jz(E,2f)
  ld(C,D,AST_A)
  untag C
  st(C,F,0)
  plus(F,8)
  ld(D,D,AST_NEXT)
  minus(E,1)
  jump 1b
2:
  leave

#ifdef __aarch64__
// Emit CopyFields and the constant with the names of its site.
// In: A = first property with a name, E = count, C = flags,
//     fewer than SHORT_CONSTS constants
// Clobbers: A, B, C, D, E, F, G, H
// Preserves: T, P, K, J (advanced), S, R
Lgen_copy_fields:
  entry
  mov R,C
  bl Lgen_name_record
  add A,A,8
  bl Lgen_const
  mov A,OP_CopyFields
  bl Lgen_op_u16
  strh w23,[J],2
  mov B,IC_COPY-4
1:
  str wzr,[J],4
  subs B,B,4
  ne 1b
  leave

// The number of computed keys in the rest of a literal.
// In: A = property or 0
// Out: C = count. Clobbers: A, B
Lgen_count_computed:
  mov C,0
1:
  cbz A,2f
  ldr wb,[A,AST_KIND]
  cmp wb,AST_COMPUTED
  cinc C,C,EQ
  ldr A,[A,AST_NEXT]
  b 1b
2:
  ret
#endif

#ifdef __aarch64__
// The room for the fields of a literal with accessors.
// In: A = first property
// Out: D = capacity in bytes, or 0 for many or without an accessor before the
//      first computed key
// Clobbers: A, B, C, E, x9 and flags
Lgen_accessor_bytes:
  mov D,0
  mov E,0
  mov C,0
1:
  cbz A,3f
  ldr wb,[A,AST_KIND]
  cmp wb,AST_COMPUTED
  eq 3f
  ldr B,[A,AST_C]
  cmp B,OwnSpread
  eq 3f
  mov x9,OwnGet
  cmp B,OwnSet
  ccmp C,x9,0,EQ
  mov C,B
  // The setter has a place behind the getter.
  eq 2f
  add D,D,8
  sub B,B,OwnGet
  cmp B,OwnSet-OwnGet
  hi 2f
  add D,D,8
  mov E,D
2:
  ldr A,[A,AST_NEXT]
  b 1b
3:
  mov B,D
  mov D,0
  cbz E,5f
  // A tree doubles its capacity, so it is a power of two.
  mov C,SHAPE_FIELDS*4
4:
  cmp C,MAX_SHAPE_FIELDS*8
  hi 5f
  mov D,C
  lsl C,C,1
  cmp D,B
  lo 4b
  ret
5:
  mov D,0
  ret
#endif

Lgen_object:
  invoke(Lgen_literal_names)
  ld(A,S,GEN_TEMP)
  keep(A,A)
  ld(A,R,AST_A)
  invoke(Lgen_count_names)
5:
  // A shape needs a constant with a 16-bit index.
  ld(C,S,GEN_NCONSTS)
  imm(D,SHORT_CONSTS)
  cmp C,D
  lo 51f
  imm(E,0)
  keep(E,D)
  gen_op OP_Object
  jump 7f
51:
  // [SP,0] = fields left, [SP,8] = offset of the next field.
  imm(D,32)
  keep(E,D)
  jnz(E,6f)
  ld(A,R,AST_A)
  jz(A,6f)
#ifdef __aarch64__
  ldr B,[A,AST_C]
  cmp B,OwnSpread
  eq Lgen_object_copy
#endif
  gen_op OP_Object
  jump 7f
6:
  ld(E,SP,0)
  ld(A,R,AST_A)
  invoke(Lgen_name_record)
#ifdef __aarch64__
  // Runs of the same eval code share the shape of a literal, so its caches
  // stay valid and objects can add fields. The site is part of the key,
  // because each site learns its own capacity.
  ldr C,[S,EVAL_BLOCK]
  cbz C,68f
  ldr C,[S,ARENA]
  sub C,J,C
  mov D,C
  ldr G,[S,HEAP_START]
  add T,S,COMPACT_SIZE
  sub G,G,T
  mov E,0
64:
  cmp E,B
  hs 65f
  add F,A,E
  ldr F,[F,16]
  sub H,F,T
  cmp H,G
  lo 61f
  // A quoted key is not a name yet.
  stp B,F,[sp,-16]!
  mov B,F
  bl Lintern_key
  mov F,B
  ldr B,[sp],16
  cbz F,68f
  add G,A,E
  str F,[G,16]
  ldr G,[S,HEAP_START]
  add T,S,COMPACT_SIZE
  sub G,G,T
61:
  add D,D,D,lsl 5
  eor D,D,F
  add E,E,8
  b 64b
65:
  eor D,D,D,lsr 15
  ldr x10,[S,NAME_AREA]
  mov x12,D
  mov x13,SITE_FIRST-1
  mov x14,x10
62:
  mov x9,SITE_PROBES
63:
  and D,D,x13
  add T,x14,D,lsl 3
  add x11,D,1
  ldr D,[T]
  cbz D,67f
  ldur F,[D,-16]
  cmp F,C
  ne 60f
  sub D,D,8
  mov E,B
66:
  add F,A,E
  ldr F,[F,8]
  add G,D,E
  ldr G,[G,8]
  cmp F,G
  ne 60f
  subs E,E,8
  b.PL 66b
  mov A,D
  b 68f
60:
  mov D,x11
  subs x9,x9,1
  ne 63b
  mov D,x12
  add x14,x14,x13,lsl 3
  add x14,x14,8
  add x13,x13,x13
  add x13,x13,1
  cmp x13,SITE_SHAPES
  lo 62b
  b 68f
67:
  add H,x10,NAME_AREA_NEXT
  ldr D,[H]
  add D,D,15
  and D,D,-8
  add F,D,B
  add F,F,16
  ldr G,[S,HEAP_START]
  cmp F,G
  hi 68f
  str F,[H]
  str C,[D,-8]
  add E,D,8
  str E,[T]
  mov E,B
  str xzr,[D]
69:
  add F,A,E
  ldr F,[F,8]
  add G,D,E
  str F,[G,8]
  subs E,E,8
  b.PL 69b
  mov A,D
68:
  // The first object already gets the room that later ones learn to have.
  ldr C,[A]
  cbnz C,62f
  stp A,B,[sp,-16]!
  ldr A,[R,AST_A]
  bl Lgen_accessor_bytes
  ldp A,B,[sp],16
  str D,[A]
62:
#endif
  plus(A,8)
  imm(D,SHAPE_TAG)
  jnz(B,63f)
  imm(D,EMPTY_KIND)
63:
  bits(A,D)
  invoke(Lgen_const)
  imm(A,OP_NewObject)
  invoke(Lgen_op_u16)
7:
  ld(A,R,AST_A)
  jz(A,Lgen_object_done)
  invoke(Lgen_temp)
  keep(A,A)
  mov B,A
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  keep(R,R)
  ld(R,R,AST_A)
#ifdef __aarch64__
  jump Lgen_object_next
// Copy the source of a leading spread into a new object that also has the
// fields for the names that follow.
Lgen_object_copy:
  ldr A,[A,AST_B]
  bl Lgen_expr
  ldr A,[R,AST_A]
  ldr A,[A,AST_NEXT]
  keep(A,A)
  bl Lgen_count_names
  ldr A,[SP]
  bl Lgen_count_computed
  lsl C,C,1
  take(A,B)
  bl Lgen_copy_fields
  bl Lgen_temp
  keep(A,A)
  mov B,A
  mov A,OP_Star
  bl Lgen_op_reg
  keep(R,R)
  ldr R,[R,AST_A]
  mov C,-FIELD_STORES
  str C,[SP,40]
  jump Lgen_object_step
#endif
Lgen_object_next:
  ld32(b,R,AST_KIND)
  cmp B,AST_COMPUTED
  ne 10f
  ld(A,R,AST_A)
  invoke(Lgen_expr)
  gen_at R
  ld(B,SP,16)
  imm(A,OP_KeyPrimitive)
  invoke(Lgen_op_reg)
  invoke(Lgen_temp)
  mov B,A
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
  ld(A,R,AST_B)
  invoke(Lgen_expr)
  ld(B,SP,16)
  imm(A,OP_DefineKeyed)
  invoke(Lgen_op_reg)
  ld(B,S,GEN_TEMP)
  minus(B,1)
  st(B,S,GEN_TEMP)
  imm(A,-1)
  minus(A,B)
  st16(a,J,0)
  ld(C,R,AST_C)
  jnz(C,12f)
  imm(C,OwnData)
12:
  st16(c,J,2)
  plus(J,4)
  jump 8f
10:
  ld(A,R,AST_B)
  invoke(Lgen_expr)
  ld(B,SP,16)
  ld(C,SP,32)
  jz(C,11f)
  minus(C,1)
  st(C,SP,32)
  imm(A,OP_InitField)
  invoke(Lgen_op_reg)
  ld(C,SP,40)
  st16(c,J,0)
  plus(J,2)
  plus(C,8)
  st(C,SP,40)
  jump 8f
11:
  imm(A,OP_DefineNamed)
  ld(C,R,AST_C)
  jz(C,2f)
  cmp C,OwnSpread
  ne 111f
  gen_at R
  mov A,C
  invoke(Lgen_emit_binary)
  // The spread helper may have cloned the source's shape.
  ld(B,SP,16)
  imm(A,OP_Star)
  invoke(Lgen_op_reg)
#ifdef __aarch64__
  mov C,-FIELD_STORES
  str C,[SP,40]
#endif
  jump 8f
111:
  imm(A,OP_DefineOwn)
2:
  invoke(Lgen_op_reg)
  ld(A,R,AST_A)
  invoke(Lgen_const_any)
  cmp B,WIDE_START
  hs 3f
  st16(b,J,0)
  plus(J,2)
  ld(C,R,AST_C)
#ifdef __aarch64__
  cbnz C,4f
  // After a spread, stores differ by layout and get a cache.
  ldr C,[SP,40]
  tbz C,63,8f
  add C,C,1
  str C,[SP,40]
  mov C,OP_SetNamed
  sturh wc,[J,-6]
  mov C,IC_SET-4
21:
  str wzr,[J],4
  subs C,C,4
  ne 21b
  mov C,FIELD_STORE
  stur wc,[J,-8]
  jump 8f
4:
#else
  jz(C,8f)
#endif
  st16(c,J,0)
  plus(J,2)
  jump 8f
3:
  invoke(Lgen_wide_key)
  st16(a,J,2)
  st16(b,J,4)
  imm(A,OP_DefineKeyed)
  st16(a,J,0)
  ld(C,R,AST_C)
  jnz(C,4f)
  imm(C,OwnData)
4:
  st16(c,J,6)
  plus(J,8)
8:
Lgen_object_step:
  ld(R,R,AST_NEXT)
  jnz(R,Lgen_object_next)
  take(R,A)
  take(B,C)
  imm(A,OP_Ldar)
  invoke(Lgen_op_reg)
Lgen_object_done:
  take(A,B)
  take(A,B)
  st(A,S,GEN_TEMP)
  leave
