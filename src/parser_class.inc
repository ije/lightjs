// A decorator is a dotted reference, one call, or a grouped expression.
Lparse_decorators:
  entry
  imm(A,0)
  keep(A,A)
1:
  invoke(Llex_next)
  cmp K,40
  ne 2f
  invoke(Llex_next)
  invoke(Lparse_expression_in)
  keep(A,A)
  parse_expect 41
  take(A,B)
  jump 5f
2:
  cmp K,TOK_NAME
  ne Lcompile_reject
  invoke(Lparse_ident)
  mov R,A
  invoke(Llex_next)
3:
  cmp K,46
  ne 4f
  invoke(Lparse_member_name)
  jump 3b
4:
  mov A,R
  cmp K,40
  ne 5f
  invoke(Lparse_call_node)
5:
  ld(B,SP,8)
  jz(B,6f)
  st(A,B,AST_NEXT)
  jump 7f
6:
  st(A,SP,0)
7:
  st(A,SP,8)
  cmp K,64
  eq 1b
  take(A,B)
  leave

// A class declaration has an outer mutable binding. Inside the class,
// methods close over a separate immutable name.
Lparse_class_body:
  entry
  check_stack 0,Lcompile_deep
  keep(A,A)
  parse_node AST_CLASS,AST_CLASS_SIZE
  mov R,A
  cmp K,64
  ne 10f
  invoke(Lparse_decorators)
  st(A,R,AST_CLASS_DECORATORS)
  cmp K,TOK_CLASS
  eq 10f
  invoke(Lparse_type_head)
  cmp A,3
  ne Lcompile_reject
10:
  take(A,B)
  ld(B,S,TOK_START)
  ld(C,S,PARSE_FN)
  ld(D,C,FUNC_FLAGS)
  keep(B,D)
  bits(D,FUNC_FLAG_STRICT)
  st(D,C,FUNC_FLAGS)
  imm(B,0)
  keep(B,A)
  cmp K,TOK_CLASS
  eq 101f
  // abstract class
  invoke(Lparse_erase_next)
101:
  invoke(Llex_next)
  ld(B,SP,8)
  cmp K,TOK_NAME
  eq 1f
  jnz(B,Lcompile_reject)
  jump 2f
1:
  ld(A,S,TOK_VALUE)
  ld32(c,A,NAME_STRICT)
  jz(C,102f)
  // An anonymous class can start with its implements clause.
  jnz(B,Lcompile_reject)
  parse_word Limplements_word
  ne Lcompile_reject
  jump 2f
102:
  st(A,R,AST_D)
  jz(B,11f)
  invoke(Lparse_ident)
  st(A,SP,8)
  ld(A,R,AST_D)
  imm(B,TOK_LET)
  invoke(Lparse_declare)
  ld(B,SP,8)
  ld32(c,B,AST_POS)
  st32(c,A,VAR_INIT)
11:
  invoke(Llex_next)
2:
  invoke(Lparse_type_list)
  imm(A,SCOPE_BLOCK)
  invoke(Lparse_scope_open)
  cmp K,TOK_EXTENDS
  ne 21f
  invoke(Llex_next)
  invoke(Lparse_call)
  st(A,R,AST_CLASS_HERITAGE)
  invoke(Lparse_type_list)
21:
  cmp K,TOK_NAME
  ne 22f
  parse_word Limplements_word
  ne Lcompile_reject
  invoke(Lparse_type_names)
22:
  // Private names are visible throughout the body, excluding heritage.
  imm(A,SCOPE_BLOCK)
  invoke(Lparse_scope_open)
  parse_expect 123
Lparse_class_next:
  cmp K,125
  eq Lparse_class_finish
  cmp K,59
  ne 31f
  invoke(Llex_next)
  jump Lparse_class_next
