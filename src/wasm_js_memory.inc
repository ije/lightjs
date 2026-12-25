// One stable mapping per memory, shared by JS views and all importing instances.
// In: A = descriptor
// Out: A = handle
Lwasm_alloc_memory:
  entry
  mov R,A
  ld(B,R,Pages)
  mov C,B
  low32 C
  cmp C,MaxMemoryPages
  hi Lthrow_range_error
  ld(D,R,Shared)
  jz(D,1f)
  mov A,S
  mov B,R
  imm(C,0)
  system(js_shared_memory)
  cmp A,0
  eq Lthrow_range_error
  leave
1:
  shrq(B,32)
  shlq(B,16)
  plus(B,MemBytes)
  mov D,C
  shlq(D,16)
  imm(C,MAP_MEMORY)
  mov A,S
  system(js_wasm_alloc)
  cmp A,0
  eq Lthrow_range_error
  ld(B,R,MemBound)
  st(B,A,MemBound)
  st(A,A,MemRecord)
  ld(B,R,Memory64)
  st(B,A,Memory64)
  ld(B,R,Pages)
  st(B,A,Pages)
  mov B,A
  plus(B,MemBytes)
  st(B,A,Memory)
  ld(B,S,WASM_STATE)
  st(B,A,MemState)
  leave

// A is the handle of the memory, B the page delta. Return the old count or -1.
Lwasm_grow:
  ld(D,A,MemShared)
  jz(D,Lwasm_grow_pages)
  entry
  keep(A,B)
  mov A,S
  system(js_shared_lock)
  take(A,B)
  invoke(Lwasm_grow_pages)
  keep(A,A)
  mov A,S
  system(js_shared_unlock)
  take(A,B)
  leave

// The same with the lock of shared buffers held if the memory is shared.
Lwasm_grow_pages:
  entry
  mov R,A
  cmp B,MaxMemoryPages
  hi 3f
  ld(H,R,MemRecord)
  ld(D,H,Pages)
  shrq(D,32)
#ifdef __aarch64__
  add G,H,Pages
1:
  ldaxr wa,[G]
  add E,A,B
  cmp E,D
  hi 3f
  stlxr wf,we,[G]
  cbnz wf,1b
#else
  mov eax,[H+Pages]
1:
  lea E,[A+B]
  cmp E,D
  ja 3f
  lock cmpxchg [H+Pages],r8d
  jne 1b
#endif
  ld(C,R,MemState)
  ld(D,C,MapCharge)
  shlq(B,16)
  plus(D,B)
  st(D,C,MapCharge)
  keep(A,A)
  ld(C,R,MemBuffer)
  ld(D,R,MemShared)
  jnz(D,4f)
  jz(C,2f)
  untag C
  ld(D,C,TB_FLAGS)
  mask(D,1)
  jnz(D,5f)
  // Fixed-length buffers detach even for grow(0).
  invoke(Lwasm_detach)
2:
  take(A,B)
  leave
4:
  // Shared buffers of a fixed length retain their size.
  jz(C,1f)
  untag C
  ld(D,C,TB_FLAGS)
  jnz(D,1f)
  st(D,R,MemBuffer)
1:
  ld(C,R,MemObject)
  jz(C,2b)
  untag C
  ld(C,C,WASM_GROWABLE)
  jz(C,2b)
  untag C
  ld(A,R,MemRecord)
  ld32(a,A,Pages)
  shlq(A,16)
  invoke(Lshared_resize)
  jump 2b
5:
  ld32(a,R,Pages)
  shlq(A,16)
  invoke(Lbuffer_adjust)
  jump 2b
3:
  imm(A,-1)
  leave

// Detach the buffer of the private memory R.
Lwasm_detach:
  entry
  ld(C,R,MemBuffer)
  imm(A,0)
  st(A,R,MemBuffer)
  untag C
  ld(D,C,TB_FLAGS)
  bits(D,2)
  st(D,C,TB_FLAGS)
  invoke(Lbuffer_adjust)
  leave

// SharedArrayBuffer.prototype.grow for the buffers of a memory. The caller holds
// the lock of shared buffers.
// In: C = first growable buffer, A = new length
// Out: A = -1 on failure
Lwasm_grow_shared:
  ld(C,C,TB_BYTES+16)
  untag C
  ld(C,C,WASM_POINTER)
  ld(D,C,MemRecord)
  ld32(b,D,Pages)
  shlq(B,16)
  cmp A,B
  lo 1f
  minus(A,B)
  mov B,A
  mask(A,65535)
  jnz(A,1f)
  shrq(B,16)
  mov A,C
  jump Lwasm_grow_pages
