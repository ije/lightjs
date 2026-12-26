// Module items use the same requests, slots and sorted exports as the linker.
Lparse_module_item:
  ld(B,S,ANALYSIS)
  jnz(B,Lparse_module_item_analyzed)
Lparse_module_item_body:
  entry
  cmp K,TOK_EXPORT
  eq Lparse_export
  ld(R,S,TOK_START)
  invoke(Llex_next)
  cmp K,40
  eq 1f
  cmp K,46
  ne 2f
1:
  mov P,R
  invoke(Llex_next)
  invoke(Lparse_statement)
  leave
2:
  // import type ... from, unless type is the default binding.
  cmp K,TOK_NAME
  ne Lparse_import_value
  parse_word Limport_type_word
  ne Lparse_import_value
  ld(R,S,TOK_START)
  invoke(Llex_next)
  cmp K,123
  eq 21f
  cmp K,42
  eq 21f
  cmp K,TOK_NAME
  ne 22f
  parse_word Lfrom_word
  ne 21f
  ld(B,S,TOK_START)
  invoke(Lparse_peek)
  cmp A,TOK_STRING
  eq 22f
21:
  invoke(Lparse_type_import)
  leave
22:
  mov P,R
  invoke(Llex_next)
Lparse_import_value:
  invoke(Lmodule_request)
  mov R,A
  cmp K,TOK_STRING
  eq Lparse_specifier
  cmp K,TOK_NAME
  ne 5f
  parse_word Ldefer_word
  ne 3f
  ld(B,S,TOK_START)
  keep(B,B)
  invoke(Llex_next)
  take(B,C)
  cmp K,42
  ne 21f
  imm(A,1)
  st(A,R,MODULE_DEP_PHASE)
  jump 5f
21:
  mov P,B
  invoke(Llex_next)
3:
  parse_word Lsource_word
  ne 4f
  ld(B,S,TOK_START)
  keep(B,B)
  invoke(Llex_next)
  cmp K,TOK_NAME
  ne 32f
  ld(B,S,TOK_VALUE)
  st(B,SP,8)
  invoke(Llex_next)
  parse_word Lfrom_word
  ne 32f
  take(A,B)
  imm(A,2)
  st(A,R,MODULE_DEP_PHASE)
  imm(A,0)
  invoke(Lparse_bind_import)
  jump Lparse_from
32:
  take(P,B)
  invoke(Llex_next)
4:
  ld(A,S,TOK_START)
  st(A,S,SYNTAX_AT)
  addr(A,Ldefault_name)
  ld(B,S,TOK_VALUE)
  invoke(Lparse_bind_import)
  invoke(Llex_next)
  cmp K,44
  ne Lparse_from
  invoke(Llex_next)
5:
  cmp K,42
  ne 6f
  invoke(Llex_next)
  parse_word Las_word
  ne Lcompile_reject
  invoke(Llex_next)
  cmp K,TOK_NAME
  ne Lcompile_reject
  imm(A,0)
  ld(B,S,TOK_VALUE)
  invoke(Lparse_bind_import)
  invoke(Llex_next)
  jump Lparse_from
6:
  parse_expect 123
7:
  cmp K,125
  eq 9f
  invoke(Lparse_type_specifier)
  jnz(A,81f)
  ld(A,S,TOK_START)
  st(A,S,SYNTAX_AT)
  imm(B,0)
  cmp K,TOK_NAME
  ne 71f
  ld(B,S,TOK_VALUE)
71:
  keep(B,B)
  invoke(Lparse_module_name)
  st(A,SP,0)
  parse_word Las_word
  eq 72f
  take(A,B)
  jz(B,Lcompile_reject)
  invoke(Lparse_bind_import)
  jump 81f
72:
  invoke(Llex_next)
  take(A,B)
  cmp K,TOK_NAME
  ne Lcompile_reject
  ld(B,S,TOK_VALUE)
  invoke(Lparse_bind_import)
  invoke(Llex_next)
81:
  cmp K,44
  ne 9f
  invoke(Llex_next)
  jump 7b
9:
  parse_expect 125
  jump Lparse_from

// A is the exported name, B is the local name entry.
Lparse_bind_import:
  entry
  keep(A,R)
  mov A,B
  imm(B,TOK_CONST)
  invoke(Lparse_declare)
  imm(B,WHERE_IMPORT)
  st32(b,A,VAR_WHERE)
  imm(B,-2)
  st32(b,A,VAR_INIT)
  ld(R,A,VAR_SLOT)
  plus(R,GLOBALS)
  plus(R,S)
  ld(B,S,NEXT_NAME)
  imm(C,MODULE_IMPORT)
  st(C,B,-24)
  jump Lmodule_bind

