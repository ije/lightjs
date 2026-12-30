// Register conventions for routines called with invoke:
//   S is the script state. P, K, J and R survive runtime calls. The parser
//   advances P, K and J. Code generation advances J.
//   A..H and T are scratch unless a contract says otherwise.
//   x9-x17, FP registers and flags are scratch unless listed in Out.
// A contract gives In, Out, Clobbers and Preserves for a normal return.
// Throw helpers (Lthrow_*, Lraise) never return, so a branch can reach them
// from any stack depth. Lreturn_* labels need an open entry frame.
// Generic reads expose binary64 numbers. IntTag lives only in dense slots.
.macro array_value reg
#ifdef __aarch64__
  sub x17,\reg,JS_TAG
  lsr x17,x17,32
  cmp x17,(IntTag-Tag)>>32
  b.NE 993f
  sbfx x17,\reg,0,32
  scvtf d31,x17
  fmov \reg,d31
993:
#else
  movq xmm15,\reg
  sar \reg,32
  cmp \reg,IntTag>>32
  jne 993f
  cvtdq2pd xmm15,xmm15
993:
  movq \reg,xmm15
#endif
.endm
.macro calendar_const reg,n
#ifdef __aarch64__
  mov \reg,((\n) & 65535)
  .if (\n) > 65535
    movk \reg,(((\n) >> 16) & 65535),lsl 16
  .endif
#else
  mov \reg,\n
#endif
.endm
// Add an offset between 0xfff000 and 0x1ffe000.
.macro plus_far reg,n
#ifdef __aarch64__
  add \reg,\reg,0xfff000
  add \reg,\reg,\n-0xfff000
#else
  add \reg,\n
#endif
.endm
.macro product dst,src
#ifdef __aarch64__
  mul \dst,\dst,\src
#else
  imul \dst,\src
#endif
.endm
.macro hash_seed key
  ld(D,S,HASH_SEED)
#ifdef __aarch64__
  ldr \key,[S,HASH_SEED+8]
#endif
.endm
// Mix WORD into the hash in D: xor the halves of (D ^ WORD) * seed.
// ARM64 has the second seed word in KEY. x64 clobbers A.
.macro hash_mix word,key,tmp
#ifdef __aarch64__
  eor D,D,\word
  mul \tmp,D,\key
  umulh D,D,\key
  eor D,D,\tmp
#else
  push C
  hash_mix_free \word
  pop C
#endif
.endm
// One round leaves patterns of the keys in the low bits. End with another.
.macro hash_end key
  ld(F,S,HASH_SEED)
  hash_mix F,\key,F
.endm
#ifdef __x86_64__
// The same as hash_mix with C as scratch.
.macro hash_mix_free word
  xor D,\word
  mov A,D
  mul qword ptr [S+HASH_SEED+8]
  xor A,C
  mov D,A
.endm
#endif
.macro untag reg
#ifdef __aarch64__
  and \reg,\reg,0xffffffffffff
#else
  shlq(\reg,16)
  shrq(\reg,16)
#endif
.endm
// Turn a constant key into the key of a property. A symbol keeps its tag.
.macro untag_key reg
#ifdef __aarch64__
  tbz \reg,49,.+8
  and \reg,\reg,0xffffffffffff
#else
  bt \reg,49
  jnc 981f
  untag \reg
981:
#endif
.endm
// A literal with its counts, so that a tagged string can point to it.
.macro js_text label,string,units=982f-981f-1
  .p2align 3
  .long 982f-981f-1,\units
\label:
981:
  .asciz "\string"
982:
.endm
// A row of a table of strings. The table starts at STR_HEAD in the first row.
.macro js_text_row label,string
  js_text \label,"\string"
  .space (1<<TEXT_ROW_SHIFT)-STR_HEAD-(.-\label)
.endm
// Set the zero flag for a string node.
.macro rope_test reg,tmp
#ifdef __aarch64__
  lsr \tmp,\reg,47
  sub \tmp,\tmp,0x1f000
  cmp \tmp,0xff5
#else
  mov \tmp,\reg
  shr \tmp,47
  cmp \tmp,0x1fff5
#endif
.endm
// Branch when a value known to be a string has a node.
.macro if_rope reg,label
#ifdef __aarch64__
  tbnz \reg,47,\label
#else
  bt \reg,47
  jc \label
#endif
.endm
// Remove STR_SPAN from counts.
.macro forget_span reg
#ifdef __aarch64__
  and \reg,\reg,0x7fffffffffffffff
#else
  btr \reg,63
#endif
.endm
// Join the counts of two texts whose surrogates do not meet. All registers
// differ. LEFT and RIGHT have no STR_SPAN.
.macro join_counts dst,left,right,tmp
#ifdef __aarch64__
  and \dst,\left,0xdfffffffffffffff
  and \tmp,\right,0xbfffffffffffffff
  add \dst,\dst,\tmp
#else
  mov \dst,\left
  btr \dst,61
  mov \tmp,\right
  btr \tmp,62
  add \dst,\tmp
#endif
.endm
.macro node_tag reg
#ifdef __aarch64__
  mov \reg,CellBase
  movk \reg,StrTag>>48&65535,lsl 48
#else
  mov \reg,StrTag+CellBase
#endif
.endm
.macro rope_node reg
#ifdef __aarch64__
  and \reg,\reg,0x7fffffffffff
#else
  shl \reg,17
  shr \reg,17
