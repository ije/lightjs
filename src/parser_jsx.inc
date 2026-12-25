// JSX in modules. An element becomes a call of the runtime module that
// ljs_set_jsx_runtime names: jsx(type, props, key), or jsxs for a list of
// children. Hidden names refer to these exports until Ljsx_import binds them.

// Hidden names. Without the # they are the exports.
Ljsx_names:
  .ascii "#jsx\0\0\0\0"
  .ascii "#jsxs\0\0\0"
  .asciz "#Fragment"
Ljsx_children_key: .ascii "children"
.p2align 2
#define JSX_ONE      0
#define JSX_LIST     1
#define JSX_FRAGMENT 2

// Go to NONE unless this is a module with a JSX runtime. Clobbers: A
.macro jsx_module none
  ld(A,S,MODULE_CURRENT)
  jz(A,\none)
  ld(A,S,EVAL_SITE)
  jnz(A,\none)
  ld(A,S,MODULE_HOST)
  ld(A,A,HOST_JSX)
  jz(A,\none)
.endm

// Tell JSX from the type parameters of an arrow function. As in .tsx files,
// only <T, <T = and <T extends U start type parameters.
// In: K = < at the start of an expression
// Out: A = 1 for JSX or 0
// Clobbers: B, C, D, E, F, G, H, T, J
// Preserves: P, K, S, R
Ljsx_ahead:
  entry
  jsx_module 4f
  ld(R,S,TOK_START)
  invoke(Llex_next)
  cmp K,TOK_CONST
  ne 1f
  invoke(Llex_next)
1:
  imm(A,1)
  cmp K,TOK_NAME
  ne 3f
  invoke(Llex_next)
  imm(A,0)
  cmp K,44
  eq 3f
  cmp K,61
  eq 3f
  imm(A,1)
  cmp K,TOK_EXTENDS
  ne 3f
  // Here extends can also be an attribute.
  invoke(Llex_next)
  ld(B,S,TOK_START)
  byte(b,B,0)
  imm(A,1)
  cmp B,47
  eq 3f
  cmp B,61
  eq 3f
  cmp B,62
  eq 3f
  imm(A,0)
3:
  mov P,R
  mov R,A
  invoke(Llex_next)
  mov A,R
  leave
4:
  imm(A,0)
  typescript 5f
  // Without JSX it can also be the assertion <T>x.
  addr(C,Lts_arrow)
  invoke(Lparse_look)
  xorq(A,1)
5:
  leave

// Continue Lparse_primary at <.
Ljsx_primary:
  jsx_module Lcompile_reject
  invoke(Llex_next)
  invoke(Ljsx_element)
  jump Lparse_primary_consume

// Parse an element. While it is open, its call node has the array of children
// in AST_A and the last property in AST_D.
// In: K = token after <
// Out: A = call node, P = source after the closing >
// Clobbers: B, C, D, E, F, G, H, T, K, J
// Preserves: S, R
Ljsx_element:
  entry
  check_stack 0,Lcompile_limit
  parse_node AST_CALL,48
  mov R,A
  invoke(Ljsx_tag)
  st(A,R,AST_B)
  typescript 1f
  invoke(Lparse_type_list)
1:
  parse_node AST_OBJECT,40
  ld(B,R,AST_B)
  st(A,B,AST_NEXT)
  imm(B,2)
  st(B,R,AST_C)
Ljsx_attribute:
  ld(A,S,TOK_START)
  byte(a,A,0)
  cmp A,62
  eq Ljsx_children
  cmp K,47
  ne 1f
  invoke(Llex_next)
  invoke(Ljsx_tag_end)
  imm(A,JSX_ONE)
  jump Ljsx_call
1:
  cmp K,123
  ne 2f
  invoke(Llex_next)
  parse_expect TOK_SPREAD
  invoke(Lparse_assign_in)
  imm(B,0)
  imm(C,OwnSpread)
  invoke(Ljsx_property)
  parse_expect 125
  jump Ljsx_attribute
2:
  invoke(Ljsx_name)
  keep(A,A)
  invoke(Llex_next)
  cmp K,61
  eq 3f
  parse_node AST_TRUE,16
  jump 7f
