// Cardinal and ordinal rules from CLDR. A case holds when all its tests do
// and the first such case wins. Operands are those of UTS 35, with c for the
// compact exponent. Values from a million up keep only their last six digits.
// A language names a rule by its offset in a byte, so the last rule must start
// within 2040 bytes. Keep the longest rule last.
.set PLURAL_n,0
.set PLURAL_i,1
.set PLURAL_f,2
.set PLURAL_t,3
.set PLURAL_v,4
.set PLURAL_c,5
.set PLURAL_OTHER,0
.set PLURAL_ZERO,1
.set PLURAL_ONE,2
.set PLURAL_TWO,3
.set PLURAL_FEW,4
.set PLURAL_MANY,5
.set PLURAL_CASE,128
.set PLURAL_END,255
.macro plural_rule name,categories
  .p2align 3
  .set Lplural_\name,(.-Lintl_plural_rules)/8+1
  .byte \categories
.endm
.macro plural_case category
  .byte PLURAL_CASE+\category
.endm
// MOD selects a divisor from Lintl_plural_mods. NOT inverts the range. The
// range counts thousands for the divisors from PLURAL_THOUSANDS on.
.set PLURAL_THOUSANDS,5
.macro plural_test operand,mod,low,high,not=0
  .byte PLURAL_\operand+\mod*8+\not*64
  .short \low,\high
.endm
#define plural_is(x,m,a,b) plural_test x,m,a,b
#define plural_not(x,m,a,b) plural_test x,m,a,b,1
.macro plural_languages cardinal,ordinal,range,languages:vararg
  .irp language,\languages
    .asciz "\language"
    .byte Lplural_\cardinal,Lplural_\ordinal,Lplural_range_\range-Lintl_plural_ranges,0
  .endr
.endm
.p2align 3
Lintl_plural_mods: .long 0x7fffffff,10,20,100,1000,100000,1000000
.p2align 3
Lintl_plural_rules:
plural_rule other,1
  .byte PLURAL_END
plural_rule am,0
  plural_case PLURAL_ONE
    plural_is(i,0,0,0)
  plural_case PLURAL_ONE
    plural_is(n,0,1,1)
  .byte PLURAL_END
plural_rule ff,0
  plural_case PLURAL_ONE
    plural_is(i,0,0,1)
  .byte PLURAL_END
plural_rule en,0
  plural_case PLURAL_ONE
    plural_is(i,0,1,1)
    plural_is(v,0,0,0)
  .byte PLURAL_END
plural_rule si,0
  plural_case PLURAL_ONE
    plural_is(n,0,0,1)
  plural_case PLURAL_ONE
    plural_is(i,0,0,0)
    plural_is(f,0,1,1)
  .byte PLURAL_END
plural_rule ak,0
  plural_case PLURAL_ONE
    plural_is(n,0,0,1)
  .byte PLURAL_END
plural_rule af,0
  plural_case PLURAL_ONE
    plural_is(n,0,1,1)
  .byte PLURAL_END
plural_rule da,0
  plural_case PLURAL_ONE
    plural_is(n,0,1,1)
  plural_case PLURAL_ONE
    plural_not(t,0,0,0)
    plural_is(i,0,0,1)
  .byte PLURAL_END
plural_rule is,0
  plural_case PLURAL_ONE
    plural_is(t,0,0,0)
    plural_is(i,1,1,1)
    plural_not(i,3,11,11)
  plural_case PLURAL_ONE
    plural_is(t,1,1,1)
    plural_not(t,3,11,11)
  .byte PLURAL_END
plural_rule mk,0
  plural_case PLURAL_ONE
    plural_is(v,0,0,0)
    plural_is(i,1,1,1)
    plural_not(i,3,11,11)
  plural_case PLURAL_ONE
    plural_is(f,1,1,1)
    plural_not(f,3,11,11)
  .byte PLURAL_END
