// Machine code of the steps of iterators of maps and sets, see opt_iterate.
// In: w0 = register of the iterator, whose exit is open
Lopt_check_table:
  mov w2,w0
  mov w1,16
  bl Lopt_decode_object
  opt_ins cbnz x17,.
  bl Ljit_bcold
  far_addr x2,Lcollection_next
  mov w1,17
  bl Ljit_imm
  opt_emit ldr x15,[x16,OBJ_KIND]
  opt_emit cmp x15,x17
  opt_guard NE
  opt_emit ldr x15,[x16,TABLE_ITERATOR_KIND]
  ldrb w1,[STA,NODE_IMM]
  opt_ins cmp x15,0
  orr w0,w0,w1,lsl 10
  str w0,[J],4
  opt_guard NE
  b Lopt_advance

// Move the iterator A to the next live entry, like collection_step. The result
// is the distance of the entry from the script, or zero at the end.
Lopt_emit_table_step:
  ldr w0,[STA,NODE_A]
  mov w1,12
  bl Lopt_box
  mov w2,w0
  mov w1,16
  mov w3,0
  opt_rrr and x0,x0,0xffffffffffff
  output_begin
    ldr x17,[x16,TABLE_ITERATOR_ENTRY]
    cbz x17,3f
    add x12,x25,ArrayHole
  1:
    ldr x15,[x17,COLLECTION_KEY]
    cmp x15,x12
    b.NE 2f
    ldr x17,[x17,COLLECTION_PREV]
    b 1b
  2:
    ldr x17,[x17,COLLECTION_NEXT]
    str x17,[x16,TABLE_ITERATOR_ENTRY]
    cbz x17,3f
    sub x17,x17,x22
  3:
  output_end
  mov w1,w24
  mov w2,0
  mov w3,17
  opt_rrr mov w0,w0
  b Lopt_done

// Load the key or the value of the entry A.
Lopt_emit_table_load:
  ldr w0,[STA,NODE_A]
  mov w1,17
  bl Lopt_src
  cmp w1,REP_INT
  b.NE Lopt_fail
  mov w3,w0
  mov w2,22
  mov w1,16
  opt_rrr add x0,x0,w0,uxtw
  mov w1,w24
  mov w2,16
  ldr w3,[STA,NODE_IMM]
  opt_mem ldr x0,[x0]
  b Lopt_done
