// Module scratch shared by the section reader and both JITs.
#define WritableEnd 72
#define FileEnd 80
#define LastSection 88
#define Locals 92
#define CurrentFunc 104
#define InitCount 208

// Code is written without a check of each instruction. Every loop that emits code
// for operands, clauses or types compares the cursor with WritableEnd in each
// iteration. The code between two checks is much shorter than CodeReserve, the
// room behind WritableEnd: the longest is a call_indirect with about 230 bytes.
#define CodeReserve 1024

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

// Set in the link word of a marked object that can hold references. Its GcOpen is 0
// as long, so that compiled code leaves the fast path of a store into an array.
#define GcOldBit 1

// Forward from the object pointer: the length of an array, and the same again as the
// bound for stores of references
#define GcLength 8
#define GcOpen 12

// Bits of a byte in the map, which is GcMarks of the state record
#define GcUnits 31     // size of an object / 16, or 31 if its header has the size
#define GcLeaf 32      // the type of the object has no references
#define GcLast 64      // the last byte of a marked object. It has no other bits.
#define GcMarked 128
#define GcObject (GcUnits | GcLeaf)

// Set in the record of a struct or array type that has references to objects. An
// i31ref (I31Ref, or with bit 7 if it is not null) is never one.
#define TypeTraced 28
#define I31Ref 0x6c

// The largest payloads that compiled code allocates inline: of an object with an
// operand for each field or element, and of an array with a computed length
#define NewFields 240
#define NewFilled 1024

// How generated code tests the type of a reference
#define CAST_RUNTIME 0
#define CAST_OBJECT 1
#define CAST_FUNC 2
#define CAST_I31 3
#define CAST_NULL 4

// Frames of calls between JS and Wasm. TYPED_KIND to TYPED_DATA are in use too.
#define WASM_CONVERT 48   // routine of a converter for all other types
#define WASM_VALUE 56     // slot that it converts