1:
  imm(A,-1)
  ret

// Return a growable buffer for the shared memory R. All of them are on the list
// of the first one, which WASM_GROWABLE of the memory object keeps.
Lwasm_growable:
  entry
  ld(D,R,MemObject)
  untag D
  ld(A,D,WASM_GROWABLE)
  jz(A,1f)
  untag A
  invoke(Lshared_wrapper)
  keep(A,C)
  mov A,C
  invoke(Lshared_follow)
  take(A,C)
  jump 2f
1:
  imm(A,0)
  imm(B,8)
  imm(C,0)
  imm(E,SharedMarker)
  invoke(Lbuffer_make)
  ld(D,R,MemRecord)
  ld(B,D,Memory)
  st(B,C,TB_DATA)
  ld(B,D,MemBound)
  minus(B,1)
  shlq(B,16)
  st(B,C,TB_MAX)
  imm(B,TB_WASM+1)
  st(B,C,TB_FLAGS)
  ld(D,R,MemObject)
  st(D,C,TB_BYTES+16)
  keep(A,C)
  mov A,S
  system(js_shared_lock)
  take(A,C)
  ld(D,R,MemRecord)
  ld32(b,D,Pages)
  shlq(B,16)
  st(B,C,TB_SIZE)
  ld(D,R,MemObject)
  untag D
  st(A,D,WASM_GROWABLE)
  keep(A,C)
  mov A,S
  system(js_shared_unlock)
  take(A,C)
2:
  imm(B,1)
  st(B,C,NONEXT)
  st(A,R,MemBuffer)
  leave

// ArrayBuffer.prototype.resize for the buffer B of a memory. A = new length.
Lwasm_resize:
  ld(D,B,TB_MAX)
  cmp A,D
  hi Lthrow_range_error
  ld(D,B,TB_SIZE)
  cmp A,D
  lo Lthrow_range_error
  minus(A,D)
  mov D,A
  mask(D,65535)
  cmp D,0
  ne Lthrow_range_error
  ld(C,B,TB_BYTES)
  mov B,A
  shrq(B,16)
  untag C
  ld(A,C,WASM_POINTER)
  invoke(Lwasm_grow)
  cmp A,-1
  eq Lthrow_range_error
  imm(A,Tag)
  jump Ldispatch_done

// Guest helper ABI: operands, opcode with memory index, immediate, instance.
wasm_entry js_wasm_memory
  entry
  mov R,arg0
  mov E,B
  shrq(E,RtMemoryShift)
  shlq(E,3)
  mov H,E
  plus(E,D)
  ld(E,E,MemStates)
  mask(B,RtOpcodeMask)
  cmp B,RtDataDrop
  eq Lwasm_drop
  ld(F,E,Memory64)
  ld(G,R,0)
  cmp F,0
  ne 1f
  low32 G
1:
  cmp B,OpMemoryGrow
  ne 2f
  ld(A,D,AtMemories)
  ld(A,A,H)
  mov B,G
  // Guest code keeps its own value in S. Growing a memory that JS has seen
  // detaches the buffer, which reads the realms from the script.
  keep(F,S)
  ld(S,D,VmScript)
  invoke(Lwasm_grow)
  take(F,S)
  cmp F,0
  ne Lwasm_mem_result
  low32 A
  jump Lwasm_mem_result
2:
  ld(H,E,Pages)
  low32 H
  shlq(H,16)
  cmp G,H
  hi Lwasm_mem_trap
  minus(H,G)
  ld(A,E,Memory)
  plus(A,G)
  cmp B,RtAtomicNotify
  hs Lwasm_wait
  ld(G,R,16)
  cmp F,0
  ne 3f
  low32 G
3:
  cmp B,RtMemoryInit
  eq Lwasm_init_data
  cmp B,RtMemoryCopy
  eq Lwasm_copy
  cmp G,H
  hi Lwasm_mem_trap
  ld(B,R,8)
  mov C,G
  system(memset)
  jump Lwasm_mem_ok

Lwasm_drop:
  shlq(C,4)
  plus_at C,D,AtSegments
  imm(A,0)
  st(A,C,8)
  jump Lwasm_mem_ok
Lwasm_init_data:
  shlq(C,4)
  plus_at C,D,AtSegments
  ld(B,C,0)
  ld(E,C,8)
  jump 1f
Lwasm_copy:
  shlq(C,3)
  plus(C,D)
  ld(C,C,MemStates)
  ld(B,C,Memory)
  ld(E,C,Pages)
  low32 E
  shlq(E,16)
  ld(F,C,Memory64)
  cmp F,0
  ne 2f
1:
  low32 G
  ld(C,R,8)
  low32 C
  jump 3f
2:
  ld(C,R,8)
3:
  cmp G,H
  hi Lwasm_mem_trap
  cmp C,E
  hi Lwasm_mem_trap
  minus(E,C)
  cmp G,E
  hi Lwasm_mem_trap
  cmp G,0
  eq Lwasm_mem_ok
  plus(B,C)
  mov C,G
  system(memmove)
  jump Lwasm_mem_ok

Lwasm_wait:
  cmp C,H
  hi Lwasm_mem_trap
  minus(H,C)
  plus(A,C)
  imm(C,4)
  cmp B,RtAtomicWait64
  ne 1f
  imm(C,8)
1:
  cmp H,C
  lo Lwasm_mem_trap
  mov G,C
  minus(G,1)
  mask(G,A)
  cmp G,0
  ne Lwasm_mem_trap
  mov G,B
  mov B,A
  ld(A,D,VmScript)
  ld(D,R,8)
  cmp G,RtAtomicNotify
  ne 2f
  mov C,D
  low32 C
  system(js_thread_notify)
  jump Lwasm_mem_result
2:
  ld(E,E,Shared)
  cmp E,0
  eq Lwasm_mem_trap
  ld(F,A,REALM_ROOT)
  ld(E,F,MAY_BLOCK)
  jnz(E,8f)
  ld(E,F,RUN_MODE)
  cmp E,RUN_POLL
  hs Lwasm_mem_trap
8:
  ld(E,R,16)
  system(js_wasm_wait)
Lwasm_mem_result:
  st(A,R,0)
Lwasm_mem_ok:
  imm(A,0)
  leave
Lwasm_mem_trap:
  imm(A,-2)
  leave

Lwasm_address: .asciz "address"
Lwasm_i32: .asciz "i32"
Lwasm_i64: .asciz "i64"
Lwasm_initial: .asciz "initial"
Lwasm_maximum: .asciz "maximum"
Lwasm_shared: .asciz "shared"
Lwasm_grow_key: .asciz "grow"
Lwasm_fixed_key: .asciz "toFixedLengthBuffer"
Lwasm_resizable_key: .asciz "toResizableBuffer"
Lwasm_memory_tag: .asciz "WebAssembly.Memory"
.p2align 2

Lwasm_address_type:
  entry
  string_key Lwasm_address
  invoke(Llookup)
  imm(B,Tag)
  cmp A,B
  eq 1f
  invoke(Lwasm_text)
  keep(A,A)
  addr(B,Lwasm_i32)
  system(strcmp)
  take(B,D)
  cmp A,0
  eq 1f
  mov A,B
  addr(B,Lwasm_i64)
  system(strcmp)
  cmp A,0
  ne Lthrow_type_error
  imm(A,1)
  leave
1:
  imm(A,0)
  leave

Lwasm_memory_new:
  entry
  invoke(Lrequire_object)
  keep(A,A)
  minus(SP,32)
  mov R,SP
  mov C,A
  invoke(Lwasm_address_type)
  st(A,R,Memory64)
  ld(C,R,32)
  string_key Lwasm_initial
  invoke(Llookup)
  invoke(Lwasm_page_value)
  st(A,R,Pages)
  ld(C,R,32)
  string_key Lwasm_maximum
  invoke(Llookup)
  imm(B,Tag)
  cmp A,B
  eq 2f
  invoke(Lwasm_page_value)
  mov B,A
  plus(B,1)
  jump 3f
2:
  ld(B,R,Memory64)
  imm(A,65536)
  cmp B,0
  eq 3f
  imm(A,MaxMemoryPages)
  imm(B,0)
3:
  st(B,R,MemBound)
  ld(B,R,Pages)
  cmp B,A
  hi Lthrow_range_error
  shlq(A,32)
  bits(A,B)
  st(A,R,Pages)
  ld(C,R,32)
  string_key Lwasm_shared
  invoke(Llookup)
  invoke(Lis_truthy)
  st(A,R,Shared)
  ld(B,R,MemBound)
  cmp A,B
  hi Lthrow_type_error
  mov A,R
  invoke(Lwasm_alloc_memory)
  plus(SP,48)
  invoke(Lwasm_memory_object)
  leave

Lwasm_memory_object:
  entry
  mov R,A
  ld(A,R,MemObject)
  cmp A,0
  ne Lreturn_value
  mov A,R
  imm(B,WasmMemory)
  invoke(Lwasm_wrap)
  st(A,R,MemObject)
  leave

