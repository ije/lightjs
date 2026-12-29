// Own properties start as inline pairs, shape fields or a descriptor list.
// Lfind_own normalizes a key and Lscan_own searches one object. Lfind_property walks
// prototypes. Llookup and Lset_property handle accessors and receivers.
// A..H and T are scratch unless a helper preserves them. entry saves R.

#include "object_prototype.inc"
#include "symbol_key.inc"
#include "object_layout.inc"
#include "object_shrink.inc"
#include "object_attributes.inc"
#include "object_slots.inc"
#include "object_scan.inc"
#include "object_place.inc"
#ifdef __aarch64__
#include "object_place_arm64.inc"
#else
#include "object_place_x64.inc"
#endif
#include "object_lookup.inc"
#include "object_store.inc"
#include "object_define.inc"
#include "object_integrity.inc"
#include "object_query.inc"
#include "object_descriptor.inc"
#include "object_keys.inc"