31:
  typescript 312f
  cmp K,64
  eq 312f
  ld(C,S,TOK_START)
  keep(C,C)
  addr(C,Lts_member)
  invoke(Lparse_try)
  take(C,D)
  jz(A,312f)
  imm(D,ERASED_MEMBER)
  invoke(Lanalysis_erase)
  jump Lparse_class_next
312:
  parse_node AST_PROPERTY,48
  cmp K,64
  ne 311f
  keep(A,A)
  invoke(Lparse_decorators)
  take(B,C)
  st(A,B,AST_D)
  mov A,B
311:
  ld(B,S,TOK_START)
  keep(B,A)
  cmp K,TOK_NAME
  ne 4f
  imm(A,0)
  invoke(Lparse_modifiers)
  mov B,A
  mask(B,MODIFIER_SEEN_ABSTRACT)
  jnz(B,Lparse_class_erased)
  // The method prefix replaces this later.
  ld(B,SP,8)
  st(A,B,AST_B)
  ld(B,S,TOK_START)
  st(B,SP,0)
  // A bare static before a key is a modifier.
  cmp K,TOK_NAME
  ne 4f
  mov C,B
  mov D,P
  invoke(Lspan_word)
  cmp A,1
  ne 4f
  ld(B,S,TOK_VALUE)
  ld(B,B,NAME_KEY)
  imm(C,StrTag)
  bits(B,C)
  ld(A,SP,8)
  st(B,A,AST_A)
  invoke(Llex_next)
  invoke(Lparse_member_type)
  ld(B,SP,8)
  ld(C,B,AST_B)
  imm(D,0)
  st(D,B,AST_B)
  cmp K,40
  eq Lparse_class_member
  jnz(A,Lparse_class_field)
  cmp K,61
  eq Lparse_class_field
  cmp K,59
  eq Lparse_class_field
  cmp K,125
  eq Lparse_class_field
  cmp K,123
  ne 32f
  jnz(C,Lcompile_reject)
  ld(C,B,AST_D)
  jnz(C,Lcompile_reject)
  imm(C,12)
  st(C,B,AST_C)
  imm(C,0)
  st(C,B,AST_A)
  imm(A,0)
  st(A,R,AST_CLASS_RUN)
  st(A,R,AST_CLASS_RUN+16)
  ld(B,SP,0)
  imm(A,4)
  invoke(Lparse_function)
  jump Lparse_class_append
32:
  // Only an access modifier can precede static, and none can follow except
  // override and readonly.
  cmp C,MODIFIER_ACCESS
  hi Lcompile_reject
  imm(C,8)
  st(C,B,AST_C)
  imm(A,MODIFIER_ABSTRACT)
  invoke(Lparse_modifiers)
  ld(B,S,TOK_START)
  st(B,SP,0)
4:
  cmp K,91
  ne 42f
  // [key: K]: T
  ld(B,S,TOK_START)
  imm(A,1)
  invoke(Lparse_peek_at)
  cmp A,58
  eq Lparse_class_index
42:
  invoke(Lparse_method_prefix)
  ld(B,SP,8)
  st(A,B,AST_B)
  invoke(Lparse_class_key)
  ld(B,SP,8)
  st(A,B,AST_A)
  keep(C,C)
  invoke(Llex_next)
  invoke(Lparse_member_type)
  take(C,D)
  cmp K,40
  eq 5f
  ld(B,SP,8)
  ld(B,B,AST_B)
  jnz(B,Lcompile_reject)
  // get: T is a field, whatever starts the next line.
  jnz(A,Lparse_class_field)
  jz(C,Lparse_class_field)
  cmp K,61
  eq Lparse_class_field
  cmp K,59
  eq Lparse_class_field
  cmp K,125
  eq Lparse_class_field
  cmp C,17
  ne 40f
  ld(D,S,TOK_NL)
  jnz(D,Lparse_class_field)
  ld(B,SP,8)
  ld(D,B,AST_C)
  plus(D,5)
  st(D,B,AST_C)
  invoke(Lparse_class_key)
  ld(B,SP,8)
  st(A,B,AST_A)
  invoke(Llex_next)
  invoke(Lparse_member_type)
  cmp K,40
  eq Lcompile_reject
  jump 5f
40:
  cmp K,42
  ne 41f
  ld(D,S,TOK_NL)
  jnz(D,Lparse_class_field)
  jump Lcompile_reject
41:
  minus(C,OwnData)
  ld(B,SP,8)
  ld(D,B,AST_C)
  plus(C,D)
  st(C,B,AST_C)
  invoke(Lparse_class_key)
  ld(B,SP,8)
  st(A,B,AST_A)
  invoke(Llex_next)
  cmp K,40
  ne Lcompile_reject
  jump 5f
Lparse_class_field:
  ld(B,SP,8)
  ld(C,B,AST_C)
  plus(C,3)
  st(C,B,AST_C)
5:
  ld(B,SP,8)
  ld32(c,B,AST_KIND)
  cmp C,AST_COMPUTED
  ne 54f
  ld(A,B,AST_A)
  ld32(c,A,AST_KIND)
  cmp C,AST_PRIVATE
  ne Lparse_class_member
  ld(A,A,AST_A)
  ld(A,A,NAME_KEY)
  plus(A,1)
  addr(B,Lconstructor_key)
  system(strcmp)
  jz(A,Lreject_constructor_member_field)
  ld(B,SP,8)
  ld(D,B,AST_C)
  ld(B,B,AST_A)
  ld(B,B,AST_A)
  ld(C,S,PARSE_SCOPE)
  mov A,B
  mov T,D
  mov D,C
  plus(D,SCOPE_VARS)
  mov E,C
  plus(E,SCOPE_VARS_INDEX)
  invoke(Lparse_find)
  mov E,D
  mov D,T
  jz(E,53f)
  // Only a getter and setter of the same kind can share a private name.
  mov F,D
  mask(F,7)
  minus(F,1)
  cmp F,1
  hi Lreject_redeclared_member
  ld32(f,E,VAR_HOME)
  xorq(F,D)
  cmp F,3
  ne Lreject_redeclared_member
  bits(D,3)
  st32(d,E,VAR_HOME)
  jump Lparse_class_member
53:
  parse_alloc VAR_SIZE
  ld(E,C,SCOPE_VARS)
  st(E,A,VAR_NEXT)
  st(A,C,SCOPE_VARS)
  st(B,A,VAR_NAME)
  st32(d,A,VAR_HOME)
  imm(D,VAR_PRIVATE)
  st32(d,A,VAR_KIND)
  imm(D,WHERE_CONTEXT)
  st32(d,A,VAR_WHERE)
  ld(C,S,PARSE_FN)
  st(C,A,VAR_FN)
  ld(B,C,FUNC_NCONTEXT)
  st(B,A,VAR_SLOT)
  plus(B,1)
  st(B,C,FUNC_NCONTEXT)
  jump Lparse_class_member
54:
  ld(A,B,AST_A)
  imm(C,StrTag)
  cmp A,C
  lo Lparse_class_member
  untag A
  ld(C,B,AST_C)
  cmp C,8
  lo 51f
  addr(B,Lproto_key)
  system(strcmp)
  jz(A,Lreject_static_prototype)
  ld(B,SP,8)
  ld(C,B,AST_C)
  cmp C,11
  eq 55f
  cmp C,13
  ne Lparse_class_member
55:
  ld(A,B,AST_A)
  untag A
  addr(B,Lconstructor_key)
  system(strcmp)
  jz(A,Lreject_constructor_member_field)
  jump Lparse_class_member
51:
  addr(B,Lconstructor_key)
  system(strcmp)
  jnz(A,Lparse_class_member)
  ld(B,SP,8)
  ld(C,B,AST_B)
  jnz(C,Lreject_constructor_mode)
  ld(C,B,AST_C)
  jnz(C,Lreject_constructor_member)
  ld(C,B,AST_D)
  jnz(C,Lcompile_reject)
  ld(C,R,AST_A)
  jnz(C,Lreject_constructor_again)
  take(B,C)
  imm(A,0)
  invoke(Lparse_function)
  ld(B,A,AST_A)
  st(B,R,AST_A)
  jump Lparse_class_next
