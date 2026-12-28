// Continue an expression after closing an inner group. Keep its actual
// lookahead until the parser consumes the saved primary.
.macro parse_continue parse
  cmp K,TOK_ARROW
  eq Lreject_arrow
  keep(A,K)
  ld(B,S,TOK_VALUE)
  keep(B,B)
  mov B,SP
  st(B,S,TOK_VALUE)
  imm(K,TOK_PRIMARY)
  invoke(\parse)
  plus(SP,32)
.endm

// In: K = first token
// Out: A = node, K = next token
// Clobbers: B, C, D, E, F, G, H, T, P, J
// Preserves: S, R
Lparse_primary:
  entry
  cmp K,TOK_PRIMARY
  ne 1f
  ld(B,S,TOK_VALUE)
  ld(A,B,16)
  ld(K,B,24)
  ld(B,B,0)
  st(B,S,TOK_VALUE)
  leave
1:
  cmp K,TOK_EOF
  eq Lcompile_reject
  cmp K,TOK_AWAIT
  eq Lcompile_reject
  cmp K,TOK_EXPORT
  eq Lcompile_reject
  cmp K,TOK_UNSUPPORTED
  eq Lcompile_reject
  cmp K,TOK_IMPORT
  ne Lparse_primary_super
  parse_node AST_IMPORT,40
  mov R,A
  invoke(Llex_next)
  cmp K,46
  ne 2f
  invoke(Llex_next)
  cmp K,TOK_NAME
  ne Lcompile_reject
  ld(A,S,TOK_START)
  mov C,P
  minus(C,A)
  cmp C,4
  ne 3f
  ld(B,S,MODULE_CURRENT)
  jz(B,Lreject_import_meta)
  ld(B,S,EVAL_SITE)
  jnz(B,Lreject_import_meta)
  addr(B,Lmeta_word)
  system(memcmp)
  jnz(A,Lcompile_reject)
  mov A,R
  jump Lparse_primary_consume
3:
  cmp C,5
  ne 4f
  addr(B,Ldefer_word)
  imm(D,2)
  jump 5f
4:
  cmp C,6
  ne Lcompile_reject
  addr(B,Lsource_word)
  imm(D,1)
5:
  shlq(D,48)
  st(D,R,AST_C)
  system(memcmp)
  jnz(A,Lcompile_reject)
  invoke(Llex_next)
2:
  cmp K,40
  ne Lreject_import
  invoke(Llex_next)
  cmp K,41
  eq Lreject_import_specifier
  cmp K,TOK_SPREAD
  eq Lcompile_reject
  cmp K,44
  eq Lcompile_reject
  invoke(Lparse_assign_in)
  st(A,R,AST_A)
  cmp K,44
  ne 6f
  invoke(Llex_next)
  cmp K,41
  eq 6f
  cmp K,TOK_SPREAD
  eq Lcompile_reject
  cmp K,44
  eq Lcompile_reject
  invoke(Lparse_assign_in)
  st(A,R,AST_B)
  cmp K,44
  ne 6f
  invoke(Llex_next)
6:
  cmp K,41
  ne Lcompile_reject
  invoke(Llex_next)
  mov A,R
  leave
Lparse_primary_super:
  cmp K,TOK_SUPER
  ne Lparse_primary_name
  ld(B,S,PARSE_FN)
  ld(C,B,FUNC_FLAGS)
  mov D,C
  mask(D,FUNC_FLAG_ARROW)
  jz(D,15f)
  bits(C,FUNC_FLAG_SUPER_ARROW)
  st(C,B,FUNC_FLAGS)
  imm32 E,(FUNC_FLAG_HAS_ARROW+FUNC_FLAG_SUPER_ARROW)
  invoke(Lparse_use_outer)