// A repeated var declaration can export an already allocated binding.
Lparse_export_var:
  entry
  mov R,D
  ld(A,A,NAME_KEY)
  imm(B,0)
  imm(C,0)
  invoke(Lmodule_entry)
  ld(B,R,VAR_SLOT)
  plus(B,GLOBALS)
  plus(B,S)
  st(B,A,MODULE_ENTRY_SLOT)
  imm(B,Var)
  st(B,A,MODULE_ENTRY_KIND)
  mov A,R
  leave

Lparse_export:
  invoke(Llex_next)
  ld(A,S,TOK_START)
  st(A,S,SYNTAX_AT)
  cmp K,42
  eq Lparse_export_star
  cmp K,123
  eq Lparse_export_list
  cmp K,TOK_DEFAULT
  eq Lparse_export_default
  cmp K,TOK_NAME
  ne 5f
  invoke(Lparse_type_head)
  jnz(A,1f)
  parse_word Limport_type_word
  ne 5f
  invoke(Llex_next)
  invoke(Lparse_type_export)
  leave
5:
  imm(A,1)
  invoke(Lparse_let_head)
  cmp K,TOK_VAR
  lo 2f
  cmp K,TOK_FUNCTION
  ls 1f
2:
  cmp K,TOK_CLASS
  eq 1f
  invoke(Lparse_async_ahead)
  cmp A,TOK_FUNCTION
  ne Lcompile_reject
1:
  ld(R,S,NEXT_NAME)
  ld(B,S,MODULE_CURRENT)
  st(K,B,MODULE_EXPORTING)
  invoke(Lparse_statement)
  ld(B,S,MODULE_CURRENT)
  imm(C,0)
  st(C,B,MODULE_EXPORTING)
  keep(A,A)
2:
  ld(A,S,NEXT_NAME)
  cmp R,A
  hs 3f
  mov A,R
  invoke(Lmodule_export_slot)
  plus(R,40)
  jump 2b
3:
  take(A,B)
  leave

Lparse_export_star:
  invoke(Llex_next)
  invoke(Lmodule_request)
  mov R,A
  parse_word Las_word
  eq 1f
  imm(A,0)
  jump 2f
1:
  invoke(Llex_next)
  invoke(Lparse_module_name)
2:
  imm(B,0)
  mov C,R
  invoke(Lmodule_entry)
  jump Lparse_from

Lparse_export_list:
  imm(B,MODULE_DEP_SIZE)
  invoke(Lmodule_alloc)
  mov R,A
  invoke(Llex_next)
1:
  cmp K,125
  eq 4f
  invoke(Lparse_type_specifier)
  jnz(A,31f)
  ld(A,S,TOK_START)
  st(A,S,SYNTAX_AT)
  // Without "from", a string or a reserved word can't name a binding.
  cmp K,TOK_NAME
  eq 11f
  st(K,R,MODULE_DEP_TARGET)
11:
  invoke(Lparse_module_name)
  keep(A,A)
  parse_word Las_word
  ne 2f
  invoke(Llex_next)
  invoke(Lparse_module_name)
  take(B,C)
  jump 3f
2:
  take(A,B)
3:
  mov C,R
  invoke(Lmodule_entry)
31:
  cmp K,44
  ne 4f
  invoke(Llex_next)
  jump 1b
4:
  parse_expect 125
  parse_word Lfrom_word
  eq 5f
  ld(A,R,MODULE_DEP_TARGET)
  jnz(A,Lcompile_reject)
  jump Lparse_module_end
5:
  imm(A,0)
  st(A,R,MODULE_DEP_TARGET)
  ld(B,S,MODULE_CURRENT)
  ld(C,B,MODREC_LAST)
  jz(C,6f)
  st(R,C,0)
  jump 7f
6:
  st(R,B,MODREC_DEPS)
7:
  st(R,B,MODREC_LAST)
Lparse_from:
  parse_word Lfrom_word
  ne Lcompile_reject
  invoke(Llex_next)
Lparse_specifier:
  cmp K,TOK_STRING
  ne Lcompile_reject
  ld(A,S,TOK_VALUE)
  untag A
  st(A,R,8)
  invoke(Llex_next)
  cmp K,TOK_WITH
  ne Lparse_module_end
  invoke(Llex_next)
  parse_expect 123