plural_rule fil,0
  plural_case PLURAL_ONE
    plural_is(v,0,0,0)
    plural_is(i,0,1,3)
  plural_case PLURAL_OTHER
    plural_is(v,0,0,0)
    plural_is(i,1,4,4)
  plural_case PLURAL_OTHER
    plural_is(v,0,0,0)
    plural_is(i,1,6,6)
  plural_case PLURAL_OTHER
    plural_is(v,0,0,0)
    plural_is(i,1,9,9)
  plural_case PLURAL_ONE
    plural_is(v,0,0,0)
  plural_case PLURAL_OTHER
    plural_is(f,1,4,4)
  plural_case PLURAL_OTHER
    plural_is(f,1,6,6)
  plural_case PLURAL_OTHER
    plural_is(f,1,9,9)
  plural_case PLURAL_ONE // the remaining values
  .byte PLURAL_END
plural_rule lv,7
  plural_case PLURAL_ZERO
    plural_is(n,1,0,0)
  plural_case PLURAL_ZERO
    plural_is(n,3,11,19)
  plural_case PLURAL_ZERO
    plural_is(v,0,2,2)
    plural_is(f,3,11,19)
  plural_case PLURAL_ONE
    plural_is(n,1,1,1)
    plural_not(n,3,11,11)
  plural_case PLURAL_ONE
    plural_is(v,0,2,2)
    plural_is(f,1,1,1)
    plural_not(f,3,11,11)
  plural_case PLURAL_ONE
    plural_not(v,0,2,2)
    plural_is(f,1,1,1)
  .byte PLURAL_END
plural_rule ksh,7
  plural_case PLURAL_ZERO
    plural_is(n,0,0,0)
  plural_case PLURAL_ONE
    plural_is(n,0,1,1)
  .byte PLURAL_END
plural_rule he,11
  plural_case PLURAL_ONE
    plural_is(i,0,1,1)
    plural_is(v,0,0,0)
  plural_case PLURAL_ONE
    plural_is(i,0,0,0)
    plural_not(v,0,0,0)
  plural_case PLURAL_TWO
    plural_is(i,0,2,2)
    plural_is(v,0,0,0)
  .byte PLURAL_END
plural_rule se,11
  plural_case PLURAL_ONE
    plural_is(n,0,1,1)
  plural_case PLURAL_TWO
    plural_is(n,0,2,2)
  .byte PLURAL_END
plural_rule shi,9
  plural_case PLURAL_ONE
    plural_is(i,0,0,0)
  plural_case PLURAL_ONE
    plural_is(n,0,1,1)
  plural_case PLURAL_FEW
    plural_is(n,0,2,10)
  .byte PLURAL_END
plural_rule ro,9
  plural_case PLURAL_ONE
    plural_is(i,0,1,1)
    plural_is(v,0,0,0)
  plural_case PLURAL_FEW
    plural_not(v,0,0,0)
  plural_case PLURAL_FEW
    plural_is(n,0,0,0)
  plural_case PLURAL_FEW
    plural_not(n,0,1,1)
    plural_is(n,3,1,19)
  .byte PLURAL_END
plural_rule sr,9
  plural_case PLURAL_ONE
    plural_is(v,0,0,0)
    plural_is(i,1,1,1)
    plural_not(i,3,11,11)
  plural_case PLURAL_ONE
    plural_is(f,1,1,1)
    plural_not(f,3,11,11)
  plural_case PLURAL_FEW
    plural_is(v,0,0,0)
    plural_is(i,1,2,4)
    plural_not(i,3,12,14)
  plural_case PLURAL_FEW
    plural_is(f,1,2,4)
    plural_not(f,3,12,14)
  .byte PLURAL_END
plural_rule fr,2
  plural_case PLURAL_ONE
    plural_is(i,0,0,1)
  plural_case PLURAL_MANY
    plural_is(c,0,0,5)
    plural_not(i,0,0,0)
    plural_is(n,6,0,0)
    plural_is(v,0,0,0)
  plural_case PLURAL_MANY
    plural_not(c,0,0,5)
  .byte PLURAL_END
plural_rule ca,2
  plural_case PLURAL_ONE
    plural_is(i,0,1,1)
    plural_is(v,0,0,0)
  plural_case PLURAL_MANY
    plural_is(c,0,0,5)
    plural_not(i,0,0,0)
    plural_is(n,6,0,0)
    plural_is(v,0,0,0)
  plural_case PLURAL_MANY
    plural_not(c,0,0,5)
  .byte PLURAL_END