15:
  parse_node AST_SUPER_GET,32
  mov R,A
  imm(B,0)
  st(B,R,AST_B)
  invoke(Llex_next)
  cmp K,40
  ne 11f
  ld(B,S,PARSE_FN)
  ld(B,B,FUNC_FLAGS)
  mask(B,FUNC_FLAG_FIELD)
  jnz(B,Lreject_super)
  imm32 A,FUNC_FLAG_DERIVED
  invoke(Lparse_super_owner)
  imm(B,AST_SUPER_CALL)
  st32(b,R,AST_KIND)
  invoke(Llex_next)
  invoke(Lparse_arguments)
  jump 14f
11:
  imm(A,FUNC_FLAG_CLASS+FUNC_FLAG_METHOD)
  invoke(Lparse_super_owner)
  ld(B,S,PARSE_FN)
  ld(C,B,FUNC_FLAGS)
  mov D,C
  mask(D,FUNC_FLAG_ARROW)
  jnz(D,16f)
  bits(C,FUNC_FLAG_SUPER)
  st(C,B,FUNC_FLAGS)
16:
  cmp K,91
  ne 12f
  invoke(Llex_next)
  invoke(Lparse_expression_in)
  cmp K,93
  ne Lcompile_reject
  jump 13f
12:
  cmp K,46
  ne Lreject_super
  invoke(Llex_next)
  cmp K,TOK_NAME
  eq 121f
  cmp K,TOK_KEYWORD
  lo Lcompile_reject
121:
  parse_node AST_STRING,24
  ld(B,S,TOK_VALUE)
  ld(B,B,NAME_KEY)
  st(B,R,AST_B)
  imm(C,StrTag)
  bits(B,C)
  st(B,A,AST_A)
13:
  st(A,R,AST_A)
  mov A,R
  jump Lparse_primary_consume
14:
  st(A,R,AST_A)
  mov A,R
  leave
// In: A = flags, one of which the function that owns this must have, R = node
// Clobbers: B, C
// Preserves: A, D, E, F, G, H, T, P, K, J, S, R
Lparse_super_owner:
  ld(B,S,PARSE_FN)
1:
  ld(C,B,FUNC_FLAGS)
  mask(C,FUNC_FLAG_ARROW)
  jz(C,2f)
  ld(B,B,FUNC_PARENT)
  jump 1b
2:
  ld(C,B,FUNC_FLAGS)
  mask(C,A)
  jz(C,Lreject_super_node)
  ret
Lparse_primary_name:
  cmp K,TOK_NAME
  ne Lparse_primary_number
  invoke(Lparse_async_ahead)
  cmp A,TOK_FUNCTION
  ne 11f
  imm(A,8)
  invoke(Lparse_async_function)
  leave
11:
  invoke(Lparse_ident)
  jump Lparse_primary_consume
Lparse_primary_number:
  cmp K,TOK_NUMBER
  ne Lparse_primary_string
  parse_node AST_NUMBER,24
  jump 7f
Lparse_primary_string:
  cmp K,TOK_STRING
  ne Lparse_primary_template
  parse_node AST_STRING,24
7:
  ld(B,S,TOK_VALUE)
  st(B,A,AST_A)
  jump Lparse_primary_consume
Lparse_primary_template:
  cmp K,96
  ne 1f
  imm(R,0)
71:
  invoke(Ltemplate_tail)
  parse_node AST_STRING,24
  ld(B,S,TOK_VALUE)
  imm(C,Tag)
  cmp B,C
  eq Lreject_unicode
  st(B,A,AST_A)
  jz(R,72f)
  invoke(Lparse_template_add)
72:
  cmp K,Template
  ne Lparse_primary_consume
  mov R,A
  invoke(Llex_next)
  invoke(Lparse_expression_in)
  cmp K,125
  ne Lreject_template_close
  keep(A,A)
  parse_node AST_UNARY,32
  take(B,C)
  st(B,A,AST_B)
  imm(B,Template)
  st(B,A,AST_A)
  invoke(Lparse_template_add)
  mov R,A
  jump 71b
