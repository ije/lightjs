// Names of time zones. scripts/zonenames.mjs describes the tables.
#include "intl_zone_rules.inc"

// A metazone: its first offset in quarters of an hour, the numbers of the short
// names for that offset, another one and any, and then those of the long names.
#define META_SHORT  1
#define META_LONG   4
#define META_GROUP  10          // number in Lintl_zone_goldens
#define META_SIZE   12
#define META_BITS   10          // below the time of a period
#define META_STAYS  9           // the highest of them: the clocks do not change for a while
#define META_UNNAMED 255        // group of a time without names
#define ZONE_QUARTER 900000     // milliseconds
#define ZONE_NAMED  281558112   // no zone has a name from the year 10000 on
#define ZONE_NONE   1           // instead of the number of a zone plus two
#define ZONE_ZERO   0x10000     // the same for +00:00
#define ZONE_ALWAYS 41380       // quarters before 1970 with summer time all year in London
#define ZONE_RECORD 160         // the part of a Temporal value up to TEMPORAL_ZONE_FILE
#define ZONE_ALONE  65535       // no zone to compare the clocks with

// The offsets of the texts of a locale
#define FORMAT_OFFSETS  0       // of the strings around offsets
#define FORMAT_SHORT    4       // number and text of short names
#define FORMAT_LONG     8       // block of names
#define FORMAT_PLACES   12      // block of locations, after the text before and after them
#define FORMAT_SIZE     16
#define PLACES_FIRST    2
#define ZONE_COMPRESSED 1       // kinds of blocks, besides the strings themselves
#define ZONE_SPARSE     2       // only the strings that differ from another locale
#define ZONE_TEXTS      512     // keys in CURRENCY_NAMES from here on are places of blocks
#define OFFSET_NEGATIVE 3       // first string for offsets below zero
#define OFFSET_GAP      6       // between hours and minutes
#define NAME_BEFORE     7       // first string around a name and its place in brackets, or 1 to swap them

// Write the name of the zone.
// In: B = type, G = pattern, H = formatter, R = frame
Lintl_zone_name:
  keep(B,G)
  invoke(Lintl_date_flush)
  ld(A,R,DATE_NAME)
  ld(B,R,DATE_PLACE)
  jz(A,Lintl_zone_gmt)
  cmp B,1
  eq 1f
  jnz(B,3f)
  invoke(Lintl_date_append)
  jump 2f
3:
  keep(A,B)
  imm(C,NAME_BEFORE)
  invoke(Lzone_seek)
  byte(b,A,0)
  cmp B,1
  ne 4f
  // The place comes first.
  take(B,A)
  keep(A,B)
  jump 5f
4:
  invoke(Lintl_date_append)
5:
  ld(A,SP,0)
  invoke(Lintl_date_append)
  imm(C,NAME_BEFORE+1)
  invoke(Lzone_around)
  ld(A,SP,8)
  invoke(Lintl_date_append)
  imm(C,NAME_BEFORE+2)
  invoke(Lzone_around)
  take(A,B)
  jump 2f
1:
  keep(A,A)
  imm(A,0)
  imm(B,FORMAT_PLACES)
  invoke(Lzone_find)
  invoke(Lzone_append)
  take(A,B)
  invoke(Lintl_date_append)
  imm(A,1)
  imm(B,FORMAT_PLACES)
  invoke(Lzone_find)
  invoke(Lzone_append)
2:
  take(B,G)
  mov E,A
  invoke(Lintl_fragment)
  jump Lintl_date_field

// Lintl_date_append for A = 0 or text.
Lzone_append:
  jnz(A,Lintl_date_append)
  ret

// Write the offset of the zone.
Lintl_zone_gmt:
  keep(P,K)
  mov F,R
  minus(F,DATE_SPACE)
  imm(K,0)
  ld(A,R,104)
  cmp A,0
  negv 1f
  jump 2f
1:
  imm(K,OFFSET_NEGATIVE)
  imm(B,0)
  minus(B,A)
  mov A,B
2:
  calendar_div 1000
  mov P,A
  mov C,K
  invoke(Lzone_piece)
  mov A,P
  calendar_div 3600
  mov P,C
  // Long offsets have two digits for hours and always minutes.
  ld(B,R,DATE_ZONE_WIDTH)
  imm(E,2)
  cmp B,108
  eq 3f
  cmp A,10
  hs 3f
  imm(E,1)