3:
  // A string has no escapes, so the lexer must not read it.
  addr(B,Llex_class)
4:
  byte(k,P,0)
  byte(a,B,K)
  minus(A,1)
  cmp A,1
  hi 5f
  plus(P,1)
  jump 4b
5:
  cmp A,6
  ne 51f
  mov A,K
  plus(P,1)
  invoke(Ljsx_string)
  plus(P,1)
  parse_node AST_STRING,24
  ld(B,S,TOK_VALUE)
  st(B,A,AST_A)
  jump 6f
51:
  invoke(Llex_next)
  cmp K,60
  ne 52f
  invoke(Llex_next)
  invoke(Ljsx_element)
  jump 6f
52:
  parse_expect 123
  invoke(Lparse_assign_in)
  cmp K,125
  ne Lcompile_reject
6:
  keep(A,A)
  invoke(Llex_next)
  take(A,B)
7:
  take(B,C)
  // The key is no property but the third argument.
  mov C,B
  untag C
  ld32(c,C,0)
  calendar_const D,0x79656b
  cmp C,D
  ne 8f
  ld(B,R,AST_B)
  ld(B,B,AST_NEXT)
  st(A,B,AST_NEXT)
  imm(B,3)
  st(B,R,AST_C)
  jump Ljsx_attribute
8:
  imm(C,0)
  invoke(Ljsx_property)
  jump Ljsx_attribute

Ljsx_children:
  invoke(Ljsx_tag_end)
  parse_node AST_ARRAY,40
  st(A,R,AST_A)
1:
  imm(A,0)
  invoke(Ljsx_string)
  ld(A,S,TOK_VALUE)
  untag A
  byte(a,A,0)
  jz(A,2f)
  parse_node AST_STRING,24
  ld(B,S,TOK_VALUE)
  st(B,A,AST_A)
  invoke(Ljsx_child)
2:
  invoke(Llex_next)
  cmp K,123
  ne 5f
  invoke(Llex_next)
  // {} and {/* comment */}
  cmp K,125
  eq 1b
  cmp K,TOK_SPREAD
  ne 3f
  invoke(Lparse_spread_item)
  jump 4f
3:
  invoke(Lparse_assign_in)
4:
  cmp K,125
  ne Lcompile_reject
  invoke(Ljsx_child)
  jump 1b
5:
  cmp K,60
  ne Lcompile_reject
  byte(a,P,0)
  cmp A,47
  eq 6f
  invoke(Llex_next)
  invoke(Ljsx_element)
  invoke(Ljsx_child)
  jump 1b
6:
  // A comment can follow </.
  plus(P,1)
  invoke(Llex_next)
  invoke(Ljsx_tag)
  // Both tags must have the same name.
  ld(B,R,AST_B)
7:
  ld32(c,A,AST_KIND)
  ld32(d,B,AST_KIND)
  cmp C,D
  ne Lcompile_reject
  cmp C,AST_THIS
  eq 9f
  cmp C,AST_MEMBER
  ne 8f
  ld(C,A,AST_B)
  ld(D,B,AST_B)
  cmp C,D
  ne Lcompile_reject
  ld(A,A,AST_A)
  ld(B,B,AST_A)
  jump 7b
8:
  ld(A,A,AST_A)
  ld(B,B,AST_A)
  cmp A,B
  eq 9f
  cmp C,AST_STRING
  ne Lcompile_reject
  untag A
  untag B
  system(strcmp)
  jnz(A,Lcompile_reject)
9:
  invoke(Ljsx_tag_end)
  ld(B,R,AST_A)
  ld(A,B,AST_A)
  imm(D,JSX_ONE)
  jz(A,3f)
  ld(C,B,AST_B)
  cmp C,1
  eq 2f
  mov A,B
  imm(D,JSX_LIST)
2:
  keep(A,D)
  addr(C,Ljsx_children_key)
  mov F,C
  plus(F,8)
  imm(A,1)
  invoke(Lintern_name)
  mov B,A
  imm(C,StrTag)
  bits(B,C)
  ld(A,SP,0)
  imm(C,0)
  invoke(Ljsx_property)
  take(A,D)
3:
  mov A,D
Ljsx_call:
  invoke(Ljsx_reference)
  st(A,R,AST_A)
  imm(B,0)
  st(B,R,AST_D)
  mov A,R
  leave

// Expect the > of a tag. Out: P = source after it
Ljsx_tag_end:
  ld(P,S,TOK_START)
  byte(a,P,0)
  cmp A,62
  ne Lcompile_reject
  plus(P,1)
  ret

// Append child A to the element in R. The array keeps its last item in AST_C.
// Clobbers: B, C, D
Ljsx_child:
  ld(B,R,AST_A)
  ld(C,B,AST_B)
  ld32(d,A,AST_KIND)
  cmp D,AST_SPREAD
  ne 1f
  imm(C,-1)
1:
  cmp C,0
  negv 2f
  plus(C,1)
2:
  st(C,B,AST_B)
  ld(C,B,AST_C)
  jz(C,3f)
  st(A,C,AST_NEXT)
  jump 4f
3:
  st(A,B,AST_A)
4:
  st(A,B,AST_C)
  ret

// Append a property to the element in R.
// In: A = value, B = tagged key, C = 0 or OwnSpread
// Clobbers: A, B, C, D, E, F, J
Ljsx_property:
  entry
  mov D,A
  mov E,B
  mov F,C
  parse_node AST_PROPERTY,40
  st(E,A,AST_A)
  st(D,A,AST_B)
  st(F,A,AST_C)
  mov B,A
  mov A,D
  invoke(Lparse_name_value)
  ld(C,R,AST_D)
  st(B,R,AST_D)
  ld(D,R,AST_B)
  ld(D,D,AST_NEXT)
  ld(E,D,AST_B)
  plus(E,1)
  st(E,D,AST_B)
  jz(C,1f)
  st(B,C,AST_NEXT)
  leave
1:
  st(B,D,AST_A)
  leave

// Parse the name of a tag. A name in lower case and one with - or : is a
// string. Any other name and a.b are references.
// In: K = first token of the name, or > for a fragment
// Out: A = node, K = next token
// Clobbers: B, C, D, E, F, G, H, T, P, J
// Preserves: S, R
Ljsx_tag:
  entry
  ld(A,S,TOK_START)
  byte(a,A,0)
  cmp A,62
  ne 1f
  imm(A,JSX_FRAGMENT)
  invoke(Ljsx_reference)
  leave
1:
  invoke(Ljsx_name)
  mov R,A
  jnz(B,4f)
  cmp K,TOK_THIS
  eq 2f
  ld(B,S,TOK_START)
  invoke(Lparse_peek)
  cmp A,46
  eq 11f
  ld(B,S,TOK_START)
  byte(b,B,0)
  minus(B,97)
  cmp B,25
  ls 4f
11:
  cmp K,TOK_NAME
  ne Lcompile_reject
2:
  invoke(Lparse_primary)
  mov R,A
3:
  cmp K,46
  ne 5f
  invoke(Lparse_member_name)
  jump 3b
4:
  parse_node AST_STRING,24
  st(R,A,AST_A)
  mov R,A
  invoke(Llex_next)
5:
  mov A,R
  leave

// Extend the name token K over - and one :.
// Out: A = tagged text, B = 1 if there was one, P = source after the name
// Clobbers: C, D, E, F, G, H, T
// Preserves: K, J, S, R
Ljsx_name:
  cmp K,TOK_NAME
  eq 1f
  cmp K,TOK_KEYWORD
  lo Lcompile_reject
1:
  entry
  mov R,P
  imm(C,0)
  addr(D,Llex_class)
2:
  byte(a,P,0)
  cmp A,45
  eq 3f
  cmp A,58
  ne 4f
  jnz(C,Lcompile_reject)
  imm(C,1)
  byte(a,P,1)
  cmp A,128
  hs 3f
  byte(b,D,A)
  cmp B,3
  ne Lcompile_reject
3:
  plus(P,1)
  jump 2b
4:
  cmp P,R
  eq 5f
  cmp A,128
  hs 3b
  byte(b,D,A)
  minus(B,3)
  cmp B,1
  ls 3b
  ld(C,S,TOK_START)
  mov F,P
  imm(A,1)
  invoke(Lintern_name)
  imm(B,1)
  jump 6f
