// Module records own dependency requests and a hash table of export entries.
// During linking each binding resolves to a global slot shared by every
// importer, star exports get entries of their own and the entries are sorted.
#define MODREC_DEPS 24
#define MODREC_LAST 32
#define MODREC_EXPORTS 40
#define MODREC_IMPORTS 48
#define MODREC_SEEN 56
#define MODREC_NS 64
#define MODREC_SOURCE 80
#define MODREC_ERROR 88
#define MODREC_LENGTH 112
#define MODREC_DEFER_NS 128
#define MODREC_VALUE 152
#define MODREC_WAIT 160
// Before evaluation, this slot records an active export var declaration.
#define MODREC_PENDING MODULE_EXPORTING
#define MODREC_JOB_KIND 176
#define MODREC_BODY 184
#define MODREC_PARENT 192
#define MODREC_CYCLE 200
// Async evaluation order, importers waiting for this module, and the next
// importer that is ready to run.
#define MODREC_ORDER 208
#define MODREC_WAITERS 216
#define MODREC_WAITERS_LAST 224
#define MODREC_READY 232
// Entries for "export *", the table of the named ones with its last index and
// their count, and the progress of the linker.
#define MODREC_STARS 240
#define MODREC_TABLE 248
#define MODREC_MASK 256
#define MODREC_COUNT 264
#define MODREC_LINK 272
#define MODREC_SIZE 304
#define MODULE_ENTRY_NAME 8
#define MODULE_ENTRY_FROM 16
#define MODULE_ENTRY_DEP 24
#define MODULE_ENTRY_SLOT 32 // zero until it is known, -1 if ambiguous
#define MODULE_ENTRY_HASH 40
#define MODULE_ENTRY_KIND 48
#define MODULE_ENTRY_LOCAL 56
#define MODULE_ENTRY_AT 64 // place in the source of an import, or of an export
#define MODULE_ENTRY_SIZE 72
#define MODULE_DEP_TARGET 16
#define MODULE_DEP_PHASE 24
#define MODULE_DEP_TYPE 32
#define MODULE_DEP_SIZE 40
#define MOD_TEXT 1
#define MOD_JSON 2
#define MOD_BYTES 3
#define MOD_DEFER 4
#define MOD_SOURCE 5
#define MOD_UNSUPPORTED 7

// MODREC_SEEN starts at zero. Both pending states require job or event delivery.
#define MODREC_EVALUATING 1
#define MODREC_FAILED 2
#define MODREC_VISITING 3
#define MODREC_EVALUATED 4
#define MODREC_WAIT_DEPS 5
#define MODREC_WAIT_BODY 6

// States of MODREC_LINK.
#define LINK_OPEN 1
#define LINK_SETTLED 2
#define LINK_DONE 3

Lmodule_alloc:
  ld(A,S,HEAP)
  plus(A,7)
  mask(A,-8)
  mov C,A
  plus(C,B)
  mov D,S
  plus(D,SCRIPT_SIZE)
  cmp C,D
  hi Lthrow_limit
  st(C,S,HEAP)
  imm(D,0)
1:
  minus(C,8)
  st(D,C,0)
  cmp C,A
  ne 1b
  ret

Lmodule_new:
  entry
  mov R,A
  keep(B,B)
  imm(B,MODREC_SIZE)
  invoke(Lmodule_alloc)
  take(B,C)
  st(B,A,MODREC_TYPE)
  cmp B,MOD_BYTES
  ne 1f
  ld(B,R,16)
  st(B,A,MODREC_LENGTH)
1:
  mov C,A
  plus(C,96)
  st(C,A,MODREC_HOST)
  ld(B,R,8)
  st(B,C,8)
  ld(B,R,0)
  ld(D,S,HEAP)
  st(D,C,0)
  mov R,A
  mov H,S
  plus(H,SCRIPT_SIZE)
  invoke(Lsource_part)
  cmp D,H
  hs Lthrow_limit
  imm(A,0)
  put(a,D,0)
  plus(D,1)
  st(D,S,HEAP)
  mov A,R
  ld(B,S,MODULE_LAST)
  cmp B,0
  ne 1f
  st(A,S,MODULE_ROOT)
  jump 2f