1:
  cmp K,TOK_THIS
  ne 11f
  invoke(Lparse_use_this)
  imm(A,AST_THIS)
  jump 6f
11:
  imm(A,AST_NULL)
  cmp K,TOK_NULL
  eq 6f
  imm(A,AST_TRUE)
  cmp K,TOK_TRUE
  eq 6f
  imm(A,AST_FALSE)
  cmp K,TOK_FALSE
  ne Lparse_primary_group
6:
  imm(B,16)
  invoke(Lparse_new_node)
Lparse_primary_consume:
  mov R,A
  invoke(Llex_next)
  mov A,R
  leave
Lparse_primary_group:
  cmp K,40
  ne Lparse_primary_class
  // Leave the innermost head to the arrow parser.
  imm(R,0)
20:
  invoke(Llex_next)
  cmp K,40
  ne 21f
  byte(b,P,0)
  cmp B,40
  ne 21f
  plus(R,1)
  jump 20b
21:
  cmp K,TOK_SPREAD
  ne 11f
  invoke(Lparse_spread_item)
  cmp K,41
  ne Lreject_rest_parameter
11:
  cmp K,41
  ne 2f
  invoke(Llex_next)
  cmp K,TOK_ARROW
  ne Lcompile_reject
  parse_node AST_SEQUENCE,24
  leave
2:
  invoke(Lparse_expression_in)
22:
  keep(R,R)
  mov R,A
  parse_expect 41
  ld32(b,R,AST_KIND)
  cmp B,AST_ARRAY
  eq 31f
  cmp B,AST_OBJECT
  eq 31f
  cmp B,AST_ASSIGN
  eq 31f
  cmp B,AST_LOGICAL
  eq 31f
  cmp B,AST_IDENT
  ne 3f
31:
  // A parenthesized identifier is not a label or a named assignment.
  ld32(b,R,AST_POS)
  imm(C,0x80000000)
  bits(B,C)
  st32(b,R,AST_POS)
3:
  mov A,R
  take(R,B)
  jz(R,4f)
  minus(R,1)
  cmp K,41
  eq 22b
  parse_continue Lparse_expression_in
  jump 22b
4:
  leave
Lparse_primary_class:
  cmp K,64
  eq 11f
  cmp K,TOK_CLASS
  ne Lparse_primary_function
11:
  imm(A,0)
  invoke(Lparse_class_body)
  leave
Lparse_primary_function:
  cmp K,TOK_FUNCTION
  ne Lparse_primary_array
  ld(B,S,TOK_START)
  keep(B,B)
  invoke(Llex_next)
  take(B,C)
  imm(A,0)
  invoke(Lparse_function)
  leave
Lparse_primary_array:
  cmp K,91
  ne 1f
  // The first element of an array can itself start with a run of '['.
  // Thread the pending parents through the unused list links.
  imm(R,0)
20:
  parse_node AST_ARRAY,32
  st(R,A,AST_NEXT)
  mov R,A
  invoke(Llex_next)
  cmp K,91
  eq 20b
  imm(A,0)
  keep(A,A)
2:
  cmp K,93
  eq 5f
  cmp K,44
  ne 3f
  parse_node AST_HOLE,16
  jump 4f
3:
  cmp K,TOK_SPREAD
  ne 31f
  invoke(Lparse_spread_item)
  imm(B,-1)
  st(B,R,AST_B)
  cmp K,44
  ne 40f
  st32(b,A,AST_POS)
  jump 40f
31:
  invoke(Lparse_assign_in)
4:
  ld(B,R,AST_B)
  cmp B,0
  negv 40f
  plus(B,1)
  st(B,R,AST_B)
40:
  ld(B,SP,0)
  jz(B,41f)
  st(A,B,AST_NEXT)
  jump 42f
41:
  st(A,R,AST_A)
42:
  st(A,SP,0)
  cmp K,93
  eq 5f
  parse_expect 44
  jump 2b