Lparse_class_index:
  take(B,A)
  ld(A,A,AST_D)
  jnz(A,Lcompile_reject)
  keep(B,B)
  invoke(Lparse_group)
  cmp K,58
  ne Lcompile_reject
  invoke(Lparse_annotation)
  invoke(Lparse_semicolon)
  take(C,D)
  imm(D,ERASED_MEMBER)
  invoke(Lanalysis_erase)
  jump Lparse_class_next
Lparse_class_erased:
  take(B,A)
  ld(A,A,AST_D)
  jnz(A,Lcompile_reject)
  invoke(Lparse_erased_member)
  jump Lparse_class_next
Lparse_class_member:
  ld(B,SP,0)
  cmp K,40
  eq 61f
  // Consecutive fields with plain names share one initializer.
  ld(D,SP,8)
  ld(A,D,AST_A)
  imm(C,StrTag)
  cmp A,C
  lo 60f
  ld(C,D,AST_C)
  mask(C,7)
  cmp C,3
  ne 60f
  ld(C,D,AST_D)
  jnz(C,60f)
  ld32(c,D,AST_KIND)
  cmp C,AST_PROPERTY
  ne 60f
  ld(A,D,AST_A)
  untag A
  byte(c,A,0)
  minus(C,48)
  cmp C,9
  ls 60f
  mov B,R
  plus(B,AST_CLASS_RUN)
  ld(C,D,AST_C)
  cmp C,8
  lo 62f
  plus(B,16)
62:
  ld(C,B,0)
  keep(C,C)
  invoke(Lparse_field_run)
  take(C,D)
  jz(C,63f)
  plus(SP,16)
  jump Lparse_class_next
63:
  ld(D,SP,8)
  imm(C,0)
  st(C,D,AST_A)
  ld(C,D,AST_C)
  plus(C,1)
  st(C,D,AST_C)
  keep(A,A)
  parse_node AST_FUNCTION,24
  take(B,C)
  st(B,A,AST_A)
  jump Lparse_class_append
60:
  imm(A,0)
  st(A,R,AST_CLASS_RUN)
  st(A,R,AST_CLASS_RUN+16)
  ld(B,SP,0)
  imm(A,3)
  invoke(Lparse_function)
  jump Lparse_class_append
61:
  ld(A,SP,8)
  ld(A,A,AST_B)
  invoke(Lparse_function)
  ld(B,A,AST_A)
  ld(C,B,FUNC_FLAGS)
  bits(C,FUNC_FLAG_METHOD)
  st(C,B,FUNC_FLAGS)
  ld(D,SP,8)
  invoke(Lparse_method_name)
  ld(E,D,AST_C)
  mask(E,7)
  jz(E,Lparse_class_append)
  mask(C,FUNC_FLAG_REST)
  jnz(C,Lreject_member_accessor)
  minus(E,1)
  ld(C,B,FUNC_NPARAMS)
  cmp C,E
  ne Lreject_member_accessor
Lparse_class_append:
  take(C,B)
  st(A,B,AST_B)
  ld(C,SP,0)
  jz(C,71f)
  st(B,C,AST_NEXT)
  jump 72f
71:
  st(B,R,AST_B)
72:
  st(B,SP,0)
  jump Lparse_class_next

// Name a method after its constant key for stacks. Its property "name" comes later.
// In: B = function, D = AST_PROPERTY or AST_COMPUTED
// Clobbers: E, F, G
// Preserves: A, B, C, D, H, T, P, K, J, S, R
Lparse_method_name:
  mov E,D
  plus(E,AST_A)
  ld32(f,D,AST_KIND)
  cmp F,AST_COMPUTED
  eq 1f
  ld(F,E,0)
  shrq(F,48)
  imm(G,(StrTag>>48)&65535)
  cmp F,G
  ne 2f
  st(E,B,FUNC_NAME)
