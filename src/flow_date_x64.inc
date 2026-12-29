// Getters of dates, getTime, valueOf and setTime in the object tier. A getter
// reads the cache of DATE_ZONE, which has the fields of the last time value.
// An invalid date leaves.
#define DATE_LAST 8640000000000000

// Out: ZF = 1 if C is the id of such a method. Clobbers A, flags
Lflow_is_date:
  lea A,[C-NativeRef-DateGet]
  cmp A,DateOffset-DateGet
  jbe 1f
  cmp C,NativeDateValue
  je 9f
  cmp C,NativeDateTime
  je 9f
  cmp C,NativeRef+DateSetTime
9:
  ret
1:
  cmp A,A
  ret

// In: H = method, FT_H = argument count, K = call
Lflow_date:
  cmp H,NativeRef+DateSetTime
  jne 1f
  cmp qword ptr [R+FT_H],0
  je Lflow_op_generic
  xor eax,eax
  native_argument
  mov G,A
  flow_value C,A
  cmp byte ptr [C+V_TYPE],VT_NUMBER
  ja Lflow_op_generic
1:
  flow_slot 2
  dec A
  call Lflow_get
  mov C,VT_OBJECT
  call Lflow_raw
  mov E,A
  mov F,D
  mov C,DateCtor
  call Lflow_kind
  cmp H,NativeRef+DateSetTime
  je Lflow_date_set
  cmp H,NativeDateValue
  je Lflow_date_time
  cmp H,NativeDateTime
  je Lflow_date_time
  // G = entry of the cache, H = result in it
  sub H,NativeRef+DateGet
  mov G,DATE_OFFSET
  cmp H,DateOffset-DateGet
  je 2f
  xor G,G
  shr H,1
  jnc 3f
  mov G,DATE_UTC
  jmp 3f
2:
  xor H,H
3:
  flow_mem FX_LOAD,RG_C,RG_S,DATE_ZONE
  flow_emit
    cmp C,1
  flow_done
  flow_guard CC_L
  flow_mem FX_LOAD,RG_A,E,32
  flow_mem FX_LEA,RG_C,RG_C,G
  flow_emit
    cmp A,[C]
    je 1f
    mov T,[S+DATE_ZONE]
    call [T+DATE_REFRESH]
1:
  flow_done
  flow_guard CC_NE
  call Lflow_result_number
  mov E,A
  mov F,B
  lea H,[H*8+DATE_FIELDS]
  cmp G,DATE_OFFSET
  je 4f
  flow_reg FX_XORPD,F,F
  flow_mem FX_CVT,F,RG_C,H
  jmp 5f
4:
  flow_mem FX_LOADSD,F,RG_C,H
5:
  mov A,E
  jmp Lflow_define
Lflow_date_time:
  call Lflow_result_number
  mov G,A
  flow_mem FX_LOADSD,B,E,32
  mov A,G
  jmp Lflow_define

// Store the number of value G as the time of the date in register E. The
// conversion to an integer turns -0 into 0, and NaN is out of range after it.
Lflow_date_set:
  mov A,G
  call Lflow_number
  mov F,A
  flow_reg FX_CVTT,RG_A,F
  flow_emit
    mov C,DATE_LAST
    lea D,[A+C]
    add C,C
    cmp D,C
  flow_done
  flow_guard CC_A
  flow_emit
    xorpd xmm0,xmm0
    cvtsi2sd xmm0,A
  flow_done
  flow_mem FX_STORESD,0,E,32
  mov qword ptr [R+FL_EXIT],0
  call Lflow_result_number
  mov E,A
  flow_reg FX_MOVAPD,B,0
  mov A,E
  jmp Lflow_define

// Fill an entry of the cache for machine code.
// In: A = time value, C = entry
// Out: ZF = 1, or 0 for an invalid date
// Preserves: all but A, D, T, xmm0, xmm14, xmm15
Ldate_refresh:
  flow_save
  mov R,C
  push A
  push A
  call Ldate_integer
  mov B,DATE_INVALID
  cmp A,B
  je 5f
  mov B,R
  sub B,[S+DATE_ZONE]
  cmp B,DATE_UTC
  je 1f
  push A
  push B
  xor B,B
  call Ldate_timezone
  pop B
  pop D
  cmp B,DATE_OFFSET
  je 3f
  add A,D
1:
  lea B,[R+DATE_FIELDS]
  call Ldate_split_near
2:
  pop A
  pop A
  mov [R],A
  cmp A,A
  jmp 9f
3:
  call Ldate_offset_minutes
  mov [R+DATE_FIELDS],A
  jmp 2b
5:
  pop A
  pop A
  test SP,SP
9:
  mov C,R
  flow_restore
  ret
