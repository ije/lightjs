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
    .byte Lplural_\cardinal,Lplural_\ordinal,\range,0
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
Lintl_plural_languages:
  plural_languages other,other,2,"adp","bam","bm","bo","bod","bur","chi","cmn","dz","dzo","ibo","id","ig","ii"
  plural_languages other,other,2,"iii","in","ind","ja","jav","jaw","jpn","jv","jw","kde","kea","khm","km","ko"
  plural_languages other,other,2,"kor","my","mya","nqo","sag","sah","ses","sg","su","sun","th","tha","tib","to"
  plural_languages other,other,2,"ton","wo","wol","yo","yor","yue","zh","zho"
  plural_languages af,ordinal_sq,2,"alb","als","sq","sqi"
  plural_languages ar,other,2,"ar","ara","arb"
  plural_languages ff,af,2,"arm","hy","hye"
  plural_languages ar,other,1,"ars"
  plural_languages am,ordinal_bn,2,"as","asm","ben","bn"
  plural_languages af,ordinal_az,2,"az","aze","azj"
  plural_languages be,ordinal_be,2,"be","bel"
  plural_languages ksh,ordinal_blo,1,"blo"
  plural_languages sr,other,2,"bos","bs","cnr","hbs","hr","hrv","scc","scr","sh","sr","srp"
  plural_languages br,other,1,"br","bre"
  plural_languages ca,ordinal_ca,1,"ca","cat"
  plural_languages cs,other,2,"ces","cs","cze","sk","slk","slo"
  plural_languages ksh,other,1,"chv","cv","ksh"
  plural_languages kw,ordinal_kw,1,"cor","kw"
  plural_languages cy,ordinal_cy,2,"cy","cym","wel"
  plural_languages dsb,other,1,"dsb","hsb"
  plural_languages en,ordinal_en,1,"en","eng"
  plural_languages es,other,1,"es","spa"
  plural_languages fil,af,2,"fil","tgl","tl"
  plural_languages fr,af,2,"fr","fra","fre"
  plural_languages ga,af,2,"ga","gle"
  plural_languages gd,ordinal_gd,1,"gd","gla"
  plural_languages af,ordinal_ka,1,"geo","ka","kat"
  plural_languages gv,other,1,"glv","gv"
  plural_languages am,ordinal_mr,1,"gom","kok"
  plural_languages am,ordinal_gu,2,"gu","guj","hi","hin","prp"
  plural_languages he,other,1,"he","heb","iw"
  plural_languages af,ordinal_hu,2,"hu","hun"
  plural_languages ca,ordinal_it,2,"it","ita"
  plural_languages ca,ordinal_it,1,"vec"
  plural_languages af,ordinal_kk,2,"kaz","kk"
  plural_languages other,af,2,"lao","lo","may","ms","msa","vi","vie","zsm"
  plural_languages lv,other,2,"lav","lv","lvs","prg"
  plural_languages en,ordinal_lij,2,"lij"
  plural_languages lt,other,2,"lit","lt"
  plural_languages mk,ordinal_mk,1,"mac","mk","mkd"
  plural_languages af,ordinal_mr,1,"mar","mr"
  plural_languages mt,other,1,"mlt","mt"
  plural_languages ro,af,2,"mo","mol","ro","ron","rum"
  plural_languages se,other,1,"naq","sat","se","sme","smn"
  plural_languages af,ordinal_ne,2,"ne","nep","npi"
  plural_languages af,ordinal_or,2,"or","ori","ory"
  plural_languages pl,other,2,"pl","pol"
  plural_languages fr,other,2,"por","pt"
  plural_languages ca,other,1,"pt-PT"
  plural_languages ru,other,2,"ru","rus"
  plural_languages en,ordinal_it,2,"sc","src","srd"
  plural_languages ca,ordinal_lij,2,"scn"
  plural_languages shi,other,1,"shi"
  plural_languages sl,other,2,"sl","slv"
  plural_languages en,ordinal_sv,1,"sv","swe"
  plural_languages af,ordinal_tk,2,"tk","tuk"
  plural_languages ru,ordinal_uk,2,"uk","ukr"
  plural_languages af,other,1,"af","bg","brx","ce","chr","ckb","ee","eo","eu","fo","fur","ha","haw","kl","ku"
  plural_languages af,other,1,"lb","lg","nb","nn","no","nd","om","os","ps","rm","sn","so","st","syr"
  plural_languages af,other,1,"tn","vun","wae","xh"
  plural_languages am,other,2,"am","kn","zu"
  plural_languages ak,other,1,"ak"
  plural_languages ak,other,2,"pa"
  plural_languages ak,other,1,"bho","ln","mg","ti","nso","csw"
  plural_languages fil,other,1,"ceb"
  plural_languages da,other,2,"da"
  plural_languages en,other,2,"de","gl","nl","sw"
  plural_languages af,other,2,"el","gsw","ky","ml","mn","sd","ta","te","tr","ug","uz"
  plural_languages am,other,1,"fa","pcm","doi"
  plural_languages ff,other,1,"ff","kab"
  plural_languages is,other,2,"is"
  plural_languages si,other,2,"si"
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
Lintl_plural_default: .byte Lplural_en,Lplural_other,1
.p2align 3
Lintl_plural_names: .ascii "other\0\0\0zero\0\0\0\0one\0\0\0\0\0two\0\0\0\0\0few\0\0\0\0\0many\0\0\0\0"
.p2align 2
