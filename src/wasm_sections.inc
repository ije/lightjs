Lmemory:
  imm(T,0)
Lmemory_type:
  cmp R,0
  eq Lsection_end
  ld32(a,J,HasMemory)
  cmp A,MaxMemories
  hs Llimit
  mov S,A
  plus(A,1)
  st32(a,J,HasMemory)
  shlq(S,6)
  plus(S,MemSpecs)
  plus(S,J)
  read(a)
  cmp A,7
  hi Lbad
  mov B,A
  mask(B,1)
  st(B,S,MemBound)
  shrq(A,1)
  mov C,A
  mask(C,1)
  cmp C,B
  hi Lbad
  st(C,S,Shared)
  shrq(A,1)
  st(A,S,Memory64)
  imm(H,65536)
  cmp A,0
  eq 2f
  shlq(H,32)
  invoke(Lu64)
  mov G,A
  ld(B,S,MemBound)
  cmp B,0
  eq 4f
  invoke(Lu64)
  jump 3f
2:
  invoke(Lu32)
  mov G,A
  ld(B,S,MemBound)
  cmp B,0
  eq 4f
  invoke(Lu32)
3:
  cmp A,H
  hi Lbad
  mov H,A
  plus(A,1)
  st(A,S,MemBound)
4:
  cmp G,H
  hi Lbad
  cmp G,MaxMemoryPages
  ls 6f
  imm(G,MaxMemoryPages)
  plus(G,1)
6:
  cmp H,MaxMemoryPages
  ls 5f
  imm(H,MaxMemoryPages)
5:
  st32(g,S,Pages)
  st32(h,S,MaxPages)
  cmp T,0
  ne Limport_next
  minus(R,1)
  cmp R,0
  ne Lmemory_type
  jump Lsection_end

Lglobals:
  cmp R,0
  eq Lsection_end
  ld32(g,J,Globals)
  mov S,G
  plus(G,R)
  cmp G,65536
  hi Llimit
  mov G,S
  shlq(G,3)
  plus(G,GlobalTypes)
  plus(G,J)
  shlq(S,4)
  plus(S,VmGlobals)
  plus(S,J)
1:
  invoke(Lnumeric)
  st32(a,G,0)
  read(b)
  cmp B,1
  hi Lbad
  st32(b,G,4)
  invoke(Lexpr)
  st(A,S,0)
  ld32(b,J,Globals)
  plus(B,1)
  st32(b,J,Globals)
  plus(S,1<<GlobalShift)
  plus(G,8)
  minus(R,1)
  cmp R,0
  ne 1b
  jump Lsection_end

Lexports:
  cmp R,0
  eq Lsection_end
  st32(r,J,ExportCount)
  // Use a power-of-two table with at most half the slots occupied.
  mov S,R
  plus(S,S)
  minus(S,1)
#ifdef __aarch64__
  clz w0,w22
  mov w22,-1
  lsr w22,w22,w0
#else
  bsr D,S
  imm(S,2)
  shl S,cl
  minus(S,1)
#endif
Lexport:
  invoke(Lname)
  imm(D,0)
  cmp S,1
  eq Lprobe
  mov D,A
  mov C,B
#ifdef __aarch64__
  mov w4,0x0193
  movk w4,0x0100,lsl 16
#endif
  cmp C,P
  eq Lprobe
1:
  byte(f,C,0)
  xorq(D,F)
#ifdef __aarch64__
  mul w3,w3,w4
#else
  imul ecx,ecx,16777619
#endif
  plus(C,1)
  cmp C,P
  lo 1b
Lprobe:
  mask(D,S)
  mov G,D
  shlq(G,4)
  plus(G,VmNames)
  plus(G,J)
  ld(C,G,0)
  cmp C,0
  eq 3f
  plus(D,1)
  ld32(e,G,8)
  cmp E,A
  ne Lprobe
  cmp E,0
  eq Lbad
2:
  minus(E,1)
  byte(f,B,E)
  byte(h,C,E)
  cmp F,H
  ne Lprobe
  cmp E,0
  ne 2b
  jump Lbad
3:
  // The JS bridge reads these slots in declaration order.
  mov C,R
  shlq(C,3)
  plus(C,VmExports)
  plus(C,J)
  st(G,C,0)
  st(B,G,0)
  st32(a,G,8)
  read(h)
  cmp H,4
  hi Lbad
  invoke(Lu32)
  addr(B,Lcounts)
  byte(b,B,H)
  ld32(b,J,B)
  cmp A,B
  hs Lbad
  cmp H,0
  ne 4f
  declared_bit
  byte(d,J,B)
  bits(D,C)
  put(d,J,B)
4:
  shlq(H,24)
  bits(A,H)
  st32(a,G,12)
  minus(R,1)
  cmp R,0
  ne Lexport
  jump Lsection_end
Lcounts: .byte Funcs,Tables,HasMemory,Globals,TagCount
.p2align 2

Lstart_section:
  ld32(a,J,Funcs)
  cmp R,A
  hs Lbad
  mov A,R
  shlq(A,FuncShift)
  plus(A,VmFuncs)
  ld(A,J,A)
  ld32(b,A,8)
  ld32(c,A,24)
  bits(B,C)
  cmp B,0
  ne Lbad
  plus(R,1)
  st32(r,J,Start)
  jump Lsection_end

Ldata_count:
  plus(R,1)
  st32(r,J,DataCount)
  jump Lsection_end
Ldata:
  st32(r,J,DataSeen)
  cmp R,0
  eq Lsection_end
  mov S,J
  plus(S,VmSegments)
1:
  invoke(Lu32)
  cmp A,1
  ne 2f
  st32(a,S,12)
  jump 3f
2:
  cmp A,0
  eq 4f
  cmp A,2
  ne Lbad
  invoke(Lu32)
4:
  ld32(b,J,HasMemory)
  cmp A,B
  hs Lbad
  // Store the memory index above the passive flag.
  mov B,A
  shlq(B,1)
  st32(b,S,12)
  shlq(A,6)
  plus(A,MemSpecs)
  plus(A,J)
  ld(B,A,Memory64)
  imm(A,127)
  minus(A,B)
  invoke(Lexpr)
  st(A,S,16)
3:
  invoke(Lu32)
  st(P,S,0)
  st32(a,S,8)
  plus(P,A)
  cmp P,K
  hi Lbad
  plus(S,24)
  minus(R,1)
  cmp R,0
  ne 1b
  jump Lsection_end
