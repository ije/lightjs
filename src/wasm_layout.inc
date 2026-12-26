// Module scratch shared by the section reader and both JITs.
#define WritableEnd 72
#define FileEnd 80
#define LastSection 88
#define Locals 92
#define CurrentFunc 104
#define InitCount 208
#define GlobalShift 4

// AtFuncs holds one record per function. Compilation replaces the forward
// call chains with the slot window, register entry offset and tail entry.
#define FuncShift 5
#define FuncSize (1 << FuncShift)
#define FuncType 0
#define FuncEntry 8
#define FuncCalls 16
#define FuncWindow 16
#define FuncRegOffset 20
#define FuncTails 24
#define FuncTailEntry 24

// VmBlocks holds the function frame followed by nested control frames.
// FrameKind is the opening opcode, or zero for the outer function.
// Branches to loops use the parameters. Other branches use the results.
#define FrameShift 6
#define FrameSize (1 << FrameShift)
#define FrameHeight 0
#ifdef __aarch64__
#define FrameInit 4
#define FrameUnreachable 12
#else
#define FrameUnreachable 4
#define FrameInit 6
#define FrameSingleType 12
#endif
#define FrameKind 8
#define FrameJumps 16
#define FrameTarget 24   // Loop head, if patch site or catch record.
#define FrameParams 32
#define FrameResult 48

// GC header fields are distances back from the object pointer.
// Each object also has a 16-byte type and length prefix before its payload.
#define GcShift 4
#define GcHeader 32
#define GcOverhead (GcHeader + 16)
#define GcSize 32
#define GcLink 24
#define GcWrapper 16
#define GcPin 8

// Values in the start map, which is GcMarks of the state record.
#define GcOccupied 1
#define GcMarked 2

// How generated code tests the type of a reference
#define CAST_RUNTIME 0
#define CAST_OBJECT 1
#define CAST_FUNC 2
#define CAST_I31 3
#define CAST_NULL 4

// Frames of calls between JS and Wasm. TYPED_KIND to TYPED_DATA are in use too.
#define WASM_CONVERT 48   // routine of a converter for all other types
#define WASM_VALUE 56     // slot that it converts
