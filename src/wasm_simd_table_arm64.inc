// The table selects a type signature and a zero-terminated NEON sequence.
CONST_SECTION
.p2align 2
Lvector_table:
.text
Lvector_code:
.set VecNext, 0
.macro vec op, form=Binary, kind=0, width=0
  CONST_SECTION
  .space 4*(\op-VecNext)
  .set VecNext, \op+1
  .short 989f-Lvector_code
  .byte \form, ((\kind & 63) << 2) | \width
  .text
  .long 0
989:
.endm

.macro compare_int base, shape
  vec \base+0
  cmeq v0.\shape, v0.\shape, v1.\shape
  vec \base+1
  cmeq v0.\shape, v0.\shape, v1.\shape
  mvn v0.16b, v0.16b
  vec \base+2
  cmgt v0.\shape, v1.\shape, v0.\shape
  vec \base+3
  cmhi v0.\shape, v1.\shape, v0.\shape
  vec \base+4
  cmgt v0.\shape, v0.\shape, v1.\shape
  vec \base+5
  cmhi v0.\shape, v0.\shape, v1.\shape
  vec \base+6
  cmge v0.\shape, v1.\shape, v0.\shape
  vec \base+7
  cmhs v0.\shape, v1.\shape, v0.\shape
  vec \base+8
  cmge v0.\shape, v0.\shape, v1.\shape
  vec \base+9
  cmhs v0.\shape, v0.\shape, v1.\shape
.endm

.macro compare_float base, shape
  vec \base+0
  fcmeq v0.\shape, v0.\shape, v1.\shape
  vec \base+1
  fcmeq v0.\shape, v0.\shape, v1.\shape
  mvn v0.16b, v0.16b
  vec \base+2
  fcmgt v0.\shape, v1.\shape, v0.\shape
  vec \base+3
  fcmgt v0.\shape, v0.\shape, v1.\shape
  vec \base+4
  fcmge v0.\shape, v1.\shape, v0.\shape
  vec \base+5
  fcmge v0.\shape, v0.\shape, v1.\shape
.endm

.macro lane_shifts base, shape, mask, reg
  vec \base+0, Shift
  and \reg, \reg, \mask
  dup v1.\shape, \reg
  ushl v0.\shape, v0.\shape, v1.\shape
  vec \base+1, Shift
  and \reg, \reg, \mask
  neg \reg, \reg
  dup v1.\shape, \reg
  sshl v0.\shape, v0.\shape, v1.\shape
  vec \base+2, Shift
  and \reg, \reg, \mask
  neg \reg, \reg
  dup v1.\shape, \reg
  ushl v0.\shape, v0.\shape, v1.\shape
.endm

.macro widen_mul base, wide, low, full
  vec \base+0
  smull v0.\wide, v0.\low, v1.\low
  vec \base+1
  smull2 v0.\wide, v0.\full, v1.\full
  vec \base+2
  umull v0.\wide, v0.\low, v1.\low
  vec \base+3
  umull2 v0.\wide, v0.\full, v1.\full
.endm

.macro float_ops base, shape
  vec \base+0, Unary
  fabs v0.\shape, v0.\shape
  vec \base+1, Unary
  fneg v0.\shape, v0.\shape
  vec \base+3, Unary
  fsqrt v0.\shape, v0.\shape
  vec \base+4
  fadd v0.\shape, v0.\shape, v1.\shape
  vec \base+5
  fsub v0.\shape, v0.\shape, v1.\shape
  vec \base+6
  fmul v0.\shape, v0.\shape, v1.\shape
  vec \base+7
  fdiv v0.\shape, v0.\shape, v1.\shape
  vec \base+8
  fmin v0.\shape, v0.\shape, v1.\shape
  vec \base+9
  fmax v0.\shape, v0.\shape, v1.\shape
  vec \base+10
  fcmgt v2.\shape, v0.\shape, v1.\shape
  bit v0.16b, v1.16b, v2.16b
  vec \base+11
  fcmgt v2.\shape, v1.\shape, v0.\shape
  bit v0.16b, v1.16b, v2.16b
