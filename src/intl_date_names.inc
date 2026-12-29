// The kinds of fields of a date and the parts of a Temporal type.

.macro if_word word
  .asciz "\word"
  .p2align 4
.endm
// Numbers of eras from one in the lists of names. The era of a calendar with
// only one is not here.
Lintl_era_slots:
  .asciz "bce"
  .byte 1,0
  .asciz "ce"
  .byte 2,0
  .asciz "broc"
  .byte 1,0
  .asciz "roc"
  .byte 2,0
  .asciz "bh"
  .byte 3,0
  .asciz "aa"
  .byte 1,0
  .asciz "am"
  .byte 2,0
  .asciz "meiji"
  .byte 3,0
  .asciz "taisho"
  .byte 4,0
  .asciz "showa"
  .byte 5,0
  .asciz "heisei"
  .byte 6,0
  .asciz "reiwa"
  .byte 7,0
  .byte 0
Lintl_related_year: .asciz "relatedYear"
Lintl_year_name: .asciz "yearName"
Lintl_first_year: .asciz "元"
.p2align 4
// The name of the fraction takes two places.
Lintl_fields:
  if_word weekday
  if_word era
  if_word year
  if_word month
  if_word day
  if_word dayPeriod
  if_word hour
  if_word minute
  if_word second
  if_word fractionalSecond
  if_word timeZoneName

Lintl_short: .asciz "short"
Lintl_long: .asciz "long"
// Fields in pattern order, from weekday to timeZoneName.
Lintl_date_mask: .ascii "11111000000"
Lintl_time_mask: .ascii "00000111110"
Lintl_datetime_mask: .ascii "11111111110"
Lintl_ym_mask: .ascii "01110000000"
Lintl_md_mask: .ascii "00011000000"
Lintl_full_mask: .ascii "11111111111"
.p2align 2