1:
  st(A,B,0)
2:
  st(A,S,MODULE_LAST)
  leave

.globl ext(js_compile_import)
ext(js_compile_import):
  start_engine 0,1
#ifdef __aarch64__
  begin_dynamic_keys
#endif
  imm(A,0)
  st(A,S,HANDLER)
  mov A,B
  invoke(Lmodule_compile)
  jump Lok

Lcompile_host_module:
  ld(A,S,MODULE_HOST)
  ld(A,A,0)
Lmodule_compile:
  entry
  keep(P,K)
  imm(B,0)
  invoke(Lmodule_new)
  mov R,A
  keep(R,R)
  ld(A,S,NEXT_NAME)
  st(A,S,MODULE_BASE)
  ld(A,S,SOURCE)
  ld(B,S,SOURCE_COPY)
  keep(A,B)
Lmodule_parse:
  st(R,S,MODULE_CURRENT)
  ld(A,R,MODREC_TYPE)
  cmp A,0
  eq 1f
  mov A,R
  invoke(Lmodule_synthetic)
  jump Lmodule_dependencies
1:
  ld(A,S,MODULE_BASE)
  st(A,S,NEXT_NAME)
  ld(B,R,MODREC_HOST)
  ld(B,B,8)
  ld(D,S,HEAP)
  mov H,S
  plus(H,SCRIPT_SIZE)
  mov P,D
  invoke(Lsource_part)
  cmp D,H
  hs Lthrow_limit
  imm(A,0)
  put(a,D,0)
  plus(D,1)
  st(D,S,HEAP)
  st(P,R,MODREC_SOURCE)
  ld(A,R,MODREC_HOST)
  st(P,A,8)
  st(P,S,SOURCE)
  st(P,S,START)
  ld(A,S,SCRIPT_DESC)
  keep(A,P)
  invoke(Lcompile_script)
  ld(B,S,SCRIPT_DESC)
  take(C,P)
  st(C,S,SCRIPT_DESC)
  st(B,R,MODREC_BODY)
  invoke(Lmodule_locals)
Lmodule_dependencies:
  keep(R,R)
  ld(R,R,MODREC_DEPS)
Lmodule_load_next:
  cmp R,0
  eq Lmodule_loaded
  ld(A,S,MODULE_HOST)
  ld(B,S,MODULE_CURRENT)
  ld(B,B,MODREC_HOST)
  ld(C,R,8)
  system(js_module_load)
  cmp A,0
  eq Lmodule_missing
  ld(C,A,8)
  ld(B,R,MODULE_DEP_PHASE)
  cmp B,2
  ne 6f
  cmp C,0
  ne Lresolution
  imm(B,MOD_SOURCE)
  st(B,R,MODULE_DEP_TYPE)
  jump 7f
6:
  cmp C,0
  eq Lresolution
7:
  keep(A,A)
  ld(B,A,0)
  ld(C,R,MODULE_DEP_TYPE)
  mov A,S
  system(js_module_find)
  mov C,A
  cmp A,0
  ne 3f
  ld(A,SP,0)
  ld(B,R,MODULE_DEP_TYPE)
  invoke(Lmodule_new)
  mov C,A
3:
  plus(SP,16)
  st(C,R,MODULE_DEP_TARGET)
  ld(R,R,0)
  jump Lmodule_load_next
Lmodule_loaded:
  take(R,A)
  ld(R,R,0)
  cmp R,0
  ne Lmodule_parse
  ld(A,S,MODULE_BASE)
  st(A,S,NEXT_NAME)
  imm(A,0)
  st(A,S,MODULE_CURRENT)
  ld(R,SP,16)
  invoke(Lmodule_link)
  take(A,B)
  st(A,S,SOURCE)
  st(B,S,SOURCE_COPY)
  plus(SP,16)
  take(P,K)
  leave