Lwasm_page_value:
  entry
  ld(B,R,Memory64)
  cmp B,0
  ne 1f
  invoke(Lto_number)
  mov B,A
  shlq(B,1)
  imm(C,0xffe0000000000000)
  cmp B,C
  hs Lthrow_type_error
  invoke(Larray_integer)
  cmp A,0
  negv Lthrow_type_error
  mov B,A
  shrq(B,32)
  cmp B,0
  ne Lthrow_type_error
  cmp A,65536
  hi Lthrow_range_error
  leave
1:
  invoke(Lwasm_u64)
  cmp A,MaxMemoryPages
  hi Lthrow_range_error
  leave

// Address arguments must fit in u64 before conversion to a guest index.
Lwasm_u64:
  entry
  invoke(Ltyped_big_raw)
  big_test H,B
  ne 1f
  cell_ptr H
  ld(B,H,0)
  cmp B,16
  hi Lthrow_type_error
  ld(B,H,8)
  cmp B,0
  ne Lthrow_type_error
1:
  leave

Lwasm_memory_method:
  mov R,C
  mov E,D
  invoke(Lrequire_object)
  untag A
  ld(B,A,8)
  cmp B,WasmMemory
  ne Lthrow_type_error
  cmp R,WasmGrow
  mov C,R
  ld(R,A,32)
  ne Lwasm_buffer
  cmp F,0
  eq Lthrow_type_error
  ld(A,E,-16)
  invoke(Lwasm_page_value)
  mov B,A
  mov A,R
  invoke(Lwasm_grow)
  cmp A,-1
  eq Lthrow_range_error
  ld(B,R,MemRecord)
  ld(B,B,Memory64)
Lwasm_index_result:
  cmp B,0
  ne 2f
  invoke(Llength_number_value)
  leave
2:
  keep(A,A)
  mov E,SP
  imm(D,0)
  imm(F,BigIntView)
  invoke(Ltyped_big_load)
  plus(SP,16)
  mov A,E
  leave

// Return the buffer of memory R. C is the method, which can ask for a buffer of
// a fixed length or a resizable one.
Lwasm_buffer:
  minus(C,WasmFixedBuffer)
  cmp C,1
  ne 1f
  ld(B,R,MemRecord)
  ld(B,B,MemBound)
  jz(B,Lthrow_type_error)
  imm32 D,MaxMemoryPages+1
  cmp B,D
  hi Lthrow_range_error
1:
  ld(A,R,MemBuffer)
  jz(A,1f)
  mov B,A
  untag B
  ld(D,B,TB_FLAGS)
  mask(D,1)
  cmp C,1
  hi 5f
  cmp D,C
  eq 5f
  ld(B,R,MemShared)
  jnz(B,1f)
  keep(C,C)
  invoke(Lwasm_detach)
  take(C,D)
  jump 1f
5:
  ld(E,R,MemShared)
  jz(E,Lreturn_value)
  // Another script can grow a shared memory.
  jnz(D,6f)
  ld(D,R,MemRecord)
  ld32(d,D,Pages)
  shlq(D,16)
  ld(E,B,TB_SIZE)
  cmp D,E
  eq Lreturn_value
1:
  keep(C,C)
  imm(E,BufferMarker)
  ld(B,R,MemShared)
  cmp B,0
  eq 2f
  imm(E,SharedMarker)
  cmp C,1
  ne 2f
  take(C,D)
  invoke(Lwasm_growable)
  leave
6:
  mov A,B
  invoke(Lshared_follow)
  ld(A,R,MemBuffer)
  leave
2:
  imm(A,0)
  imm(B,8)
  imm(C,0)
  invoke(Lbuffer_make)
  take(G,H)
  ld(D,R,MemRecord)
  ld(B,D,Memory)
  st(B,C,TB_DATA)
  ld(B,D,Pages)
  low32 B
  shlq(B,16)
  st(B,C,TB_SIZE)
  st(B,C,TB_MAX)
  // The buffer keeps the memory object alive.
  ld(D,R,MemObject)
  ld(B,R,MemRecord)
  ld(B,B,Shared)
  cmp B,0
  eq 3f
  st(B,C,NONEXT)
  st(D,C,TB_BYTES+16)
  jump 4f
3:
  imm(B,TB_WASM)
  st(B,C,TB_FLAGS)
  st(D,C,TB_BYTES)
  cmp G,1
  ne 4f
  plus(B,1)
  st(B,C,TB_FLAGS)
  ld(B,R,MemBound)
  minus(B,1)
  shlq(B,16)
  st(B,C,TB_MAX)
4:
  st(A,R,MemBuffer)
  leave