5:
  ld(A,S,TOK_VALUE)
  ld(A,A,NAME_KEY)
  imm(B,0)
6:
  imm(C,StrTag)
  bits(A,C)
  leave

// Read text or an attribute string and decode its entities. A line break in
// text goes away with the spaces around it. Between text it leaves one space.
// In: P = first character, A = closing quote or 0 for text
// Out: TOK_VALUE = tagged string, P = the quote, { or < after it
// Clobbers: A, B, C, D, E, F, G, H, T, K
// Preserves: J, S, R
Ljsx_string:
  entry
  mov K,A
  // The scratch space is larger than any source, and no entity grows.
  ld(R,S,ARENA_END)
  mov D,R
  mov F,R
Ljsx_string_next:
1:
  byte(a,P,0)
  jz(A,Lcompile_reject)
  cmp A,K
  eq Ljsx_string_end
  jnz(K,2f)
  cmp A,60
  eq Ljsx_string_end
  cmp A,123
  eq Ljsx_string_end
  cmp A,62
  eq Lcompile_reject
  cmp A,125
  eq Lcompile_reject
  cmp A,10
  eq 4f
  cmp A,13
  eq 4f
2:
  cmp A,38
  eq Ljsx_entity
Ljsx_string_byte:
3:
  put(a,D,0)
  plus(D,1)
  plus(P,1)
  cmp A,32
  eq 1b
  cmp A,9
  eq 1b
  // F = end of the text without spaces after it
  mov F,D
  jump 1b
4:
  mov D,F
5:
  plus(P,1)
  byte(a,P,0)
  cmp A,32
  eq 5b
  cmp A,9
  eq 5b
  cmp A,10
  eq 5b
  cmp A,13
  eq 5b
  cmp D,R
  eq 1b
  cmp A,60
  eq Ljsx_string_end
  cmp A,123
  eq Ljsx_string_end
  imm(A,32)
  put(a,D,0)
  plus(D,1)
  jump 1b
Ljsx_string_end:
  mov C,R
  mov F,D
  jump Llex_string_intern

// P is at an &. Without a known entity it stands for itself.
Ljsx_entity:
  mov E,P
  byte(a,P,1)
  cmp A,35
  ne Ljsx_entity_name
  plus(E,2)
  imm(H,10)
  byte(a,E,0)
  cmp A,120
  ne 1f
  imm(H,16)
  plus(E,1)
1:
  mov G,E
  imm(C,0)
2:
  byte(a,E,0)
  cmp A,59
  eq 4f
  plus(E,1)
  minus(A,48)
  cmp A,9
  ls 3f
  cmp H,10
  eq Ljsx_entity_none
  plus(A,48)
  bits(A,32)
  minus(A,97)
  cmp A,5
  hi Ljsx_entity_none
  plus(A,10)
3:
  product C,H
  plus(C,A)
  imm(B,0x110000)
  cmp C,B
  lo 2b
Ljsx_entity_none:
  imm(A,38)
  jump Ljsx_string_byte
4:
  cmp E,G
  eq Ljsx_entity_none
  jump Ljsx_entity_found
Ljsx_entity_name:
  addr(B,Ljsx_entities)
1:
  ld16(c,B,0)
  jz(C,Ljsx_entity_none)
  plus(B,2)
2:
  mov E,P
  byte(h,B,0)
  jz(H,6f)
3:
  plus(E,1)
  byte(a,E,0)
  byte(h,B,0)
  plus(B,1)
  jz(H,5f)
  cmp A,H
  eq 3b
4:
  byte(h,B,0)
  plus(B,1)
  jnz(H,4b)
  plus(C,1)
  jump 2b
5:
  cmp A,59
  eq Ljsx_entity_found
  plus(C,1)
  jump 2b
6:
  plus(B,1)
  jump 1b
// C = code point, E = its semicolon
Ljsx_entity_found:
  mov P,E
  plus(P,1)
  mov A,C
  mov C,R
  imm(E,ARENA_SCRATCH)
  plus(C,E)
  invoke(Lencode_utf8)
  mov F,D
  jump Ljsx_string_next