#endif
.endm
#ifdef __aarch64__
// Find the bytes and the length of ASCII text shorter than ROPE_MIN. TEXT is
// a string without its tag. Go to OTHER for the rest, or if a block read
// could cross a page. Clobbers: B, x16
.macro ascii_text text,len,bytes,other
  and \bytes,\text,0x7fffffffffff
  ldur \len,[\bytes,STR_COUNTS]
  tbz \text,47,994f
  ldr \bytes,[\bytes,STR_DATA]
  cbz \bytes,\other
994:
  ubfx B,\len,32,29
  and \len,\len,0xffffffff
  cmp B,\len
  b.NE \other
  cmp B,ROPE_MIN
  b.HS \other
  and x16,B,-16
  add x16,x16,\bytes
  and x16,x16,4095
  cmp x16,4080
  b.HI \other
.endm
#endif
// Decode a link of a buffer's view list. Zero ends the list.
.macro view_link reg,tmp
#ifdef __aarch64__
  eor \reg,\reg,\reg,asr 63
#else
  mov \tmp,\reg
  sar \tmp,63
  xor \reg,\tmp
#endif
.endm

// r = address of a table of the Intl data, see TABLE_* in engine.h. Keeps the flags.
// A semicolon starts a comment on Apple ARM64, so this needs two lines.
.macro intl_load reg,offset
  ld(\reg,S,INTL_TABLES)
  ld(\reg,\reg,\offset)
.endm
#define intl_table(r,table) intl_load r,8*table

// Flatten A in code without a frame.
.macro flat_leaf
  entry
  invoke(Lflatten)
#ifdef __aarch64__
  take(R,x30)
#else
  pop R
#endif
.endm

#include "object_cache.inc"

// Once settled, a rejected promise reuses the reaction tail to track
// its first observer, even when the handler belongs to another realm.
.macro observe_rejection promise
  ld(E,\promise,PROMISE_TAIL)
  cmp E,0
  eq 981f
  ld(F,E,UNHANDLED)
  minus(F,1)
  st(F,E,UNHANDLED)
  imm(F,0)
  st(F,\promise,PROMISE_TAIL)
981:
.endm

#ifdef __aarch64__

.macro js_registers
  mov x24,SCRIPT_BYTES
  mov JS_TAG,Tag
  mov ARRAY_TAG,ArrTag
  mov OBJECT_TAG,ObjTag
  mov FUNCTION_TAG,FnTag
.endm
#endif

// System libraries compare sp with the stack limits of the thread on Windows.
// Save them in front of the other registers. Lexit_registers restores them.
#ifdef _WIN32
.macro stack_save
#ifdef __aarch64__
  ldp x16,x17,[x18,8]
  stp x16,x17,[sp,-16]!
#else
  push qword ptr gs:[8]
  push qword ptr gs:[16]
#endif
.endm

// In: TOP = end of an engine stack. Clobbers TMP.
.macro stack_limits top,tmp
#ifdef __aarch64__
  sub \tmp,\top,STACK_SPACE
  stp \top,\tmp,[x18,8]
#else
  mov gs:[8],\top
  lea \tmp,[\top-STACK_SPACE]
  mov gs:[16],\tmp
#endif
.endm
#endif

.macro start_engine resume=0,nested=0
#ifdef _WIN32
  stack_save
#endif
#ifdef __aarch64__
  stp x29,x30,[sp,-160]!
  stp x19,x20,[sp,16]
  stp x21,x22,[sp,32]
  stp x23,x24,[sp,48]
  stp x25,x26,[sp,64]
  stp x27,x28,[sp,80]
  // Generated code can use d8-d15. Preserve the host's values across the run.
  stp d8,d9,[sp,96]
  stp d10,d11,[sp,112]
  stp d12,d13,[sp,128]
  stp d14,d15,[sp,144]
  js_registers
#else
  push rbp
  push rbx
  push r12
  push r13
  push r14
  push r15
  sub rsp,8
#endif
  mov S,arg0
  mov T,SP
.if !\nested
  ld(J,S,STACK_TOP)
#ifdef _WIN32
  stack_limits J,A
#endif
  mov SP,J
.endif
  keep(T,T)
  mov BP,SP
  imm(J,0)
.if !\resume
  // Compiled literals outlive the compiler header saved by eval and import.
  imm(A,-1)
  st(A,S,POOL_AT)
.endif
.endm

// Find the innermost entry frame if this code runs on its stack.
.macro entry_frame reg,tmp,none
  ld(\reg,S,REALM_ROOT)
  ld(\reg,\reg,ENTRY_FRAME)
  jz(\reg,\none)
  ld(\tmp,\reg,ENTRY_BP)
  cmp \tmp,BP
  ne \none
.endm

// Go to LABEL if the host wants to stop the script. Clobbers: T, flags
.macro interrupted label
#ifdef __aarch64__
  ldr w8,[S,INTERRUPT]
  cbz w8,.+8
  b \label
#else
  cmp dword ptr [S+INTERRUPT],0
  jne \label
#endif
.endm

.macro literal value
#ifdef __aarch64__
.if (\value) - Tag >= 0 && (\value) - Tag < 0x1000000
  tagged A,(\value) - Tag
.else
  ldr A,980f
  b 981f
980: .quad \value
981:
.endif
#else
  movabs A,\value
#endif
.endm

