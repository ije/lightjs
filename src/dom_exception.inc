// DOMException carries two strings. Its legacy code depends on the name.
#define DOM_NAME 32
#define DOM_MESSAGE 40

Ldom_code_key: .asciz "code"
Ldom_codes:
  .asciz "INDEX_SIZE_ERR","IndexSizeError"
  .asciz "DOMSTRING_SIZE_ERR",""
  .asciz "HIERARCHY_REQUEST_ERR","HierarchyRequestError"
  .asciz "WRONG_DOCUMENT_ERR","WrongDocumentError"
  .asciz "INVALID_CHARACTER_ERR","InvalidCharacterError"
  .asciz "NO_DATA_ALLOWED_ERR",""
  .asciz "NO_MODIFICATION_ALLOWED_ERR","NoModificationAllowedError"
  .asciz "NOT_FOUND_ERR","NotFoundError"
  .asciz "NOT_SUPPORTED_ERR","NotSupportedError"
  .asciz "INUSE_ATTRIBUTE_ERR","InUseAttributeError"
  .asciz "INVALID_STATE_ERR","InvalidStateError"
  .asciz "SYNTAX_ERR","SyntaxError"
  .asciz "INVALID_MODIFICATION_ERR","InvalidModificationError"
  .asciz "NAMESPACE_ERR","NamespaceError"
  .asciz "INVALID_ACCESS_ERR","InvalidAccessError"
  .asciz "VALIDATION_ERR",""
  .asciz "TYPE_MISMATCH_ERR","TypeMismatchError"
  .asciz "SECURITY_ERR","SecurityError"
  .asciz "NETWORK_ERR","NetworkError"
  .asciz "ABORT_ERR","AbortError"
  .asciz "URL_MISMATCH_ERR","URLMismatchError"
  .asciz "QUOTA_EXCEEDED_ERR","QuotaExceededError"
  .asciz "TIMEOUT_ERR","TimeoutError"
  .asciz "INVALID_NODE_TYPE_ERR","InvalidNodeTypeError"
  .asciz "DATA_CLONE_ERR"
Lclone_error_name: .asciz "DataCloneError",""
.p2align 2

Ldom_proto:
  entry
  mov R,C
  keep(G,H)
  tagged C,Error
  string_key Lproto_key
  invoke(Llookup)
  keep(A,A)
  invoke(Lnew_object)
  take(D,E)
  st(D,C,PROTO)
  proto_method Lconstructor_key,DomException
  take(G,H)
  imm(A,StrTag)
  bits(A,G)
  tagged B,ToStringTagSymbol
  invoke(Ladd_property)
  imm(E,CONFIG)
  st(E,D,PROP_FLAGS)
  .macro dom_getter key,id
    tagged A,\id
    addr(B,\key)
    invoke(Ladd_property)
    imm(E,ACCESSOR+ENUMERABLE+CONFIG)
    st(E,D,PROP_FLAGS)
  .endm
  dom_getter Lname_key,DomName
  dom_getter Lmessage_key,DomMessage
  dom_getter Ldom_code_key,DomCode
  addr(G,Ldom_codes)
  imm(H,1)
1:
  mov A,H
  invoke(Llength_number_value)
  mov B,G
  invoke(Ladd_property)
  imm(E,ENUMERABLE)
  st(E,D,PROP_FLAGS)
  keep(C,R)
  mov C,R
  invoke(Ladd_property)
  imm(E,ENUMERABLE)
  st(E,D,PROP_FLAGS)
  take(C,R)
  invoke(Lskip_name)
  invoke(Lskip_name)
  plus(H,1)
  byte(e,G,0)
  cmp E,0
  ne 1b
  tag_object A,C
  mov C,R
  leave

Ldom_get:
  imm(B,ObjTag)
  cmp A,B
  lo Lthrow_receiver
  untag A
  ld(B,A,OBJ_KIND)
  cmp B,DomException
  ne Lthrow_receiver_raw
  cmp C,DomMessage
  ne 1f
  ld(A,A,DOM_MESSAGE)
  jump Ldispatch_done
1:
  ld(A,A,DOM_NAME)
  cmp C,DomName
  eq Ldispatch_done
  untag A
  byte(b,A,0)
  cmp B,0
  eq 3f
  addr(G,Ldom_codes)
  imm(H,1)
1:
  invoke(Lskip_name)
  keep(G,H)
  keep(A,A)
  mov B,G
  system(strcmp)
  low32 A
  cmp A,0
  take(A,B)
  take(G,H)
  eq 2f
  invoke(Lskip_name)
  plus(H,1)
  byte(b,G,0)
  cmp B,0
  ne 1b
3:
  imm(H,0)
2:
  mov A,H
  invoke(Llength_number_value)
  jump Ldispatch_done

Ldom_construct:
  mov F,A
  string_key Lempty
  mov A,B
  cmp F,0
  eq 1f
  ld(C,R,-16)
  imm(D,Tag)
  cmp C,D
  eq 1f
  mov A,C
  keep(F,R)
  invoke(Lerror_string)
  take(F,R)
1:
  string_key Lerror_type
  cmp F,2
  lo 2f
  ld(C,R,-32)
  imm(D,Tag)
  cmp C,D
  eq 2f
  keep(A,R)
  mov A,C
  invoke(Lerror_string)
  invoke(Lflatten)
  mov B,A
  take(A,R)
2:
  invoke(Ldom_new)
  mov D,R
  leave

Lthrow_clone_error:
  minus(SP,TEXT_SAVED)
  mov B,SP
  st(R,B,TEXT_R)
  addr(A,Ltext_clone)
  invoke(Lerror_message)
  imm(B,StrTag)
  bits(A,B)
  string_key Lclone_error_name
  invoke(Ldom_new)
  jump Lraise

// In: A = message, B = flat name
// Out: A = DOMException
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Ldom_new:
  entry
  keep(A,B)
  tagged C,DomException
  string_key Lproto_key
  invoke(Llookup)
  mov R,A
  imm(B,48)
  invoke(Lallocate_object)
  st(R,C,PROTO)
  imm(D,DomException)
  st(D,C,OBJ_KIND)
  take(B,D)
  st(B,C,DOM_MESSAGE)
  st(D,C,DOM_NAME)
  leave
