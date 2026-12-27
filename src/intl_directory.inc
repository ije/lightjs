// The header of the Intl data: magic, bytes, number of tables and their offsets
// in the order of TABLE_* in engine.h. The offset of a table that the English
// data lacks is zero. Change INTL_VERSION with the layout of a table.
  .ascii "LJSINTL",INTL_VERSION
  .long Lintl_file_end-Lintl_file,INTL_TABLE_COUNT
  .long Lintl_supported-Lintl_file
  .long Lintl_region-Lintl_file
  .long Lintl_language-Lintl_file
  .long Lintl_maximum-Lintl_file
  .long Lintl_undefined_language-Lintl_file
  .long Lintl_likely-Lintl_file
  .long Lintl_scripts-Lintl_file
  .long Lintl_regions-Lintl_file
  .long Lintl_date_locales-Lintl_file
  .long Lintl_date_rows-Lintl_file
  .long Lintl_date_tables-Lintl_file
  .long Lintl_date_groups-Lintl_file
  .long Lintl_date_literals-Lintl_file
  .long Lintl_date_patterns-Lintl_file
  .long Lintl_date_names-Lintl_file
  .long Lintl_zone_codes-Lintl_file
  .long Lintl_zone_rules-Lintl_file
  .long Lintl_zone_names-Lintl_file
  .long Ldisplay_names_languages-Lintl_file
  .long Ldisplay_names_tables-Lintl_file
  .long Lintl_rel_codes-Lintl_file
  .long Lintl_rel_plurals-1-Lintl_file
  .long Lintl_rel_rules-Lintl_file
  .long Lintl_rel_text-Lintl_file
  .long Lintl_unit_languages-Lintl_file
  .long Lintl_unit_english-Lintl_file
  .long Lintl_unit_rules-Lintl_file
  .long Lintl_unit_offsets-Lintl_file
  .long Lintl_units_en-Lintl_file
  .long Lcurrency_blocks-Lintl_file
  .long Lcurrency_places-Lintl_file
  .long Lcurrency_scripts-Lintl_file
  .long Lcurrency_languages-Lintl_file
  .long Lcurrency_data-Lintl_file
#ifdef INTL_FILE
  .long Lwords_cj-Lintl_file
  .long Lwords_cj_data-0x2000-Lintl_file
  .long Lwords_thai-Lintl_file
  .long Lwords_third-Lintl_file
  .long Lwords_tails-256-Lintl_file
  .long Lwords_kana-Lintl_file
  .long Lwords_voiced-Lintl_file
  .long Lwords_kana_cost-Lintl_file
#else
  .fill 8,4,0
#endif