5:
  invoke(Llex_next)
  mov A,R
  ld(R,A,AST_NEXT)
  jz(R,6f)
  imm(B,0)
  st(B,A,AST_NEXT)
  st(B,SP,0)
  cmp K,93
  eq 4b
  cmp K,44
  eq 4b
  parse_continue Lparse_assign_in
  jump 4b
6:
  plus(SP,16)
  leave
1:
  // A regular expression where an expression starts.
  cmp K,47
  eq 2f
  cmp K,TOK_ASSIGN_OP
  ne Lparse_primary_object
  ld(A,S,TOK_VALUE)
  cmp A,47
  ne Lcompile_reject
2:
  ld(A,S,TOK_START)
  st(A,S,START)
  invoke(Lregexp_read)
  ld(C,S,EVAL_BLOCK)
  jz(C,24f)
  // A literal in eval may reuse the immutable program, never the object.
  // Compare both zero-terminated strings, including the original flags.
  untag A
  untag B
  mov C,A
  imm(E,0)
21:
  byte(f,C,0)
  mov G,E
  shlq(E,5)
  plus(E,G)
  xorq(E,F)
  plus(C,1)
  cmp C,D
  lo 21b
  minus(D,A)
  mask(E,1023)
  shlq(E,5)
  ld(R,S,MEMBER_TABLE)
  minus(R,REGEXP_LITERAL_OFFSET)
  plus(R,E)
  ld(E,R,0)
  ld(F,S,REGEXP_EPOCH)
  cmp E,F
  ne 22f
  ld(E,R,8)
  cmp D,E
  ne 22f
  keep(A,B)
  keep(D,D)
  ld(B,R,16)
  ld(B,B,32)
  untag B
  mov C,D
  system(memcmp)
  mov F,A
  take(D,E)
  take(A,B)
  jnz(F,22f)
  minus(A,STR_HEAD)
  st(A,S,HEAP)
  ld(A,R,16)
  jump 25f
22:
  keep(D,D)
  minus(B,A)
  minus(A,STR_HEAD)
  invoke(Lpool_bytes)
  plus(A,STR_HEAD)
  plus(B,A)
  imm(C,StrTag)
  bits(A,C)
  bits(B,C)
  mov C,P
  invoke(Lregexp_compile)
  take(D,E)
  ld(B,S,REGEXP_EPOCH)
  st(B,R,0)
  st(D,R,8)
  st(A,R,16)
  jump 25f
24:
  mov C,P
  invoke(Lregexp_compile)
25:
  invoke(Lgen_keep)
  mov R,A
  parse_node AST_REGEXP,24
  st(R,A,AST_A)
  jump Lparse_primary_consume
// Lparse_ident for the name at the start of property B, one token later.
Lparse_shorthand:
  entry
  keep(B,B)
  invoke(Lparse_ident)
  take(B,C)
  ld32(c,B,AST_POS)
  st32(c,A,AST_POS)
  leave
Lparse_primary_object:
  cmp K,123
  eq 11f
  jump Lcompile_reject
11:
  parse_node AST_OBJECT,40
  mov R,A
  imm(A,0)
  keep(A,A)
  invoke(Llex_next)
Lparse_object_next:
  cmp K,125
  eq Lparse_object_done
  // [SP,0] = start of the property, [SP,8] = its node.
  parse_node AST_PROPERTY,48
  ld(B,S,TOK_START)
  keep(B,A)
  cmp K,TOK_SPREAD
  ne 20f
  imm(C,OwnSpread)
  st(C,A,AST_C)
  invoke(Llex_next)
  invoke(Lparse_assign_in)
  cmp K,44
  ne Lparse_object_value
  ld(B,SP,8)
  imm(C,-1)
  st32(c,B,AST_POS)
  jump Lparse_object_value
