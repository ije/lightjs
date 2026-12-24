// Unicode and transformed extensions.

Llocale_extensions:
  byte(a,P,0)
  cmp A,0
  eq Llocale_options
  mov A,P
  invoke(Llocale_class)
  cmp B,1
  ne Lthrow_range_error
  mov K,P
  mov P,D
  byte(b,P,0)
  cmp B,0
  eq Lthrow_range_error
  byte(c,K,0)
  cmp C,120
  eq Llocale_private_use
  byte(b,P,1)
  cmp B,0
  eq Lthrow_range_error
  cmp C,117
  eq Llocale_unicode_ext
  cmp C,116
  eq Llocale_transformed
  imm(A,0)
1:
  byte(b,P,0)
  cmp B,0
  eq 2f
  byte(b,P,1)
  cmp B,0
  eq 2f
  mov B,P
  invoke(Llocale_join)
  keep(A,R)
  mov A,P
  invoke(Llocale_class)
  mov P,D
  take(A,R)
  jump 1b
2:
  mov D,A
  jump Llocale_keep_ext
Llocale_private_use:
  mov A,K
1:
  mov B,P
  invoke(Llocale_join)
  keep(A,R)
  mov A,P
  invoke(Llocale_class)
  mov P,D
  take(A,R)
  byte(b,P,0)
  cmp B,0
  ne 1b
  st(A,R,LOCALE_PRIVATE)
  jump Llocale_options

// A transformed extension contains a base language and sorted letter-digit
// fields. Stop at the next singleton before parsing the language.
Llocale_transformed:
  imm(A,0)
  keep(A,A)
1:
  mov A,P
  invoke(Llocale_class)
  cmp B,1
  ls 3f
  cmp B,2
  ne 2f
  byte(c,P,1)
  cmp C,57
  ls 3f
2:
  mov B,A
  mov P,D
  ld(A,SP,8)
  invoke(Llocale_join)
  st(A,SP,8)
  jump 1b
3:
  ld(A,SP,8)
  cmp A,0
  eq Llocale_tfields
  imm(B,StrTag)
  bits(A,B)
  imm(B,Tag)
  invoke(Llocale_new)
  untag A
  ld(A,A,LOCALE_BASE)
  invoke(Llocale_lower)
  st(A,SP,8)
1:
  byte(b,A,0)
  plus(A,1)
  cmp B,0
  ne 1b
  byte(b,A,0)
  cmp B,0
  eq Llocale_tfields
  imm(B,45)
  put(b,A,-1)
  jump 1b
Llocale_tfields:
  mov A,P
  invoke(Llocale_class)
  cmp B,2
  lo 2f
  ne Lthrow_range_error
  byte(c,P,0)
  cmp C,97
  lo Lthrow_range_error
  byte(c,P,1)
  cmp C,57
  hi Lthrow_range_error
  keep(P,K)
  mov P,D
  invoke(Llocale_type)
  cmp A,0
  eq Lthrow_range_error
  ld(B,SP,0)
  byte(c,B,0)
  cmp C,109
  ne 1f
  byte(c,B,1)
  cmp C,48
  ne 1f
  addr(B,Llocale_transforms)
  invoke(Llocale_alias)
1:
  mov D,A
  take(A,K)
  mov C,SP
  imm(B,0)
  invoke(Llocale_insert)
  jump Llocale_tfields
2:
  take(B,A)
  invoke(Llocale_flatten)
  mov D,A
  jump Llocale_keep_ext

Llocale_unicode_ext:
  mov A,P
  invoke(Llocale_class)
  cmp B,3
  lo Llocale_unicode_key
  mov P,D
  imm(D,0)
  imm(B,0)
  mov C,R
  plus(C,LOCALE_ATTR_LIST)
  invoke(Llocale_insert)
  jump Llocale_unicode_ext
Llocale_unicode_key:
  cmp B,2
  lo 1f
  hi Lthrow_range_error
  byte(c,A,1)
  cmp C,97
  lo Lthrow_range_error
  mov P,D
  keep(A,K)
  invoke(Llocale_type)
  mov D,A
  take(A,K)
  imm(B,0)
  invoke(Llocale_key)
  mov A,P
  invoke(Llocale_class)
  jump Llocale_unicode_key
1:
  imm(D,0)
Llocale_keep_ext:
  mov A,K
  imm(B,1)
  mov C,R
  plus(C,LOCALE_EXT_LIST)
  invoke(Llocale_insert)
  jump Llocale_extensions

Llocale_type:
  entry
  imm(R,0)
1:
  mov A,P
  invoke(Llocale_class)
  cmp B,3
  lo 2f
  mov P,D
  mov B,A
  mov A,R
  invoke(Llocale_join)
  mov R,A
  jump 1b
2:
  mov A,R
  leave

Llocale_bool_types: .asciz "true","",""
Llocale_yes_types: .asciz "yes","","true","",""
Llocale_yes_keys: .asciz "kb","kc","kh","kk","kn",""
.p2align 2
Llocale_key:
  entry
  cmp D,0
  eq 2f
  keep(A,B)
  keep(D,R)
  addr(B,Llocale_yes_keys)
  invoke(Lintl_member)
  mov F,A
  take(D,R)
  mov A,D
  addr(B,Llocale_types)
  ld(C,SP,0)
  byte(d,C,0)
  byte(e,C,1)
  shlq(E,8)
  bits(D,E)
  imm(E,0x6772)
  cmp D,E
  eq 3f
  imm(E,0x6473)
  cmp D,E
  eq 3f
  imm(E,0x7a74)
  cmp D,E
  ne 4f
  addr(B,Lintl_timezone)
  jump 4f
3:
  addr(B,Lintl_subdivision)
4:
  invoke(Llocale_alias)
  addr(B,Llocale_bool_types)
  cmp F,0
  eq 1f
  addr(B,Llocale_yes_types)
1:
  invoke(Llocale_alias)
  mov D,A
  byte(c,D,0)
  cmp C,0
  ne 1f
  imm(D,0)
1:
  take(A,B)
2:
  mov C,R
  plus(C,LOCALE_KEY_LIST)
  invoke(Llocale_insert)
  leave