// The handler points at a jump to the catch block. Protect the lexical
// environment and the generated frame even when a nested call throws.
.macro protect
  keep(P,J)
  keep(K,R)
  ld(B,S,HANDLER)
  keep(B,A)
  mov B,SP
  st(B,S,HANDLER)
.endm

// Allocate in the root realm until root_end. An error becomes a RangeError
// of the current realm.
// Clobbers: A, B
.macro root_begin
  keep(S,D)
  ld(S,S,REALM_ROOT)
  addr(A,Lroot_failed)
  protect
.endm
// Clobbers: B, C, D
.macro root_end
  take(B,C)
  st(B,S,HANDLER)
  take(K,R)
  take(P,J)
  take(S,D)
.endm

.macro check_stack call=0,fail=Lthrow_stack
  mov T,SP
  // Leave room to construct and catch a RangeError in guest calls.
.if \call
  plus(T,CALL_BUDGET)
  cmp T,BP
  lo Lcall_overflow
.else
  plus(T,STACK_BUDGET)
  cmp T,BP
  lo \fail
.endif
.endm

// Keep the block that a unit adds code to.
.macro gen_unit_save unit,tmp
  ld(\tmp,S,EVAL_BLOCK)
  st(\tmp,\unit,UNIT_BLOCK)
  ld(\tmp,S,EVAL_POS)
  st(\tmp,\unit,UNIT_POS)
  ld(\tmp,S,EVAL_END)
  st(\tmp,\unit,UNIT_END)
.endm

// The end of the linear heap. The code of a waiting function has less room.
.macro heap_end reg
  ld(\reg,S,COMPILE_LAZY)
  jz(\reg,981f)
  ld(\reg,S,COMPILE_HEAP_LIMIT)
  jump 982f
981:
  mov \reg,S
  plus(\reg,SCRIPT_SIZE)
982:
.endm

// Branch if function descriptor DESC has no code yet.
.macro if_lazy desc,tmp,other,label
  ld(\tmp,\desc,ENTRY_PC)
  addr(\other,Lcompile_lazy_entry)
  cmp \tmp,\other
  eq \label
.endm

// Clear the unwound stack below C after the RangeError of a full pool. Later
// frames can leave words of it unset, which would keep the old values alive.
// Clobbers: B, D, flags
.macro clear_unwound
  ld(B,S,POOL_STATE)
  cmp B,POOL_TIGHT
  ls 983f
  imm(D,POOL_MARKED)
  st(D,S,POOL_STATE)
  minus(B,DEAD_STACK)
  // The setup of a realm has its own stack.
  mov D,B
  plus(D,STACK_SPACE)
  cmp D,C
  lo 983f
  imm(D,0)
982:
  cmp B,C
  hs 983f
  st(D,B,0)
  plus(B,8)
  jump 982b
983:
.endm

// Bytes for an array header and COUNT elements. An empty array has room for
// one, or its elements would start at the next cell and keep it alive.
.macro array_bytes dst,count
  mov \dst,\count
  cmp \dst,1
#ifdef __aarch64__
  cinc \dst,\dst,LO
#else
  adc \dst,0
#endif
  shlq(\dst,3)
  plus(\dst,ARR_HEADER)
.endm

// FLAGS stores the index of the first default plus one, when present.
.macro formal_length dst,src
  ld(\dst,\src,FLAGS)
  shlq(\dst,2)
  shrq(\dst,LENGTH_SHIFT+2)
  cmp \dst,0
  eq 981f
  minus(\dst,1)
  jump 982f
981:
  ld(\dst,\src,ARITY)
982:
.endm

.macro root_proto reg,tmp
  mov \reg,S
  plus(\reg,OBJECT_PROTO)
  imm(\tmp,ObjTag)
  bits(\reg,\tmp)
.endm

// Allocate a cell of KIND without a call. B is a multiple of 8, from SMALL_MIN on.
// Code that can run while a function is compiled must set CLOSED, since the pool is
// closed then.
// In: B = size in bytes
// Out: C = cell
// Clobbers: D, x16 on ARM64
// Preserves: B and all others
.macro reserve_cell slow,kind,closed=0,size=0
#ifdef __aarch64__
.if \closed
  ldr D,[S,HEAP]
  ldr x16,[S,POOL_AT]
  cmp D,x16
  b.LO \slow
.endif
.if \size
  ldr C,[S,(\kind>>8)+4*\size]
  ldr D,[S,(\kind>>8)+4*\size+BIN_END]
  add x16,C,\size
  cmp x16,D
  b.HI \slow
  str x16,[S,(\kind>>8)+4*\size]
.else
  cmp B,SMALL_MAX
  b.HI \slow
  add D,S,B,lsl 2
  ldr C,[D,\kind>>8]
  ldr x16,[D,(\kind>>8)+BIN_END]
  sub x16,x16,C
  cmp x16,B
  b.LO \slow
  add x16,C,B
  str x16,[D,\kind>>8]
.endif
#else
.if \closed
  mov D,[S+HEAP]
  cmp D,[S+POOL_AT]
  jb \slow
.endif
  cmp B,SMALL_MAX
  ja \slow
  mov C,[S+B*4+(\kind>>8)]
  lea D,[C+B]
  cmp D,[S+B*4+(\kind>>8)+BIN_END]
  ja \slow
  mov [S+B*4+(\kind>>8)],D
#endif
.endm

#ifdef __aarch64__
// Allocate a text of 40 bytes without a frame. A shorter one would leave this bin empty.
// Out: C = cell
// Clobbers: B, D, x15 to x17
.macro reserve_text closed=0
  mov B,40
  reserve_cell 991f,KIND_LEAF,\closed,40
  b 992f
991:
  stp x30,xzr,[sp,-16]!
  reserve KIND_LEAF
  ldr x30,[sp],16
992:
.endm
#endif

// Allocate B bytes for a cell of KIND, see Lreserve.
.macro reserve kind
#ifdef __aarch64__
  imm32 D,\kind
#else
  mov ecx,\kind
#endif
  invoke(Lreserve)
.endm

// Pass KIND to Lallocate_cell.
.macro cell_kind kind
#ifdef __aarch64__
  imm32 x17,\kind
#else
  mov dword ptr [S+POOL_KIND],\kind
#endif
.endm

// Allocate C bytes for a cell of KIND, see Lallocate_cell.
.macro allocate kind,name=Lallocate_cell,call=
  cell_kind \kind
.ifb \call
  invoke(\name)
.else
  \call \name
.endif
.endm

// Lallocate_object for a cell of another kind.
.macro allocate_object kind
#ifdef __aarch64__
  imm32 D,\kind
#else
  mov ecx,\kind
#endif
  invoke(Lallocate_as)
.endm


#ifdef __aarch64__
// Map the first two letters of a name to a bit of OBJECT_KEYS_MASK.
.macro first_letters dst,key,tmp
  ldrb \tmp,[\key]
  cbz \tmp,971f
  ldrb \tmp,[\key,1]
  lsl \tmp,\tmp,2
971:
  ldrb \dst,[\key]
  add \dst,\dst,\tmp
.endm

// One of 64 bits for a raw name or a tagged symbol. DST and TMP are the
// numbers of registers.
.macro key_bit dst,key,tmp
  lsr x\dst,\key,4
  cmp \key,JS_TAG
  b.HS 972f
  first_letters w\dst,\key,w\tmp
972:
  mov x\tmp,1
  lsl x\dst,x\tmp,x\dst
.endm
#endif

// Array patterns skip the iterator until a script changes one of its methods.
// CLOBBERS tmp.
.macro invalidate_iteration slot,tmp
  ld(\tmp,\slot,PROP_FLAGS)
  mask(\tmp,ITERATION_SLOT)
  cmp \tmp,0
  eq 987f
  invoke(Literation_changed)
987:
.endm

// Point dst at the count slots behind the header of an array cell. Without
// slots it stays in the header: the address behind the cell belongs to the
// next one, which the collector would keep.
.macro inline_elements dst,cell,count
#ifdef __aarch64__
  cmp \count,0
  cset \dst,EQ
  sub \dst,\cell,\dst,lsl 3
  add \dst,\dst,ARR_HEADER
#else
  cmp \count,1
  sbb \dst,\dst
  lea \dst,[\cell+\dst*8+ARR_HEADER]
#endif
.endm

// Optimized code can embed a watched method, prototype or builtin.
.macro invalidate_method_write object,slot
#ifdef __aarch64__
  ldr x16,[\slot,PROP_FLAGS]
  tbz x16,NATIVE_PINNED_BIT,983f
  and x16,x16,~NATIVE_PINNED
  str x16,[\slot,PROP_FLAGS]
  b 984f
983:
  ldr x16,[\slot,16]
  cmp x16,OBJECT_TAG
  b.HS 984f
  ldr x16,[\object,8]
  cmp x16,ArrayProto
  b.EQ 984f
  cmp x16,FnPrototype
  b.NE 985f
984:
  invalidate_prototype \object,[\slot,PROP_KEY]
985:
#endif
.endm

// Hash a flat text for the table of a CaseIndex: words from its end, then the first one.
// Two halves or three bytes overlap in a short text. Lcase_hash has the same for x64.
// HASH is the number of bytes at first. The others are the numbers of free registers.
#define CASE_HASH 0x9e3779b97f4a7c15
#ifdef __aarch64__
.macro case_hash text,hash,at,word,high,factor
  mov x\factor,CASE_HASH&0xffff
  movk x\factor,CASE_HASH>>16&0xffff,lsl 16
  movk x\factor,CASE_HASH>>32&0xffff,lsl 32
  movk x\factor,CASE_HASH>>48&0xffff,lsl 48
  subs x\at,x\hash,8
  b.LO 962f
  b.EQ 963f
961:
  ldr x\word,[\text,x\at]
  eor x\hash,x\hash,x\word
  umulh x\high,x\hash,x\factor
  mul x\hash,x\hash,x\factor
  eor x\hash,x\hash,x\high
  subs x\at,x\at,8
  b.HI 961b
963:
  ldr x\word,[\text]
  b 965f
962:
  subs x\at,x\hash,4
  b.LO 964f
  ldr w\word,[\text]
  ldr w\high,[\text,x\at]
  orr x\word,x\word,x\high,lsl 32
  b 965f
964:
  ldrb w\word,[\text]
  lsr x\at,x\hash,1
  ldrb w\high,[\text,x\at]
  orr x\word,x\word,x\high,lsl 8
  sub x\at,x\hash,x\at
  ldrb w\high,[\text,x\at]
  orr x\word,x\word,x\high,lsl 32
965:
  eor x\hash,x\hash,x\word
  umulh x\high,x\hash,x\factor
  mul x\hash,x\hash,x\factor
  eor x\hash,x\hash,x\high
.endm
#endif