20:
  invoke(Lparse_method_prefix)
  ld(B,SP,8)
  jz(A,204f)
  keep(A,B)
  invoke(Lparse_key)
  ld(B,SP,8)
  st(A,B,AST_A)
  imm(C,OwnNamed)
  st(C,B,AST_C)
  invoke(Llex_next)
  cmp K,40
  ne Lcompile_reject
  take(A,B)
  jump 221f
204:
  invoke(Lparse_key)
  ld(B,SP,8)
  st(A,B,AST_A)
  st(C,B,AST_C)
  ld(D,S,TOK_VALUE)
  keep(K,D)
  invoke(Llex_next)
  take(C,D)
  ld(B,SP,8)
  cmp C,TOK_NAME
  ne 201f
  cmp K,61
  ne 203f
  // Shorthand with a default is only valid in a pattern.
  imm(C,-1)
  st(C,B,AST_C)
  st(C,R,AST_C)
  st(D,S,TOK_VALUE)
  invoke(Lparse_shorthand)
  keep(A,A)
  parse_node AST_ASSIGN,40
  take(B,C)
  st(B,A,AST_B)
  keep(A,A)
  invoke(Llex_next)
  invoke(Lparse_assign_in)
  take(B,C)
  st(A,B,AST_C)
  mov A,B
  jump Lparse_object_value
203:
  cmp K,44
  eq 202f
  cmp K,125
  ne 201f
202:
  // Shorthand uses the identifier as a value, including __proto__.
  imm(C,0)
  st(C,B,AST_C)
  st(D,S,TOK_VALUE)
  invoke(Lparse_shorthand)
  jump Lparse_object_value
201:
  cmp K,58
  eq 3f
  cmp K,40
  ne 21f
  imm(C,OwnNamed)
  st(C,B,AST_C)
  jump 22f
21:
  // get k() {} and set k(v) {}
  ld(C,B,AST_C)
  jz(C,Lcompile_reject)
  invoke(Lparse_key)
  ld(B,SP,8)
  st(A,B,AST_A)
  invoke(Llex_next)
  cmp K,40
  ne Lcompile_reject
22:
  imm(A,0)
221:
  imm(B,FUNC_FLAG_METHOD)
  st(B,S,PARSE_METHOD)
  ld(B,SP,0)
  invoke(Lparse_function)
  ld(B,A,AST_A)
  ld(C,SP,8)
  ld(C,C,AST_C)
  minus(C,OwnGet)
  cmp C,1
  hi 23f
  ld(D,B,FUNC_NPARAMS)
  cmp C,D
  ne Lreject_accessor
  ld(D,B,FUNC_FLAGS)
  mask(D,FUNC_FLAG_REST)
  jnz(D,Lreject_accessor)
23:
  ld(D,SP,8)
  invoke(Lparse_method_name)
  jump Lparse_object_value
3:
  imm(C,0)
  st(C,B,AST_C)
  // __proto__: v sets the prototype.
  ld(A,B,AST_A)
  imm(C,StrTag)
  cmp A,C
  lo 31f
  untag A
  addr(B,Lliteral_proto_key)
30:
  byte(c,A,0)
  byte(d,B,0)
  cmp C,D
  ne 31f
  plus(A,1)
  plus(B,1)
  jnz(C,30b)
  ld(C,SP,24)
  jz(C,32f)
  // Duplicate prototype setters are allowed in assignment patterns.
  ld(D,R,AST_C)
  jnz(D,32f)
  st(C,R,AST_C)
32:
  ld(B,SP,8)
  imm(C,OwnProto)
  st(C,B,AST_C)
  st(C,SP,24)
31:
  invoke(Llex_next)
  invoke(Lparse_assign_in)
  // An anonymous function takes the key as its name.
  ld32(b,A,AST_KIND)
  cmp B,AST_CLASS
  eq 311f
  cmp B,AST_FUNCTION
  ne Lparse_object_value