plural_rule es,2
  plural_case PLURAL_ONE
    plural_is(n,0,1,1)
  plural_case PLURAL_MANY
    plural_is(c,0,0,5)
    plural_not(i,0,0,0)
    plural_is(n,6,0,0)
    plural_is(v,0,0,0)
  plural_case PLURAL_MANY
    plural_not(c,0,0,5)
  .byte PLURAL_END
plural_rule gd,10
  plural_case PLURAL_ONE
    plural_is(n,0,1,1)
  plural_case PLURAL_ONE
    plural_is(n,0,11,11)
  plural_case PLURAL_TWO
    plural_is(n,0,2,2)
  plural_case PLURAL_TWO
    plural_is(n,0,12,12)
  plural_case PLURAL_FEW
    plural_is(n,0,3,19)
  .byte PLURAL_END
plural_rule sl,10
  plural_case PLURAL_ONE
    plural_is(v,0,0,0)
    plural_is(i,3,1,1)
  plural_case PLURAL_TWO
    plural_is(v,0,0,0)
    plural_is(i,3,2,2)
  plural_case PLURAL_FEW
    plural_is(v,0,0,0)
    plural_is(i,3,3,4)
  plural_case PLURAL_FEW
    plural_not(v,0,0,0)
  .byte PLURAL_END
plural_rule dsb,10
  plural_case PLURAL_ONE
    plural_is(v,0,0,0)
    plural_is(i,3,1,1)
  plural_case PLURAL_ONE
    plural_is(f,3,1,1)
  plural_case PLURAL_TWO
    plural_is(v,0,0,0)
    plural_is(i,3,2,2)
  plural_case PLURAL_TWO
    plural_is(f,3,2,2)
  plural_case PLURAL_FEW
    plural_is(v,0,0,0)
    plural_is(i,3,3,4)
  plural_case PLURAL_FEW
    plural_is(f,3,3,4)
  .byte PLURAL_END
plural_rule cs,5
  plural_case PLURAL_ONE
    plural_is(i,0,1,1)
    plural_is(v,0,0,0)
  plural_case PLURAL_FEW
    plural_is(i,0,2,4)
    plural_is(v,0,0,0)
  plural_case PLURAL_MANY
    plural_not(v,0,0,0)
  .byte PLURAL_END
plural_rule pl,5
  plural_case PLURAL_ONE
    plural_is(i,0,1,1)
    plural_is(v,0,0,0)
  plural_case PLURAL_FEW
    plural_is(v,0,0,0)
    plural_is(i,1,2,4)
    plural_not(i,3,12,14)
  plural_case PLURAL_MANY
    plural_is(v,0,0,0)
  .byte PLURAL_END
plural_rule be,5
  plural_case PLURAL_ONE
    plural_is(n,1,1,1)
    plural_not(n,3,11,11)
  plural_case PLURAL_FEW
    plural_is(n,1,2,4)
    plural_not(n,3,12,14)
  plural_case PLURAL_MANY
    plural_is(n,1,0,9)
  .byte PLURAL_END
plural_rule lt,5
  plural_case PLURAL_ONE
    plural_is(n,1,1,1)
    plural_not(n,3,11,19)
  plural_case PLURAL_FEW
    plural_is(n,1,2,9)
    plural_not(n,3,11,19)
  plural_case PLURAL_MANY
    plural_not(f,0,0,0)
  .byte PLURAL_END
plural_rule ru,5
  plural_case PLURAL_ONE
    plural_is(v,0,0,0)
    plural_is(i,1,1,1)
    plural_not(i,3,11,11)
  plural_case PLURAL_FEW
    plural_is(v,0,0,0)
    plural_is(i,1,2,4)
    plural_not(i,3,12,14)
  plural_case PLURAL_MANY
    plural_is(v,0,0,0)
  .byte PLURAL_END
plural_rule br,4
  plural_case PLURAL_MANY
    plural_not(n,0,0,0)
    plural_is(n,6,0,0)
  plural_case PLURAL_OTHER
    plural_is(n,3,10,19)
  plural_case PLURAL_OTHER
    plural_is(n,3,70,79)
  plural_case PLURAL_OTHER
    plural_is(n,3,90,99)
  plural_case PLURAL_ONE
    plural_is(n,1,1,1)
  plural_case PLURAL_TWO
    plural_is(n,1,2,2)
  plural_case PLURAL_FEW
    plural_is(n,1,3,4)
  plural_case PLURAL_FEW
    plural_is(n,1,9,9)
  .byte PLURAL_END