// Missing dependencies are host failures, distinct from linking errors
// when the graph is loaded dynamically.
Lmodule_missing:
  imm(A,-1)
  st(A,S,MODULE_CURRENT)
Lresolution:
  // R = dependency
  ld(D,R,8)
  st(D,S,SYNTAX_REQUEST)
  addr(C,Ltext_load)
Lresolution_text:
  imm(D,0)
  jump 1f
// Report an import or an export without a binding.
// In: R = entry, B = module that has it, A = slot of the binding, 0 or -1
Lmodule_unbound:
  addr(C,Ltext_import_missing)
  jz(A,2f)
  addr(C,Ltext_import_conflict)
2:
  ld(D,R,MODULE_ENTRY_DEP)
  ld(D,D,8)
  st(D,S,SYNTAX_REQUEST)
  jump 3f
Lmodule_undeclared:
  ld(B,S,MODULE_CURRENT)
  addr(C,Ltext_export_missing)
3:
  ld(D,R,MODULE_ENTRY_FROM)
  st(D,S,SYNTAX_NAME)
  ld(A,R,MODULE_ENTRY_AT)
  ld(D,B,MODREC_SOURCE)
  minus(A,D)
  st(A,S,SYNTAX_AT)
  st(A,S,SYNTAX_END)
1:
  st(D,S,SYNTAX_TEXT)
  st(C,S,SYNTAX_MESSAGE)
  // Only a missing local name is an early error of the module itself.
  addr(D,Ltext_export_missing)
  cmp C,D
  eq Lreport_syntax_error
Lresolution_failed:
  invoke(Lsyntax_report)
  imm(A,-6)
  jump Lexit

Lfrom_word: .asciz "from"
Las_word: .asciz "as"
Lmeta_word: .asciz "meta"
Lsource_word: .asciz "source"
Ldefer_word: .asciz "defer"
Ldefault_name: .asciz "default"
Lwith_word: .asciz "with"
Limport_type_word: .asciz "type"
Limport_text_word: .asciz "text"
Limport_json_word: .asciz "json"
Limport_bytes_word: .asciz "bytes"
.p2align 2

Lmodule_type:
  entry
  mov R,B
  addr(A,Limport_text_word)
  system(strcmp)
  cmp A,0
  ne 1f
  imm(A,MOD_TEXT)
  leave
1:
  addr(A,Limport_json_word)
  mov B,R
  system(strcmp)
  cmp A,0
  ne 1f
  imm(A,MOD_JSON)
  leave
1:
  addr(A,Limport_bytes_word)
  mov B,R
  system(strcmp)
  cmp A,0
  ne 1f
  imm(A,MOD_BYTES)
  leave
1:
  imm(A,0)
  leave
.p2align 2

// Exact token spelling for contextual keywords.
Lmodule_spelling:
1:
  cmp B,P
  hs 2f
  byte(c,A,0)
  byte(d,B,0)
  cmp C,D
  ne 3f
  plus(B,1)
  plus(A,1)
  jump 1b
2:
  byte(c,A,0)
  cmp C,0
3:
  ret

Lmodule_request:
  entry
  imm(B,MODULE_DEP_SIZE)
  invoke(Lmodule_alloc)
  ld(B,S,MODULE_CURRENT)
  ld(C,B,MODREC_LAST)
  cmp C,0
  ne 1f
  st(A,B,MODREC_DEPS)
  jump 2f
1:
  st(A,C,0)
2:
  st(A,B,MODREC_LAST)
  leave

Lmodule_bind:
  imm(B,MODULE_ENTRY_SIZE)
  invoke(Lmodule_alloc)
  ld(B,S,SYNTAX_AT)
  st(B,A,MODULE_ENTRY_AT)
  take(B,C)
  st(B,A,MODULE_ENTRY_FROM)
  st(C,A,MODULE_ENTRY_DEP)
  st(R,A,MODULE_ENTRY_LOCAL)
  st(A,R,0)
  ld(B,S,MODULE_CURRENT)
  ld(C,B,MODREC_IMPORTS)
  st(C,A,0)
  st(A,B,MODREC_IMPORTS)
  leave