// Refer to an export of the runtime module.
// In: A = JSX_*
// Out: A = AST_IDENT node
// Clobbers: B, C, D, E, J, TOK_VALUE
// Preserves: F, G, H, T, P, K, S, R
Ljsx_reference:
  entry
  shlq(A,3)
  ld(B,S,MODULE_CURRENT)
  plus(B,A)
  ld(C,B,MODREC_JSX)
  jnz(C,1f)
  addr(D,Ljsx_names)
  plus(D,A)
  mov C,J
  plus(J,NAME_SIZE)
  st(D,C,NAME_KEY)
  imm(D,TOK_NAME)
  st32(d,C,NAME_TOKEN)
  st(C,B,MODREC_JSX)
1:
  st(C,S,TOK_VALUE)
  invoke(Lparse_ident)
  leave

// Import what the JSX of a module uses. The runtime module comes before the
// other imports.
// In: PARSE_SCOPE = scope of the script or module
// Clobbers: A, B, C, D, E, F, G, H, T, J
// Preserves: P, K, S, R
Ljsx_import:
  entry
  jsx_module 4f
  keep(P,K)
  ld(P,S,MODULE_CURRENT)
  plus(P,MODREC_JSX)
  imm(K,3)
  imm(R,0)
1:
  ld(A,P,0)
  jz(A,3f)
  jnz(R,2f)
  imm(B,MODULE_DEP_SIZE)
  invoke(Lmodule_alloc)
  mov R,A
  ld(A,S,MODULE_HOST)
  ld(A,A,HOST_JSX)
  st(A,R,8)
  ld(B,S,MODULE_CURRENT)
  ld(C,B,MODREC_DEPS)
  st(C,R,0)
  st(R,B,MODREC_DEPS)
  jnz(C,2f)
  st(R,B,MODREC_LAST)
2:
  ld(B,P,0)
  imm(A,0)
  st(A,P,0)
  ld(A,B,NAME_KEY)
  plus(A,1)
  invoke(Lparse_bind_import)
3:
  plus(P,8)
  minus(K,1)
  jnz(K,1b)
  take(P,K)
4:
  leave

