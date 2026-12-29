// The kinds of fields of a date and the parts of a Temporal type.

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
  js_text Lintl_related_year,"relatedYear"
  js_text Lintl_year_name,"yearName"
  js_text Lintl_first_year,"元",1
.p2align 3
.set Lintl_fields,.+STR_HEAD
  js_text_row Lintl_fields_weekday,"weekday"
  js_text_row Lintl_fields_era,"era"
  js_text_row Lintl_fields_year,"year"
  js_text_row Lintl_fields_month,"month"
  js_text_row Lintl_fields_day,"day"
  js_text_row Lintl_fields_dayPeriod,"dayPeriod"
  js_text_row Lintl_fields_hour,"hour"
  js_text_row Lintl_fields_minute,"minute"
  js_text_row Lintl_fields_second,"second"
  js_text_row Lintl_fields_fractionalSecond,"fractionalSecond"
  js_text_row Lintl_fields_timeZoneName,"timeZoneName"

  js_text Lintl_short,"short"
  js_text Lintl_long,"long"
// Fields in pattern order, from weekday to timeZoneName.
Lintl_date_mask: .ascii "11111000000"
Lintl_time_mask: .ascii "00000111110"
Lintl_datetime_mask: .ascii "11111111110"
Lintl_ym_mask: .ascii "01110000000"
Lintl_md_mask: .ascii "00011000000"
Lintl_full_mask: .ascii "11111111111"
.p2align 2