Lmodule_export_slot:
  entry
  mov R,A
  ld(A,R,0)
  imm(B,0)
  imm(C,0)
  invoke(Lmodule_entry)
  mov B,R
  invoke(Lmodule_slot)
  mov A,R
  leave

// Add an export to the module being compiled. A repeated name is an error.
// In: A = name, or 0 for "export *", B = name in the source module or 0,
//   C = dependency or 0
// Out: A = entry (MODULE_ENTRY_*)
// Clobbers: B, C, D, E, F, G, H, T
// Preserves: P, K, J, S, R
Lmodule_entry:
  entry
  keep(A,B)
  keep(C,C)
  imm(B,MODULE_ENTRY_SIZE)
  invoke(Lmodule_alloc)
  mov R,A
  ld(B,S,SYNTAX_AT)
  st(B,R,MODULE_ENTRY_AT)
  take(C,D)
  take(A,B)
  st(A,R,MODULE_ENTRY_NAME)
  st(B,R,MODULE_ENTRY_FROM)
  st(C,R,MODULE_ENTRY_DEP)
  ld(C,S,MODULE_CURRENT)
  jz(A,1f)
  invoke(Lmodule_hash)
  st(E,R,MODULE_ENTRY_HASH)
  invoke(Lmodule_find)
  jnz(B,2f)
  invoke(Lmodule_insert)
  mov A,R
  leave
1:
  ld(D,C,MODREC_STARS)
  st(D,R,0)
  st(R,C,MODREC_STARS)
  mov A,R
  leave
2:
  ld(B,R,MODULE_ENTRY_NAME)
  st(B,S,SYNTAX_NAME)
  ld(B,R,MODULE_ENTRY_AT)
  st(B,S,TOK_START)
  addr(A,Ltext_export_twice)
  jump Lreject_place

// In: A = name
// Out: E = hash
// Clobbers: F, G, H
Lmodule_hash:
  mov H,A
  calendar_const E,0x811c9dc5
  calendar_const G,0x1000193
1:
  byte(f,H,0)
  jz(F,2f)
  xorq(E,F)
  product E,G
  plus(H,1)
  jump 1b
2:
  mov F,E
  shrq(F,32)
  xorq(E,F)
  ret

// In: A = name, C = module, E = hash
// Out: B = export entry or 0, D = its place in the table
// Clobbers: F, G, H, T
// Preserves: A, C, E, P, K, J, S, R
Lmodule_find:
  imm(B,0)
  ld(F,C,MODREC_TABLE)
  jz(F,5f)
  mov G,E
1:
  ld(H,C,MODREC_MASK)
  mask(G,H)
  mov D,G
  shlq(D,3)
  plus(D,F)
  ld(B,D,0)
  jz(B,5f)
  ld(H,B,MODULE_ENTRY_HASH)
  cmp H,E
  ne 4f
  ld(H,B,MODULE_ENTRY_NAME)
  cmp H,A
  eq 5f
  keep(A,G)
2:
  byte(g,A,0)
  byte(t,H,0)
  cmp G,T
  ne 3f
  plus(A,1)
  plus(H,1)
  jnz(G,2b)
  take(A,G)
  ret
3:
  take(A,G)
4:
  plus(G,1)
  jump 1b
5:
  ret

// In: R = entry with a new name and its hash, C = module
// Clobbers: A, B, D, E, F, G, H, T
// Preserves: C, P, K, J, S, R
Lmodule_insert:
  ld(D,C,MODREC_EXPORTS)
  st(D,R,0)
  st(R,C,MODREC_EXPORTS)
  ld(A,C,MODREC_COUNT)
  plus(A,1)
  st(A,C,MODREC_COUNT)
  // Keep half of the table free.
  ld(B,C,MODREC_MASK)
  shlq(A,1)
  cmp A,B
  hi 1f
  mov A,R
  jump 4f