// The named entities of XHTML. Each run has a first code point and names for
// consecutive code points, up to an empty name.
Ljsx_entities:
  .short 34
  .asciz "quot"
  .byte 0
  .short 38
  .asciz "amp","apos"
  .byte 0
  .short 60
  .asciz "lt"
  .byte 0
  .short 62
  .asciz "gt"
  .byte 0
  .short 160
  .asciz "nbsp","iexcl","cent","pound","curren","yen","brvbar","sect","uml","copy","ordf"
  .asciz "laquo","not","shy","reg","macr","deg","plusmn","sup2","sup3","acute","micro"
  .asciz "para","middot","cedil","sup1","ordm","raquo","frac14","frac12","frac34","iquest"
  .asciz "Agrave","Aacute","Acirc","Atilde","Auml","Aring","AElig","Ccedil","Egrave"
  .asciz "Eacute","Ecirc","Euml","Igrave","Iacute","Icirc","Iuml","ETH","Ntilde","Ograve"
  .asciz "Oacute","Ocirc","Otilde","Ouml","times","Oslash","Ugrave","Uacute","Ucirc"
  .asciz "Uuml","Yacute","THORN","szlig","agrave","aacute","acirc","atilde","auml","aring"
  .asciz "aelig","ccedil","egrave","eacute","ecirc","euml","igrave","iacute","icirc"
  .asciz "iuml","eth","ntilde","ograve","oacute","ocirc","otilde","ouml","divide","oslash"
  .asciz "ugrave","uacute","ucirc","uuml","yacute","thorn","yuml"
  .byte 0
  .short 338
  .asciz "OElig","oelig"
  .byte 0
  .short 352
  .asciz "Scaron","scaron"
  .byte 0
  .short 376
  .asciz "Yuml"
  .byte 0
  .short 402
  .asciz "fnof"
  .byte 0
  .short 710
  .asciz "circ"
  .byte 0
  .short 732
  .asciz "tilde"
  .byte 0
  .short 913
  .asciz "Alpha","Beta","Gamma","Delta","Epsilon","Zeta","Eta","Theta","Iota","Kappa"
  .asciz "Lambda","Mu","Nu","Xi","Omicron","Pi","Rho"
  .byte 0
  .short 931
  .asciz "Sigma","Tau","Upsilon","Phi","Chi","Psi","Omega"
  .byte 0
  .short 945
  .asciz "alpha","beta","gamma","delta","epsilon","zeta","eta","theta","iota","kappa"
  .asciz "lambda","mu","nu","xi","omicron","pi","rho","sigmaf","sigma","tau","upsilon"
  .asciz "phi","chi","psi","omega"
  .byte 0
  .short 977
  .asciz "thetasym","upsih"
  .byte 0
  .short 982
  .asciz "piv"
  .byte 0
  .short 8194
  .asciz "ensp","emsp"
  .byte 0
  .short 8201
  .asciz "thinsp"
  .byte 0
  .short 8204
  .asciz "zwnj","zwj","lrm","rlm"
  .byte 0
  .short 8211
  .asciz "ndash","mdash"
  .byte 0
  .short 8216
  .asciz "lsquo","rsquo","sbquo"
  .byte 0
  .short 8220
  .asciz "ldquo","rdquo","bdquo"
  .byte 0
  .short 8224
  .asciz "dagger","Dagger","bull"
  .byte 0
  .short 8230
  .asciz "hellip"
  .byte 0
  .short 8240
  .asciz "permil"
  .byte 0
  .short 8242
  .asciz "prime","Prime"
  .byte 0
  .short 8249
  .asciz "lsaquo","rsaquo"
  .byte 0
  .short 8254
  .asciz "oline"
  .byte 0
  .short 8260
  .asciz "frasl"
  .byte 0
  .short 8364
  .asciz "euro"
  .byte 0
  .short 8465
  .asciz "image"
  .byte 0
  .short 8472
  .asciz "weierp"
  .byte 0
  .short 8476
  .asciz "real"
  .byte 0
  .short 8482
  .asciz "trade"
  .byte 0
  .short 8501
  .asciz "alefsym"
  .byte 0
  .short 8592
  .asciz "larr","uarr","rarr","darr","harr"
  .byte 0
  .short 8629
  .asciz "crarr"
  .byte 0
  .short 8656
  .asciz "lArr","uArr","rArr","dArr","hArr"
  .byte 0
  .short 8704
  .asciz "forall"
  .byte 0
  .short 8706
  .asciz "part","exist"
  .byte 0
  .short 8709
  .asciz "empty"
  .byte 0
  .short 8711
  .asciz "nabla","isin","notin"
  .byte 0
  .short 8715
  .asciz "ni"
  .byte 0
  .short 8719
  .asciz "prod"
  .byte 0
  .short 8721
  .asciz "sum","minus"
  .byte 0
  .short 8727
  .asciz "lowast"
  .byte 0
  .short 8730
  .asciz "radic"
  .byte 0
  .short 8733
  .asciz "prop","infin"
  .byte 0
  .short 8736
  .asciz "ang"
  .byte 0
  .short 8743
  .asciz "and","or","cap","cup","int"
  .byte 0
  .short 8756
  .asciz "there4"
  .byte 0
  .short 8764
  .asciz "sim"
  .byte 0
  .short 8773
  .asciz "cong"
  .byte 0
  .short 8776
  .asciz "asymp"
  .byte 0
  .short 8800
  .asciz "ne","equiv"
  .byte 0
  .short 8804
  .asciz "le","ge"
  .byte 0
  .short 8834
  .asciz "sub","sup","nsub"
  .byte 0
  .short 8838
  .asciz "sube","supe"
  .byte 0
  .short 8853
  .asciz "oplus"
  .byte 0
  .short 8855
  .asciz "otimes"
  .byte 0
  .short 8869
  .asciz "perp"
  .byte 0
  .short 8901
  .asciz "sdot"
  .byte 0
  .short 8968
  .asciz "lceil","rceil","lfloor","rfloor"
  .byte 0
  .short 9001
  .asciz "lang","rang"
  .byte 0
  .short 9674
  .asciz "loz"
  .byte 0
  .short 9824
  .asciz "spades"
  .byte 0
  .short 9827
  .asciz "clubs"
  .byte 0
  .short 9829
  .asciz "hearts","diams"
  .byte 0
  .short 0
.p2align 2