3:
  invoke(Ldate_digits)
  plus(K,1)
  ld(B,R,DATE_ZONE_WIDTH)
  cmp B,108
  eq 4f
  jz(P,5f)
4:
  plus(K,1)
  mov A,P
  calendar_div 60
  mov P,C
  invoke(Lzone_pair)
  jz(P,5f)
  mov A,P
  invoke(Lzone_pair)
5:
  mov C,K
  invoke(Lzone_piece)
  take(P,K)
  take(B,G)
  mov E,F
  mov A,R
  minus(A,DATE_SPACE)
  invoke(Lintl_fragment)
  jump Lintl_date_field

// Append the gap and two digits to an offset.
// In: A = number, F = end of the text, H = formatter
// Out: F = new end
// Clobbers: A, B, C, D, E, T
// Preserves: G, H, P, K, J, S, R
Lzone_pair:
  entry
  mov R,A
  imm(C,OFFSET_GAP)
  invoke(Lzone_piece)
  mov A,R
  imm(E,2)
  invoke(Ldate_digits)
  leave

// Append a string of the locale to an offset.
// In: C = its number, F = end of the text, H = formatter
// Out: F = new end
// Clobbers: A, B, C
// Preserves: D, E, G, H, T, P, K, J, S, R
Lzone_piece:
  entry
  invoke(Lzone_seek)
3:
  byte(b,A,0)
  plus(A,1)
  jz(B,4f)
  put(b,F,0)
  plus(F,1)
  jump 3b
4:
  leave

// Lintl_date_append for string C of the locale.
Lzone_around:
  entry
  invoke(Lzone_seek)
  invoke(Lintl_date_append)
  leave

// Find a string of the locale.
// In: C = its number, H = formatter
// Out: A = raw text
// Clobbers: B, C
// Preserves: D, E, F, G, H, T, P, K, J, S, R
Lzone_seek:
  ld(B,H,INTL_zoneFormat)
  ld32(b,B,FORMAT_OFFSETS)
  intl_table(A,TABLE_ZONE_TEXT)
  plus(A,B)
1:
  jz(C,3f)
2:
  byte(b,A,0)
  plus(A,1)
  jnz(B,2b)
  minus(C,1)
  jump 1b
3:
  ret

// Find the texts of the locale. A locale without its own has those of English.
// In: H = formatter
// Out: INTL_zoneFormat
// Clobbers: A, B, C, D, E, F
// Preserves: G, H, T, P, K, J, S, R
Lzone_format:
  entry
  ld(A,H,INTL_zoneFormat)
  jnz(A,2f)
  mov A,H
  intl_table(B,TABLE_ZONE_LOCALES)
  invoke(Lintl_local_entry)
  imm(C,1)
  jz(B,1f)
  byte(c,A,0)
1:
  minus(C,1)
  shlq(C,4)
  intl_table(A,TABLE_ZONE_FORMATS)
  plus(A,C)
  st(A,H,INTL_zoneFormat)
2:
  leave

// Find the name of the zone at the time of the frame. The formatter keeps the last one.
// In: H = formatter with INTL_zoneFormat, R = frame
// Out: A = raw text or 0 for an offset, B = 1 if it is a location, or the place in brackets
// Clobbers: C, D, E, F, G, T
// Preserves: H, P, K, J, S, R
Lzone_name:
  ld(A,R,DATE_INSTANT)
  ld(B,H,INTL_zoneFrom)
  cmp A,B
  negv 1f
  ld(B,H,INTL_zoneTo)
  cmp A,B
  negv 2f
  jump 1f
2:
  ld(A,R,104)
  ld(B,H,INTL_zoneOffset)
  cmp A,B
  ne 1f
  ld(A,H,INTL_zoneText)
  ld(B,H,INTL_zonePlace)
  ret
1:
  entry
  keep(P,K)
  keep(J,J)
  imm(A,Tag)
  st(A,H,INTL_zoneTo)
  // P is 1 for long names, K the column of the metazone: 2 for generic names. J is the metazone.
  imm(P,0)
  imm(K,0)
  imm(J,0)
  ld(B,R,DATE_ZONE_WIDTH)
  cmp B,108
  ne 1f
  imm(P,1)
1:
  ld(A,H,INTL_timeZoneName)
  untag A
  jz(A,3f)
  minus(A,P)
  byte(a,A,5)
  cmp A,79
  eq 9f
  cmp A,71
  ne 3f
  imm(K,2)