1:
  cmp K,125
  eq 4f
  invoke(Lparse_module_name)
  keep(A,R)
  ld(R,R,MODULE_DEP_TARGET)
2:
  jz(R,3f)
  ld(A,SP,0)
  ld(B,R,8)
  system(strcmp)
  jz(A,Lcompile_reject)
  ld(R,R,0)
  jump 2b
3:
  imm(B,16)
  invoke(Lmodule_alloc)
  take(B,R)
  st(B,A,8)
  ld(C,R,MODULE_DEP_TARGET)
  st(C,A,0)
  st(A,R,MODULE_DEP_TARGET)
  keep(B,B)
  parse_expect 58
  take(B,A)
  cmp K,TOK_STRING
  ne Lcompile_reject
  // The host of an analysis can know other attributes.
  ld(C,S,ANALYSIS)
  jnz(C,31f)
  addr(A,Limport_type_word)
  system(strcmp)
  jnz(A,Lresolution)
  ld(B,S,TOK_VALUE)
  untag B
  invoke(Lmodule_type)
  jz(A,Lresolution)
  st(A,R,MODULE_DEP_TYPE)
31:
  invoke(Llex_next)
  cmp K,44
  ne 4f
  invoke(Llex_next)
  jump 1b
4:
  parse_expect 125
Lparse_module_end:
  invoke(Lparse_semicolon)
  parse_node AST_EMPTY,16
  leave

Lparse_module_name:
  entry
  ld(R,S,TOK_VALUE)
  cmp K,TOK_STRING
  ne 1f
  untag R
  mov B,R
2:
  byte(c,B,0)
  jz(C,3f)
  plus(B,1)
  cmp C,237
  ne 2b
  byte(c,B,0)
  cmp C,160
  hs Lcompile_reject
  jump 2b
1:
  cmp K,TOK_NAME
  eq 11f
  cmp K,TOK_KEYWORD
  lo Lcompile_reject
11:
  ld(R,R,NAME_KEY)
3:
  invoke(Llex_next)
  mov A,R
  leave

Lparse_export_default:
  ld(R,S,TOK_VALUE)
  addr(A,Ldefault_name)
  imm(B,0)
  imm(C,0)
  invoke(Lmodule_entry)
  ld(B,S,NEXT_NAME)
  keep(A,B)
  invoke(Llex_next)
  invoke(Lparse_type_head)
  cmp A,3
  ne 11f
  invoke(Lparse_erase_next)
11:
  // A named declaration exports its own live binding.
  ld(B,S,TOK_START)
  keep(B,K)
  cmp K,TOK_FUNCTION
  eq 1f
  cmp K,TOK_CLASS
  eq 1f
  invoke(Lparse_async_ahead)
  cmp A,TOK_FUNCTION
  ne 5f
  invoke(Llex_next)
1:
  invoke(Llex_next)
  cmp K,42
  ne 2f
  invoke(Llex_next)
2:
  st(K,SP,8)
  ld(P,SP,0)
  invoke(Llex_next)
  take(A,B)
  cmp B,TOK_NAME
  ne 3f
  invoke(Lparse_statement)
  jump 7f
3:
  cmp K,TOK_CLASS
  eq 4f
  invoke(Lparse_primary)
  ld(A,A,AST_A)
  st(R,A,FUNC_NAME)
  keep(A,A)
  mov A,R
  imm(B,TOK_FUNCTION)
  invoke(Lparse_declare)
  st(A,SP,8)
  parse_node AST_DECLARE,32
  take(B,C)
  st(B,A,AST_A)
  st(C,A,AST_B)
  jump 7f
4:
  invoke(Lparse_primary)
  jump 6f
5:
  plus(SP,16)
  invoke(Lparse_assign)
  keep(A,A)
  invoke(Lparse_semicolon)
  take(A,B)
6:
  keep(A,A)
  mov A,R
  imm(B,TOK_CONST)
  invoke(Lparse_declare)
  st(A,SP,8)
  parse_node AST_IDENT,48
  st(R,A,AST_A)
  ld(B,SP,8)
  st(B,A,AST_B)
  ld32(c,A,AST_POS)
  st32(c,B,VAR_INIT)
  ld(B,S,PARSE_FN)
  st(B,A,AST_D)
  st(A,SP,8)
  parse_node AST_ASSIGN,40
  take(B,C)
  st(C,A,AST_B)
  st(B,A,AST_C)
  mov R,A
  parse_node AST_VAR,40
  st(R,A,AST_A)
7:
  mov R,A
  take(A,B)
  invoke(Lmodule_slot)
  mov A,R
  leave
