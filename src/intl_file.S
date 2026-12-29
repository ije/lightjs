// The Intl data for ljs_set_intl_data. intl_file.c writes it to a file.
#include "engine.h"
#define INTL_FILE

#ifdef __APPLE__
#define js_intl_file _js_intl_file
#define js_intl_file_end _js_intl_file_end
#endif

// Data sections pad with zeros, so the file is the same for all CPUs.
.data
.p2align 3
.globl js_intl_file, js_intl_file_end
js_intl_file:
Lintl_file:
#include "intl_directory.inc"
.p2align 3
#include "intl_locale_data.inc"
#include "intl_date_data.inc"
#include "intl_zone_data.inc"
#include "intl_display_data.inc"
#include "intl_relative_data.inc"
.p2align 1
#include "intl_units.inc"
#include "intl_currency_blocks.inc"
#include "intl_notation_data.inc"
#include "intl_words_data.inc"
#include "intl_pinyin_data.inc"
#include "intl_stroke_data.inc"
#include "intl_kanji_data.inc"
js_intl_file_end:
Lintl_file_end:
// Only for the numbers of plural rules in the tables above.
#include "intl_plural_data.inc"

#ifdef __ELF__
.section .note.GNU-stack,"",%progbits
#endif