3:
  invoke(Lzone_number)
  cmp A,ZONE_NONE
  eq 9f
  mov G,A
  minus(G,2)
  cmp A,ZONE_ZERO
  ne 7f
  imm(G,ZONE_ABIDJAN)
7:
  invoke(Lzone_meta)
  jz(A,6f)
  mov J,A
  cmp K,2
  eq 4f
  ld(A,R,104)
  calendar_floor ZONE_QUARTER
  mask(A,255)
  byte(b,J,0)
  cmp A,B
  eq 3f
  imm(K,1)
3:
  mov A,K
  invoke(Lzone_column)
  jump 51f
4:
  // Generic names are the standard ones while the clocks stay, unless both are equal.
  jz(B,5f)
  imm(A,0)
  invoke(Lzone_column)
  jz(A,5f)
  keep(A,A)
  imm(A,2)
  invoke(Lzone_column)
  take(B,C)
  jz(A,42f)
  mov D,B
41:
  byte(c,D,0)
  byte(e,A,0)
  cmp C,E
  ne 42f
  plus(D,1)
  plus(A,1)
  jnz(C,41b)
  jump 5f
42:
  mov A,B
  jump 51f
5:
  imm(A,2)
  invoke(Lzone_column)
  jz(A,6f)
  keep(A,A)
  invoke(Lzone_bracket)
  take(A,C)
  jump 8f
51:
  imm(B,0)
  jnz(A,8f)
6:
  cmp K,2
  ne 9f
  ld(A,H,INTL_zoneRules)
  cmp A,ZONE_ZERO
  eq 9f
  mov A,G
  plus(A,PLACES_FIRST)
  imm(B,FORMAT_PLACES)
  invoke(Lzone_string)
  imm(B,1)
  jump 8f
9:
  imm(A,0)
  imm(B,0)
8:
  jz(J,1f)
  cmp K,2
  hi 1f
  st(A,H,INTL_zoneText)
  st(B,H,INTL_zonePlace)
  ld(C,R,104)
  st(C,H,INTL_zoneOffset)
  ld(C,H,INTL_zoneEnd)
  st(C,H,INTL_zoneTo)
1:
  take(J,C)
  take(P,K)
  leave

// Find a name of a metazone.
// In: A = column, P = 1 for long names, J = metazone, H = formatter
// Out: A = raw text or 0
// Clobbers: B, C, D, E, F, T
// Preserves: G, H, P, K, J, S, R
Lzone_column:
  entry
  jnz(P,1f)
  plus(A,J)
  byte(a,A,META_SHORT)
  invoke(Lzone_short)
  jump 2f
1:
  shlq(A,1)
  plus(A,J)
  ld16(a,A,META_LONG)
  jz(A,2f)
  minus(A,1)
  imm(B,FORMAT_LONG)
  invoke(Lzone_string)
2:
  leave

// A generic name needs a place while the clocks differ from those of the zone that
// stands for the metazone in the region of the locale.
// In: G = number of the zone, J = metazone, H = formatter, R = frame
// Out: B = raw text of the place or 0, K = 3 if it depends on more than the metazone
// Clobbers: A, C, D, E, F, T
// Preserves: G, H, P, J, S, R
Lzone_bracket:
  entry
  keep(G,P)
  ld16(b,J,META_GROUP)
  cmp B,META_UNNAMED
  eq 8f
  addr(C,Lintl_zone_goldens)
  plus(C,B)
  plus(C,B)
  ld16(f,C,0)
  imm(C,ZONE_ALONE)
  cmp F,C
  eq 8f
  ld(A,H,40)
  ld(A,A,LOCALE_MAX)
  ld(A,A,LOCALE_REGION)
  untag A
  ld16(a,A,0)
  addr(C,Lintl_zone_regions)
1:
  ld16(d,C,0)
  jz(D,3f)
  cmp D,A
  ne 2f
  ld16(d,C,2)
  cmp D,B
  ne 2f
  ld16(f,C,4)
  jump 3f
2:
  plus(C,6)
  jump 1b
3:
  cmp F,G
  eq 8f
  imm(K,3)
  ld(A,H,INTL_zoneGolden)
  cmp A,F
  eq 4f
  invoke(Lzone_rules)