// Give the key if nothing else changes, in a register or in memory.
.macro invalidate_prototype object,key:vararg
#ifdef __aarch64__
  ldr x16,[\object,NONEXT]
  tbz x16,2,986f
  stp x0,x30,[sp,-16]!
  .ifb \key
  mov x17,0
  .else
  .ifc \key,B
  mov x17,B
  .else
  ldr x17,\key
  .endif
  .endif
  mov x0,\object
  bl Linterp_invalidate
  ldp x0,x30,[sp],16
986:
#endif
.endm

// Forget the memory that machine code has checked. CLOBBERS tmp.
.macro forget_memory script,tmp
  add \tmp,\script,0x2000
  .irp offset,0,16,32,48,64,80,96,112,128,144,160
    stp xzr,xzr,[\tmp,VIEW_CACHE-0x2000+\offset]
  .endr
.endm

// Read a counter that runs at a constant rate. Clobbers on x64: A, C
.macro mark_ticks dst
#ifdef __aarch64__
  mrs \dst,cntvct_el0
#else
  rdtsc
  shl C,32
  or A,C
#endif
.endm

// Address of a table in native_table.
.macro native_address reg,label
#ifdef __aarch64__
  far_addr \reg,\label
#else
  addr(\reg,\label)
#endif
.endm

// A = first argument of a built-in function, or undefined. See Lnative_method.
.macro native_first
#ifdef __aarch64__
  mov A,JS_TAG
  cbz F,991f
#else
  mov A,Tag
  test F,F
  jz 991f
#endif
  ld(A,D,-16)
991:
.endm

// End the life of every cached descriptor. CLOBBERS tmp.
.macro forget_members script,tmp,indexes=0
  ld(\tmp,\script,MEMBER_EPOCH)
  plus(\tmp,1)
  st(\tmp,\script,MEMBER_EPOCH)
  imm(\tmp,0)
  st(\tmp,\script,CACHE_CONFLICTS)
#ifdef __aarch64__
  str xzr,[\script,ARRAY_SPECIES_CACHE]
  str xzr,[\script,ARRAY_SPECIES_CACHE+8]
  str xzr,[\script,OBJECT_KEYS_HEAD]
.if \indexes
  forget_memory \script,\tmp
.endif
#else
  mov qword ptr [\script+ARRAY_SPECIES_CACHE],0
  mov qword ptr [\script+ARRAY_SPECIES_CACHE+8],0
#endif
.endm

// Use few rows of the weak tables again.
.macro start_caches script,tmp
  imm(\tmp,CACHE_ROWS-1)
  st(\tmp,\script,CACHE_MASK)
  imm(\tmp,REGEXP_ROWS-1)
  st(\tmp,\script,REGEXP_MASK)
  imm(\tmp,TEXT_HASH_ROWS-1)
  st(\tmp,\script,TEXT_HASH_MASK)
  ld(\tmp,\script,PROPERTY_EPOCH)
  plus(\tmp,1)
  st(\tmp,\script,PROPERTY_EPOCH)
.endm

// The code of any realm can edit an object of another one, and each realm caches
// lookups in its own objects.
.macro forget_descriptors tmp,realm,indexes=0,places=1
  ld(\realm,S,REALM_ROOT)
986:
.if \places
  ld(\tmp,\realm,PROPERTY_EPOCH)
  plus(\tmp,1)
  st(\tmp,\realm,PROPERTY_EPOCH)
.endif
  forget_members \realm,\tmp,\indexes
  imm(\tmp,0)
  st(\tmp,\realm,INDEX_OWNER)
  ld(\realm,\realm,REALM_NEXT)
  jnz(\realm,986b)
.endm

// Set DST to the byte of PLACE_HOLDERS for a raw object. TABLE = MEMBER_TABLE.
.macro holder_byte dst,object,table,tmp
  mov \dst,\object
  shrq(\dst,4)
  mov \tmp,\dst
  shrq(\tmp,12)
  xorq(\dst,\tmp)
  mask(\dst,HOLDER_GROUPS-1)
  plus(\dst,\table)
  minus(\dst,PLACE_HOLDERS)
.endm

// A cache keeps a property of a raw object or its absence, see Ldescriptors_changed.
// Clobbers: E, F, G
.macro depend_on object
  ld(G,S,MEMBER_TABLE)
  jz(G,982f)
  holder_byte E,\object,G,F
  imm(F,1)
  put(f,E,0)
982:
.endm

// See layout_integrity.inc. Set LEVEL to the integrity level of raw layout LAYOUT of this realm, or zero.
// Clobbers: TMP
.macro layout_level level,layout,tmp
  ld(\tmp,S,SHAPE_BASE)
  mov \level,\layout
  minus(\level,\tmp)
  imm(\tmp,0x1000000-4096)
  cmp \level,\tmp
  imm(\level,0)
  hs 976f
#ifdef __aarch64__
  ldr \tmp,[\layout,SHAPE_FACT]
  tbz \tmp,FACT_FIXED_BIT,976f
#else
  // Only such a layout has no room for its own keys.
  cmp qword ptr [\layout-24],0
  jne 976f
#endif
  ld(\tmp,\layout,0)
  plus(\tmp,\layout)
  ld(\level,\tmp,8)
976:
.endm