2:
  ret
1:
  ld(E,E,0)
  ld32(f,E,AST_KIND)
  cmp F,AST_PRIVATE
  ne 2b
  ld(E,E,AST_A)
  st(E,B,FUNC_NAME)
  ret

// Parse a field into the initializer of its run, or into a new one.
// In: A = raw key, B = run of the class (AST_CLASS_RUN), K = token after the key
// Out: A = initializer function
// Clobbers: B, C, D, E, F, G, H, T, J
// Preserves: S, R
Lparse_field_run:
  entry
  keep(A,B)
  ld(R,B,0)
  jnz(R,1f)
  parse_alloc FUNC_BYTES
  mov R,A
  st(R,B,0)
  imm(A,0)
  st(A,B,8)
  ld(B,S,PARSE_FN)
  st(B,R,FUNC_PARENT)
  ld(B,S,PARSE_FN_TAIL)
  st(R,B,FUNC_NEXT)
  st(R,S,PARSE_FN_TAIL)
  ld(B,S,TOK_START)
  st(B,R,FUNC_START)
  imm(A,FUNC_FLAG_STRICT+FUNC_FLAG_METHOD+FUNC_FLAG_FIELD)
  st(A,R,FUNC_FLAGS)
1:
  st(R,S,PARSE_FN)
  imm(A,SCOPE_FUNCTION)
  invoke(Lparse_scope_open)
  st(A,R,FUNC_SCOPE)
  ld(A,S,PARSE_NO_IN)
  imm(B,0)
  st(B,S,PARSE_NO_IN)
  keep(A,A)
  parse_node AST_THIS,16
  keep(A,A)
  parse_node AST_FIELD,40
  take(B,C)
  st(B,A,AST_C)
  ld(B,SP,16)
  st(B,A,AST_A)
  // Append it to the body.
  ld(B,SP,24)
  ld(C,B,8)
  st(A,B,8)
  jz(C,2f)
  st(A,C,AST_NEXT)
  jump 3f
2:
  st(A,R,FUNC_BODY)
3:
  cmp K,61
  ne 5f
  keep(A,A)
  invoke(Llex_next)
  invoke(Lparse_assign)
  take(C,D)
  st(A,C,AST_B)
  ld32(b,A,AST_KIND)
  cmp B,AST_FUNCTION
  eq 4f
  cmp B,AST_CLASS
  ne 5f
4:
  ld(B,A,AST_A)
  ld(D,B,FUNC_NAME)
  jnz(D,5f)
  // The key word of the field serves as a name entry.
  plus(C,AST_A)
  st(C,B,FUNC_NAME)
5:
  ld(B,S,TOK_PREV_END)
  st(B,R,FUNC_END)
  invoke(Lparse_semicolon)
  take(B,C)
  st(B,S,PARSE_NO_IN)
  invoke(Lparse_scope_close)
  ld(A,R,FUNC_PARENT)
  st(A,S,PARSE_FN)
  // Eval code sees one field only, and a run has a limit for its constants.
  ld(A,R,FUNC_FLAGS)
  mask(A,FUNC_FLAG_EVAL)
  jnz(A,6f)
  ld(A,R,FUNC_END)
  ld(B,R,FUNC_START)
  minus(A,B)
  cmp A,FIELD_RUN_BYTES
  lo 7f
6:
  imm(A,0)
  ld(B,SP,8)
  st(A,B,0)
7:
  plus(SP,16)
  mov A,R
  leave