plural_rule mt,4
  plural_case PLURAL_ONE
    plural_is(n,0,1,1)
  plural_case PLURAL_TWO
    plural_is(n,0,2,2)
  plural_case PLURAL_FEW
    plural_is(n,0,0,0)
  plural_case PLURAL_FEW
    plural_is(n,3,3,10)
  plural_case PLURAL_MANY
    plural_is(n,3,11,19)
  .byte PLURAL_END
plural_rule ga,4
  plural_case PLURAL_ONE
    plural_is(n,0,1,1)
  plural_case PLURAL_TWO
    plural_is(n,0,2,2)
  plural_case PLURAL_FEW
    plural_is(n,0,3,6)
  plural_case PLURAL_MANY
    plural_is(n,0,7,10)
  .byte PLURAL_END
plural_rule gv,4
  plural_case PLURAL_ONE
    plural_is(v,0,0,0)
    plural_is(i,1,1,1)
  plural_case PLURAL_TWO
    plural_is(v,0,0,0)
    plural_is(i,1,2,2)
  plural_case PLURAL_FEW
    plural_is(v,0,0,0)
    plural_is(i,2,0,0)
  plural_case PLURAL_MANY
    plural_not(v,0,0,0)
  .byte PLURAL_END
plural_rule ar,3
  plural_case PLURAL_ZERO
    plural_is(n,0,0,0)
  plural_case PLURAL_ONE
    plural_is(n,0,1,1)
  plural_case PLURAL_TWO
    plural_is(n,0,2,2)
  plural_case PLURAL_FEW
    plural_is(n,3,3,10)
  plural_case PLURAL_MANY
    plural_is(n,3,11,99)
  .byte PLURAL_END
plural_rule cy,3
  plural_case PLURAL_ZERO
    plural_is(n,0,0,0)
  plural_case PLURAL_ONE
    plural_is(n,0,1,1)
  plural_case PLURAL_TWO
    plural_is(n,0,2,2)
  plural_case PLURAL_FEW
    plural_is(n,0,3,3)
  plural_case PLURAL_MANY
    plural_is(n,0,6,6)
  .byte PLURAL_END
plural_rule ordinal_sv,0
  plural_case PLURAL_ONE
    plural_is(n,1,1,2)
    plural_not(n,3,11,12)
  .byte PLURAL_END
plural_rule ordinal_hu,0
  plural_case PLURAL_ONE
    plural_is(n,0,1,1)
  plural_case PLURAL_ONE
    plural_is(n,0,5,5)
  .byte PLURAL_END
plural_rule ordinal_ne,0
  plural_case PLURAL_ONE
    plural_is(n,0,1,4)
  .byte PLURAL_END
plural_rule ordinal_be,6
  plural_case PLURAL_FEW
    plural_is(n,1,2,3)
    plural_not(n,3,12,13)
  .byte PLURAL_END
plural_rule ordinal_uk,6
  plural_case PLURAL_FEW
    plural_is(n,1,3,3)
    plural_not(n,3,13,13)
  .byte PLURAL_END
plural_rule ordinal_tk,6
  plural_case PLURAL_FEW
    plural_is(n,1,6,6)
  plural_case PLURAL_FEW
    plural_is(n,1,9,9)
  plural_case PLURAL_FEW
    plural_is(n,0,10,10)
  .byte PLURAL_END
plural_rule ordinal_kk,12
  plural_case PLURAL_MANY
    plural_is(n,1,6,6)
  plural_case PLURAL_MANY
    plural_is(n,1,9,9)
  plural_case PLURAL_MANY
    plural_is(n,1,0,0)
    plural_not(n,0,0,0)
  .byte PLURAL_END
plural_rule ordinal_it,12
  plural_case PLURAL_MANY
    plural_is(n,0,8,8)
  plural_case PLURAL_MANY
    plural_is(n,0,11,11)
  plural_case PLURAL_MANY
    plural_is(n,0,80,80)
  plural_case PLURAL_MANY
    plural_is(n,0,800,800)
  .byte PLURAL_END
plural_rule ordinal_lij,12
  plural_case PLURAL_MANY
    plural_is(n,0,8,8)
  plural_case PLURAL_MANY
    plural_is(n,0,11,11)
  plural_case PLURAL_MANY
    plural_is(n,0,80,89)
  plural_case PLURAL_MANY
    plural_is(n,0,800,899)
  .byte PLURAL_END
plural_rule ordinal_ka,2
  plural_case PLURAL_ONE
    plural_is(i,0,1,1)
  plural_case PLURAL_MANY
    plural_is(i,0,0,0)
  plural_case PLURAL_MANY
    plural_is(i,3,2,20)
  plural_case PLURAL_MANY
    plural_is(i,3,40,40)
  plural_case PLURAL_MANY
    plural_is(i,3,60,60)
  plural_case PLURAL_MANY
    plural_is(i,3,80,80)
  .byte PLURAL_END
plural_rule ordinal_sq,2
  plural_case PLURAL_ONE
    plural_is(n,0,1,1)
  plural_case PLURAL_MANY
    plural_is(n,1,4,4)
    plural_not(n,3,14,14)
  .byte PLURAL_END
plural_rule ordinal_en,10
  plural_case PLURAL_ONE
    plural_is(n,1,1,1)
    plural_not(n,3,11,11)
  plural_case PLURAL_TWO
    plural_is(n,1,2,2)
    plural_not(n,3,12,12)
  plural_case PLURAL_FEW
    plural_is(n,1,3,3)
    plural_not(n,3,13,13)
  .byte PLURAL_END
plural_rule ordinal_mr,10
  plural_case PLURAL_ONE
    plural_is(n,0,1,1)
  plural_case PLURAL_TWO
    plural_is(n,0,2,3)
  plural_case PLURAL_FEW
    plural_is(n,0,4,4)
  .byte PLURAL_END
plural_rule ordinal_gd,10
  plural_case PLURAL_ONE
    plural_is(n,0,1,1)
  plural_case PLURAL_ONE
    plural_is(n,0,11,11)
  plural_case PLURAL_TWO
    plural_is(n,0,2,2)
  plural_case PLURAL_TWO
    plural_is(n,0,12,12)
  plural_case PLURAL_FEW
    plural_is(n,0,3,3)
  plural_case PLURAL_FEW
    plural_is(n,0,13,13)
  .byte PLURAL_END
plural_rule ordinal_ca,10
  plural_case PLURAL_ONE
    plural_is(n,0,1,1)
  plural_case PLURAL_ONE
    plural_is(n,0,3,3)
  plural_case PLURAL_TWO
    plural_is(n,0,2,2)
  plural_case PLURAL_FEW
    plural_is(n,0,4,4)
  .byte PLURAL_END
plural_rule ordinal_mk,13
  plural_case PLURAL_ONE
    plural_is(i,1,1,1)
    plural_not(i,3,11,11)
  plural_case PLURAL_TWO
    plural_is(i,1,2,2)
    plural_not(i,3,12,12)
  plural_case PLURAL_MANY
    plural_is(i,1,7,8)
    plural_not(i,3,17,18)
  .byte PLURAL_END
plural_rule ordinal_az,5
  plural_case PLURAL_ONE
    plural_is(i,1,1,2)
  plural_case PLURAL_ONE
    plural_is(i,1,5,5)
  plural_case PLURAL_ONE
    plural_is(i,1,7,8)
  plural_case PLURAL_ONE
    plural_is(i,3,20,20)
  plural_case PLURAL_ONE
    plural_is(i,3,50,50)
  plural_case PLURAL_ONE
    plural_is(i,3,70,70)
  plural_case PLURAL_ONE
    plural_is(i,3,80,80)
  plural_case PLURAL_FEW
    plural_is(i,1,3,4)
  plural_case PLURAL_FEW
    plural_not(i,4,0,0)
    plural_is(i,3,0,0)
  plural_case PLURAL_MANY
    plural_is(i,0,0,0)
  plural_case PLURAL_MANY
    plural_is(i,1,6,6)
  plural_case PLURAL_MANY
    plural_is(i,3,40,40)
  plural_case PLURAL_MANY
    plural_is(i,3,60,60)
  plural_case PLURAL_MANY
    plural_is(i,3,90,90)
  .byte PLURAL_END
plural_rule ordinal_gu,4
  plural_case PLURAL_ONE
    plural_is(n,0,1,1)
  plural_case PLURAL_TWO
    plural_is(n,0,2,3)
  plural_case PLURAL_FEW
    plural_is(n,0,4,4)
  plural_case PLURAL_MANY
    plural_is(n,0,6,6)
  .byte PLURAL_END
plural_rule ordinal_bn,4
  plural_case PLURAL_ONE
    plural_is(n,0,1,1)
  plural_case PLURAL_ONE
    plural_is(n,0,5,5)
  plural_case PLURAL_ONE
    plural_is(n,0,7,10)
  plural_case PLURAL_TWO
    plural_is(n,0,2,3)
  plural_case PLURAL_FEW
    plural_is(n,0,4,4)
  plural_case PLURAL_MANY
    plural_is(n,0,6,6)
  .byte PLURAL_END
plural_rule ordinal_or,4
  plural_case PLURAL_ONE
    plural_is(n,0,1,1)
  plural_case PLURAL_ONE
    plural_is(n,0,5,5)
  plural_case PLURAL_ONE
    plural_is(n,0,7,9)
  plural_case PLURAL_TWO
    plural_is(n,0,2,3)
  plural_case PLURAL_FEW
    plural_is(n,0,4,4)
  plural_case PLURAL_MANY
    plural_is(n,0,6,6)
  .byte PLURAL_END
plural_rule ordinal_cy,3
  plural_case PLURAL_ZERO
    plural_is(n,0,0,0)
  plural_case PLURAL_ZERO
    plural_is(n,0,7,9)
  plural_case PLURAL_ONE
    plural_is(n,0,1,1)
  plural_case PLURAL_TWO
    plural_is(n,0,2,2)
  plural_case PLURAL_FEW
    plural_is(n,0,3,4)
  plural_case PLURAL_MANY
    plural_is(n,0,5,6)
  .byte PLURAL_END
plural_rule ordinal_kw,2
  plural_case PLURAL_ONE
    plural_is(n,0,1,4)
  plural_case PLURAL_ONE
    plural_is(n,3,1,4)
  plural_case PLURAL_ONE
    plural_is(n,3,21,24)
  plural_case PLURAL_ONE
    plural_is(n,3,41,44)
  plural_case PLURAL_ONE
    plural_is(n,3,61,64)
  plural_case PLURAL_ONE
    plural_is(n,3,81,84)
  plural_case PLURAL_MANY
    plural_is(n,0,5,5)
  plural_case PLURAL_MANY
    plural_is(n,3,5,5)
  .byte PLURAL_END
plural_rule ordinal_blo,8
  plural_case PLURAL_ZERO
    plural_is(i,0,0,0)
  plural_case PLURAL_ONE
    plural_is(i,0,1,1)
  plural_case PLURAL_FEW
    plural_is(i,0,2,6)
  .byte PLURAL_END
plural_rule kw,3
  plural_case PLURAL_ZERO
    plural_is(n,0,0,0)
  plural_case PLURAL_ONE
    plural_is(n,0,1,1)
  plural_case PLURAL_TWO
    plural_is(n,3,2,2)
  plural_case PLURAL_TWO
    plural_is(n,3,22,22)
  plural_case PLURAL_TWO
    plural_is(n,3,42,42)
  plural_case PLURAL_TWO
    plural_is(n,3,62,62)
  plural_case PLURAL_TWO
    plural_is(n,3,82,82)
  plural_case PLURAL_TWO
    plural_is(n,4,0,0)
    plural_is(n,5,1,20)
  plural_case PLURAL_TWO
    plural_is(n,5,40,40)
  plural_case PLURAL_TWO
    plural_is(n,5,60,60)
  plural_case PLURAL_TWO
    plural_is(n,5,80,80)
  plural_case PLURAL_TWO
    plural_is(n,6,100,100)
  plural_case PLURAL_FEW
    plural_is(n,3,3,3)
  plural_case PLURAL_FEW
    plural_is(n,3,23,23)
  plural_case PLURAL_FEW
    plural_is(n,3,43,43)
  plural_case PLURAL_FEW
    plural_is(n,3,63,63)
  plural_case PLURAL_FEW
    plural_is(n,3,83,83)
  plural_case PLURAL_MANY
    plural_is(n,3,1,1)
  plural_case PLURAL_MANY
    plural_is(n,3,21,21)
  plural_case PLURAL_MANY
    plural_is(n,3,41,41)
  plural_case PLURAL_MANY
    plural_is(n,3,61,61)
  plural_case PLURAL_MANY
    plural_is(n,3,81,81)
  .byte PLURAL_END
// The category of a range of numbers from CLDR. It is always other or that of the
// end, except for the pairs of a start and an end that have a row.
.macro plural_range name,end
Lplural_range_\name:
  .byte \end
.endm
.macro plural_pair start,end,category
  .byte PLURAL_\start*8+PLURAL_\end,PLURAL_\category
.endm
Lintl_plural_ranges:
  .byte 0
plural_range other,0
  .byte PLURAL_END
plural_range end,1
  .byte PLURAL_END
plural_range ar,1
  plural_pair ZERO,ONE,ZERO
  plural_pair ZERO,TWO,ZERO
  plural_pair ONE,TWO,OTHER
  plural_pair OTHER,ONE,OTHER
  plural_pair OTHER,TWO,OTHER
  .byte PLURAL_END
plural_range many,1
  plural_pair ONE,MANY,OTHER
  plural_pair OTHER,MANY,OTHER
  .byte PLURAL_END
plural_range ka,0
  plural_pair ONE,OTHER,ONE
  .byte PLURAL_END
plural_range lv,1
  plural_pair ZERO,ZERO,OTHER
  plural_pair ONE,ZERO,OTHER
  plural_pair OTHER,ZERO,OTHER
  .byte PLURAL_END
plural_range ro,1
  plural_pair FEW,ONE,FEW
  .byte PLURAL_END
plural_range sl,1
  plural_pair ONE,ONE,FEW
  plural_pair TWO,ONE,FEW
  plural_pair FEW,ONE,FEW
  plural_pair OTHER,ONE,FEW
  .byte PLURAL_END
plural_range ak,0
  plural_pair OTHER,ONE,ONE
  .byte PLURAL_END
plural_range si,1
  plural_pair OTHER,ONE,OTHER
  .byte PLURAL_END