// Go from the layout of a sealed or frozen object to the one that extensible
// objects have. In: KIND = kind word with a layout of this realm.
// Clobbers: TMP, TMP2, TMP3
.macro open_layout kind,tmp,tmp2,tmp3
  mov \tmp,\kind
  untag \tmp
  layout_level \tmp2,\tmp,\tmp3
  jz(\tmp2,975f)
  ld(\tmp2,\tmp,0)
  plus(\tmp2,\tmp)
  ld(\tmp2,\tmp2,16)
  xorq(\kind,\tmp)
  xorq(\kind,\tmp2)
975:
.endm

// Set a flag that holds for the prototypes of all realms.
.macro flag_realms field,tmp,realm
  ld(\realm,S,REALM_ROOT)
985:
  imm(\tmp,1)
  st(\tmp,\realm,\field)
  ld(\realm,\realm,REALM_NEXT)
  jnz(\realm,985b)
.endm

// The exec method of a changed RegExp.prototype needs a new lookup.
.macro forget_exec object,tmp,realm
  ld(\realm,S,REALM_ROOT)
984:
  mov \tmp,\object
  minus(\tmp,\realm)
  cmp \tmp,REGEXP_PROTO
  ne 983f
  imm(\tmp,0)
  st(\tmp,\realm,REGEXP_EXEC_SLOT)
983:
  ld(\realm,\realm,REALM_NEXT)
  jnz(\realm,984b)
.endm

// Branch if a raw string is the key of a private name in a layout.
.macro if_hidden key,tmp,byte,where
#ifdef __aarch64__
  ldrb \byte,[\key]
  cmp \tmp,HIDDEN_NAME
  eq \where
#endif
.endm

// A key that no lookup can name. Enumeration skips it as a private name.
.macro dead_key reg,tmp
  imm(\reg,Tag)
  imm(\tmp,CellBase)
  bits(\reg,\tmp)
  plus(\reg,SymbolCell+PrivateBase)
.endm

// Clear the decoded strings, cached concatenations and the prepend buffer. CLOBBERS A-C.
.macro forget_views
#ifdef __aarch64__
  str xzr,[S,REGEXP_INPUT]
  str xzr,[S,REGEXP_LONG]
  // Rows of an older epoch never match, but would keep their strings.
  mov A,CONCAT_CACHE
  add A,A,S
  add B,A,1024
990:
  stp xzr,xzr,[A],32
  stp xzr,xzr,[A,-16]
  cmp A,B
  b.LO 990b
#endif
  ld(A,S,REGEXP_EPOCH)
  plus(A,1)
  st(A,S,REGEXP_EPOCH)
  mov A,S
  plus(A,0x2000)
  plus(A,UNIT_VIEWS-0x2000)
  imm(B,256/8+3)
  imm(C,0)
990:
  st(C,A,0)
  plus(A,8)
  minus(B,1)
  cmp B,0
  ne 990b
  mov A,S
  plus(A,TEXT_UNITS)
  .irp row,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15
  st(C,A,\row*32)
  .endr
  st(C,S,GROW_TOP)
  .irp row,0,16,32,48
    st(C,S,SCAN_TIMES+\row)
  .endr
.endm

// Reset the linear heap to REG unless REG points into the pool.
.macro release_units reg,tmp
  ld(\tmp,S,POOL_MARK)
  cmp \reg,\tmp
  lo 988f
  st(\reg,S,HEAP)
988:
.endm

// The 32-byte row for KEY in the weak table of 1 << BITS rows at OFFSET.
.macro weak_row dst,key,tmp,bits,offset
  calendar_const \dst,0x9e3779b1
  product \dst,\key
  low32 \dst
  shrq(\dst,32-\bits)
  shlq(\dst,5)
  ld(\tmp,S,MEMBER_TABLE)
  minus(\tmp,\offset)
  plus(\dst,\tmp)
.endm

// Count a row that loses another key of this epoch, see CACHE_MASK.
// Clobbers: \tmp, \tmp2, flags
.macro cache_replace tmp,tmp2,rows=CACHE_MASK,count=CACHE_CONFLICTS,max=CACHE_MAX
  ld(\tmp,S,\rows)
  ld(\tmp2,S,\count)
  plus(\tmp2,2)
  cmp \tmp2,\tmp
  lo 986f
  shlq(\tmp,1)
  bits(\tmp,1)
  mask(\tmp,\max-1)
  st(\tmp,S,\rows)
  imm(\tmp2,0)
986:
  st(\tmp2,S,\count)
.endm

// Before KEY takes over a row: count it if the row has another key of this
// epoch. AT and EPOCH are offsets in the row.
// Clobbers: \tmp, \tmp2, flags
.macro cache_conflict row,key,tmp,tmp2,epoch=24,at=0
  ld(\tmp,S,MEMBER_EPOCH)
  ld(\tmp2,\row,\epoch)
  cmp \tmp,\tmp2
  ne 987f
  ld(\tmp,\row,\at)
  cmp \tmp,\key
  eq 987f
  cache_replace \tmp,\tmp2
987:
.endm

// Set DST to the row of the text KEY, see STRING_CURSOR_BITS. Clobbers TMP, x16.
.macro text_row dst,key,tmp
  weak_row \dst,\key,\tmp,STRING_CURSOR_BITS,STRING_CURSOR_OFFSET
  ld(\tmp,\dst,0)
  cmp \tmp,\key
  ne 985f
#ifdef __aarch64__
  ldr x16,[\dst,24]
  ldr \tmp,[S,REGEXP_EPOCH]
  cmp \tmp,x16
#else
  mov \tmp,[S+REGEXP_EPOCH]
  cmp \tmp,[\dst+24]