311:
  ld(B,A,AST_A)
  ld(B,B,FUNC_NAME)
  jnz(B,Lparse_object_value)
  ld(B,SP,8)
  ld(C,B,AST_C)
  jnz(C,Lparse_object_value)
  imm(C,OwnNamed)
  st(C,B,AST_C)
  ld32(c,A,AST_KIND)
  cmp C,AST_FUNCTION
  ne Lparse_object_value
  mov D,B
  ld(B,A,AST_A)
  invoke(Lparse_method_name)
Lparse_object_value:
  take(C,B)
  st(A,B,AST_B)
  ld(C,R,AST_B)
  plus(C,1)
  st(C,R,AST_B)
  ld(C,SP,0)
  jz(C,41f)
  st(B,C,AST_NEXT)
  jump 42f
41:
  st(B,R,AST_A)
42:
  st(B,SP,0)
  cmp K,125
  eq Lparse_object_done
  parse_expect 44
  jump Lparse_object_next
Lparse_object_done:
  plus(SP,16)
  ld(A,R,AST_C)
  jz(A,1f)
  ld(A,S,PARSE_COVER)
  st(A,J,0)
  st(R,J,8)
  st(J,S,PARSE_COVER)
  plus(J,16)
1:
  invoke(Llex_next)
  mov A,R
  leave

// Read the key of property B into A, leaving K on its last token.
// C is OwnGet or OwnSet for the plain names get or set.
// Consume a method prefix and return the corresponding function kind.
Lparse_method_prefix:
  entry
  imm(R,0)
  cmp K,42
  eq 2f
  invoke(Lparse_async_ahead)
  cmp A,42
  eq 1f
  cmp A,91
  eq 1f
  cmp A,TOK_NAME
  lo 3f
  cmp A,TOK_STRING
  ls 1f
  cmp A,TOK_PRIVATE
  eq 1f
  cmp A,TOK_KEYWORD
  lo 3f
1:
  imm(R,8)
  invoke(Llex_next)
  cmp K,42
  ne 3f
2:
  plus(R,5)
  invoke(Llex_next)
3:
  mov A,R
  leave
Lparse_class_key:
  cmp K,TOK_NAME
  ne 1f
  ld(C,S,TOK_START)
  mov D,P
  minus(D,C)
  cmp D,8
  ne Lparse_key
  entry
  mov D,P
  invoke(Lspan_word)
  mov R,A
  invoke(Lparse_key)
  cmp R,17
  ne 2f
  imm(C,17)
2:
  leave
1:
  cmp K,TOK_PRIVATE
  ne Lparse_key
  entry
  imm(A,AST_COMPUTED)
  st32(a,B,AST_KIND)
  invoke(Lparse_ident)
  imm(C,0)
  leave
Lparse_key:
  cmp K,91
  ne 1f
  entry
  imm(C,AST_COMPUTED)
  st32(c,B,AST_KIND)
  invoke(Llex_next)
  invoke(Lparse_assign_in)
  cmp K,93
  ne Lcompile_reject
  imm(C,0)
  leave
1:
  imm(C,0)
  ld(A,S,TOK_VALUE)
  cmp K,TOK_STRING
  eq 9f
  cmp K,TOK_NUMBER
  eq 9f
  cmp K,TOK_NAME
  eq 1f
  cmp K,TOK_KEYWORD
  lo Lcompile_reject
1:
  ld32(b,A,NAME_LENGTH)
  ld(A,A,NAME_KEY)
  cmp B,3
  ne 2f
  // An accessor prefix cannot contain an escape.
  ld(D,S,TOK_START)
  mov B,P
  minus(B,D)
  cmp B,3
  ne 2f
  byte(b,A,1)
  cmp B,101
  ne 2f
  byte(b,A,2)
  cmp B,116
  ne 2f
  byte(b,A,0)
  cmp B,103
  ne 3f
  imm(C,OwnGet)
3:
  cmp B,115
  ne 2f
  imm(C,OwnSet)
2:
  imm(B,StrTag)
  bits(A,B)
9:
  ret