Lintl_plural_languages:
  plural_languages other,other,end,"adp","bam","bm","bo","bod","bur","chi","cmn","dz","dzo","ibo","id","ig","ii"
  plural_languages other,other,end,"iii","in","ind","ja","jav","jaw","jpn","jv","jw","kde","kea","khm","km","ko"
  plural_languages other,other,end,"kor","my","mya","nqo","sag","sah","ses","sg","su","sun","th","tha","tib","to"
  plural_languages other,other,end,"ton","wo","wol","yo","yor","yue","zh","zho"
  plural_languages af,ordinal_sq,end,"alb","als","sq","sqi"
  plural_languages ar,other,ar,"ar","ara","arb"
  plural_languages ff,af,end,"arm","hy","hye"
  plural_languages ar,other,other,"ars"
  plural_languages am,ordinal_bn,end,"as","asm","ben","bn"
  plural_languages af,ordinal_az,end,"az","aze","azj"
  plural_languages be,ordinal_be,end,"be","bel"
  plural_languages ksh,ordinal_blo,other,"blo"
  plural_languages sr,other,end,"bos","bs","cnr","hbs","hr","hrv","scc","scr","sh","sr","srp"
  plural_languages br,other,other,"br","bre"
  plural_languages ca,ordinal_ca,other,"ca","cat"
  plural_languages cs,other,end,"ces","cs","cze","sk","slk","slo"
  plural_languages ksh,other,other,"chv","cv","ksh"
  plural_languages kw,ordinal_kw,other,"cor","kw"
  plural_languages cy,ordinal_cy,end,"cy","cym","wel"
  plural_languages dsb,other,other,"dsb","hsb"
  plural_languages en,ordinal_en,other,"en","eng"
  plural_languages es,other,other,"es","spa"
  plural_languages fil,af,end,"fil","tgl","tl"
  plural_languages fr,af,many,"fr","fra","fre"
  plural_languages ga,af,end,"ga","gle"
  plural_languages gd,ordinal_gd,other,"gd","gla"
  plural_languages af,ordinal_ka,ka,"geo","ka","kat"
  plural_languages gv,other,other,"glv","gv"
  plural_languages am,ordinal_mr,other,"gom","kok"
  plural_languages am,ordinal_gu,end,"gu","guj","hi","hin","prp"
  plural_languages he,other,other,"he","heb","iw"
  plural_languages af,ordinal_hu,end,"hu","hun"
  plural_languages ca,ordinal_it,many,"it","ita"
  plural_languages ca,ordinal_it,other,"vec"
  plural_languages af,ordinal_kk,end,"kaz","kk"
  plural_languages other,af,end,"lao","lo","may","ms","msa","vi","vie","zsm"
  plural_languages lv,other,lv,"lav","lv","lvs","prg"
  plural_languages en,ordinal_lij,end,"lij"
  plural_languages lt,other,end,"lit","lt"
  plural_languages mk,ordinal_mk,other,"mac","mk","mkd"
  plural_languages af,ordinal_mr,other,"mar","mr"
  plural_languages mt,other,other,"mlt","mt"
  plural_languages ro,af,ro,"mo","mol","ro","ron","rum"
  plural_languages se,other,other,"naq","sat","se","sme","smn"
  plural_languages af,ordinal_ne,end,"ne","nep","npi"
  plural_languages af,ordinal_or,end,"or","ori","ory"
  plural_languages pl,other,end,"pl","pol"
  plural_languages fr,other,many,"por","pt"
  plural_languages ca,other,other,"pt-PT"
  plural_languages ru,other,end,"ru","rus"
  plural_languages en,ordinal_it,end,"sc","src","srd"
  plural_languages ca,ordinal_lij,many,"scn"
  plural_languages shi,other,other,"shi"
  plural_languages sl,other,sl,"sl","slv"
  plural_languages en,ordinal_sv,other,"sv","swe"
  plural_languages af,ordinal_tk,end,"tk","tuk"
  plural_languages ru,ordinal_uk,end,"uk","ukr"
  plural_languages af,other,other,"af","bg","brx","ce","chr","ckb","ee","eo","eu","fo","fur","ha","haw","kl","ku"
  plural_languages af,other,other,"lb","lg","nb","nn","no","nd","om","os","ps","rm","sn","so","st","syr"
  plural_languages af,other,other,"tn","vun","wae","xh"
  plural_languages am,other,end,"am","kn","zu"
  plural_languages ak,other,ak,"ak"
  plural_languages ak,other,end,"pa"
  plural_languages ak,other,other,"bho","ln","mg","ti","nso","csw"
  plural_languages fil,other,other,"ceb"
  plural_languages da,other,end,"da"
  plural_languages en,other,end,"de","gl","nl","sw"
  plural_languages af,other,end,"el","gsw","ky","ml","mn","sd","ta","te","tr","ug","uz"
  plural_languages am,other,other,"fa","pcm","doi"
  plural_languages ff,other,other,"ff","kab"
  plural_languages is,other,end,"is"
  plural_languages si,other,si,"si"
  .byte 0
.p2align 5
Lintl_category_names:
  .asciz "one,other"
  .p2align 5
  .asciz "other"
  .p2align 5
  .asciz "one,many,other"
  .p2align 5
  .asciz "zero,one,two,few,many,other"
  .p2align 5
  .asciz "one,two,few,many,other"
  .p2align 5
  .asciz "one,few,many,other"
  .p2align 5
  .asciz "few,other"
  .p2align 5
  .asciz "zero,one,other"
  .p2align 5
  .asciz "zero,one,few,other"
  .p2align 5
  .asciz "one,few,other"
  .p2align 5
  .asciz "one,two,few,other"
  .p2align 5
  .asciz "one,two,other"
  .p2align 5
  .asciz "many,other"
  .p2align 5
  .asciz "one,two,many,other"
  .p2align 5
Lintl_categories: .asciz "pluralCategories"
Lintl_plural_default: .byte Lplural_en,Lplural_other,Lplural_range_other-Lintl_plural_ranges
.p2align 3
Lintl_plural_names: .ascii "other\0\0\0zero\0\0\0\0one\0\0\0\0\0two\0\0\0\0\0few\0\0\0\0\0many\0\0\0\0"
.p2align 2