4:
  // Compare the offsets at the same time on the wall.
  ld(P,R,DATE_INSTANT)
  ld(A,R,104)
  plus(P,A)
  mov A,P
  calendar_const D,86400000
  minus(A,D)
  ld(B,H,INTL_zoneGoldenFile)
  invoke(Ltemporal_zone_search)
  mov G,A
  mov A,P
  calendar_const D,86400000
  plus(A,D)
  ld(B,H,INTL_zoneGoldenFile)
  invoke(Ltemporal_zone_search)
  cmp A,G
  eq 5f
  minus(P,A)
  keep(A,A)
  mov A,P
  ld(B,H,INTL_zoneGoldenFile)
  invoke(Ltemporal_zone_search)
  take(B,C)
  cmp A,B
  eq 5f
  mov A,G
5:
  ld(B,R,104)
  cmp A,B
  eq 8f
  ld(A,SP,0)
  addr(C,Lintl_zone_brackets)
6:
  ld16(b,C,0)
  cmp B,A
  eq 7f
  plus(C,4)
  imm(D,ZONE_ALONE)
  cmp B,D
  ne 6b
  jump 71f
7:
  ld16(a,C,2)
71:
  plus(A,PLACES_FIRST)
  imm(B,FORMAT_PLACES)
  invoke(Lzone_string)
  mov B,A
  jump 9f
8:
  imm(B,0)
9:
  take(G,P)
  leave

// Load the rules of the zone that stands for a metazone.
// In: F = its number, H = formatter
// Out: INTL_zoneGolden, INTL_zoneGoldenFile
// Clobbers: A, B, C, D, E, F, G, T
// Preserves: H, P, K, J, S, R
Lzone_rules:
  entry
  keep(F,H)
  addr(C,Ltemporal_zone_index-4)
1:
  plus(C,4)
  ld32(d,C,0)
  mov E,D
  shrq(E,16)
  cmp E,F
  ne 1b
  mask(D,65535)
  minus(D,1)
  addr(A,Lintl_values_timeZone)
  imm(C,32768)
  cmp D,C
  lo 2f
  minus(D,C)
  addr(A,Ltemporal_zone_extra)
2:
  plus(A,D)
  minus(SP,ZONE_RECORD)
  mov R,SP
  imm(B,0)
  st(B,R,136)
  invoke(3f)
  ld(A,R,TEMPORAL_ZONE_FILE)
  plus(SP,ZONE_RECORD)
  take(F,H)
  st(F,H,INTL_zoneGolden)
  st(A,H,INTL_zoneGoldenFile)
  leave
3:
  entry
  jump Ltemporal_zone_file

// Find the number of the zone in the index of zones.inc.
// In: H = formatter
// Out: A = number plus two, ZONE_NONE or ZONE_ZERO, also in INTL_zoneRules
// Clobbers: B, C, D, E, F, G, T
// Preserves: H, P, K, J, S, R
Lzone_number:
  entry
  ld(A,H,INTL_zoneRules)
  jnz(A,2f)
  keep(H,H)
  ld(A,H,INTL_timeZone)
  untag A
  invoke(Ltemporal_zone_lookup)
  mov A,H
  take(H,C)
  jz(B,1f)
  plus(A,2)
  cmp A,ZONE_NAME_COUNT+2
  lo 3f
1:
  // The offset of zero has the names of Greenwich Mean Time.
  ld(A,H,INTL_timeZone)
  untag A
  byte(b,A,0)
  imm(A,ZONE_NONE)
  cmp B,45
  hi 3f
  ld(B,R,104)
  jnz(B,3f)
  imm(A,ZONE_ZERO)
3:
  st(A,H,INTL_zoneRules)
2:
  leave

// Find the metazone of a zone at the time of the frame.
// In: G = number of the zone, K = 2 for generic names, H = formatter, R = frame
// Out: A = metazone or 0, B = 1 if the clocks stay, INTL_zoneFrom, INTL_zoneEnd
// Clobbers: C, D, E, T
// Preserves: F, G, H, P, K, J, S, R
Lzone_meta:
  ld(A,R,DATE_INSTANT)
  calendar_floor ZONE_QUARTER
  // The names of UTC have no beginning or end.
  jnz(G,1f)
  imm(A,0)
1:
  calendar_const C,ZONE_NAMED
  cmp A,C
  hs 4f
  addr(B,Lintl_zone_starts)
  mov C,G
  shlq(C,1)
  plus(B,C)
  ld16(b,B,2)
  addr(C,Lintl_zone_periods)
  shlq(B,2)
  plus(C,B)
  calendar_const D,ZONE_NAMED
