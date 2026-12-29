// Read the map of the guest heap, see wasm_gc.inc. Both collectors do.

// Branch unless the map byte REG is the start of an object without a mark.
.macro gc_if_unmarked reg,tmp,other
  mov \tmp,\reg
  minus(\tmp,1)
  cmp \tmp,GcObject
  hs \other
.endm

// UNITS = size / 16 of the object OBJECT with the map byte REG.
.macro gc_units units,reg,object
  mov \units,\reg
  mask(\units,GcUnits)
  cmp \units,GcUnits
  ne 991f
  ld(\units,\object,-GcSize)
  shrq(\units,GcShift)
991:
.endm
