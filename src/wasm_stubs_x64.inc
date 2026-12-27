// Instructions of the converters. K = slot, R = number of values.
// At run time G = r10 is the source, H = r11 the destination and R = rbx.

.macro stub_begin
  emit LTstub_begin,LTstub_begin_end
.endm
.macro stub_return
  emit LTstub_return,LTstub_return_end
.endm
.macro stub_failed
  emit LTstub_failed,LTstub_failed_end
.endm
// Each template ends at the code cursor. AT is the end of a 32-bit field in it.
// Parameter K is below the source by 16 bytes for each one up to it.
.macro stub_load name,at,more=0
  mov eax,r13d
  not eax
  shl eax,4
  add eax,\more
  stub_field \name\()_end-\name\at
.endm
.macro stub_slot name,at
  lea eax,[r13*8]
  stub_field \name\()_end-\name\at
.endm
// Pair K, counted down from the last one.
.macro stub_pair name,at
  mov eax,ebx
  sub eax,r13d
  dec eax
  shl eax,4
  stub_field \name\()_end-\name\at
.endm
.macro stub_guard name,at
  mov rax,[rsp+16]
  sub rax,r15
  .att_syntax
  leaq \name\()_end-\name\at(%rax),%rax
  .intel_syntax noprefix
  stub_field \name\()_end-\name\at
.endm

.macro stub_in_i32
  emit LTin_i32,LTin_i32_end
  stub_load LTin_i32,_load
  stub_guard LTin_i32,_ne
  stub_guard LTin_i32,_nan
  stub_slot LTin_i32,_end
.endm
.macro stub_in_f64
  emit LTin_f64,LTin_f64_end
  stub_load LTin_f64,_tag,4
  stub_guard LTin_f64,_fail
  stub_load LTin_f64,_load
  stub_slot LTin_f64,_end
.endm
.macro stub_in_f32
  emit LTin_f32,LTin_f32_end
  stub_load LTin_f32,_tag,4
  stub_guard LTin_f32,_fail
  stub_load LTin_f32,_load
  stub_slot LTin_f32,_end
.endm
.macro stub_in_other
  push rax
  emit LTin_other,LTin_other_end
  pop rax
  stub_field LTin_other_end-LTin_other_type
  stub_load LTin_other,_load
  stub_guard LTin_other,_fail
  stub_slot LTin_other,_end
.endm
.macro stub_out_i32
  emit LTout_i32,LTout_i32_end
  stub_slot LTout_i32,_load
  stub_pair LTout_i32,_end
.endm
.macro stub_out_f64
  emit LTout_f64,LTout_f64_end
  stub_slot LTout_f64,_end
  emit LTout_number,LTout_number_end
  stub_pair LTout_number,_end
.endm
.macro stub_out_f32
  emit LTout_f32,LTout_f32_end
  stub_slot LTout_f32,_end
  emit LTout_number,LTout_number_end
  stub_pair LTout_number,_end
.endm
.macro stub_out_other
  push rax
  emit LTout_other,LTout_other_end
  pop rax
  stub_field LTout_other_end-LTout_other_type
  stub_slot LTout_other,_load
  stub_pair LTout_other,_end
.endm

// jcc with a 32-bit displacement
.macro stub_jump code
  .byte 0x0f,\code
  .long 0
.endm
LTstub_begin:
  push rax
LTstub_begin_end:
LTstub_return:
  pop rcx
  mov eax,1
  ret
LTstub_return_end:
LTstub_failed:
  pop rcx
  xor eax,eax
  ret
LTstub_failed_end:
// An integer past 64 bits becomes the smallest one, whose low half is zero
// like that of the only double it equals.
LTin_i32:
  movsd xmm0,[r10+Patch32]
LTin_i32_load:
  cvttsd2si rax,xmm0
  pxor xmm1,xmm1
  cvtsi2sd xmm1,rax
  ucomisd xmm0,xmm1
  stub_jump 0x85
LTin_i32_ne:
  stub_jump 0x8a
LTin_i32_nan:
  mov eax,eax
  mov [r11+Patch32],rax
LTin_i32_end:
LTin_f64:
  mov eax,[r10+Patch32]
LTin_f64_tag:
  cmp eax,Tag>>32
  stub_jump 0x83
LTin_f64_fail:
  mov rax,[r10+Patch32]
LTin_f64_load:
  mov [r11+Patch32],rax
LTin_f64_end:
LTin_f32:
  mov eax,[r10+Patch32]
LTin_f32_tag:
  cmp eax,Tag>>32
  stub_jump 0x83
LTin_f32_fail:
  cvtsd2ss xmm0,qword ptr [r10+Patch32]
LTin_f32_load:
  movd eax,xmm0
  mov [r11+Patch32],rax
LTin_f32_end:
LTin_other:
  mov rax,[r10+Patch32]
LTin_other_load:
  mov esi,Patch32
LTin_other_type:
  call qword ptr [rbx+WASM_CONVERT]
  test rsi,rsi
  stub_jump 0x84
LTin_other_fail:
  mov [r11+Patch32],rax
LTin_other_end:
LTout_i32:
  pxor xmm0,xmm0
  cvtsi2sd xmm0,dword ptr [r10+Patch32]
LTout_i32_load:
  movsd [r11+Patch32],xmm0
LTout_i32_end:
LTout_f64:
  movsd xmm0,[r10+Patch32]
LTout_f64_end:
LTout_f32:
  cvtss2sd xmm0,dword ptr [r10+Patch32]
LTout_f32_end:
// A NaN of the guest could look like a tagged value.
LTout_number:
  movq rax,xmm0
  ucomisd xmm0,xmm0
  jnp 1f
  movabs rax,NaNValue
1:
  mov [r11+Patch32],rax
LTout_number_end:
LTout_other:
  mov rax,[r10+Patch32]
LTout_other_load:
  mov esi,Patch32
LTout_other_type:
  call qword ptr [rbx+WASM_CONVERT]
  mov [r11+Patch32],rax
LTout_other_end:
