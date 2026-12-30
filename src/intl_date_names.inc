// Patterns, eras, months and days.

Lintl_mdy: .byte 0,3,4,2,1,6,7,8,9,5,10,255
Lintl_dmy: .byte 0,4,3,2,1,6,7,8,9,5,10,255
Lintl_ymd: .byte 0,2,3,4,1,6,7,8,9,5,10,255
Lintl_ymd_regions: .asciz "CA","JP","KR","CN","SE","LT","HU","TW",""
Lintl_mdy_regions: .asciz "US","PH","FM","PW",""
Lintl_pad_regions: .asciz "GB","FR","BR","PT","CA","IT","SE",""
Lintl_dot_regions: .asciz "DE","AT","CH","PL","RU","FI",""
  js_text Lintl_slash,"/"
  js_text Lintl_colon,":"
  js_text Lintl_am,"AM"
  js_text Lintl_pm,"PM"
  js_text Lintl_morning,"in the morning"
  js_text Lintl_noon,"noon"
  js_text Lintl_noon_short,"n"
  js_text Lintl_afternoon,"in the afternoon"
  js_text Lintl_evening,"in the evening"
  js_text Lintl_night,"at night"
Lintl_era_names:
  .asciz "be","BE","ce","AD","bce","BC","roc","Minguo","broc","Before R.O.C."
  .asciz "aa","AA","am","AM","ah","AH","bh","BH","ap","AP","shaka","Śaka"
  .asciz "meiji","Meiji","taisho","Taishō","showa","Shōwa","heisei","Heisei","reiwa","Reiwa",""
  js_text Lintl_related_year,"relatedYear"
  js_text Lintl_year_name,"yearName"
  js_text Lintl_year_mark,"年",1
  js_text Lintl_ad,"AD"
  js_text Lintl_bc,"BC"
.macro if_word word
  .asciz "\word"
  .p2align 4
.endm
.p2align 4
Lintl_months:
  if_word January
  if_word February
  if_word March
  if_word April
  if_word May
  if_word June
  if_word July
  if_word August
  if_word September
  if_word October
  if_word November
  if_word December
  if_word Thirteenth
Lintl_indian_months:
  if_word Chaitra
  if_word Vaisakha
  if_word Jyaistha
  if_word Asadha
  if_word Sravana
  if_word Bhadra
  if_word Asvina
  if_word Kartika
  if_word Agrahayana
  if_word Pausa
  if_word Magha
  if_word Phalguna
Lintl_coptic_months:
  if_word Tout
  if_word Baba
  if_word Hator
  if_word Kiahk
  if_word Toba
  if_word Amshir
  if_word Baramhat
  if_word Baramouda
  if_word Bashans
  if_word Paona
  if_word Epep
  if_word Mesra
  if_word Nasie
Lintl_ethiopic_months:
  if_word Meskerem
  if_word Tekemt
  if_word Hedar
  if_word Tahsas
  if_word Ter
  if_word Yekatit
  if_word Megabit
  if_word Miazia
  if_word Genbot
  if_word Sene
  if_word Hamle
  if_word Nehasse
  if_word Pagumen
Lintl_persian_months:
  if_word Farvardin
  if_word Ordibehesht
  if_word Khordad
  if_word Tir
  if_word Mordad
  if_word Shahrivar
  if_word Mehr
  if_word Aban
  if_word Azar
  if_word Dey
  if_word Bahman
  if_word Esfand
Lintl_islamic_months:
  if_word Muharram
  if_word Safar
  if_word "Rabiʻ I"
  if_word "Rabiʻ II"
  if_word "Jumada I"
  if_word "Jumada II"
  if_word Rajab
  if_word Shaʻban
  if_word Ramadan
  if_word Shawwal
  if_word "Dhuʻl-Qiʻdah"
  if_word "Dhuʻl-Hijjah"
Lintl_islamic_short:
  if_word Muh.
  if_word Saf.
  if_word "Rab. I"
  if_word "Rab. II"
  if_word "Jum. I"
  if_word "Jum. II"
  if_word Raj.
  if_word Sha.
  if_word Ram.
  if_word Shaw.
  if_word "Dhuʻl-Q."
  if_word "Dhuʻl-H."
Lintl_hebrew_months:
  if_word Tishri
  if_word Heshvan
  if_word Kislev
  if_word Tevet
  if_word Shevat
  if_word Adar
  if_word Nisan
  if_word Iyar
  if_word Sivan
  if_word Tamuz
  if_word Av
  if_word Elul
Lintl_hebrew_leap:
  if_word Tishri
  if_word Heshvan
  if_word Kislev
  if_word Tevet
  if_word Shevat
  if_word "Adar I"
  if_word "Adar II"
  if_word Nisan
  if_word Iyar
  if_word Sivan
  if_word Tamuz
  if_word Av
  if_word Elul
Lintl_chinese_months:
  if_word "First Month"
  if_word "Second Month"
  if_word "Third Month"
  if_word "Fourth Month"
  if_word "Fifth Month"
  if_word "Sixth Month"
  if_word "Seventh Month"
  if_word "Eighth Month"
  if_word "Ninth Month"
  if_word "Tenth Month"
  if_word "Eleventh Month"
  if_word "Twelfth Month"
Lintl_chinese_cycle:
  if_word jia
  if_word yi
  if_word bing
  if_word ding
  if_word wu
  if_word ji
  if_word geng
  if_word xin
  if_word ren
  if_word gui
  if_word zi
  if_word chou
  if_word yin
  if_word mao
  if_word chen
  if_word si
  if_word wu
  if_word wei
  if_word shen
  if_word you
  if_word xu
  if_word hai
Lintl_chinese_han: .ascii "甲乙丙丁戊己庚辛壬癸子丑寅卯辰巳午未申酉戌亥"
.p2align 4
Lintl_days:
  if_word Sunday
  if_word Monday
  if_word Tuesday
  if_word Wednesday
  if_word Thursday
  if_word Friday
  if_word Saturday
Lintl_de_days:
  if_word Sonntag
  if_word Montag
  if_word Dienstag
  if_word Mittwoch
  if_word Donnerstag
  if_word Freitag
  if_word Samstag
Lintl_de_short_days:
  if_word So.
  if_word Mo.
  if_word Di.
  if_word Mi.
  if_word Do.
  if_word Fr.
  if_word Sa.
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
// Fields in pattern order, from weekday to timeZoneName.
Lintl_date_mask: .ascii "11111000000"
Lintl_time_mask: .ascii "00000111110"
// The options era and timeZoneName keep the defaults of a clock.
Lintl_clock_mask: .ascii "01000111111"
Lintl_datetime_mask: .ascii "11111111110"
Lintl_ym_mask: .ascii "01110000000"
Lintl_md_mask: .ascii "00011000000"
Lintl_full_mask: .ascii "11111111111"
.p2align 2