1:
  plus(B,1)
  shlq(B,1)
  cmp B,8
  hs 2f
  imm(B,8)
2:
  entry
  keep(B,C)
  shlq(B,3)
  invoke(Lmodule_alloc)
  take(B,C)
  minus(B,1)
  st(B,C,MODREC_MASK)
  st(A,C,MODREC_TABLE)
  ld(R,C,MODREC_EXPORTS)
3:
  mov A,R
  invoke(4f)
  ld(R,R,0)
  jnz(R,3b)
  leave
  // Put entry A in the first free place.
4:
  ld(F,C,MODREC_TABLE)
  ld(G,A,MODULE_ENTRY_HASH)
  ld(H,C,MODREC_MASK)
5:
  mask(G,H)
  mov D,G
  shlq(D,3)
  plus(D,F)
  plus(G,1)
  ld(E,D,0)
  jnz(E,5b)
  st(A,D,0)
  ret

Lmodule_slot:
  ld(C,B,24)
  plus(C,S)
  ld(D,B,16)
  imm(E,MODULE_IMPORT)
  cmp D,E
  eq 1f
  st(C,A,MODULE_ENTRY_SLOT)
  st(D,A,MODULE_ENTRY_KIND)
  ret
1:
  ld(C,C,0)
  ld(D,C,MODULE_ENTRY_FROM)
  st(D,A,MODULE_ENTRY_FROM)
  ld(D,C,MODULE_ENTRY_DEP)
  st(D,A,MODULE_ENTRY_DEP)
  ret

// A synthetic module owns its copied input and one immutable default binding.
Lmodule_synthetic:
  ld(B,A,MODREC_TYPE)
  cmp B,MOD_SOURCE
  ne 1f
  ret
1:
  entry
  mov R,A
  ld(A,R,MODREC_LENGTH)
  cmp A,0
  ne 1f
  ld(A,R,MODREC_HOST)
  ld(A,A,8)
  system(strlen)
  st(A,R,MODREC_LENGTH)
1:
  imm(B,0x4000000)
  cmp A,B
  hi Lthrow_limit
  mov C,A
  ld(A,S,HEAP)
  mov D,A
  plus(D,C)
  mov H,S
  plus(H,SCRIPT_SIZE)
  cmp D,H
  hs Lthrow_limit
  imm(B,0)
  put(b,D,0)
  plus(D,1)
  st(D,S,HEAP)
  ld(D,R,MODREC_HOST)
  ld(B,D,8)
  st(A,D,8)
  st(A,R,MODREC_SOURCE)
  system(memcpy)
  ld(A,S,MODULE_CURRENT)
  keep(A,A)
  cmp A,0
  eq 2f
  ld(B,R,MODREC_TYPE)
  cmp B,MOD_JSON
  ne 2f
  // Reject malformed JSON during linking. Each run gets its own fresh value.
  ld(A,S,HEAP)
  keep(A,A)
  invoke(Lmodule_json)
  take(A,B)
  st(A,S,HEAP)
2:
  st(R,S,MODULE_CURRENT)
  addr(A,Ldefault_name)
  imm(B,0)
  imm(C,0)
  invoke(Lmodule_entry)
  take(B,C)
  st(B,S,MODULE_CURRENT)
  mov B,R
  plus(B,MODREC_VALUE)
  st(B,A,MODULE_ENTRY_SLOT)
  imm(B,Const)
  st(B,A,MODULE_ENTRY_KIND)
  mov A,R
  leave

Lmodule_json:
  entry
  ld(A,R,MODREC_SOURCE)
  imm(B,StrTag)
  bits(A,B)
  mov D,SP
  keep(A,A)
  imm(F,1)
  imm(C,JsonParse)
  invoke(Ljson_method)
  plus(SP,16)
  leave

#include "module_link.inc"
#include "module_execute.inc"
#include "parser_module.inc"
#include "parser_jsx.inc"
#include "parser_analysis.inc"