#endif
  eq 986f
985:
  st(\key,\dst,0)
  imm(\tmp,0)
  st(\tmp,\dst,8)
  st(\tmp,\dst,16)
  ld(\tmp,S,REGEXP_EPOCH)
  st(\tmp,\dst,24)
986:
.endm

// Keep the address of the marks from the last word of a row.
.macro row_marks reg
#ifdef __aarch64__
  and \reg,\reg,(1<<ROW_CREDIT)-1
#else
  shl \reg,64-ROW_CREDIT
  shr \reg,64-ROW_CREDIT
#endif
.endm

// Set DST to the entry of the text at SRC, see TEXT_UNITS.
.macro text_entry dst,src
#ifdef __aarch64__
  ubfx \dst,\src,CHAR_SHIFT,TEXT_UNITS_BITS
  add \dst,S,\dst,lsl 5
#else
  mov \dst,\src
  shrq(\dst,CHAR_SHIFT)
  mask(\dst,(1<<TEXT_UNITS_BITS)-1)
  shlq(\dst,5)
  plus(\dst,S)
#endif
  plus(\dst,TEXT_UNITS)
.endm

// Set WORDS words at AT to zero.
.macro clear_words at,words
  .irp word,0,1,2,3
  .if \word<\words
#ifdef __aarch64__
  str xzr,[\at,\word*8]
#else
  mov qword ptr [\at+\word*8],0
#endif
  .endif
  .endr
.endm

// An engine descriptor inherits nothing from Object.prototype.
.macro drop_proto object,tmp,null
  mov \tmp,\object
  untag \tmp
  tagged \null,1
  st(\null,\tmp,PROTO)
.endm

// Set the non-extensible flag. Keep a private record but forget an index.
.macro seal_object object,tmp
  ld(\tmp,\object,NONEXT)
  cmp \tmp,0
  negv 987f
  imm(\tmp,0)
987:
  bits(\tmp,1)
  st(\tmp,\object,NONEXT)
.endm

// Test the non-extensible flag.
.macro sealed_object reg,object
  ld(\reg,\object,NONEXT)
  mask(\reg,1)
  cmp \reg,0
.endm

// Decode the two bytes after a lead byte 237 into A, for Lencode_utf8 to
// join a raw low surrogate with an escaped high one. CLOBBERS E.
.macro surrogate_tail cursor
  byte(a,\cursor,0)
  byte(e,\cursor,1)
  plus(\cursor,2)
  mask(A,63)
  shlq(A,6)
  mask(E,63)
  bits(A,E)
  plus(A,0xd000)
.endm

// Allocate a runtime record. Other registers are kept.
.macro record_cell dst,bytes,kind
  cell_kind \kind
#ifdef __aarch64__
  .ifc \dst,x2
  keep(D,x30)
  mov C,\bytes
  bl Lallocate_cell
  take(D,x30)
  .else
  keep(C,x30)
  mov C,\bytes
  bl Lallocate_cell
  mov \dst,C
  take(C,x30)
  .endif
#else
  .ifc \dst,rdx
  mov C,\bytes
  call Lallocate_cell
  .else
  push C
  mov C,\bytes
  call Lallocate_cell
  mov \dst,C
  pop C
  .endif
#endif
.endm

// Sparse arrays keep a logical length after the backing object's header.
.macro array_length dst,arr,tmp
  ld(\tmp,\arr,ARR_BACKING)
  ld(\dst,\arr,ARR_LENGTH)
  cmp \tmp,0
  eq 979f
  untag \tmp
  ld(\tmp,\tmp,SPARSE_LENGTH)
  cmp \tmp,\dst
  ls 979f
  mov \dst,\tmp
979:
.endm

// Set DST to the row of the raw text KEY, see TEXT_HASH_ROWS. The product spreads
// cells of any size. Clobbers: \tmp, flags
.macro text_hash_row dst,key,tmp
  calendar_const \dst,0x9e3779b1
  product \dst,\key
  shrq(\dst,20)
  ld(\tmp,S,TEXT_HASH_MASK)
  mask(\dst,\tmp)
  shlq(\dst,4)
  ld(\tmp,S,MEMBER_TABLE)
  plus(\dst,\tmp)
  minus(\dst,TEXT_HASH_OFFSET)
.endm

// Find the entry of an object, which is equal only to itself.
// In: B = raw collection, E = key above ArrTag
// Out: H = entry. Clobbers: D, F and flags
.macro object_entry miss
  ld(H,B,COLLECTION_MASK)
  jz(H,\miss)
  mov D,E
  .irp bits,32,16,8,3
    mov F,D
    shrq(F,\bits)
    xorq(D,F)
  .endr
  mask(H,D)
  shlq(H,3)
  ld(F,B,COLLECTION_TABLE)
  plus(H,F)
  ld(H,H,0)
  jz(H,\miss)
985:
  ld(F,H,COLLECTION_KEY)
  cmp F,E
  eq 986f
  ld(H,H,COLLECTION_CHAIN)
  jnz(H,985b)
  jump \miss
986:
.endm

.macro typed_immutable view,tmp
  ld(\tmp,\view,TYPED_FLAGS)
#ifdef __aarch64__
  tst \tmp,TB_IMMUTABLE
#else
  mask(\tmp,TB_IMMUTABLE)
  cmp \tmp,0
#endif
.endm

.macro if_proxy obj,tmp,marker,where
  mov \tmp,\obj
  shrq(\tmp,48)
  bits(\tmp,2)
  imm(\marker,65535)
  cmp \tmp,\marker
  ne 987f
  mov \tmp,\obj
  untag \tmp
  ld(\tmp,\tmp,8)
  addr(\marker,Lproxy_marker)
  cmp \tmp,\marker
  eq \where
987:
.endm

.macro if_private key,tmp,where
  cell_test \key,\tmp,3
  eq \where
.endm

// Compare the tag and the kind bits of a primitive cell.
.macro cell_test value,tmp,kind
#ifdef __aarch64__
  lsr \tmp,\value,47
  bfi \tmp,\value,17,2
#else
  mov \tmp,\value
  ror \tmp,47
  and \tmp,0x7ffff
#endif
  imm(T,Tag)
  shrq(T,47)
  plus(T,1)
  .if \kind
  plus(T,\kind*0x20000)
  .endif
  cmp \tmp,T
.endm

.macro cell_ptr reg
#ifdef __aarch64__
  and \reg,\reg,0x7ffffffffff8
#else
  shlq(\reg,17)
  shrq(\reg,20)
  shlq(\reg,3)
#endif
.endm

// Branch to YES if the offset from Tag is a symbol. C is scratch.
.macro symbol_offset reg,yes
  cmp \reg,Primitive
  lo 989f
  imm(C,CellBase)
  cmp \reg,C
  lo \yes
  imm(C,CellBase*2)
  cmp \reg,C
  hs 989f
  mov C,\reg
  mask(C,1)
  cmp C,0
  ne \yes
989:
.endm

// The initializers of an activation that began before its class was fused.
.macro fused_fields dst,closure,tmp
  ld(\dst,\closure,INSTANCE_LIST)
  ld(\tmp,\closure,8)
  ld(\tmp,\tmp,FNDESC_FUSED)
  cmp \tmp,4096
  negv 981f
  ld(\dst,\dst,FUSE_LIST)
981:
.endm

// A = the text of the stub with the return address REG. Clobbers: B, C
#ifdef __aarch64__
#define STUB_SIZE 8 // instruction, call of a routine
#else
#define STUB_SIZE 5
#endif
.macro stub_text reg
#ifdef __aarch64__
  adr B,Lthrow_stubs+STUB_SIZE
  sub B,\reg,B
#else
  lea B,[rip+Lthrow_stubs+STUB_SIZE]
  sub B,\reg
  neg B
#endif
  addr(A,Ltexts)
988:
  jz(B,989f)
  // The texts are in the order of the stubs.
987:
  byte(c,A,0)
  plus(A,1)
  jnz(C,987b)
  minus(B,STUB_SIZE)
  jump 988b
989:
.endm
// Make a string of the raw text REG, which can be anywhere. Uses the frame.
.macro text_value reg,maker=Lcopy_cstring
.ifnc \reg,A
  keep(A,A)
  mov A,\reg
  invoke(\maker)
  mov \reg,A
  ld(A,SP,0)
  plus(SP,16)
.else
  invoke(\maker)
.endif
.endm
// The same for the name of a property or a function.
.macro key_value reg
  text_value \reg,Lkey_value
.endm
// Set OUT to the UTF-16 units that start in the 16 bytes of WTF-8 text
// in the first vector register. unit_masks sets up two others.
.macro unit_masks
#ifdef __aarch64__
  movi v2.16b,0xbf
  movi v3.16b,0xf0
#else
  pcmpeqb xmm2,xmm2
  movdqa xmm3,xmm2
  movdqa xmm1,xmm2
  psrlw xmm2,15
  psllw xmm2,6
  packuswb xmm2,xmm2
  pxor xmm2,xmm1
  psrlw xmm3,12
  packuswb xmm3,xmm3
  pxor xmm3,xmm1
#endif
.endm
.macro count_units out
#ifdef __aarch64__
  // Each match is -1.
  cmgt v1.16b,v0.16b,v2.16b
  cmhs v0.16b,v0.16b,v3.16b
  add v0.16b,v0.16b,v1.16b
  neg v0.16b,v0.16b
  addv b0,v0.16b
  fmov \out,d0
#else
  movdqa xmm1,xmm0
  pcmpgtb xmm1,xmm2
  movdqa xmm4,xmm0
  pmaxub xmm4,xmm3
  pcmpeqb xmm4,xmm0
  paddb xmm1,xmm4
  pxor xmm4,xmm4
  psubb xmm4,xmm1
  pxor xmm1,xmm1
  psadbw xmm4,xmm1
  pshufd xmm1,xmm4,0x4e
  paddd xmm1,xmm4
  movq \out,xmm1
#endif
.endm

// Turn a small unsigned integer into a number. Clobbers: d0
.macro number_value reg
#ifdef __aarch64__
  ucvtf d0,\reg
  fmov \reg,d0
#else
  cvtsi2sd xmm0,\reg
  movq \reg,xmm0
#endif
.endm
// The number of units that COUNTS has.
.macro text_units dst,counts
#ifdef __aarch64__
  ubfx \dst,\counts,32,29
#else
  mov \dst,\counts
  shl \dst,3
  shr \dst,35
#endif
.endm
// Go to LABEL unless COUNTS are those of ASCII text. Clobbers: TMP
.macro text_wide counts,tmp,label
  mov \tmp,\counts
  shrq(\tmp,32)
  xorq(\tmp,\counts)
  low32 \tmp
  jnz(\tmp,\label)
.endm