.endm

  vec 0x0e
  tbl v0.16b, {v0.16b}, v1.16b
  vec 0x0f, Splat, 127
  dup v0.16b, w2
  vec 0x10, Splat, 127
  dup v0.8h, w2
  vec 0x11, Splat, 127
  dup v0.4s, w2
  vec 0x12, Splat, 126
  dup v0.2d, x2
  vec 0x13, Splat, 125
  dup v0.4s, w2
  vec 0x14, Splat, 124
  dup v0.2d, x2
  vec 0x15, Extract, 127, 0
  smov w0, v0.b[0]
  vec 0x16, Extract, 127, 0
  umov w0, v0.b[0]
  vec 0x17, Replace, 127, 0
  mov v0.b[0], w2
  vec 0x18, Extract, 127, 1
  smov w0, v0.h[0]
  vec 0x19, Extract, 127, 1
  umov w0, v0.h[0]
  vec 0x1a, Replace, 127, 1
  mov v0.h[0], w2
  vec 0x1b, Extract, 127, 2
  umov w0, v0.s[0]
  vec 0x1c, Replace, 127, 2
  mov v0.s[0], w2
  vec 0x1d, Extract, 126, 3
  umov x0, v0.d[0]
  vec 0x1e, Replace, 126, 3
  mov v0.d[0], x2
  vec 0x1f, Extract, 125, 2
  umov w0, v0.s[0]
  vec 0x20, Replace, 125, 2
  mov v0.s[0], w2
  vec 0x21, Extract, 124, 3
  umov x0, v0.d[0]
  vec 0x22, Replace, 124, 3
  mov v0.d[0], x2
  compare_int 0x23, 16b
  compare_int 0x2d, 8h
  compare_int 0x37, 4s
  compare_float 0x41, 4s
  compare_float 0x47, 2d
  vec 0x4d, Unary
  mvn v0.16b, v0.16b
  vec 0x4e
  and v0.16b, v0.16b, v1.16b
  vec 0x4f
  bic v0.16b, v0.16b, v1.16b
  vec 0x50
  orr v0.16b, v0.16b, v1.16b
  vec 0x51
  eor v0.16b, v0.16b, v1.16b
  vec 0x52, Ternary
  bif v0.16b, v1.16b, v2.16b
  vec 0x53, Reduce
  umaxv b0, v0.16b
  umov w0, v0.b[0]
  cmp w0, #0
  cset w0, ne
  vec 0x5e, Unary
  fcvtn v0.2s, v0.2d
  vec 0x5f, Unary
  fcvtl v0.2d, v0.2s
  vec 0x60, Unary
  abs v0.16b, v0.16b
  vec 0x61, Unary
  neg v0.16b, v0.16b
  vec 0x62, Unary
  cnt v0.16b, v0.16b
  vec 0x63, Reduce
  uminv b0, v0.16b
  umov w0, v0.b[0]
  cmp w0, #0
  cset w0, ne
  vec 0x64, Reduce
  ushr v0.16b, v0.16b, #7
  usra v0.8h, v0.8h, #7
  usra v0.4s, v0.4s, #14
  usra v0.2d, v0.2d, #28
  umov w0, v0.b[0]
  umov w1, v0.b[8]
  bfi w0, w1, #8, #8
  and w0, w0, #65535
  vec 0x65
  sqxtn v0.8b, v0.8h
  sqxtn2 v0.16b, v1.8h
  vec 0x66
  sqxtun v0.8b, v0.8h
  sqxtun2 v0.16b, v1.8h
  vec 0x67, Unary
  frintp v0.4s, v0.4s
  vec 0x68, Unary
  frintm v0.4s, v0.4s
  vec 0x69, Unary
  frintz v0.4s, v0.4s
  vec 0x6a, Unary
  frintn v0.4s, v0.4s
  lane_shifts 0x6b, 16b, #7, w2
  vec 0x6e
  add v0.16b, v0.16b, v1.16b
  vec 0x6f
  sqadd v0.16b, v0.16b, v1.16b
  vec 0x70
  uqadd v0.16b, v0.16b, v1.16b
  vec 0x71
  sub v0.16b, v0.16b, v1.16b
  vec 0x72
  sqsub v0.16b, v0.16b, v1.16b
  vec 0x73
  uqsub v0.16b, v0.16b, v1.16b
  vec 0x74, Unary
  frintp v0.2d, v0.2d
  vec 0x75, Unary
  frintm v0.2d, v0.2d
  vec 0x76
  smin v0.16b, v0.16b, v1.16b
  vec 0x77
  umin v0.16b, v0.16b, v1.16b
  vec 0x78
  smax v0.16b, v0.16b, v1.16b
  vec 0x79
  umax v0.16b, v0.16b, v1.16b
  vec 0x7a, Unary
  frintz v0.2d, v0.2d
  vec 0x7b
  urhadd v0.16b, v0.16b, v1.16b
  vec 0x7c, Unary
  saddlp v0.8h, v0.16b
  vec 0x7d, Unary
  uaddlp v0.8h, v0.16b
  vec 0x7e, Unary
  saddlp v0.4s, v0.8h
  vec 0x7f, Unary
  uaddlp v0.4s, v0.8h
  vec 0x80, Unary
  abs v0.8h, v0.8h
  vec 0x81, Unary
  neg v0.8h, v0.8h
  vec 0x82
  sqrdmulh v0.8h, v0.8h, v1.8h
  vec 0x83, Reduce
  uminv h0, v0.8h
  umov w0, v0.h[0]
  cmp w0, #0
  cset w0, ne
  vec 0x84, Reduce
  ushr v0.8h, v0.8h, #15
  usra v0.4s, v0.4s, #15
  usra v0.2d, v0.2d, #30
  umov w0, v0.b[0]
  umov w1, v0.b[8]
  bfi w0, w1, #4, #4
  and w0, w0, #255
  vec 0x85
  sqxtn v0.4h, v0.4s
  sqxtn2 v0.8h, v1.4s
  vec 0x86
  sqxtun v0.4h, v0.4s
  sqxtun2 v0.8h, v1.4s
  vec 0x87, Unary
  sxtl v0.8h, v0.8b
  vec 0x88, Unary
  sxtl2 v0.8h, v0.16b
  vec 0x89, Unary
  uxtl v0.8h, v0.8b
  vec 0x8a, Unary
  uxtl2 v0.8h, v0.16b
  lane_shifts 0x8b, 8h, #15, w2
  vec 0x8e
  add v0.8h, v0.8h, v1.8h
  vec 0x8f
  sqadd v0.8h, v0.8h, v1.8h
  vec 0x90
  uqadd v0.8h, v0.8h, v1.8h
  vec 0x91
  sub v0.8h, v0.8h, v1.8h
  vec 0x92
  sqsub v0.8h, v0.8h, v1.8h
  vec 0x93
  uqsub v0.8h, v0.8h, v1.8h
  vec 0x94, Unary
  frintn v0.2d, v0.2d
  vec 0x95
  mul v0.8h, v0.8h, v1.8h
  vec 0x96
  smin v0.8h, v0.8h, v1.8h
  vec 0x97
  umin v0.8h, v0.8h, v1.8h
  vec 0x98
  smax v0.8h, v0.8h, v1.8h
  vec 0x99
  umax v0.8h, v0.8h, v1.8h
  vec 0x9b
  urhadd v0.8h, v0.8h, v1.8h
  widen_mul 0x9c, 8h, 8b, 16b
  vec 0xa0, Unary
  abs v0.4s, v0.4s
  vec 0xa1, Unary
  neg v0.4s, v0.4s
  vec 0xa3, Reduce
  uminv s0, v0.4s
  umov w0, v0.s[0]
  cmp w0, #0
  cset w0, ne
  vec 0xa4, Reduce
  ushr v0.4s, v0.4s, #31
  usra v0.2d, v0.2d, #31
  umov w0, v0.b[0]
  umov w1, v0.b[8]
  bfi w0, w1, #2, #2
  and w0, w0, #15
  vec 0xa7, Unary
  sxtl v0.4s, v0.4h
  vec 0xa8, Unary
  sxtl2 v0.4s, v0.8h
  vec 0xa9, Unary
  uxtl v0.4s, v0.4h
  vec 0xaa, Unary
  uxtl2 v0.4s, v0.8h
  lane_shifts 0xab, 4s, #31, w2
  vec 0xae
  add v0.4s, v0.4s, v1.4s
  vec 0xb1
  sub v0.4s, v0.4s, v1.4s
  vec 0xb5
  mul v0.4s, v0.4s, v1.4s
  vec 0xb6
  smin v0.4s, v0.4s, v1.4s
  vec 0xb7
  umin v0.4s, v0.4s, v1.4s
  vec 0xb8
  smax v0.4s, v0.4s, v1.4s
  vec 0xb9
  umax v0.4s, v0.4s, v1.4s
  vec 0xba
  smull v2.4s, v0.4h, v1.4h
  smull2 v0.4s, v0.8h, v1.8h
  addp v0.4s, v2.4s, v0.4s
  widen_mul 0xbc, 4s, 4h, 8h
  vec 0xc0, Unary
  abs v0.2d, v0.2d
  vec 0xc1, Unary
  neg v0.2d, v0.2d
  vec 0xc3, Reduce
  cmeq v0.2d, v0.2d, #0
  umaxv b0, v0.16b
  umov w0, v0.b[0]
  cmp w0, #0
  cset w0, eq
  vec 0xc4, Reduce
  ushr v0.2d, v0.2d, #63
  umov w0, v0.b[0]
  umov w1, v0.b[8]
  bfi w0, w1, #1, #1
  and w0, w0, #3
  vec 0xc7, Unary
  sxtl v0.2d, v0.2s
  vec 0xc8, Unary
  sxtl2 v0.2d, v0.4s
  vec 0xc9, Unary
  uxtl v0.2d, v0.2s
  vec 0xca, Unary
  uxtl2 v0.2d, v0.4s
  lane_shifts 0xcb, 2d, #63, x2
  vec 0xce
  add v0.2d, v0.2d, v1.2d
  vec 0xd1
  sub v0.2d, v0.2d, v1.2d
  vec 0xd5
  rev64 v2.4s, v1.4s
  mul v2.4s, v2.4s, v0.4s
  addp v2.4s, v2.4s, v2.4s
  uzp1 v0.4s, v0.4s, v1.4s
  ext v1.16b, v0.16b, v0.16b, #8
  shll v2.2d, v2.2s, #32
  umlal v2.2d, v0.2s, v1.2s
  mov v0.16b, v2.16b
  vec 0xd6
  cmeq v0.2d, v0.2d, v1.2d
  vec 0xd7
  cmeq v0.2d, v0.2d, v1.2d
  mvn v0.16b, v0.16b
  vec 0xd8
  cmgt v0.2d, v1.2d, v0.2d
  vec 0xd9
  cmgt v0.2d, v0.2d, v1.2d
  vec 0xda
  cmge v0.2d, v1.2d, v0.2d
  vec 0xdb
  cmge v0.2d, v0.2d, v1.2d
  widen_mul 0xdc, 2d, 2s, 4s
  float_ops 0xe0, 4s
  float_ops 0xec, 2d
  vec 0xf8, Unary
  fcvtzs v0.4s, v0.4s
  vec 0xf9, Unary
  fcvtzu v0.4s, v0.4s
  vec 0xfa, Unary
  scvtf v0.4s, v0.4s
  vec 0xfb, Unary
  ucvtf v0.4s, v0.4s
  vec 0xfc, Unary
  fcvtzs v0.2d, v0.2d
  sqxtn v0.2s, v0.2d
  vec 0xfd, Unary
  fcvtzu v0.2d, v0.2d
  uqxtn v0.2s, v0.2d
  vec 0xfe, Unary
  sxtl v0.2d, v0.2s
  scvtf v0.2d, v0.2d
  vec 0xff, Unary
  uxtl v0.2d, v0.2s
  ucvtf v0.2d, v0.2d
  vec 0x105, Ternary
  fmla v2.4s, v0.4s, v1.4s
  mov v0.16b, v2.16b
  vec 0x106, Ternary
  fmls v2.4s, v0.4s, v1.4s
  mov v0.16b, v2.16b
  vec 0x107, Ternary
  fmla v2.2d, v0.2d, v1.2d
  mov v0.16b, v2.16b
  vec 0x108, Ternary
  fmls v2.2d, v0.2d, v1.2d
  mov v0.16b, v2.16b
  vec 0x112
  smull v2.8h, v0.8b, v1.8b
  smull2 v0.8h, v0.16b, v1.16b
  addp v0.8h, v2.8h, v0.8h
  vec 0x113, Ternary
  sdot v2.4s, v0.16b, v1.16b
  mov v0.16b, v2.16b
  .long 0