2:
  mov E,D
  minus(C,4)
  ld32(b,C,0)
  mov D,B
  shrq(D,META_BITS)
  cmp D,A
  hi 2b
  calendar_mul D,ZONE_QUARTER
  st(D,H,INTL_zoneFrom)
  product E,T
  st(E,H,INTL_zoneEnd)
  mov C,B
  mask(C,(1<<META_STAYS)-1)
  calendar_mul C,META_SIZE
  addr(A,Lintl_zone_metas)
  plus(A,C)
  shrq(B,META_STAYS)
  mask(B,1)
  ret
4:
  // Only London and Dublin have their own names for summer, at any time.
  cmp K,2
  eq 5f
  calendar_const D,ZONE_ALWAYS
  plus(A,D)
  cmp A,D
  lo 5f
  ld(B,R,104)
  cmp B,1
  negv 5f
  calendar_const A,ZONE_NAMED-1
  cmp G,ZONE_LONDON
  eq 1b
  cmp G,ZONE_DUBLIN
  eq 1b
5:
  imm(A,0)
  ret

// Find a short name.
// In: A = its number, H = formatter
// Out: A = raw text or 0
// Clobbers: B, C
// Preserves: D, E, F, G, H, T, P, K, J, S, R
Lzone_short:
  mov C,A
  ld(B,H,INTL_zoneFormat)
  ld32(b,B,FORMAT_SHORT)
  intl_table(A,TABLE_ZONE_TEXT)
  plus(A,B)
1:
  byte(b,A,0)
  jz(B,3f)
  plus(A,1)
  cmp B,C
  eq 4f
2:
  byte(b,A,0)
  plus(A,1)
  jnz(B,2b)
  jump 1b
3:
  imm(A,0)
4:
  ret

// Find a string in a block and keep it in the formatter.
// In: A = its number, B = FORMAT_LONG or FORMAT_PLACES, H = formatter
// Out: A = raw text or 0
// Clobbers: B, C, D, E, F, T
// Preserves: G, H, P, K, J, S, R
Lzone_string:
  entry
  // Names of two offsets follow each other and take two places.
  mov C,B
  minus(C,FORMAT_LONG)
  shlq(C,8)
  plus(C,A)
  plus(C,1)
  mov D,C
  mask(D,1)
  shlq(D,4)
  plus(D,H)
  ld(E,D,INTL_zoneNames)
  cmp E,C
  eq 1f
  keep(C,D)
  invoke(Lzone_find)
  take(C,D)
  st(C,D,INTL_zoneNames)
  st(A,D,INTL_zoneNames+8)
1:
  ld(A,D,INTL_zoneNames+8)
  leave

// Find a string in a block. A dialect can refer to the block of its language.
// In: A = its number, B = FORMAT_LONG or FORMAT_PLACES, H = formatter
// Out: A = raw text or 0
// Clobbers: B, C, D, E, F, T
// Preserves: G, H, P, K, J, S, R
Lzone_find:
  entry
  keep(P,K)
  keep(G,H)
  mov P,A
  mov K,B
  ld(R,H,INTL_zoneFormat)
1:
  mov B,R
  plus(B,K)
  ld32(a,B,0)
  intl_table(B,TABLE_ZONE_TEXT)
  plus(A,B)
  byte(b,A,0)
  plus(A,1)
  cmp B,ZONE_SPARSE
  eq 5f
  cmp B,ZONE_COMPRESSED
  ne 2f
  intl_table(B,TABLE_ZONE_TEXT)
  minus(A,B)
  plus(A,ZONE_TEXTS)
  invoke(Lnames_text)
2:
  jz(P,4f)
3:
  byte(b,A,0)
  plus(A,1)
  jnz(B,3b)
  minus(P,1)
  jump 2b
4:
  byte(b,A,0)
  jnz(B,8f)
  imm(A,0)
  jump 8f
5:
  // Each string follows its number. The first byte is the other locale.
  byte(b,A,0)
  plus(A,1)
  shlq(B,4)
  intl_table(R,TABLE_ZONE_FORMATS)
  plus(R,B)
6:
  byte(b,A,0)
  byte(c,A,1)
  plus(A,2)
  shlq(C,8)
  bits(B,C)
  cmp B,P
  eq 4b
  imm(C,65535)
  cmp B,C
  eq 1b
7:
  byte(b,A,0)
  plus(A,1)
  jnz(B,7b)
  jump 6b
8:
  take(G,H)
  take(P,K)
  leave