Lparse_class_finish:
  // A default derived constructor forwards the original argument area.
  ld(B,R,AST_A)
  jnz(B,81f)
  parse_alloc FUNC_BYTES
  mov B,A
  st(B,R,AST_A)
  ld(C,S,PARSE_FN_TAIL)
  st(B,C,FUNC_NEXT)
  st(B,S,PARSE_FN_TAIL)
  ld(C,S,PARSE_FN)
  st(C,B,FUNC_PARENT)
  parse_alloc SCOPE_SIZE
  st(A,B,FUNC_SCOPE)
  st(B,A,SCOPE_FN)
  imm(C,SCOPE_FUNCTION)
  st(C,A,SCOPE_KIND)
  ld(C,R,AST_CLASS_HERITAGE)
  jz(C,81f)
  imm(C,FUNC_FLAG_DEFAULT)
  st(C,B,FUNC_FLAGS)
81:
  ld(C,B,FUNC_FLAGS)
  ld(D,R,AST_CLASS_HERITAGE)
  jz(D,82f)
  bits(C,FUNC_FLAG_DERIVED)
82:
  bits(C,FUNC_FLAG_CLASS)
  bits(C,FUNC_FLAG_STRICT)
  // Methods go straight to the prototype. Decorators can add initializers.
  ld(D,R,AST_CLASS_DECORATORS)
  jnz(D,821f)
  ld(D,R,AST_B)
820:
  jz(D,822f)
  ld(E,D,AST_D)
  jnz(E,821f)
  ld(E,D,AST_C)
  cmp E,8
  hs 823f
  ld32(f,D,AST_KIND)
  mask(E,7)
  cmp E,3
  hs 821f
  cmp F,AST_COMPUTED
  ne 823f
  ld(E,D,AST_A)
  ld32(f,E,AST_KIND)
  cmp F,AST_PRIVATE
  eq 821f
823:
  ld(D,D,AST_NEXT)
  jump 820b
821:
  bits(C,FUNC_FLAG_FIELDS)
822:
  st(C,B,FUNC_FLAGS)
  ld(C,R,AST_D)
  st(C,B,FUNC_NAME)
  ld(C,SP,16)
  st(C,B,FUNC_START)
  st(P,B,FUNC_END)
  ld(C,S,PARSE_SCOPE)
  ld(C,C,SCOPE_VARS)
  st(C,R,AST_CLASS_PRIVATE)
  invoke(Lparse_scope_close)
  // The class name may occur in a default parameter expression. Keep
  // its private binding outside the caller's incoming argument slots.
  ld(B,R,AST_D)
  jz(B,85f)
  ld(C,S,PARSE_SCOPE)
  ld(D,C,SCOPE_EVAL)
  jnz(D,84f)
  ld(D,C,SCOPE_REFS)
83:
  jz(D,85f)
  ld(E,D,AST_A)
  cmp E,B
  eq 84f
  ld(D,D,AST_C)
  jump 83b
84:
  parse_alloc VAR_SIZE
  st(A,R,AST_C)
  st(A,C,SCOPE_VARS)
  st(B,A,VAR_NAME)
  imm(B,TOK_CONST)
  st32(b,A,VAR_KIND)
  imm(B,-2)
  st32(b,A,VAR_INIT)
  imm(B,WHERE_CONTEXT)
  st32(b,A,VAR_WHERE)
  ld(C,S,PARSE_FN)
  st(C,A,VAR_FN)
  ld(B,C,FUNC_NCONTEXT)
  st(B,A,VAR_SLOT)
  plus(B,1)
  st(B,C,FUNC_NCONTEXT)
85:
  invoke(Lparse_scope_close)
  ld(C,S,PARSE_FN)
  ld(D,C,FUNC_FLAGS)
  ld(B,SP,24)
  mask(B,FUNC_FLAG_STRICT)
  mask(D,-2)
  bits(D,B)
  st(D,C,FUNC_FLAGS)
  invoke(Llex_next)
  take(C,B)
  plus(SP,16)
  mov A,R
  jz(B,9f)
  keep(B,B)
  parse_node AST_ASSIGN,40
  take(B,C)
  st(B,A,AST_B)
  st(R,A,AST_C)
  mov R,A
  parse_node AST_VAR,40
  st(R,A,AST_A)
9:
  leave
