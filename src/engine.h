// mmap reserves address space on demand. Compact values retain 24-bit
// arena offsets while ordinary heap addresses use the full pointer.
#define COMPACT_SIZE 0xff0000
// x64 has signed 32-bit offsets, so this stays below 2 GB.
#define SCRIPT_BYTES 0x7f000000
// Reserved between the compiled data and the runtime bump allocator.
#define POOL_SPACE 0x67000000
#define POOL_BYTES 0x49000000
#define POOL_TAGS (POOL_BYTES / 8)
// Larger allocations stay in the linear heap until the run ends.
#define POOL_LIMIT 0x20000000
#define POOL_SMALL_MAX 256 // longer cells have their own runs
// Mark again after the script opened what it allocates in GC_SHARE times the time
// of the last mark. This is at least a quarter of the live size plus GC_MIN_BUDGET
// and at most half of it plus GC_GROWTH, but never more than four times the live
// size. The least and the most are not below GC_MIN_BUDGET and GC_MAX_BUDGET.
// The first mark waits for GC_FIRST_BUDGET unless a probe within its limits
// reaches everything. Mark a full pool for each request that does
// not fit. Fail if the mark gives no room for it, or if two marks in a row
// leave less than GC_RECLAIM bytes. A failure opens a reserve of GC_RECLAIM
// bytes at the end of the pool. The sweep takes it back once it is free. Until
// then each mark sets other free runs aside (POOL_SPARE).
// So the handler of the error has GC_RECLAIM bytes, unless the handlers since
// the last complete reserve kept more than the script dropped. Once N bytes are
// dead, N bytes can be allocated again in cells that are not longer than the
// dead ones. Cells do not move, so a long cell can fail while short runs are free.
#define GC_SHARE 48
#define GC_MIN_BUDGET 0x1000000
#define GC_FIRST_BUDGET 0x2000000
#define GC_MAX_BUDGET 0x2800000
#define GC_GROWTH 0x4000000
#define GC_PROBE_BYTES 0x800000
#define GC_PROBE_CELLS 0x4000
#define GC_PARALLEL 0x4000000 // share the mark of a pool from this size, or a quarter of it live
#define GC_RECLAIM 0x800000
// macOS on ARM64: mark a copy of the pool in other threads from this live size (gc_copy_arm64.inc).
#define GC_COPY 0x10000000
// struct heap_copy
#define COPY_SCRIPT 0   // copy of the realm
#define COPY_START 8    // POOL_START, bytes and tags to mark
#define COPY_TAGS 24
#define COPY_DATA 32    // copy of the pool
#define COPY_ROOTS 40   // from, to and step of each range, then their number
#define COPY_CODE 56    // word and slot of machine code that keeps the word, then their number
#define COPY_LIVE 72    // bytes found
#define COPY_WEAK 80    // weak containers whose entries were traced
// Release the pages of free runs from this size, and use them again in chunks.
#define GC_RELEASE 0x10000
#define GC_CHUNK 0x40000 // smaller cells take a longer run only once nothing else is free
#define COLD_RUN (1 << 40) // more than any run
// Collect while the event loop waits, after a second with less allocation
// than GC_IDLE_BYTES.
#define GC_IDLE_MS 1000
#define GC_IDLE_BYTES 0x100000
// Functions of eval code wait for their first call once the pool has this size.
#if defined(__aarch64__) && defined(__ASSEMBLER__)
#define SCRIPT_SIZE x24
#else
#define SCRIPT_SIZE SCRIPT_BYTES
#endif
#define CONCAT_SIZE 0x8000000
#ifdef __ASSEMBLER__
#define SCRIPT_MAPPING (SCRIPT_BYTES + CONCAT_SIZE)
#else
#define SCRIPT_MAPPING ((size_t)SCRIPT_BYTES + CONCAT_SIZE)
#endif
#define APPEND_CALL 4104
#define APPEND_OPEN 4112
#define REALM_ROOT 4136
#define REALM_NEXT 4144
#define REALM_SETUP 4152
#define MODULE_HOISTS 120
#define MODULE_EXPORTING 168
#define ASYNC_HANDLER 4160
#define THREAD_DATA 4168
#define HOST_PENDING 4176
#define THREAD_NO_BLOCK 4184
#define SMALL_BIGINT 4192
#define CONCAT_TOP (SMALL_BIGINT + 16 * 32)
#define WITH_REF 32768
#define STATIC_REF 4095
#define ASYNC_FN_PROTO 0x1278
#define ASYNC_GEN_FN_PROTO (ASYNC_FN_PROTO + 8)
#define WITH_CLOSURES (ASYNC_GEN_FN_PROTO + 8)
#define REGEXP_STATE (WITH_CLOSURES + 8)
#define REGEXP_ITER_PROTO (REGEXP_STATE + 8)
#define RANDOM_STATE 0x12a8
#define EVAL_BINDINGS 0x1308
#define PRELUDE_END (EVAL_BINDINGS + 8)
#define PRINT_HANDLER 0x1398
#define PRINT_CONTEXT (PRINT_HANDLER + 8)
#define MODULE_SOURCE_PROTO (PRINT_CONTEXT + 8)
#define GLOBAL_END 0x13c0
#define UNHANDLED (GLOBAL_END + 8)
#define SLOTS_BARE (UNHANDLED + 8)  // list or layout of a prototype without indexes
#define SHARED_READS (UNHANDLED + 40) // x64: counts the reads of share_step
#define INITIAL_PROTO_HEAD (UNHANDLED + 64)
#define WASM_STATE 0x1428
#define WASM_FOUND (WASM_STATE + 8)  // JS cells with guest pointers that the current mark found
#define REALM_TRACE (WASM_FOUND + 8)  // struct realm_trace while a mark looks for dead shadow realms
#define TIMERS_HEAD (WASM_FOUND + 16)
#define TIMERS_TAIL (TIMERS_HEAD + 8)
#define TIMER_DUE 8           // time of a timer record in the heap at TIMERS_HEAD
#define TIMER_ID (TIMERS_TAIL + 8)
#define RUN_VALUE (TIMER_ID + 8)
#define RUN_MODULE (RUN_VALUE + 8)
#define RUN_MODE (RUN_MODULE + 8)
#define RUN_NAMES (RUN_MODE + 8)
#define RUN_SLOTS (RUN_NAMES + 8)
#define ASYNC_CONTEXT (RUN_SLOTS + 8)
#define ASYNC_ROOTS (ASYNC_CONTEXT + 8)
#define NEW_TARGET 0x14b0
// The shape of {value, done} built with the script.
#define RESULT_SHAPE (NEW_TARGET + 8)
// The root realm keeps the heads of lists that for-in found without enumerable
// properties in rows of two, see clean_row. Runs, marks and redefinitions clear them.
#define FORIN_CLEAN 0x1340
#define FORIN_CLEAN_BYTES 64
#define FORIN_KEY (FORIN_CLEAN + FORIN_CLEAN_BYTES)  // x64: address of the last key that a loop took from a layout
#define FORIN_PROXIES 4096 // proxies on one chain before a RangeError
// The root realm links the frames of all running array joins.
#define JOIN_ACTIVE (RESULT_SHAPE + 24)
#define PROMISE_PROTO 0x14d8
#define CLOCK_ORIGIN 0x1520
#define HAS_DDA (CLOCK_ORIGIN + 8)
#define RUN_BLOCK 1
#define RUN_POLL 2
#define RUN_YIELD 3
#define EVENT_TIMER 5
#define EVENT_RESOLVE 6
#define EVENT_PENDING 7
#define EVENT_REJECT 8
#define EVENT_IDLE 9
#define SHAPE_ROOTS 0x2000 // 32-byte roots with capacities 2, 4, 8, 16, 32 and 64
#define SHAPE_DEFAULT_ROOT (24 + 2 * 32)
#define SHAPE_WIDE_ROOT (24 + 5 * 32)
// Names and literal shapes first seen in eval code, below HEAP_START.
// A table of the shapes comes first, then the cursor and the number of names.
// A dynamic import restores the script header, so they can't live there.
#define NAME_AREA 0x20c0
#define NAMED_STORE 0x20c8 // key that a named store adds, or 0
#define KEYED_LAYOUTS 0x20d0 // layouts past the capacity of their tree made by other stores
// The end of the last rope text with room behind it, and the end of the room.
#define GROW_TOP 0x20d8
#define GROW_LIMIT (GROW_TOP + 8)
// Free part of the cell that holds the short text of a large eval, or 0.
#define EVAL_TEXT 0x20f8
#define EVAL_TEXT_END (EVAL_TEXT + 8)
#define EVAL_TEXT_BYTES 512 // most that one string can keep alive
#define EVAL_TEXT_MAX 128 // longer text gets a cell of its own
// The first part of the table has SITE_FIRST rows, and each next one twice as
// many. A lookup goes on to the next part after SITE_PROBES rows in use.
#define SITE_SHAPES 32768
#define SITE_FIRST 1024
#define SITE_PROBES 16
#define NAME_AREA_NEXT (SITE_SHAPES * 8)
#define NAME_AREA_BYTES 0x400000
#define EVAL_SHARED 512 // most code, with 24 bytes, that shares a block with other code
#define EVAL_NAMES 16384 // keep room in the key table, so that a miss is short
// Limits for keys that no named store adds, such as those of maps.
#define RUNTIME_NAMES 12288
#define NAME_FIELDS 32
#define MAX_KEYED_LAYOUTS 4096
#define NAME_BRANCHES 128
#define NAME_SHAPE_BYTES 0x800000
// Functions of the main script that wait for their first call put their
// bytecode here, one after another. The code stays across runs.
#define LAZY_START 0x1538
#define LAZY_NEXT (LAZY_START + 8)
#define LAZY_END (LAZY_NEXT + 8) // during compilation, bytes to reserve
// Host entries (embed.inc). The root realm has the state of embed.c, the
// innermost entry frame and the promises that were rejected without a handler.
#define HOST_STATE 0x1550
#define ENTRY_FRAME (HOST_STATE + 8)
#define REJECTIONS (ENTRY_FRAME + 8)
#define HOST_ERROR (REJECTIONS + 8)  // what the last entry threw
#define HOST_VALUE (HOST_ERROR + 8)  // completion value. Keeps the result of the last entry alive
#define HOST_NAME (HOST_VALUE + 8)   // name of the host function, owned by the realm
#define POOL_LIVE (HOST_NAME + 8)    // bytes that the last mark found
#define HOST_HELD (POOL_LIVE + 8)    // array of the values that ljs_hold keeps
#define HOST_REFS (HOST_HELD + 8)    // struct refs, owned by the realm
#define DEBUG_ROOT (HOST_REFS + 8)   // struct debug of debug.c, in the root realm
#define DEBUG_STATE (DEBUG_ROOT + 8) // the same in a realm with debug code, else 0
// The root realm has the async context: the object that new promise jobs keep and
// that is current again while they run, or zero.
#define TASK_CONTEXT (DEBUG_STATE + 8)
#define MAY_BLOCK (TASK_CONTEXT + 8) // root realm: nonzero if Atomics.wait works in all entries
#define GLOBAL_FIXED (MAY_BLOCK + 8) // nonzero if the prototype of globalThis can't change
// 0 while Error.prototype.stack is an accessor. Else errors have an own stack: Tag+1, or
// the function that makes its value.
#define STACK_HOST (GLOBAL_FIXED + 8)
#define PARSE_SKELETON (STACK_HOST + 8) // skeleton of the text that is compiled, or 0
#define WEAK_REPORTS (PARSE_SKELETON + 8) // dead WeakRefs that __ljsWatchRef still reports
#define DEBUG_FLAGS 0    // struct debug: a byte for each site, nonzero to stop there
#define DEBUG_ACTIVE 8   // 32 bits, nonzero to stop at the next site
#define DEBUG_THROWS 12  // 32 bits, nonzero to stop at exceptions
// An entry frame. BP is the same for all entries on one stack.
#define ENTRY_SP 0
#define ENTRY_BP 8
#define ENTRY_PREVIOUS 16
#define ENTRY_SCRIPT 24
#define ENTRY_HANDLER 32
#define ENTRY_TOP 48
#define ENTRY_PC_SAVED 56
#define ENTRY_THROWN -7  // LJS_THROWN
#define LAUNCH_SPACE 4096  // C frames between STACK_TOP and the first entry
// The collector scans the compiled heap up to this field.
#define COMPILED_END LAZY_START
// Processor ticks at the last mark, then the ticks before that mark and the
// bytes that the script opened in them.
#define GC_CLOCK 0x2108
#define GC_TICKS (GC_CLOCK + 8)
#define GC_OPENED (GC_CLOCK + 16)
// Rows for Object.assign and later spreads of a literal: layouts of the target
// and the source, result, number of fields, head of Object.prototype and epoch
// for Object.assign, and the place of each field in words.
#define MERGE_TABLE  0x2120
#define MERGE_TARGET 0
#define MERGE_SOURCE 8
#define MERGE_RESULT 16
#define MERGE_COUNT  24
#define MERGE_HEAD   32
#define MERGE_EPOCH  40
#define MERGE_SLOTS  48
#define MERGE_FIELDS 16
#define MERGE_ROW_SHIFT 6
#define MERGE_HASH_BITS 6
#define MERGE_BYTES (1 << (MERGE_ROW_SHIFT + MERGE_HASH_BITS))
#define PRIVATE_NAMES 0x2128 // number of private names that a layout can have as keys
#define MAX_PRIVATE_NAMES 4096
// Two random words for the hashes of keys. All realms of a script share them.
#define HASH_SEED 0x2130
#define APPEND_END 0x2140
// Two weak rows about memory that machine code has checked: its address and
// bytes, then for each element kind a typed array over all of it. ObjTag
// fills the other places. A collection or a resize clears the rows.
#define VIEW_CACHE 0x2150
#define VIEW_BYTES 8
#define VIEW_ARRAYS 16
#define VIEW_ROW 88
#define REGEXP_INPUT 0x2200
#define REGEXP_UNITS 0x2208
#define REGEXP_INPUT_END 0x2210
#define REGEXP_EPOCH 0x2218
// The same for a subject behind the first bytes of the buffer, and whether
// it was used again.
#define REGEXP_LONG 0x2220
#define REGEXP_LONG_UNITS 0x2228
#define REGEXP_LONG_END 0x2230
#define REGEXP_LONG_USED 0x2238
#define REGEXP_SHORT_BYTES 0x2000
// Eight layouts without conversion methods of their own: kind, prototype,
// epoch and the descriptors of the default valueOf and toString, or zero.
#define TEXT_LAYOUTS 0x2640
#define TEXT_LAYOUT_ROW 48
#define CONCAT_CACHE 0x2800
#define SHAPE_BASE 0x2f00
#define SHAPE_NEXT 0x2f08
#define POOL_FRESH 0x2f10
#define POOL_SMALL 0x2f18
#define MEMBER_TABLE 0x2f20
#define ADD_CACHE_OFFSET 0x40000   // additions to layouts
#define OWN_CACHE_OFFSET 0x80000   // searches of one object
#define SHAPE_HINT_OFFSET 0x210000 // 1024 sizes of new objects by prototype
#define EVAL_KEYS_OFFSET 0x630000  // 1024 names of the current compilation
#define REGEXP_BUFFER_OFFSET 0x780000
#define SHAPE_CACHE_OFFSET (REGEXP_BUFFER_OFFSET + 0x20000)
// The fields of layouts by (key, layout). Neither changes nor goes away, so a
// row stays until another one takes its place. FIELD_AT is the offset of the
// value in the object plus FIELD_INLINE, or in its vector plus FIELD_OUTLINE,
// or zero if the layout has no such field.
#define FIELD_KEY     0
#define FIELD_LAYOUT  8
#define FIELD_NAME    16  // address of the key in the layout, or zero
#define FIELD_AT      24
#define FIELD_INLINE  1
#define FIELD_OUTLINE 2
// 4096 places of names by (name, prototype), see object_place.
#define PLACE_OFFSET (SHAPE_CACHE_OFFSET + 0x100000)
#define PLACE_KEY    0
#define PLACE_START  8
#define PLACE_EPOCH  16  // 32 bits
#define PLACE_LAYOUT 20  // low half of a layout without the name, or zero
#define PLACE_COUNT  24  // bytes of the guards, 32 bits
#define PLACE_AT     28  // the place relative to the realm, 32 bits
#define PLACE_GUARDS 32  // objects with their first two words
#define PLACE_GUARD  24
#define PLACE_LIMIT  4
#define PLACE_SHIFT  7
// A byte for each group of objects that is nonzero if a row can depend on one
#define PLACE_HOLDERS (PLACE_OFFSET - (CACHE_MAX<<PLACE_SHIFT))
#define HOLDER_GROUPS 4096
#define PLACE_NONE     -1
#define PLACE_ACCESSOR 1 // the value is the getter
#define PLACE_PROPERTY 2 // the value belongs to a property, see PROP_VALUE
#define PLACE_FIXED    4 // the value is read-only
// Weak RegExp rows: 8192 replacements, 8192 execs, 512 literals and
// 1 << REGEXP_MEMBER_BITS rows of class members.
#define REGEXP_REPLACE_OFFSET (PLACE_OFFSET + 0x80000)
#define REGEXP_SPANS_OFFSET (REGEXP_REPLACE_OFFSET + 0x200000)
#define REGEXP_LITERAL_OFFSET (REGEXP_SPANS_OFFSET + 0x8000)
#define REGEXP_MEMBER_BITS 9
#define REGEXP_MEMBER_OFFSET (REGEXP_LITERAL_OFFSET + 0x10000)
// Weak rows of text that is not ASCII: its address, the last place used in it
// (units, and bytes from bit 32), its marks or 0 and the epoch.
#define STRING_CURSOR_BITS 9
#define STRING_CURSOR_OFFSET (REGEXP_MEMBER_OFFSET + 0x4000)
#define STRING_CURSOR_MIN 32
// Weak rows of text that is a key of collections: its address, then its hash and the
// low half of REGEXP_EPOCH.
#define TEXT_HASH_COUNT 1024
#define TEXT_HASH_OFFSET (STRING_CURSOR_OFFSET + 0x4000)
// Marks have the place of each 64th unit: their number, then the bytes before the
// character with the unit, shifted by one, and 1 if it is the second half of a pair.
#define MARK_SHIFT 6
#define MARK_UNITS (1 << MARK_SHIFT)
#define MARK_FAR 1024  // units to walk before a text gets marks
#define ROW_CREDIT 48  // bits above the address of the marks, see READ_CREDIT_SHIFT
// Epochs in which a cache last remembered a property, by its address. See Lnote_property.
#define NOTE_BITS 11
#define NOTE_OFFSET (TEXT_HASH_OFFSET + 0x8000)
#define POOL_RANGES 0x10000  // 4096 marked allocation ranges
// Threads that share the mark of a large pool, and whether they can mark a copy of it.
#if defined(__aarch64__) && (defined(__APPLE__) || defined(__linux__))
#define POOL_WORKERS 6
#else
#define POOL_WORKERS 0
#endif
#if defined(__aarch64__) && defined(__APPLE__)
#define POOL_COPY 1
#else
#define POOL_COPY 0
#endif
// One bit for each 32 bytes of the pool, behind the mark stacks: the cell that starts
// there has no references. A mark does not read it. No two cells start in 32 bytes.
// Short texts have a run of their own from TEXT_TOP to TEXT_END, with all bits set.
#define POOL_LEAF (POOL_TAGS + POOL_RANGES + POOL_BYTES/4 + POOL_WORKERS*0x100000) // from POOL_MARK
#define POOL_AREAS (POOL_LEAF + POOL_BYTES/256)
#if POOL_BYTES + POOL_AREAS > POOL_SPACE - 0x1040000 - NOTE_OFFSET
#error Mark queue overlaps member caches
#endif
#define MEMBER_EPOCH 0x2f28
#define PROPERTY_EPOCH 0x2f88 // counts changes of properties that no guard notices
#define REGEXP_EXEC_SLOT 0x2f30
#define REGEXP_MATCH_SLOT 0x2f38
#define REGEXP_REPLACE_SLOT 0x2f40
#define REGEXP_SEARCH_SLOT 0x2f48
#define POOL_TAG_BASE 0x2f50
// The tables of MEMBER_EPOCH use the first rows of their space: CACHE_MASK + 1,
// or half of them if a table has 2048. Once rows of the current epoch replaced
// half as many others, the number doubles. Rows at old places are only missed.
#define CACHE_MASK 0x2f58
#define CACHE_CONFLICTS 0x2f60
#define CACHE_ROWS 256
#define CACHE_MAX 4096
// The same for the replacements and execs of RegExps in one REGEXP_EPOCH.
#define REGEXP_MASK 0x2f68
#define REGEXP_CONFLICTS 0x2f80
#define REGEXP_ROWS 64
#define REGEXP_MAX 8192
#define POOL_LARGE 0x2f70
#define POOL_LARGE_END 0x2f78
#define SHAPE_FIELDS 8
#define MAX_SHAPE_FIELDS 64
#define VECTOR_FIELDS 512
#define EMPTY_KIND 0x05a1000000000000
#define PROMISE_STATE 32
#define PROMISE_VALUE 40
#define PROMISE_HEAD 48
#define PROMISE_TAIL 56
#define EVAL_VAR 1025
#define EVAL_PARAM 1026
// A sloppy reference to the name of a function expression ignores writes.
#define SELF_NAME 1037
// A resolved parameter that a var from a sloppy direct eval may hide.
#define HIDDEN_PARAM 1039
// Eight decoded strings: source, UTF-16 data, unit count and source end.
#define UNIT_VIEWS 0x2c00
#define UNIT_NEXT 0x2d00
// Fused constructors (fuse.inc) lie below HEAP_START. The end of the next one
// is behind the cursor of the names, or in the first word without them.
#define FUSE_BYTES 0x40000
#define PAGE_MAX 0x4000
#define FUSE_LIST 0          // record in INSTANCE_LIST of a fused class: the original list
#define FUSE_CHILDREN 8      // cells with the next cell and a fused subclass
#define FUSE_RECORD 16
#define FUSE_COUNT 3          // constructions before an attempt
// Each script runs on its own stack. Running code and a nested compilation
// can each use STACK_BUDGET. Calls stop earlier to leave room for an error.
#define STACK_TOP 0x2d18
#define LIMIT_RAISED 0x2d20
// Free runs without pages, what the last mark expected the pool to need
// (POOL_IDLE frees all it can) and the state of js_thread_event.
#define POOL_COLD 0x2d28
#define POOL_KEEP 0x2d30
#define POOL_IDLE -1
#define IDLE_SINCE 0x2d38
#define IDLE_USED 0x2d40
// Lazy sweep cursor and gap, bytes opened since the last mark, the
// threshold for the next mark and what a full pool did last: one of the
// values below or, after a RangeError, the stack pointer of the request.
#define POOL_SWEEP 0x2d48
#define POOL_GAP 0x2d50
#define POOL_USED 0x2d58
#define POOL_BUDGET 0x2d60
#define POOL_STATE 0x2d68
#define POOL_MARKED 1  // 0 before the first mark
#define POOL_RETRIED 2 // marked when full, nothing opened since
#define POOL_TIGHT 3   // marked when full, then opened a run
// Weak maps and sets found by the current mark, and the job count that
// decides which WeakRef targets are still kept.
#define POOL_WEAK 0x2d70
#define WEAK_EPOCH 0x2d78
// Largest pool prefix opened by an earlier run of this script, in bytes.
#define POOL_PRIOR 0x2d80
#define VIEW_BUFFERS 0x2db8  // weak list of buffers with several views
#define ARRAY_NATIVE 0x2d88  // Array constructor object in NATIVE_CACHE
#define ARRAY_SPECIES_CACHE 0x2d90  // constructor and @@species descriptors
#define OBJECT_KEYS_HEAD 0x2da0  // Object.prototype descriptor list
#define OBJECT_KEYS_MASK 0x2da8  // first letters of its string keys
#define LOCAL_FORMATS 0x2db0  // last formatters without options
#define REGEXP_STACK 0x2dc0  // large stack of the current regexp attempt, or zero
#define REGEXP_STACK_BYTES 0x10000000
#define ITER_METHOD 0x2dc8  // @@iterator descriptor of Array.prototype
#define ITER_METHOD_EPOCH 0x2dd0  // MEMBER_EPOCH when it was found
#define PROMISE_SPECIES_CACHE 0x2dd8  // like ARRAY_SPECIES_CACHE, then the epoch
#define LIMIT_ERROR 0x2de8  // spare RangeError, or 0
#define ITERATION_CHANGED 0x2df0  // set once a script changed how arrays iterate
#define CURRENCY_NAMES 0x2df8  // decoded names of currencies, newest first
#define FUSED_CLOSURES 0x2e00  // cells that keep the closures in fused constants alive
// x64: 32-bit indices of slots that stopped a scan for numeric elements.
// The last syntax error of a script, a module, eval, a function constructor or
// a regular expression.
#define SYNTAX_TEXT 0x2e08  // raw source text
#define SYNTAX_AT   0x2e10  // byte offset of the token that is wrong
#define SYNTAX_END  0x2e18  // its end
#define SYNTAX_MESSAGE 0x2e20  // text in exception_text.inc
#define ERROR_NAME 0x2e28  // private name of the last lookup without a cache
#define JSON_SOURCE 0x2e30 // text of the last JSON.parse
#define DELETE_KEY 0x2e38  // operands of the last delete
#define DELETE_OBJECT 0x2e40
#define ERROR_REST 0x2e48  // rest of a text while a part of it is printed, or 0
#define SYNTAX_NAME 0x2e50  // raw name of the import or export that is wrong
#define SYNTAX_REQUEST 0x2e58  // raw specifier of the module without it
#define ASYNC_OWNER 0x2e60  // raw object of an async function that has just reached its first await, or 0
#define INTL_TABLES 0x2e68  // addresses of the tables of Intl, see TABLE_*
#define TEXT_TOP 0x2e70  // see POOL_LEAF
#define TEXT_END 0x2e78
#define TEXT_RUN_MIN 256
#define TEXT_RUN_MAX 8192
#define POOL_SPARE (UNHANDLED + 16)  // free runs set aside for the handler of a full pool
#define KEYS_LAYOUT (UNHANDLED + 24)  // kind of an object whose layout has only keys for a loop, during one MEMBER_EPOCH
// Tables of intl_directory.inc. ljs_set_intl_data replaces those of English.
#define INTL_VERSION "1"
#define TABLE_SUPPORTED 0
#define TABLE_REGION 1
#define TABLE_LANGUAGE 2
#define TABLE_MAXIMUM 3
#define TABLE_UNDEFINED 4
#define TABLE_LIKELY 5
#define TABLE_SCRIPTS 6
#define TABLE_REGIONS 7
#define TABLE_DATE_LOCALES 8
#define TABLE_DATE_INDEX 9
#define TABLE_DATE_ROWS 10
#define TABLE_DATE_TABLES 11
#define TABLE_DATE_BLOCKS 12
#define TABLE_DATE_GROUPS 13
#define TABLE_DATE_LITERALS 14
#define TABLE_DATE_PATTERNS 15
#define TABLE_DATE_PERIODS 16
#define TABLE_DATE_NAMES 17
#define TABLE_ZONE_LOCALES 18
#define TABLE_ZONE_FORMATS 19
#define TABLE_ZONE_TEXT 20
#define TABLE_DISPLAY_LANGUAGES 21
#define TABLE_DISPLAY_TABLES 22
#define TABLE_RELATIVE_CODES 23
#define TABLE_RELATIVE_PLURALS 24
#define TABLE_RELATIVE_RULES 25
#define TABLE_RELATIVE_TEXT 26
#define TABLE_UNIT_LANGUAGES 27
#define TABLE_UNIT_ENGLISH 28
#define TABLE_UNIT_RULES 29
#define TABLE_UNIT_OFFSETS 30
#define TABLE_UNITS_EN 31
#define TABLE_CURRENCY_BLOCKS 32
#define TABLE_CURRENCY_PLACES 33
#define TABLE_CURRENCY_SCRIPTS 34
#define TABLE_CURRENCY_LANGUAGES 35
#define TABLE_CURRENCY_DATA 36
#define TABLE_NOTATION_LOCALES 37
#define TABLE_NOTATION_ROWS 38
#define TABLE_NOTATION_TEXT 39
#define TABLE_WORDS_CJ 40
#define TABLE_WORDS_CJ_DATA 41
#define TABLE_WORDS_THAI 42
#define TABLE_WORDS_THIRD 43
#define TABLE_WORDS_TAILS 44
#define TABLE_WORDS_KANA 45
#define TABLE_WORDS_VOICED 46
#define TABLE_WORDS_KANA_COST 47
#define TABLE_PINYIN 48
#define TABLE_STROKE 49
#define TABLE_KANJI 50
#define TABLE_DATE_PAGES 51
#define INTL_TABLE_COUNT 52
#define SCAN_HINTS 0x2e80
#define SCAN_HINT_COUNT 16
// Four rows of a large array and the time of its last scan for numeric
// elements. A new scan must wait for a time similar to its own cost, or many
// short loops could scan the whole array each time that it changes. After a
// conversion from packed integers the time is in the future: loops and stores
// that disagree about the kind would convert the array in turn.
#define SCAN_TIMES 0x2ec0
#define SCAN_TIMED_MIN 256
#define SCAN_HOLD 4        // log2 of the pause relative to the conversion
// Collections: header fields, then entry fields.
#define WeakSetCtor 462
#define WeakMapCtor 463
#define COLLECTION_SIZE 32
#define COLLECTION_HEAD 40
#define COLLECTION_TAIL 48
#define COLLECTION_TABLE 56
#define COLLECTION_MASK 64
// Not in weak containers. Nonzero after a chain got longer than COLLECTION_LONG.
// Numbers and strings have a seeded hash from then on.
#define COLLECTION_SEEDED 72
#define COLLECTION_BYTES 80
#define COLLECTION_LONG 16
// An iterator has the last entry it gave, or 0 at the end, and its kind.
#define TABLE_ITERATOR_ENTRY 32
#define TABLE_ITERATOR_KIND  40
#define TABLE_ENTRIES 7
#define TABLE_KEYS    9
#define TABLE_SET     16      // added to the kind for a set
#define COLLECTION_NEXT 0
#define COLLECTION_CHAIN 8
#define COLLECTION_KEY 16
#define COLLECTION_HASH 24
#define COLLECTION_PREV 32
#define COLLECTION_VALUE 40  // not in the entries of a Set
#define COLLECTION_ENTRY 48
// Weak entries have a word for the collector. While a mark waits for a key, the
// first entry of that key holds the first word of its block.
#define COLLECTION_SAVED 48
#define COLLECTION_WEAK_ENTRY 56
// Top three bits of the size word that names the first record of a key. Bit 63 alone
// flags a weak container, bits 63 and 62 a weak record.
#define WEAK_WAITING 5
#define JOB_FINAL 6
// A WeakRef has its target and the epoch of its last read at 32 and 40.
#define WEAK_NUMBER 48  // number that __ljsWatchRef gave it, or undefined
#define WEAK_REPORT 56  // next in WEAK_REPORTS
#define DEAD_STACK 0x2000 // cleared below the frames that a full pool unwinds
#define STACK_SPACE 0x800000
#define STACK_BUDGET 0x3c0000
#define CALL_BUDGET (STACK_BUDGET - 8192)
// Tail calls are ordinary calls in this much stack. Below it they replace the
// frame, which only the interpreter can do. Optimized functions with
// RETURNS_CALL start in their baseline there.
#define TAIL_SPACE 0x100000
#define TAIL_MARGIN 1024   // stack between a decision before a call and the new frame
#define ZONE_CACHE  0x2f90
#define POOL_AT      0x2fb0
#define POOL_START   0x2fb8
#define POOL_TOP     0x2fc0
#define POOL_END     0x2fc8
#define POOL_FREE    0x2fd0
#define POOL_MARK    0x2fd8
#define ZONE_TRANSITIONS 2048
// Two rules, a second table header, the last change and three years of changes.
#define ZONE_RULE_BYTES (2 * 40 + 80 + 7 * 16)
#define ZONE_BYTES (80 + ZONE_TRANSITIONS * 16 + ZONE_RULE_BYTES)
#define DATE_PROTO  0x2fe0
#define DATE_ZONE   0x2fe8
#define INTL_FALLBACK 0x2ff0
#define HEADER_BYTES 0x3000  // eval and import copy the fields up to here
// Global variables follow the compact area: their values, then 40-byte
// records with their names. The index by name links the records with equal
// hashes, newest first. It fills up when a later script looks for a name.
// Running out is a RangeError. Untouched pages take no memory.
#define MAX_GLOBALS  0x3fe00
#define GLOBALS      COMPACT_SIZE
#define SYMBOLS      0x11f0000
#define SYMBOLS_END  (SYMBOLS + MAX_GLOBALS * 40)
#define NAME_HEADS   0x1bf0000
#define NAME_BUCKETS 0x8000
#define NAME_CHAIN   0x1c10000
// Keys that find no place in KEY_CACHE. The table has KEY_COUNT slots, or 0 before
// the first use, and starts KEY_COUNT slots behind KEY_MORE. When a key finds it
// full, all keys move to the next one, of twice the size.
#define KEY_MORE     0x1d10000
#define KEY_MORE_FIRST 2048
#define KEY_MORE_SLOTS 0x10000
#define KEY_MIX      0x9e37
#define COMPILED_START 0x1d90000
// ARM64 has 16 KB pages, so this one ends where the string area starts.
// Every realm writes to both.
#ifdef __aarch64__
#define CACHE_PAGE       0x14000
#define CPU_JCVT         0x3f98  // nonzero if the CPU has fjcvtzs
#define MARK_THREADS     0x3f9c  // Linux: nonzero if Lpool_parallel can use more than one CPU
#else
#define CACHE_PAGE       0x3000
#endif
// Another thread sets the 32-bit flag INTERRUPT to stop the script. Loops and
// calls test it. The fields are outside the header that eval and import restore.
#define RT_STOP          0x3f88  // ARM64: Linterp_stop
#define FREE_RECORDS     0x3f88  // x64: unused pages of property records
#define INTERRUPT        0x3f90
#define DEBUG_ARMED      0x3f94  // 32 bits: the debugger can stop, so debug code leaves the JIT
#define RT_TAIL          0x3fa0  // ARM64: Linterp_jit_tail
#define RT_DEEP          0x3fa8  // ARM64: Linterp_deep
#define FUNCTION_RECORDS 0x3fb0  // ARM64: what functions outside the script learned, struct function_records
#define KEY_COUNT        0x3fb8  // ARM64: slots of the table at KEY_MORE
#define INTERRUPTED      2       // in the root realm once code has stopped
// Weak entries for reads by index in text that is not ASCII: its address, its
// decoded units and their number. Units below 256 take a byte each, at an odd address.
#define TEXT_UNITS       CACHE_PAGE
#define TEXT_UNITS_BITS  4
#define TEXT_UNITS_DATA  8
#define TEXT_UNITS_COUNT 16
// A read without an entry pays for decoding this many bytes. The row of the text
// counts them, and the text is decoded when they cover it.
#define READ_CREDIT_SHIFT 6
#define READ_CREDIT_MIN  8
// The caches of a run start with these.
#define RUN_CACHES       (CACHE_PAGE + 0x600)
#define NATIVE_TABLE     RUN_CACHES            // objects of NATIVE_CACHE by the low bits of their function
#define NATIVE_SLOTS     256
#define TYPED_PROTOS     (NATIVE_TABLE + NATIVE_SLOTS * 8)  // prototypes from Float16View to BufferMarker
#define TYPED_KINDS      14
#define TYPED_SPECIES    (TYPED_PROTOS + TYPED_KINDS * 8)  // see Ltyped_default_species
#define SPECIES_KEY      0       // tagged constructor
#define SPECIES_EPOCH    8       // MEMBER_EPOCH when the rest was found
#define SPECIES_PROTO    16      // its prototype object
#define SPECIES_NATIVE   24      // raw property object of the constructor
#define SPECIES_HEAD     32      // OBJ_HEAD of that
#define SPECIES_CTOR     40      // descriptor of `constructor`
#define SPECIES_GETTER   48      // descriptor of %TypedArray%[@@species]
#define RESULT_CACHE     (TYPED_SPECIES + 56)  // layout of the last iterator result, see Literation_learn
#define RESULT_KIND      0       // OBJ_KIND, or zero
#define RESULT_EPOCH     8       // MEMBER_EPOCH when it was found
#define RESULT_DONE      16      // offsets of the two values in the object
#define RESULT_VALUE     24
#define DESCRIBED_CACHE  (RESULT_CACHE + 32)   // ARM64: layouts of property descriptors, see Ldescribe_learn
#define DESCRIBED_KIND   0       // OBJ_KIND for data, zero or 1 if there is none
#define DESCRIBED_PAIR   8       // the same for an accessor
#define JSON_LAYOUT      (DESCRIBED_CACHE + 16)  // kind of the last layout without toJSON and indexes, see Ljson_learn_shape
#define RUN_CACHES_END   (JSON_LAYOUT + 8)
#define CACHE_SITES      (CACHE_PAGE + 0xf60)  // x64: struct cache_sites, or zero
#define GC_SWEEP_AT      (CACHE_PAGE + 0xf68)  // POOL_USED at which to sweep the next part ahead
#define GC_SWEEP_STEP    (CACHE_PAGE + 0xf70)  // bytes between two parts, or zero
#define GC_COPY_AT       (CACHE_PAGE + 0xf78)  // POOL_USED at which to start or finish the mark of a copy, or zero
#define GC_COPY_OPENED   (CACHE_PAGE + 0xf80)  // bytes that the script opened during the last one
#define HEAP_COPY        (CACHE_PAGE + 0xf88)  // struct heap_copy while threads mark a copy of the pool, or zero
#define FULL_LIVE        (CACHE_PAGE + 0xf90)  // POOL_LIVE after the last mark that stopped the script
#define REALM_GROUP      (CACHE_PAGE + 0xf50)  // root realm: struct realm_group while ljs_gc marks all realms, or zero
#define GROUP_LIVE       (CACHE_PAGE + 0xf58)  // POOL_LIVE after the last collection that marked other realms too
#define NAMES_INDEXED    (CACHE_PAGE + 0xf98)  // records in the index
#define STAGED_NAMES     (CACHE_PAGE + 0xfa0)  // end of the names of a host script that is being checked
#define REALM_STATE      (CACHE_PAGE + 0xfa8)  // zero, or one of these for a realm that a script made
#define REALM_LIVE       1
#define REALM_WAITING    2        // the current mark has not reached it
#define REALM_LINK       (CACHE_PAGE + 0xfb0)  // next realm that the mark reached
#define REALM_TRACER     (CACHE_PAGE + 0xfb8)  // root realm: struct realm_trace, kept between marks
// Such a realm counts as this many bytes opened in its creator's pool.
#define REALM_CHARGE     0x100000
#define ARENA_CACHE      (CACHE_PAGE + 0xfc0)  // root realm: one idle eval workspace
#define ARENA_SIZE       0x40000000
#define ARENA_HEAD       0x100000  // constant scratch buffer
#define JIT_PROTO_CELLS  (CACHE_PAGE + 0xfc8)  // prototype objects and dependent code
#define JIT_CHUNKS       (CACHE_PAGE + 0xfd0)  // bytecode JIT chunks and bytes published since the last sweep
#define JIT_PROTO_TABLE  (CACHE_PAGE + 0xfe0)  // hash table of JIT_PROTO_CELLS
#define PROTO_CELL_CHANGES 32  // 32 bits: how often dependent code was lost
#define PROTO_USER_KEYS  16    // key bits of a vm_user
#define PROTO_HASH       0x9e3779b1            // multiplier for the address above bit 4
#define JIT_CHUNK_SIZE   0x400000
#define JIT_MAX_DEPS     64
#define PROTO_CHANGES    8       // code stops watching a prototype after it was lost this often
// Offsets in struct vm_block (host.c).
#define JIT_BLOCK_FALLBACK 8
#define JIT_BLOCK_START  16
#define JIT_BLOCK_SLOT   24     // address of FNDESC_JIT or a JmpLoop entry
#define JIT_BLOCK_LIVE   36     // set while collecting code or objects
#define JIT_BLOCK_COUNTER 40  // address of the 32-bit hotness counter
#define JIT_BLOCK_VALID  48    // 32-bit flag checked by active ARM64 code
#define JIT_BLOCK_EXITS  56    // exits from cold arms until the next check of their rate
#define JIT_BLOCK_RESUME 60    // FNDESC_RESUME of this code if it is a fallback
#define JIT_BLOCK_STAMP  64    // time of the last check
#define JIT_BLOCK_RECORDS 72   // x64: pages of property records, linked by their first word
#define REGEXP_CODE  (CACHE_PAGE + 0xfe8)
#define REGEXP_BYTES 0x200000  // starts again when it is full
#define THREAD_GROUP (CACHE_PAGE + 0xff8)
#define KEY_CACHE   0x4000
#ifdef __aarch64__
#define KEY_SLOTS   8192
#define STRINGS     (CACHE_PAGE + 0x1000)
#else
#define KEY_SLOTS   256
#define STRINGS     (KEY_CACHE + KEY_SLOTS * 8)
#endif
#if KEY_CACHE < THREAD_GROUP + 8 && KEY_CACHE + KEY_SLOTS * 8 > CACHE_PAGE
#error Key cache overlaps script state
#endif
#if RUN_CACHES_END > REALM_GROUP
#error Run caches overlap script state
#endif
#if GLOBALS + MAX_GLOBALS * 8 > SYMBOLS || SYMBOLS_END > NAME_HEADS || \
    NAME_HEADS + NAME_BUCKETS * 4 > NAME_CHAIN || NAME_CHAIN + MAX_GLOBALS * 4 > KEY_MORE || KEY_MORE + KEY_MORE_SLOTS * 8 > COMPILED_START
#error Global variables overlap
#endif
#define SOURCE      0
#define START       8
#define NEXT_NAME   48
#define SLOTS       64
#define HEAP        80
#define HEAP_START  88
#define BINARY      104
#define UNARY       112
#define COMPLETION  128
#define OUTPUT      136
#define SET_INDEX   160
#define REPORT_UNCAUGHT 176
#define UNCAUGHT    184
#define ROOT_ENV    216

// Compiled function descriptor
#define ENTRY_PC    0
#define ARITY       8
#define FRAME_SIZE  16
#define FLAGS       24
#define FN_NAME     32
#define FN_START    48
#define FN_SIZE     56
// A bound function continues with its target, receiver and argument count.
#define BOUND_LENGTH 88
#define BOUND_NAME  96
#define BOUND_ARGS  104
#define ESCAPES     1
#define LEXICAL     2
#define NEED_ARGS   4
#define NEED_ENV    8
#define METHOD      16
#define IS_CLASS    32
#define DEFAULT_CTOR 64  // forwards its arguments to the parent class
#define BOUND       128
#define DERIVED     256

// Local slots follow the environment header.
#define PARENT      0
#define RECEIVER    8
#define SELF        16
#define ARGS        24
#define FIRST_SLOT  32

// Compact arguments share the owning frame. After expansion the frame
// pointer is zero and the count slot holds the first descriptor.
#define ARG_FRAME 48
#define ARG_COUNT 56
#define ARG_MAPPED 64
#define ARG_VALUES 72
// Operand word of GetArrayLength that holds Arguments once the site has read
// the length of such an object.
#define IC_LENGTH_KIND 8

#define SOURCE_COPY 328
#define HANDLER     376
#define OBJECT_PROTO 440
#define INDEXED_PROTO 448
#define GLOBAL_THIS 472

// Ordinary object header. Shape and inline fields follow it.
#define OBJ_HEAD     0   // newest property in the descriptor list
#define OBJ_KIND     8
#define PROTO       16
// The property index is 8-byte aligned. Bit 0 marks a non-extensible object.
#define NONEXT      24
#define OBJ_HEADER  32
#define WATCHED_PROTO 2  // bit 1 invalidates member caches on insertion
#define PROTO_CELL 4     // bit 2 has native code dependencies

// Stored property. An accessor uses the value slot for its getter.
#define PROP_NEXT    0
#define PROP_KEY     8   // raw string or tagged symbol
#define PROP_VALUE  16
#define PROP_FLAGS  24
#define PROP_SETTER 32
#define PROP_ALIAS  32   // address of the live binding for GLOBAL_ALIAS
#define FIRST_OWN    0   // PROP_SETTER of the head of a function's list with nothing but its first properties
#define PROP_SIZE   40

// Private fields of an object. A negative NONEXT word holds the record above
// its flags: the end of the entries, its size, then pairs of a name and a
// value. A site remembers the offset of its entry. The low bits of that offset
// mark a method, whose entry holds the table of the class, and the kind of the
// receiver. The kind is the tag of the receiver xor that of an object.
#define PRIVATE_USED 0
#define PRIVATE_SIZE 8
// The key that a private name has in a layout follows its cell. No string starts
// with this byte.
#define PRIVATE_TEXT 32
#define HIDDEN_NAME 0xff
// The key that a symbol has in a layout starts with this byte. See symbol_key.inc.
#define SYMBOL_NAME 0xfe
#define SYMBOL_ENTRY 16  // symbol and text
#define SYMBOL_ENTRY_SHIFT 4
#define SYMBOL_TEXT 8
#define MAX_SYMBOL_KEYS 1023
#define SYMBOL_TABLE_BYTES ((MAX_SYMBOL_KEYS + 1) * SYMBOL_ENTRY)
// The first entry of the table has the number of symbols and how often a delete
// made layouts.
#define SHAPE_DELETES 8
#define MAX_SHAPE_DELETES 1024
#define PRIVATE_FIRST 16
#define PRIVATE_VALUE 8
#define PRIVATE_ENTRY 16
#define PRIVATE_METHOD 1
#define PRIVATE_FUNCTION 2
#define PRIVATE_BOX 3    // listed
#define PRIVATE_ARRAY 6  // the record belongs to the object in ARR_BACKING
#define PRIVATE_KIND 6
#define PRIVATE_LIMIT 512  // more fields go to the property list
#ifdef __aarch64__
// Operands of GetPrivate and SetPrivate behind their registers. The layout and
// the offset are at the places of those in a GetNamedOwn. The offset in the
// record also marks a method. The lowest bit of the layout is set if the
// receivers have several.
#define PRIVATE_SITE_OFFSET 4
#define PRIVATE_SITE_KIND 8
#define PRIVATE_SITE_RECORD 16
#define PRIVATE_SITE_CHANGES 18
#define PRIVATE_LEARNED 0x80000000
#define PRIVATE_SITE_LAYOUTS 4  // changes that a site follows
#define PRIVATE_SITE_NAME 20    // the name that has the field in this layout
#define GET_PRIVATE_BYTES 28
#define SET_PRIVATE_BYTES 28
#else
#define GET_PRIVATE_BYTES 4
#define SET_PRIVATE_BYTES 6
#endif

// Property index in the NONEXT word, above the flag bits.
#define DICTIONARY_LIST 8  // properties that a dictionary holds without an index
#define IX_HEAD 0
#define IX_MASK 8
#define IX_FREE 16
// Live entries minus dead ones.
#define IX_BALANCE 24
#define IX_SLOTS 32
// An inline object's kind is INLINE_BASE plus the bytes following its header.
#define INLINE_BASE 4096
#define INLINE_BYTES 256
// Literal shapes hold a byte count and the immutable keys. Each instance
// stores the tagged shape in its kind word and only values after its header.
#define SHAPE_KIND 0x5a0
#define SHAPE_TAG 0x05a0000000000000
#define OUTLINE_KIND 0x5a2
#define OUTLINE_KIND_BIT 49 // tells it from SHAPE_KIND
#define OUTLINE_TAG 0x05a2000000000000
// A layout that also has accessors or data with other attributes. All keys but
// theirs are ordinary fields. See object_attributes.inc.
#define ATTR_KIND 0x5a4
#define ATTR_TAG 0x05a4000000000000
#define ATTR_KIND_BIT 50 // set in the kinds of such objects, inline or not
#define ATTR_NAME 0xfd   // first byte of the key of such a property
#define ATTR_BASE -16    // its raw name or the key of its symbol
#define ATTR_FLAGS -8
#define ATTR_RECORD 24
#define ATTR_SETTER 16   // flag of the field with the setter, behind the getter
// ARM64: the word before the layout of a literal is the root of its tree, or less
// than this, the bytes that its first object needs.
#define LITERAL_ROOM 4096
// An ordinary object can have slots for array indexes beside its layout or list.
// The NONEXT word is then this tag, the address of the slots and the flag bits.
// The slots start like an array, so that both grow in the same way. See
// object_slots.inc.
#define SLOTS_MARK 0x600
#define SLOTS_TAG 0x0600000000000000
#define SLOTS_BIT 58     // set for no other NONEXT word of an ordinary object
#define SLOTS_USED 24    // slots without a hole
#define SLOTS_BASE 32    // index of the first slot
#define SLOTS_ASIDE 40   // property index of the object, or 0
#define SLOTS_HEADER 48
#define SLOTS_FIRST 6    // slots of a new table
#define SLOTS_ROOM 256   // a table spans this many indexes and eight per index
#define SLOTS_START 264  // one index alone can have a table below this
#define SHAPE_PARENT -40 // layouts below a root, see object_facts.inc
#define SHAPE_FACT -32
#define SHAPE_GIVEN -48 // a bit per field whose fact is known to be FACT_ANY
#define FACT_FIELDS 32 // longer layouts have no facts, a store walks the parents
#define FACT_LAYOUT 0x0fffffffffffffff
#define FACT_ANY 0x1000000000000000       // values of any kind
#define FACT_ANY_BIT 60
#define FACT_UNSTABLE 0x2000000000000000  // objects leave this layout
#define FACT_UNSTABLE_BIT 61
#define FACT_WATCHED 0x4000000000000000   // code depends on this layout
#define FACT_WATCHED_BIT 62
#define FACT_FIXED 0x8000000000000000     // the layout records an integrity level
#define FACT_FIXED_BIT 63
// Object.freeze, seal and preventExtensions keep the layout of an object. It
// moves to a child with the same fields and a level in place of a further key.
// Such an object has bit 0 of NONEXT.
#define FIXED_PREVENT 1
#define FIXED_SEAL    2
#define FIXED_FREEZE  3
#ifdef __aarch64__
#define FIXED_PLAIN SHAPE_PARENT  // the layout without the level
#else
#define FIXED_PLAIN -24
#endif
#define ACCESSOR    1
#define WRITABLE    2
#define ENUMERABLE  4
#define CONFIG      8
#define SCRIPT_BINDINGS 3576
#define RETURNS_CALL 512  // strict code with a tail call, which can replace its frame
#define NEED_TARGET 1024
#define FUSED_TARGET 262144 // new.target is the callee, other targets run the original code
#define TARGET_FLAGS (NEED_TARGET+FUSED_TARGET)
#define NAMED_FIELD 2048
#define REST_PARAM 4096
#define REST_ROOM 64    // ARM64: frame bytes for rest arguments past the registers
#define ARRAY_CALL_MAX 32 // ARM64: longer argument arrays take the generic call
#define LENGTH_SHIFT 18
#define HOSTED_SHIFT 40
#define HOSTED_METHOD (1 << HOSTED_SHIFT) // array method in JS, its second parameter is the result
#define SCRIPT_SHIFT 41 // code outside of functions
#define FIELD_SHIFT 42  // initializers of a class
#define GETTER_SHIFT 43 // closures have the name "get " and FN_NAME
#define SETTER_SHIFT 44
#define PREFIX_FLAGS ((1 << GETTER_SHIFT) + (1 << SETTER_SHIFT))
#define FIELD_RECORD 40
#define ASYNC_GEN 131072
#define ASYNC_BODY 65536
#define REFLECT_THIS 3584
#define INSTANCE_LIST 40
#define HOME_OBJECT 40
#define STATIC_LIST 64
#define CLASS_HOME  STATIC_LIST // prototype of a finished class
#define ARRAY_PROTO 3360

// An error holds the name of its innermost frame, then a flag for traps,
// stack overflows and other limits. Wasm code cannot catch those.
#define ERROR_FRAME 32  // raw stack record of stack.c, or 0
#define DOM_NAME    40  // of a DOMException, instead of ERROR_TRAP
#define DOM_MESSAGE 48
#define STACK_TEXT  8
#define STACK_PAIRS 16
#define STACK_LIMIT 200

// The places of the code that the JIT writes, in its arena. An item has the
// position in the main code and in the cold code, the offset of the
// instruction and the frame. A frame has the descriptor of a function, its
// parent frame and the offset of the call there. Frame 0 is the function.
// There is room for the instructions of the longest function that is compiled.
#ifdef __aarch64__
#define JIT_LOG 0x3c10000
#define JIT_LOG_END 0x4010000
#else
#define JIT_LOG 0xc00000
#define JIT_LOG_END 0x1000000
#endif
#define JIT_LOG_FRAMES 128
#define LOG_COUNT  0
#define LOG_FRAMES 4
#define LOG_FRAME  8
#define LOG_ITEMS  (LOG_FRAME+JIT_LOG_FRAMES*16)
#define ERROR_TRAP 40
#define ERROR_SIZE 48

// DATE_ZONE points to the cache of dates. It starts with an entry for the local
// getters, the UTC getters and getTimezoneOffset. Each has the last time value,
// or Tag, and the results for it. Machine code reads them, see Ldate_refresh.
#define DATE_LOCAL      0
#define DATE_UTC        80
#define DATE_OFFSET     160
#define DATE_FIELDS     8    // in an entry: the fields from Ldate_split or the number of minutes
#define DATE_ENTRY_DAY  72   // in an entry: the day of the fields
// The span of time around the last instant whose offset was searched
#define DATE_SPAN_START 176
#define DATE_SPAN_END   184
#define DATE_SPAN_SHIFT 192  // the offset within the span
#define DATE_FILE       200  // the table of the host time zone, or 0 to ask the host
#define DATE_REFRESH    208  // Ldate_refresh
#define DATE_CACHE_SIZE 216
#define DATE_INVALID 0x8000000000000000 // instead of an integer

// Dense array header. Capacity and element flags share a word.
#define ARR_LENGTH   0
#define ARR_CAPACITY 8
#define ARR_ELEMENTS 16
#define ARR_BACKING  24  // ordinary object for named properties, or zero
#define ARR_HEADER   32
// Extra fields after the backing object's header.
#define SPARSE_LENGTH 32
#define SPARSE_COUNT  40  // estimate used by Larray_densify
#define SPARSE_SIZE   48
#define SPARSE_MIN    262144 // no gaps in dense storage from this index on
#define SPARSE_GAP    4096   // largest gap below it
#define FROZEN_FLAG 0x20000000
#define INT_ELEMENTS 0x40000000
#define DOUBLE_ELEMENTS 0x80000000
#define ELEMENT_KIND (INT_ELEMENTS+DOUBLE_ELEMENTS)
#define SHARED_ELEMENTS 0x100000000 // immutable literal slots, three bits above FROZEN_FLAG
#define PACKED_MIN 256 // shorter arrays convert on every change of use
#define LENGTH_LOCK 0x10000000
#define SEALED_FLAG 0x08000000
#define DENSE_LIMIT 0xfff000
// Dense storage limit outside JIT fast paths. Lengths keep eight digits.
#define DENSE_MAX 0x5f50000
#define STRING_PROTO 3392
#define INDEXED_STRING_PROTO 3432
#define FUNCTION_PROTO 3440
#define NATIVE_CACHE 3472
#define SYMBOL_REGISTRY 3480
#define SYMBOL_PROTO 3488
#define HOSTED_METHODS 3784 // table of array methods compiled for one callback, or 0
#define NUMBER_PROTO 3808
#define BOOL_PROTO 3816
#define BIG_PROTO 3824
#define BOX_VALUE 32

// Typed arrays share an ArrayBuffer. Each view caches its first byte.
#define TYPED_KIND 32
#define TYPED_COUNT 40
#define TYPED_BUFFER 48
#define TYPED_OFFSET 56
#define TYPED_DATA 64
#define TYPED_NEXT 72
#define TYPED_LIMIT 80
// A view inherits immutability at creation. Resizing only changes
// TYPED_BAD and TYPED_COUNT.
#define TYPED_FLAGS 88
#define TYPED_BAD 89
#define TB_SIZE 32
#define TB_DATA 40
#define TB_MAX 48
#define TB_FLAGS 56
#define TB_HEAD 64
// A second view puts the buffer on the VIEW_BUFFERS list through TB_LINK.
// From then on the collector drops dead views from TB_HEAD, so both lists
// hold inverted addresses that marking does not see.
#define TB_LINK 72
#define TB_OWNER 80
#define TB_NEXT 88
// A private buffer on that list also has a weak array of its views, so that a
// collection does not read the dead ones. Each collection drops the array.
#define TB_VIEWS 80
#define VIEWS_COUNT 0
#define VIEWS_ROOM 8
#define VIEWS_START 16
#define TB_BYTES 88
#define TYPED_BYTES 96
#define TYPED_SHORT (POOL_SMALL_MAX-TB_BYTES) // most bytes of a view that Ltyped_short makes
#define COPY_SHORT 32 // most bytes that Lcopy_short copies
#define TB_IMMUTABLE 4
#define TB_WASM 8
#define BUFFER_MAX 0x100000000
#define BUFFER_INLINE 0x100000 // larger buffers have their own mapping
#define BUFFER_SLACK 0x4000 // and so do buffers with more unused capacity
// JS cells for guest pointers, see Lwasm_cell. An empty Wasm buffer keeps
// its memory object in the first word of its unused data.
#define WASM_POINTER 32
#define WASM_BYTES 40
#define WASM_GROWABLE 48   // of a shared WebAssembly.Memory: first buffer from toResizableBuffer
// A tag record holds the address and the number of its parameter types and
// its canonical type id: zero for a tag made by JS, one for the JS tag.
#define TAG_INSTANCE 24 // the instance that the types refer to, or zero
#define TAG_TYPES 32    // the types of a tag made by JS
#define GENERATOR 8192
#define GENERATOR_PROTO 3904
#define SET_ITER_PROTO 4040
#define MAP_ITER_PROTO 4048
#define GENERATOR_FN_PROTO 4056
#define JOBS_HEAD 4064
#define JOBS_TAIL 4072
#define PROMISE_CALLBACK 4080
#define ASYNC_GEN_PROTO 4088
#define STRICT_FN 16384
#define UNMAPPED_ARGS 32768

#define REVOKER 3664  // 64 bytes: descriptor of the functions that revoke a proxy
#define MODULE_HOST 3736 // struct module_host
#define MODULE_ROOT 3744
#define MODULE_CURRENT 3752
#define MODREC_HOST 8
#define MODREC_META 72
#define MODREC_TYPE 144
#define MODREC_ASYNC 136
#define MODULE_BASE 3760
#define MODULE_LAST 3768
#define MODULE_ORDER 3776 // counts modules that evaluate asynchronously
#define MODULE_IMPORT 317
#define MODULE_ALIAS 256
#define GLOBAL_ALIAS 128
#define ARGUMENT_ALIAS 512
#define ARRAY_LENGTH_FLAG 1024 // the length of Array.prototype: caches decline a store
#define ITERATION_SLOT 2048 // property that array iteration relies on, never cached for writes
#define REGEXP_PROTO 3960
#define REGEXP_LAST  48   // the lastIndex property inside a regular expression
#define ITER_PROTO 4000
#define ITER_ARRAY_PROTO 4008
#define ITER_HELPER_PROTO 4016
#define ITER_WRAP_PROTO 4024
#define ITER_STRING_PROTO 4032

// Wasm module and instance mappings.
// A header of fixed fields comes first. It has the addresses (At*) of the tables,
// which follow in the sizes that the module needs. Tables that only the
// compiler uses lie before the module. js_wasm_compile frees them.
#define WASM_SCRATCH 0x800000
#define MaxFuncs 0x100000    // above any function index
#define WASM_CODE_SIZE 0x4000000
#define WASM_POOL 64
#define TypePool 112
#define ElementPool 288
#define ElementEnd 296
#define WASM_CODE_END 136
#define WASM_PREVIOUS 256
#define WASM_OPTIONS 232     // struct wasm_source of host.c
#define TypeNew 272
#define TypeBuckets 0x10000
#define TypeBucketBytes 0x80000

// Memory descriptors in modules and live memory records start with the same fields.
// Compiled code reads the record. JS uses the handle, which belongs to one script. The
// record of a shared memory is in a struct ljs_shared. Any other is its own handle.
#define MemBound 0          // Declared maximum + 1, or zero for no maximum.
#define Shared 8
#define Memory64 16
#define Pages 24
#define MaxPages 28
#define Memory 32
// Fields of the handle
#define MemBuffer 40
#define MemObject 48
#define MemState 56
#define MemRecord 64
#define MemShared 72        // the struct ljs_shared, or zero
#define MemBytes 80

// Counts in modules
#define ModuleTypes 0
#define ModuleFuncs 4
#define ModuleImports 8
#define ModuleTables 12
#define ModuleMemories 16
#define ModuleGlobals 20
#define ModuleTags 24
#define ModuleElements 40
#define ModuleData 100

// Addresses of tables. Modules and instances share the first four.
#define AtTables 0x420
#define AtElements 0x428
#define AtSegments 0x430
#define AtFuncs 0x438        // instances: instance, function index and cached JS function
#define AtGlobals 0x440      // initial values
#define AtGlobalTypes 0x448
#define AtTypeInfo 0x450
#define AtTypeIds 0x458
#define TypeId 0     // equal for equal types of all modules of a script
#define TypeFirst 4  // first index of an equal type in this module
#define AtTags 0x460
#define AtImports 0x468
#define AtExports 0x470      // name slots in declaration order
#define AtNames 0x478
#define AtStubs 0x480        // converters of each type, see wasm_stubs.inc
#define AtSupers 0x488       // row of supertypes of each type

// Extra fields after the descriptor of an exported Wasm function
#define WASM_INDEX 64
#define WASM_SIGNATURE 72
#define WASM_ANCHOR 80
#define WASM_OPAQUE 88 // nonzero if JS cannot call the function: v128 or exnref
#define WASM_STUBS 96  // converters of its type, or zero
// ARM64: a function whose parameters are i32, f32 or f64, with one result at most
#define WASM_PLAIN 104   // StubIn of its type, or zero for other functions
#define WASM_ENTRY 112
#define WASM_RESULT 120  // type of the result, or zero
#define WASM_FN_SIZE 128

// Converters of a function type, or zero, and what its calls return.
#define StubIn 0           // parameters from JS values
#define StubOut 8          // parameters to JS values
#define StubResults 16     // several results to JS values
#define StubResult 24      // type of the only result, 0 for none or 1 for several
#define StubHeld 28        // 1 if converted parameters need a root, plus 2 if one is no number of JS
#define StubSize 32
#define StubParams 31      // most parameters that StubIn takes

// Rows of 32-bit words for constant-time casts: the TypeIds of the supertypes
// of a type, starting at the root, then its own and zeros. Types that are
// deeper than the row only list the first ones. The last word is the kind.
#define SuperShift 5
#define SuperDepth 7
#define SuperKind (4*SuperDepth)

#define AtBindings 0x440     // a record for each imported function
#define BindTarget 0       // function record, JS value or number of a string builtin
#define BindType 8
#define BindOut 16         // StubOut of its type
#define BindBytes 24       // size of its parameters or results, whichever is larger
#define BindLocal 28       // ARM64: nonzero for a function made by this script
#define BindShift 5
#define AtGlobalObjects 0x448
#define AtTagObjects 0x450
#define AtItems 0x458        // element items
#define AtStack 0x460
#define AtStackLimit 0x468   // Frames start below it.
#define VmSupers 0x470       // AtSupers of the module
#define FuncSupers 24        // in a function record of an instance: row of its type
#define AtMemories 0x478     // the handles of the records in MemStates
#define VmTypes 0x2000       // types of a module
#define VmGlobals 0x500      // globals of an instance
#define VmModule 96
#define VmNext 152
#define VmOwner 184
#define WASM_STACK 0x780000
#define WASM_MAX_COUNT 10000001     // above the limit of every section
#define WASM_STACK_MARGIN 0x100000  // more than the largest frame, see MaxSlots

// Each realm with Wasm has one state record. It owns the mappings and the
// guest heap, and heads the instance list. The interned type groups of all
// realms are in the record of the root realm.
#define WASM_STATE_SIZE (TypeBuckets + TypeBucketBytes)
#define GcBase 112         // guest heap, or zero
#define MapItems 0      // mappings sorted by address
#define MapCount 8
#define MapLow 24       // bounds of all mappings
#define MapHigh 32
#define MapCharge 40    // bytes mapped since the last collection
#define MapBudget 48
#define VmPrevious 192
// The mark sets MAP_LIVE. Fields are relative to the data of a mapping.
#define WASM_MAP_DATA 48
#define MAP_LINK (24 - WASM_MAP_DATA)
#define MAP_KIND (40 - WASM_MAP_DATA)
#define MAP_LIVE (44 - WASM_MAP_DATA)
#define MAP_PLAIN 0     // modules and table entries: traced through their owner
#define MAP_INSTANCE 1
#define MAP_MEMORY 2
#define MAP_TABLE 3
#define MAP_GLOBAL 4
#define MAP_HEAP 5      // kept until the run ends
#define MAP_BUFFER 6    // starts with the ArrayBuffer that owns it
#define MAP_COMMON 8    // the SharedArrayBuffer that owns it, the data, then the struct ljs_shared
#define SHARED_HEAD 64  // that struct comes before the data that it owns
#define SHARED_LENGTH (8 - SHARED_HEAD)
#define MAP_EXTERNAL 7  // the ArrayBuffer over memory of the host, then that memory

// Value tags, constructors and object kinds that embed.c also reads.
#define Tag 0xfff9000000000000
#define IntTag 0xfff9000100000000
#define StrTag 0xfffa000000000000

// A tagged string points behind its counts: the bytes in the low half, the
// UTF-16 units from bit 32, bit 61 for a high surrogate at the end and bit 62
// for a low one at the start. Text is ASCII if it has as many bytes as units.
// A high surrogate never meets a low one inside a string.
// Bit 47 of the pointer is clear for flat text, which has a NUL at its end and
// U+0000 as C0 80. It is set for a node. A node with STR_DATA has its text there.
// It is a part of another string with STR_SPAN in the counts, and then has no
// NUL and no counts of its own. A node without it is a rope of two tagged strings.
// Names in PROP_KEY, FN_NAME and tables of the engine are raw flat text that can
// lack counts. key_value and text_value make strings of them.
#define STR_HEAD 8
#define STR_COUNTS -8
#define STR_DATA 0
#define STR_LEFT 8
#define STR_RIGHT 16
#define STR_NODE 32
#define STR_SPAN 0x8000000000000000
#define SPAN_MIN 24 // shorter text is as small as a node of it
#ifndef ROPE_MIN
#define ROPE_MIN 256
#endif
#define CHAR_SHIFT 4 // size of a shared one-character string
#define CHAR_BYTES (256 << CHAR_SHIFT)
#define ArrTag 0xfffb000000000000
#define NaNValue 0x7ff8000000000000
#define ErrorTag 0xfffc000000000000
#define ObjTag 0xfffd000000000000
#define BoxTag 0xfffe000000000000
#define FnTag 0xffff000000000000
#define Error 199
#define TypeErr 220
#define RangeErr 222
#define ArrayHole 248
#define BufferMarker 585
#define SharedMarker 400
#define WasmModule 1853
#define WasmMemory 1855
#define TypedMarker 576
#define ViewMarker 573
#define DateCtor 236
#define MapCtor 461
#define SetCtor 460
#define WeakRefCtor 464
#define PromiseCtor 465
#define RegExpCtor 279
#define Arguments 214
#define ProxyCtor 273
#define Float16View 572

// Primitive cells set bit 47 above an aligned pointer. The low bits give
// the kind: zero for a BigInt, SymbolCell, or SymbolCell+PrivateBase.
#define CellBase 0x800000000000
#define SymbolCell 1
// References of Wasm guests, which js_copy_begin reads too.
#define ImportGlobals 224
#define VmAnchor 200      // JS cell that keeps the instance alive
#define VmException 208   // JS exception being thrown into the guest
#define TableSize 0
#define TableData 16
#define GLOBAL_BYTES 40
#define GlobalShift 4      // 16 bytes for each global of an instance
#ifdef __ASSEMBLER__
.macro wasm_entry name
#ifdef __APPLE__
  .private_extern _\name
_\name:
#else
  .globl \name
#ifdef __ELF__
  .hidden \name
#endif
\name:
#endif
.endm
#define Types ModuleTypes
#define Funcs ModuleFuncs
#define Imports ModuleImports
#define Tables ModuleTables
#define HasMemory ModuleMemories
#define Globals ModuleGlobals
#define TagCount ModuleTags
#define Handlers 32
#define Elements ModuleElements
#define ExportCount 48
#define Start 52
#define Bodies 56
#define DataCount 60
#define Pool WASM_POOL
#define Module VmModule
#define DataSeen ModuleData
#define CodeEnd WASM_CODE_END
#define MaxMemories 100
#define MaxMemoryPages (1 << 20)
#define MemSpecs 0x500
#define ImportCount 28
#define ImportTables 228
#define Options WASM_OPTIONS
#define CustomFirst 240
#define CustomLast 248
#define VmCaller 160
#define VmOverflow 168
#define VmJsTag 176
#define GcOwner VmOwner   // the script's state record
#define VmScript 64
#define GcCursor 72
#define GcEnd 80
#define GcLimit 88         // heap size that calls for a full collection
#define GcFound 96         // marked objects and mappings to trace
#define MapFound 104
#define GcMarks 120
#define GcLive 128         // bytes of marked guest objects
#define GcPinned 136
#define GcNext 144         // next object of the window for new objects, see wasm_gc.inc
#define GcStop 152         // its end
#define GcMap 160          // GcMarks - (GcBase >> GcShift)
#define GcSweep 216        // next byte of the map to sweep, or zero
#define GcOld 224          // old objects with new references
#define GcOldPins 232      // GcPinned at the last collection
#define GcSkip 240         // full collections until the next partial one
#define GcSkips 248        // last value that GcSkip started from
#define GcGiven 288        // bytes cut from free memory since the last collection
#define GcYoung 296        // set if that one was partial
#define GcFull 304         // GcLive after the last full collection
#define GcCapacity 0x80000000
#define GcMinLimit 0x4000000
#define GcLists 0x1000
#define MemStates 256
#define VmBlocks -WASM_SCRATCH
#define VmBlocksEnd -0x400000
#define NewTypeBuckets -0x300000  // TypeBuckets for the groups new in this module
#define VmSlots -0x200000
#define LocalSlots -0x1c0000
#define InitFlags -0x180000
#define InitList -0x170000
#define Declared -0x140000   // One bit per function.
#define TypeRoot 264
#define TypeSerial 280  // identity of the next interned type
#define TypeGroups 120
#define TypeLimit 124
#define GroupStart 128
#define RefBase 164
#define RefDead 168
#define RefOpcode 172
#define RefImm 176
#define RefResult 184
#define RefStart 188
#define RefDepth 192
#define RefTaken 196
#define RefField 304   // type of the accessed field or element
#define RefObject 308  // actual type of the object operand
#define RefForm 312    // CAST_* of a cast. RefField is the byte in the row and RefObject the id there.
#define TableMax 8
#define TableInstance 24
#define TableObject 32
#define TableType 40
#define Table64 48
#define TableBound 52
#define TableInit 56
// Limits of the WebAssembly JavaScript API.
#define MaxTables 100000
#define MaxTypes 1000000
#define MaxEntries 1000000   // imports, exports, globals or tags
#define MaxSegments 100000
#define MaxElements 10000000
#define MaxBranches 65520
#define MaxTableEntries 10000000
#define MaxSignature 1000  // parameters or results
#define MaxFields 10000    // fields of a struct or operands of array.new_fixed
#define MaxSubtyping 63
#define MaxLocals 50000    // with the parameters
#define MaxBody 7654321
// Global records: type, mutable, instance, slot address and the slot of JS globals.
#define GlobalValue 32
#define Thrown 144
#define CatchCursor 216
// Frames hold at most MaxSlots slots.
#define MaxSlots 0xf000
// An indirect call packs the table index + 1 above the type index. Zero is call_ref.
// The first word of a guest object has its type index below the instance address,
// which is a multiple of 16.
#define TypeBits 20
#define TypeIndexMask ((1 << TypeBits) - 1)
#define OwnerShift (TypeBits - 4)
#endif

// Shared layout of the bytecode pipeline: tokens, AST, scopes, bytecode
// and interpreter frames.

// Script header slots.
#define INTERP_TOP        0x1708  // innermost interpreter frame
#define SCRIPT_DESC       0x1710  // descriptor of the script function
#define ARENA             0x1718  // compile arena: base, end
#define ARENA_END         0x1720
#define COMPILE_FAIL_SP   0x1728  // stack to restore when compilation gives up
#define PARSE_NAMES       0x1730  // name table
#define PARSE_FN          0x1738  // function being parsed or generated
#define PARSE_SCOPE       0x1740  // innermost scope
#define TOK_START         0x1748
#define TOK_VALUE         0x1750
#define TOK_NL            0x1758
#define PARSE_FUNCTIONS   0x1760  // all functions in source order: head, tail
#define PARSE_FN_TAIL     0x1768
#define GEN_CODE_BASE     0x1770  // bytecode buffer of the current function
#define PRELUDE_DESC      0x1778  // optional descriptor run before the script
#define GEN_CONSTS        0x1780  // constants of the current function: base, count
#define GEN_NCONSTS       0x1788
#define GEN_TEMP          0x1790  // next free register
#define GEN_MAX_REG       0x1798
#define GEN_LOOP          0x17a0  // innermost break and continue target
#define TOK_PREV_END      0x17a8  // end of the previous token
#define GEN_EXIT_POS      TOK_PREV_END // code generation: finally targets above the handler table
#define SAVED_HEAP        0x17b0
#define SAVED_NAME        0x17b8
#define SAVED_SLOTS       0x17c0
#define NAME_MASK         0x17c8
#define NAME_LEFT         0x17cc
#define GEN_COMPLETION    0x17d0  // completion register of the script function, or -1
#define INTERP_PC         0x17d8  // bytecode pc of the innermost frame at its last call out
#define GEN_HANDLERS      0x17e0  // try ranges of the current function: base, next
#define GEN_HANDLER_POS   0x17e8
#define PARSE_NO_IN       0x17f0  // nonzero while parsing a for-init: in ends the expression
#define GEN_LABELS        0x17f8  // labels for the next loop or switch record
#define RT_DISPATCH       0x1800 // interpreter entries for machine code
#define RT_RETURN         0x1808
#define RT_CALL           0x1810
#define RT_GET            0x1820
#define RT_DEOPT          0x1828
#define RT_ENTER          0x1830
#define IC_POLY_TRIED     168     // count at the last tier 2 attempt, plus TRIED_AGAIN per later exit
#define TRIED_AGAIN       256
#define TRIED_LIMIT       (3*TRIED_AGAIN)
#define IC_POLY_SIZE      176     // count, 4 copies of the operands, then IC_POLY_TRIED
#define JIT_COLD_EXITS    256     // exits from cold arms between two checks of their rate
#define JIT_COLD_SHIFT    20      // they may take 2^-20 s for each byte of bytecode
#define JIT_COLD_BYTES    512     // and for the exit itself
#define JIT_COLD_LEAVING  3       // log2 of how much more often a branch may leave to an arm without a form
#define JIT_COLD_LEARNT   3       // log2 of how much less often an arm with feedback has to run
#define JIT_ENTRIES       7       // places in the baseline where whole optimized functions can leave
#define JIT_DEOPTS        4       // exits that taught something before the machine code is replaced
#define JIT_RECOMPILES    40    // new code for a function at most this many times
#define LOOP_HOISTS       6       // builds of a loop whose guards fail before it
#define JIT_BACKOFF       6        // the exits before new code double this many times at most
#define ACCESSOR_HOME     2       // like ACCESSOR_ONE for a read of super
#define ACCESSOR_ONE      1       // kind word of a GetNamed with a getter that one receiver owns or inherits
#define ACCESSOR_WAYS     3       // the site has a record instead, see interp_ways_arm64
#define IC_CHAIN_GUARDS   48      // objects below the owner that a chain record can guard
#define IC_CHAIN_SHORT    6       // guards that most records have room for
#define IC_CHAIN_MEDIUM   16      // and most of the others
#define IC_CHAIN_HEADER   24      // the words before the slot
#define IC_CHAIN_ROOM     -24     // number of guards that fit
#define IC_CHAIN_VERSION  -16     // counts the times the record got other contents: machine code holds a copy
#define IC_CHAIN_TRACKED  (IC_CHAIN_VERSION+4)  // the epoch guards all intermediate dictionaries
#define CHAIN_SETTER      2       // the same, and the slot is the setter of its descriptor
#define IC_CHAIN_OWNER    (IC_CHAIN_VERSION+8)  // raw prototype holding the descriptor, or 0
#define IC_CHAIN_SLOTS    16      // bytes of the slot and the count, then guards {object, head, kind}
#define GC_COUNT          0x1818  // collections: they move MEMBER_EPOCH but no shape
// Reference record of an unbound name: 0, 0, name, 0, flags. On x64 the
// interpreter adds the property of the global object and the epoch.
#define LATE_SLOT         40
#define LATE_EPOCH        48
#ifdef __aarch64__
#define LATE_SIZE         40
#else
#define LATE_SIZE         56
#endif
#define EVAL_SITE         0x1838  // snapshot of the direct eval being compiled, or 0
#define EVAL_TARGET       0x1840 // function whose eval object takes var declarations, or 0
#define EVAL_VARS         0x1848  // scope of the caller's own variables, or 0
#define COMPILE_HEAP_LIMIT 0x1850  // end of the compile heap
#define GEN_NWIDE         0x1858  // constants of the current function from index WIDE_START
#define RT_THIS           0x1860
#define JIT_BIGINTS       RT_THIS // x64: three more routines, see jit_x64.inc
#define RT_INSTANCE       0x1868
#define RT_BLAME          0x1878  // x15 = instruction whose guess failed; the exit itself is elsewhere
#define RT_LEAVE          0x1870  // machine code ends where its loop ends: no failed guess
#define RT_OPT            0x1880  // tier up from a baseline entry or back edge
#define RT_SET            0x1888  // learn a named store from machine code
#define RT_FORWARD        0x1890  // apply in a forwarding wrapper
#define RT_MEGA           0x1898  // shared lookup for megamorphic loads
#define RT_RESUME         0x18a0  // continue after an inlined effect
#define RT_PLAN           0x18a8  // validate a field plan and allocate this
#define RT_RETIRE         0x18b0  // retire an optimized entry on deopt
#define RT_ALLOC          0x18b8  // refill an allocation in optimized code
#define RT_ARRAY          0x18c0  // array methods on a guarded receiver
#define EVAL_CACHE        0x18c8 // rows for recently evaluated texts, or 0
#define EVAL_ROW_BITS     4
#define EVAL_ROWS         (1 << EVAL_ROW_BITS)
#define EVAL_ROW_SITE     0      // record of the direct eval, or the mode of Lcompile_global_eval
#define EVAL_ROW_PART     8      // parameter boundary for Function, or 0
#define EVAL_ROW_TEXT     16
#define EVAL_ROW_NAMES    24     // global bindings when compiled
#define EVAL_ROW_CODE     32
#define EVAL_ROW_SIZE     40
#define EVAL_LARGE        0x10000 // longer texts share the first row
#define OPT_CALL_THRESHOLD 512
#define OPT_CALL_WORK 0x40000   // bytes of bytecode to call before optimizing
#define OPT_CALL_MINIMUM 4
#define OPT_LOOP_THRESHOLD 1024
#define OPT_LOOP_WORK 5         // ARM64: log2 of the code a loop runs per byte of its function before
                                // the optimizer analyzes that function
#define JIT_CALL_THRESHOLD 60      // calls before a function is compiled
#define JIT_LOOP_THRESHOLD 300     // back edges before a loop is compiled
#define LOOP_SHORT 32           // ARM64: outer iterations before an inner loop is optimized, if it is short
#define LOOP_REACH 1024         // ARM64: bytes of bytecode after a loop to look for the end of the outer one
#define JIT_LOOP_WORK 4         // ARM64: like OPT_LOOP_WORK for the baseline
#ifdef __aarch64__
#define JMPLOOP_SIZE  16      // offset, counter, machine code entry
#define LOOP_REFUSED  0x7fffffff // counter of a loop that the optimizer or the baseline refused
#define LOOP_REFUSED_BIT 30   // the code of such a loop does not count
#define JMPIF_SIZE    4
#else
// x64 also counts how often an optimized loop may start again after an exit
// and how often a conditional branch falls through in baseline code.
#define JMPLOOP_SIZE  20
#define JMPIF_SIZE    8
#define LOOP_RETRIES  10000
#define LOOP_MIXED    0x7fffffff // both arms were common, so keep the baseline
#define LOOP_FLOW     0x7ffffff0 // code of the object tier
#define LOOP_REVIEW   0x100000   // iterations until a new profile
#define LOOP_RETRY    32      // baseline iterations after an exit
#endif
#define GEN_EFFECT        0x18d0 // expression evaluated only for its effect
#define EVAL_PENDING      0x18e0 // literal eval sites waiting for bytecode
#define GEN_WITH          0x18e8  // active with environments during code generation
#define PARSE_COVER       GEN_LOOP // before that: object literals only valid as patterns, [next, node]
#define GEN_UNIT          TOK_NL // code generation: UNIT_* record of the text, or 0
#define PARSE_METHOD      GEN_LABELS // and flags of the next function: FUNC_FLAG_METHOD, _CLASS or _DERIVED
#define PARSE_WITH        GEN_WITH // before that: with statements around the parser
#define EVAL_NAME         0x18f0  // name entries of eval and arguments
#define ARGS_NAME         0x18f8
#define COMPILE_LAZY      0x1900  // descriptor that is compiled for its first call, or 0
#define EVAL_BLOCK        0x1908  // current block of runtime bytecode, or 0 at compile time
#define EVAL_POS          0x1910
#define EVAL_END          0x1918
#define ARENA_TOP         0x1920  // end of the largest generated function in the arena
#define RT_GROW           0x1928  // grow a plain dense array in optimized code
#define RT_INTS           0x1930
#define RT_DOUBLES        0x1938
#define JIT_TAGS          0x1940  // x64: tags of objects, arrays and functions, see jit_x64.inc
// The mark lists here what can still die, from the end of its stack downwards, 16 bytes each. No
// block is also on the stack and all have 64 bytes, so there is room. The first word is the index of
// the block in the pool, and above 32 bits zero for a WeakRef, WAIT_REGISTRY or, for the entry of a weak
// map or set, the index of the container. The second word of a WeakRef is the index of the target, or
// -1 if it is cleared and __ljsWatchRef still reports it. That of an entry has the number of the next record for the same key above bit 0. Bit 0 of the first one
// tells that the key has its own size word.
#define POOL_WAIT         0x1960
#define WAIT_END          (POOL_TAGS + POOL_RANGES + POOL_BYTES/4)  // from POOL_MARK
#define WAIT_REGISTRY     0xffffffff
// The frame of Lpool_trim while it sweeps, else 0. Free runs with a whole page then go to TRIM_LONG.
#define SWEEP_LONG        0x1958
#define TRIM_TAIL         0   // last short run of the list that Lpool_sweep returns
#define TRIM_LONG         8
#define TRIM_FIRST        16  // list of the runs that stay
#define TRIM_LAST         24
#define TRIM_KEEP         32  // free bytes that keep their pages, 0 when idle
#define TRIM_COLD         40  // last run without pages
#define TRIM_FRAME        48
#define RT_REPLAN         0x1968  // recheck a constructor after a collection
#define PARSE_ARROWS      0x1970  // a byte for each source position, 1 where an arrow starts, or 0 before the first
#define SITE_KEY          0x1978  // constant key of a named load that missed its cache, or 0
#define INSTANCE_RUNS     0x1980 // eight top/end pairs for direct constructors
#define INSTANCE_BYTES    0x2000
#define JIT_TABLE         INSTANCE_RUNS // x64: constants and routines of machine code, up to SHAPE_ROOTS
#define CTOR_CACHE        0x1a00   // 16 weak {callee, epoch, descriptor, prototype} rows
#define NAME_SLOTS        65536    // the table grows when it is half full
#define ARENA_SCRATCH     0x4000000  // decoded strings past the arena end
#define ARENA_WIDE        0x1000000  // then constants that LdaWide loads
#define ARENA_RANGES      0x4000000  // then try ranges, and targets from their end
#define ARENA_PLACES      0x4000000  // finally the source places of a function
// A function has 65535 constants with a 16-bit index. The last ones are
// kept for the operands that have no wide form.
#define SHORT_CONSTS      0xe000
#define WIDE_START        0x10000
#define WIDE_OPERAND      0xffff
// Variables from this register on live in the context of their function.
// Hidden registers and temporaries stay below MAX_REGISTERS.
#define LOCAL_REGISTERS   0x6000
#define MAX_REGISTERS     0x7000
#define SUPER_REGISTERS   64      // arguments of super that go through registers

// Single-character tokens use their ASCII codes.
#define TOK_EOF        0
#define TOK_NAME       128
#define TOK_NUMBER     129
#define TOK_STRING     130
#define TOK_PRIMARY    131      // already parsed inner group or array
#define TOK_INC        151
#define TOK_DEC        152
#define TOK_OR         158
#define TOK_AND        159
#define TOK_NULLISH    160
#define TOK_EQ         161
#define TOK_NE         162
#define TOK_SEQ        163
#define TOK_SNE        164
#define TOK_LE         165
#define TOK_GE         166
#define TOK_POW        167
#define TOK_SHL        168
#define TOK_SAR        169
#define TOK_SHR        170
#define TOK_ARROW      213
#define TOK_SPREAD     214
#define TOK_PRIVATE    275
#define TOK_OPTIONAL   285
#define TOK_ASSIGN_OP  2000 // compound assignment, value is the binary operator
// Keywords.
#define TOK_KEYWORD    2048
#define TOK_VAR        2048
#define TOK_LET        2049
#define TOK_CONST      2050
#define TOK_FUNCTION   2051
#define TOK_RETURN     2052
#define TOK_IF         2053
#define TOK_ELSE       2054
#define TOK_FOR        2055
#define TOK_WHILE      2056
#define TOK_DO         2057
#define TOK_BREAK      2058
#define TOK_CONTINUE   2059
#define TOK_NEW        2060
#define TOK_THIS       2061
#define TOK_NULL       2062
#define TOK_TRUE       2063
#define TOK_FALSE      2064
#define TOK_TYPEOF     2065
#define TOK_VOID       2066
#define TOK_DELETE     2067
#define TOK_IN         2068
#define TOK_INSTANCEOF 2069
#define TOK_THROW      2070
#define TOK_TRY        2071
#define TOK_CATCH      2072
#define TOK_FINALLY    2073
#define TOK_SWITCH     2074
#define TOK_CASE       2075
#define TOK_DEFAULT    2076
#define TOK_UNSUPPORTED 2077 // a reserved word the new pipeline does not compile yet
#define TOK_DEBUGGER   2078
#define TOK_WITH       2079
#define TOK_CLASS      2080
#define TOK_EXTENDS    2081
#define TOK_SUPER      2082
#define TOK_YIELD      2083
#define TOK_AWAIT      2084
#define TOK_IMPORT     2085
#define TOK_EXPORT     2086

// Name table entry.
#define NAME_KEY     0    // interned NUL-terminated text
#define NAME_HASH    8    // 32 bits
#define NAME_STRICT  12   // 1 eval, 2 arguments, 3 reserved in strict code
#define NAME_VAR     16   // scratch for scope resolution
#define NAME_TOKEN   24   // keyword token or TOK_NAME
#define NAME_LENGTH  28
#define NAME_FREE    32   // last FREE_* entry of the name
#define NAME_SIZE    40

// AST nodes. Every node starts with its kind, source offset and list link.
#define AST_KIND       0    // 32 bits
#define AST_POS        4    // 32 bits
#define AST_NEXT       8
#define AST_A          16
#define AST_B          24
#define AST_C          32
#define AST_D          40
#define AST_FOR_SCOPE  48   // lexical bindings of for, for-in or for-of
#define AST_FOR_AWAIT  56   // for-of consumes an async iterator
#define AST_WITH_SCOPE 48
#define AST_CLASS_HERITAGE   48
#define AST_CLASS_PRIVATE    56
#define AST_CLASS_DECORATORS 64
#define AST_CLASS_RUN 72     // [function, last field] for instance fields, then for static ones
#define AST_CLASS_SIZE 104

#define AST_NUMBER     1    // A value
#define AST_STRING     2    // A tagged string
#define AST_IDENT      3    // A name entry, B variable, C next reference, D function and with depth
#define AST_THIS       4
#define AST_NULL       5
#define AST_TRUE       6
#define AST_FALSE      7
#define AST_BINARY     8    // A operator, B left, C right
#define AST_LOGICAL    9    // A token, B left, C right
#define AST_UNARY      10   // A token, B operand
#define AST_UPDATE     11   // A +1 or -1, B target, C prefix
#define AST_ASSIGN     12   // A operator or 0, B target, C value
#define AST_COND       13   // A test, B then, C else
#define AST_CALL       14   // A callee, B arguments, C count, D scope of a direct eval
#define AST_NEW        15   // A callee, B arguments, C count
#define AST_MEMBER     16   // A object, B key
#define AST_INDEX      17   // A object, B key expression
#define AST_FUNCTION   18   // A function
#define AST_ARRAY      19   // A elements, B count
#define AST_OBJECT     20   // A properties, B count, C not 0 if only valid as a pattern
#define AST_PROPERTY   21   // A key (tagged string or number), B value, C 0 or the Own operator, D raw key
                            // as the name entry of a function. Rest element: A first name, D count
#define AST_SEQUENCE   22   // A expressions
#define AST_UNDEFINED  23
#define AST_HOLE       24   // array elision
#define AST_REGEXP     25   // A compiled pattern
#define AST_COMPUTED   26   // like AST_PROPERTY with a key expression in A
#define AST_SPREAD     27   // A iterable, call count is -1
#define AST_NEW_TARGET 28
#define AST_TAIL       29   // AST_CALL in strict tail position
#define AST_CONCAT     30   // A first string literal, B last
#define AST_TEMPLATE   31   // A frozen template object at one tagged site

// Statements occupy one range. Expressions link directly into statement lists.
#define AST_FIELD      32   // A raw key, B value or 0, C this. Defines a field in the initializer of a class.
#define AST_VAR        33   // A initializers, B last plain declaration, C kind
#define AST_RETURN     34   // A expression or 0
#define AST_IF         35   // A test, B then, C else
#define AST_FOR        36   // A init, B test, C update, D body
#define AST_WHILE      37   // A test, B body
#define AST_DO         38   // A body, B test
#define AST_BLOCK      39   // A statements. In a catch: B binding pattern, C declarations
#define AST_BREAK      40   // A label name entry or 0
#define AST_CONTINUE   41   // A label name entry or 0
#define AST_EMPTY      42   // with AST_POS -1 a debug site: A position, B scope, C debugger statement
#define AST_THROW      43   // A expression
#define AST_DECLARE    44   // A hoisted function or 0 for a lexical binding, B variable
#define AST_TRY        45   // A block, B catch variable or 0, C catch block or 0, D finally block or 0
#define AST_LABEL      46   // A name entry, B statement, C enclosing label. During parsing, B is the start of
                            // the statement, negated for a loop
#define AST_SWITCH     47   // A discriminant, B cases, C declarations
#define AST_CASE       48   // A test or 0 for default, B statements, C scratch
#define AST_FORIN      49   // A target, B object, C body, D enumeration register
#define AST_WITH       50   // A object, B body, C slot + 1 (bit 32 for loops), D owner
#define AST_ANNEX      51   // A block binding, B outer variable or 0, C enclosing scope
#define AST_FOROF      52   // A target, B iterable, C body, D iterator register
#define AST_RESOURCES  53   // A protected statement, B stack or first pair, C for-of declaration, D count
#define AST_RESOURCES_NEXT 48       // register pair for the next resource
#define AST_RESOURCES_SIZE 56
#define RESOURCES_AWAIT_SHIFT 16    // the count has a bit above it for await using
#define RESOURCES_INLINE  8         // up to this count, each value and its method stay in registers

#define AST_CHAIN      54   // A expression, B jumps to its end
#define AST_OPTIONAL   55   // A reference or value, B enclosing chain
#define AST_CLASS      56   // A constructor, B members, C inner binding, D name. See N_CLASS_* above.
#define AST_SUPER_GET  57   // A key expression
#define AST_SUPER_CALL 58   // A arguments
#define AST_YIELD      59   // A expression or 0, B delegate
#define AST_AWAIT      60   // A expression
#define AST_PRIVATE    61   // private name reference, same layout as AST_IDENT
#define AST_IMPORT     62   // A specifier or 0 for meta, B options, C phase
#define AST_USING_BIND 65   // like AST_ASSIGN, A points to the using declaration
#define AST_ARG_LENGTH 66   // verified read of the current arguments vector
#define AST_ARG_AT     67   // B index
#define AST_ARG_APPLY  68   // A member receiving this and arguments
#define AST_LOCAL_FN   69   // anonymous function used only as a direct callee

// Scope.
#define SCOPE_PARENT    0
#define SCOPE_FN        8
#define SCOPE_VARS      16   // variable list
#define SCOPE_REFS      24   // unresolved references
#define SCOPE_KIND      32
#define SCOPE_DECLS     40   // block or eval: next, name, kind. Function: next, parameter, body variable
#define SCOPE_HOISTED   48   // functions initialized on entry to the scope
#define SCOPE_HOISTED_TAIL 56
#define SCOPE_EVAL      64   // visible to a direct eval
#define SCOPE_USING     72   // AST_RESOURCES for this scope
#define SCOPE_VARS_INDEX  80 // name indexes of long lists, or 0
#define SCOPE_DECLS_INDEX 88
#define SCOPE_ITER      96   // iteration slots used by the scopes inside
#define SCOPE_CALLEE    104   // last bare callee in this scope. During code generation, its record for the debugger
#define SCOPE_NAMES     112  // during code generation, its names for direct eval, or 1 without any. Set early in the caller's scopes of eval code
#define SCOPE_CLEAN     120  // 32 bits, slot that is true while only this frame can reach the cells of the scope, or 0
#define SCOPE_CELLS     124  // 32 bits, number of these cells
#define SCOPE_SIZE      128
// The first slots of an iteration context have one owner each. Only scopes with these have a SCOPE_CLEAN.
#define ITER_OWNED      16

// The names of a scope that direct evals see. All evals in the scope share
// them. The entries are followed by a hash index of 32-bit entry numbers.
#define NAMES_PARENT    0    // of the next scope outside that has names, or 0
#define NAMES_COUNT     8    // 32 bits
#define NAMES_UP        12   // 32 bits, context hops to the function of the parent
#define NAMES_MASK      16   // 32 bits, slots of the index less one
#define NAMES_FN        24   // ENCLOSING_* record of the function, or 0 if only evals use the names
#define NAMES_LIST      32
#define EVAL_NAME_TEXT  0
#define EVAL_NAME_SLOT  8    // 32 bits, a global slot number for WHERE_GLOBAL and WHERE_IMPORT
#define EVAL_NAME_KIND  12   // 16 bits, VAR_KIND as eval sees it
#define EVAL_NAME_WHERE 14   // 16 bits, VAR_WHERE and the real VAR_KIND from bit 4
#define EVAL_NAME_HOME  16   // 32 bits, VAR_HOME
#define EVAL_NAME_INIT  20   // 32 bits, VAR_INIT
#define EVAL_NAME_SIZE  24

// A function around others that wait for their first call. The parser gets a
// function with these properties when it reads one of them again.
#define ENCLOSING_PARENT   0
#define ENCLOSING_OUTER    8    // record of FUNC_OUTER and its OUTER_ALL
#define ENCLOSING_UNIT     16
#define ENCLOSING_FLAGS    24   // 32 bits
#define ENCLOSING_NCONTEXT 28   // 32 bits
#define ENCLOSING_NITER    32   // 32 bits
#define ENCLOSING_ONCE     36   // 32 bits, see Lgen_binds_once
#define ENCLOSING_SIZE     40

// The skeleton of a text, see skeleton.inc. The names of all functions follow the
// functions: 32 bits for the place of a reference with its VAR_STRING, VAR_APPEND
// and the mark of a call or plain store in bit 31.
// Raise the version when the parser or the generator changes what a record or a name
// says, or FUNC_FLAG_* or VAR_* bits change. ljs_skeleton gives the data to hosts.
#define SKELETON_VERSION "1"
#define SKELETON_ONLY   1    // see js_op_eval
#define SKELETON_COUNT  0    // 32 bits, functions
#define SKELETON_LIST   8
#define SKIP_AT         0    // 32 bits, FUNC_AT
#define SKIP_END        4    // 32 bits, offset behind the function
#define SKIP_FLAGS      8    // 32 bits, FUNC_FLAGS. PARAMETERS says that it has initializers. HAS_ARROW,
                             // TARGET and SUPER of an arrow are what the function around it gets
#define SKIP_NPARAMS    12   // 16 bits
#define SKIP_LENGTH     14   // 16 bits
#define SKIP_NAMES      16   // 32 bits, number of names up to its last one
#define SKIP_SIZE       20
#define SKIP_PLACE      0xfffffff
#define SKIP_FLAG_BITS  (0x7fffffff-FUNC_FLAG_PARAMETERS-FUNC_FLAG_TRY-FUNC_FLAG_ESCAPE-FUNC_FLAG_DUP_PARAMS)
// A name that a function uses from outside.
#define FREE_FN         0
#define FREE_REF        8    // one reference
#define FREE_NEXT       16
#define FREE_PLACE      24   // 32 bits, its word in the skeleton
#define FREE_SIZE       32

// A compiled text with functions that wait. Their code joins its last block.
#define UNIT_BLOCK      0    // EVAL_BLOCK, EVAL_POS and EVAL_END, or 0 for the linear heap
#define UNIT_POS        8
#define UNIT_END        16
#define UNIT_MODULE     24   // MODULE_CURRENT
#define UNIT_TEXT       32   // the text, or 0 for SOURCE_COPY
#define UNIT_FLAGS      40   // FUNC_FLAG_REFLECT of the script
#define UNIT_SKELETON   48
#define UNIT_SIZE       56

// The record of a direct eval (see Lgen_snapshot).
#define SITE_STRICT     0    // 1 in strict code, 2 for an invalid literal, or the descriptor of a literal
#define SITE_NAMES      8    // names of the innermost scope that has any, or 0
#define SITE_TARGET     16   // where sloppy declarations go: context hops << 32 | slot, or -1
#define SITE_OBJECTS    24   // 32 bits, number of eval objects
#define SITE_HOPS       28   // 32 bits, context hops to the function of SITE_NAMES
#define SITE_OWN        32   // names of the caller's own variables, or 0
#define SITE_LIST       40   // context hops and slot of each eval object
#define SITE_HEAD       56   // bytes before the record

// Scope kinds. A block is the only zero kind.
#define SCOPE_BLOCK     0
#define SCOPE_FUNCTION  1
#define SCOPE_SCRIPT    2
#define SCOPE_EVAL_CODE 3
#define SCOPE_PARAMS    4

// Variable.
#define VAR_NEXT       0
#define VAR_NAME       8
#define VAR_KIND       16   // TOK_VAR, TOK_LET, TOK_CONST, TOK_FUNCTION or 0 for a parameter
#define VAR_WHERE      20   // 32 bits, see below
#define VAR_SLOT      24   // register, context slot or global slot offset
#define VAR_FN         32
#define VAR_HOME       40   // register given at the declaration, 32 bits
#define VAR_READY      0x40000000 // VAR_HOME now holds the initialization offset
#define VAR_INIT       44   // lexical initializer position, string flags on var and let
#define VAR_ESCAPES    0x10000000 // var read outside a direct call
#define VAR_STRING     0x40000000
#define VAR_APPEND     0x20000000
#define TOK_APPEND        4094 // internal binary and unary tokens
#define TOK_SEAL          4095
// Unary operators for the operands of a text: a string or a number stays, an
// object becomes a primitive as in a template or as in a + b.
#define TOK_TEXT          4092
#define TOK_ADDEND        4093
#define TEXT_LEVELS 16   // most nested operators whose operands one instruction takes
#define JOIN_NEW    0
#define JOIN_APPEND 1    // append the result to the first value
#define JOIN_OPEN   2    // write behind the first value
#define VAR_LOOP       48   // scope with SCOPE_CLEAN whose cells include this one, or 0
#define VAR_SIZE       56
#define WHERE_REGISTER   0
#define WHERE_CONTEXT    1
#define WHERE_GLOBAL     2
#define WHERE_EVAL       3    // declared by sloppy eval code in the caller's scope
#define WHERE_ITER       4    // captured binding with a fresh cell each iteration
#define WHERE_IMPORT     5    // global slot holds the exporting module's slot address

// Function being compiled.
#define FUNC_PARENT     0
#define FUNC_SCOPE      8
#define FUNC_BODY       16   // statement list, -1 to wait for the first call
#define FUNC_NAME       24   // name entry or 0
#define FUNC_NPARAMS    32
#define FUNC_NLOCALS    40   // registers for parameters and variables
#define FUNC_NCONTEXT   48   // context slots, 0 for none
#define FUNC_START      56   // source span
#define FUNC_END        64
#define FUNC_DESC       72   // run-time descriptor
#define FUNC_LABELS     72   // active labels during parsing, before FUNC_DESC
#define FUNC_NEXT       80   // next in source order
#define FUNC_FLAGS      88
#define FUNC_EVAL_SLOT   96   // context slot of the eval object
#define FUNC_DEFAULTS    104  // variable, initializer, next, pattern, slot, references
#define DEFAULT_REGISTER 32
#define DEFAULT_SLOT     40  // during code generation, context slot of a late incoming value
#define FUNC_DEFAULT_TAIL 112
#define FUNC_WITH        120  // captured with environments, [node, next] from outside in
#define FUNC_NITER       128  // 32 bits, size of the iteration context
#define FUNC_LOOP_DEPTH  132  // 32 bits, nesting within this function
#define FUNC_CREATED     132  // after parsing, closure offset in parent or 0 for hoisted
#define FUNC_ARG_PREFIX  136  // context slots used by the arguments object and mapped parameters
#define FUNC_ANNEX       144  // AST_ANNEX nodes, linked by AST_B until the body ends
#define FUNC_ANNEX_TAIL  152
#define FUNC_AT          160  // 32 bits, see LAZY_AT
#define LAZY_NOW         0x80000000 // or needs its code together with the function around it
#define FUNC_SWITCH_DEPTH 164 // 32 bits, switch statements around the parser within this function
// The nearest outer function whose context this one or a function inside it
// uses, or 0. Closures link straight to that context. During code generation,
// OUTER_ALL marks functions that link to the context of their parent.
#define FUNC_OUTER       168
#define OUTER_ALL        1
#define FUNC_HOME        176  // CODE_HDR_HOME
#define FUNC_RECORD      184  // during code generation, its ENCLOSING_* record or 0
#define FUNC_FREE        192  // names that it uses from outside (FREE_*)
#define FUNC_UP          200  // 32 bits, for an arrow: FUNC_FLAGS that the function around it needs
#define FUNC_STOP        204  // 32 bits, SKIP_END. A class moves FUNC_END of its constructor
#define FUNC_BYTES       208
#define FUNC_FLAG_STRICT    1
#define FUNC_FLAG_SCRIPT    2
#define FUNC_FLAG_ARGUMENTS 4    // the body uses the arguments object
#define FUNC_FLAG_METHOD    8
#define FUNC_FLAG_EVAL      16   // a direct eval may see the variables: they live in the context
#define FUNC_FLAG_EVAL_CALL 32   // sloppy direct eval: its declarations go to the eval object
#define FUNC_FLAG_SUPER    64    // reads properties of super here or can do so in a direct eval
#define FUNC_FLAG_ARROW    128
#define FUNC_FLAG_HAS_ARROW 256  // last context slot holds this for nested arrows
#define FUNC_FLAG_TARGET   512   // function reads new.target directly or in an arrow
#define FUNC_FLAG_TRY     1024   // inside a protected try or catch
#define FUNC_FLAG_ESCAPE  2048   // legacy escape in a possible directive
#define FUNC_FLAG_REST    4096   // last parameter collects the remaining arguments
#define FUNC_FLAG_CLASS   8192   // class constructor
#define FUNC_FLAG_FIELD  16384   // class field initializer
#define FUNC_FLAG_FIELD_NAME 32768 // name an anonymous field value from its key
#define FUNC_FLAG_GENERATOR 65536
#define FUNC_FLAG_DERIVED 131072
#define FUNC_FLAG_DEFAULT 262144 // forward arguments to the inherited constructor
#define FUNC_FLAG_CLASS_CONTEXT 524288 // strict class expression inside a sloppy function
#define FUNC_FLAG_PARAMETERS 1048576 // parsing generator or async parameters
#define FUNC_FLAG_ASYNC 2097152
#define FUNC_FLAG_SUPER_ARROW 4194304 // lexical super or its owning method
#define FUNC_FLAG_STATIC_BLOCK 8388608 // await is reserved in a class static block
#define FUNC_FLAG_DUP_PARAMS 16777216 // repeated names in a simple parameter list
#define FUNC_FLAG_ANONYMOUS 33554432 // Function constructor, no local name binding
#define FUNC_FLAG_TAIL      134217728 // has a tail call
#define FUNC_FLAG_WITH      268435456 // closures capture a with environment of this function
#define FUNC_FLAG_FIELDS    536870912 // constructor of a class with instance elements
#define FUNC_FLAG_SUPER_DONE 1073741824 // the code that follows runs after super()
#define FUNC_FLAG_REFLECT   67108864 // code in this script consults caller or arguments
#define VAR_SELF       1    // immutable name of a function expression
#define VAR_ARGUMENTS  2    // VAR_KIND of the arguments binding
#define VAR_CATCH      3    // catch clause parameter
#define VAR_PARAM      4    // parameter visible before its initialization
#define VAR_PRIVATE    5    // a class's private symbol
#define VAR_SHADOW     6    // earlier argument slot hidden by a later parameter
#define VAR_OUTER      7    // parameter outside the body variable environment of eval
#define ARGS_SLOTS   3    // context slots in front of mapped parameters

// Bytecode fields follow the common function descriptor and fill its gaps.
#define FNDESC_SKIP      40   // 32 bits: contexts between a new closure and the one that it links to
#ifdef __aarch64__
#define FNDESC_WORK      44   // 32 bits: bytes that loops ran and no compilation has used up
#define WORK_LONG_BIT    31   // of FNDESC_WORK: an optimized loop runs too long to optimize the one around it
#endif
#define FNDESC_FUSED     64   // see fuse.inc
#define FNDESC_SUPER     72   // arrow's method depth/slot or derived this slot + 1
#define FNDESC_CTOR_FIELDS FNDESC_SUPER // functions and base classes only, expected inline field count
#define FNDESC_JIT       80   // machine code of the whole function, or 0
#define FNDESC_CONSTS    88   // calls load both
#define FNDESC_FRAME     96   // frame bytes below K, a multiple of 16
#define FNDESC_NPARAMS   104
#define FNDESC_COUNTER   112
#ifdef __aarch64__
// Offset from FNDESC_JIT. Low bits 00 select loop continuations, 10 selects
// a leaf reading argument homes, bit 0 selects a numeric entry (bit 1 checks scope).
#define FNDESC_RESUME    116
#endif
#define FNDESC_CODE_END  120
#define FNDESC_CODE      128  // bytecode
#define FNDESC_DEOPTS    136  // 32 bits: exits from its machine code
#define FNDESC_RECOMPILES 140 // 32 bits
#ifdef __aarch64__
#define FNDESC_SIZE      144
#else
#define FNDESC_DIRECT    144  // baseline: continuation offset << 1 | local frame
                          // optimized: FNDESC_JIT for a pure leaf, FNDESC_JIT | 2 for a caller
#define FNDESC_SIZE      152
#endif
// Until the first call, fields that only code needs say how to compile it.
#define LAZY_OUTER       FNDESC_FRAME    // ENCLOSING_* record of the function around it
#define LAZY_CREATED     FNDESC_COUNTER  // 32 bits, FUNC_CREATED
#define LAZY_NAMES       FNDESC_CODE_END // names (NAMES_*) around it, or 0
#define LAZY_AT          FNDESC_DEOPTS   // 32 bits, offset of its own name in an expression, else of the parameters
#define LAZY_FLAGS       FNDESC_RECOMPILES // 32 bits, FUNC_FLAGS

// Interpreter frame, relative to K. Register i is at K-8-8i.
#define FRAME_CONTEXT   0
#define FRAME_THIS      8
#define FRAME_CALLEE    16
#define FRAME_ARGS      24
#define FRAME_RETURN    32   // caller's bytecode pc, or 0 for a native caller
#define FRAME_CALLER    40   // caller's K
#define FRAME_ARGC      48
#define FRAME_SP        56   // this frame's stack pointer
#define FRAME_CONSTS    64
#define FRAME_BYTES     80
#define FRAME_BCP       72   // ARM64 bytecode PC for a throw from native code

// Header before the constant pool. It also has what only compiled functions need.
#ifdef __aarch64__
#define CODE_HDR_ENTRIES   -56 // JIT_ENTRIES bytecode offsets where optimized code often leaves, from
                               // Lfunction_record, or 0. The last word is 1 if the baseline lacks one
#define CODE_HDR_SIZE      56
#else
#define CODE_HDR_BASE      -64 // FNDESC_DIRECT and code of the baseline below object code. Without
                               // FNDESC_JIT the same of an outer loop, with the offset of its slot
                               // from FNDESC_CODE in the high half, see Ljit_continue_loop
#define CODE_HDR_BASE_JIT  -56
#define CODE_HDR_SIZE      64
#endif
// Memory from Lfunction_record or 0, two bits per bytecode unit. ARM64: even bytes
// mark failed speculations, odd bytes cold arms that may not leave again.
#define CODE_HDR_NOSPEC    -48
#define CODE_HDR_HOME      -40 // register slot that only holds the home object's prototype, or 0
#define CODE_HDR_UNFUSED   -32 // the class left this fused code
#define CODE_HDR_DESC      -24
#define CODE_HDR_CODE      -16
#define CODE_HDR_HANDLERS  -8

// Lgen_range writes 32-bit byte offsets from CODE_HDR_CODE, innermost first.
// Linterp_caught matches start < saved PC <= end. A start of -1 ends the list.
#define RANGE_START       0
#define RANGE_END         4
#define RANGE_HANDLER     8
#define RANGE_SIZE        12

// Cache offsets and sizes in bytes from the first operand, after the 16-bit opcode.
// GetNamed: r, k, offset (32 bits), receiver kind, prototype, its kind.
// SetNamed: r, k, offset (32 bits), kind, new kind, prototype and its
// first two words, the first word of Object.prototype, member epoch.
// SetNamedPoly: r, k, count (32 bits), 4 kinds, 4 offsets (32 bits each).
// IC_SET_ADD points to up to four 64-byte SetNamedAdd records with a
// leading count, or a hash table when pointer bit 0 is set. Bit 63
// marks epochs that include GC.
#define IC_SET_HASH_BITS 7
#define IC_SET_HASH_BYTES (64 << IC_SET_HASH_BITS)
#define IC_SET_KINDS 8
#define IC_SET_OFFSETS 40
#define IC_SET_ADD   56
#define IC_SET_EPOCH 68   // SetNamedAdd: full epoch to pin a live prototype
#define IC_SET_TRIED 68   // SetNamedPoly: like IC_POLY_TRIED, -1 after an add
#define IC_GET       48
#define IC_SET       72   // the 32-bit word at IC_SET-8 is 1 in strict code, FIELD_STORE to define a field
#define FIELD_STORE  2
#define FIELD_RUN_BYTES 32768  // source bytes of an initializer after which a new one starts
// Constructor plan: closure, epoch, prototype slot, prototype, kind,
// defaults, descriptor, final shape and size. Forwarders also guard
// the initializer descriptor, both keys, its slot and value, and apply.
#ifdef __aarch64__
#define IC_NEW       36       // frame, argc, descriptor, prototype, epoch, plan
#define IC_NEW_PLAN  28
#else
#define IC_NEW       12       // frame, argc and descriptor
#endif
#define IC_FIELDS_KIND    32     // direct prototype's shape, zero for dictionaries
#define IC_FIELDS_ZERO    40     // one bit per field with a falsy-to-zero default
#define IC_FIELDS_APPLY   112   // inherited Function.prototype.apply slot
#define PLAN_CHAIN        48     // prototypes below Object.prototype that a plan or an added field can watch
#define IC_FIELDS_SIZE    120    // then a source instruction per initialized field
#define INTERP_SLOT_SHIFT 7
#define FRAME_HEADER    9    // registers a call site reserves in front of the arguments

// Bytecode. One 16-bit unit for the opcode, one for each operand.
// r: register slot (negative), k: constant index, i: signed integer,
// j: jump (two units, relative to the end of the instruction).
#define OP_Halt          0
#define OP_LdaUndefined  1
#define OP_LdaNull       2
#define OP_LdaTrue       3
#define OP_LdaFalse      4
#define OP_LdaSmi        5   // i
#define OP_LdaConst      6   // k
#define OP_Ldar          7   // r
#define OP_Star          8   // r
#define OP_Mov           9   // r from, r to
#define OP_LdaGlobal     10  // u32 slot
#define OP_StaGlobal     11  // u32 slot
#define OP_LdaLate       12  // k reference record
#define OP_StaLate       13  // k reference record
#define OP_Add           14  // r: acc = r + acc
#define OP_Sub           15
#define OP_Mul           16
#define OP_Div           17
#define OP_Mod           18
#define OP_BitOr         19
#define OP_BitAnd        20
#define OP_BitXor        21
#define OP_Shl           22
#define OP_Sar           23
#define OP_Shr           24
#define OP_TestLt        25  // r: acc = r < acc
#define OP_TestGt        26
#define OP_TestLe        27
#define OP_TestGe        28
#define OP_TestEq        29
#define OP_TestNe        30
#define OP_TestSeq       31
#define OP_TestSne       32
#define OP_Binary        33  // r, i token: generic operator
#define OP_Inc           34
#define OP_Dec           35
#define OP_Neg           36
#define OP_Not           37
#define OP_Unary         38  // i token, 43 for +x and 126 for ~x
#define OP_ToNumeric     39
#define OP_Jmp           40  // j
#define OP_JmpIfTrue     41  // j
#define OP_JmpIfFalse    42  // j
#define OP_JmpLoop       43  // j
#define OP_Call          44  // r callee frame, i argc
#define OP_Return        45
#define OP_Undefs        46  // r first, i count
#define OP_Closure       47  // descriptor pointer
#define OP_LdaContext    48  // i depth, i slot
#define OP_StaContext    49  // i depth, i slot
#define OP_PushContext   50  // i slots
#define OP_GetNamed      51  // r object, k key: a name or a well-known symbol
#define OP_SetNamed      52  // r object, k key
#define OP_GetKeyed      53  // r object, key in acc
#define OP_SetKeyed      54  // r object, r key
#define OP_New           55  // r callee frame as for Call, i argc, 8 bytes descriptor; NewResult follows
#define OP_Array         56  // r first element, i count
#define OP_Object        57
#define OP_DefineNamed   58  // r object, k key
// Quickened forms. The site's cache follows the operands in the code.
#define OP_GetNamedOwn 59
#define OP_GetNamedProto 60
#define OP_SetNamedOwn 61
#define OP_SetNamedAdd 62
#define OP_ForIn         63  // r record, j exit: acc = next key of the for-in record
// Offsets in the record. The source is the raw layout of the object while that lends its
// key list, then the object itself for a list of its own keys, or null for a list with
// the keys of its prototypes too.
#define FORIN_CURSOR 0
#define FORIN_END    8
#define FORIN_OBJECT 16
#define FORIN_SOURCE 24
#define FORIN_LISTED 1   // bit of a kind word in FORIN_SOURCE, see Lfor_in_listed
#define OP_JmpIfNotSmi   64  // i, j: jump unless acc is the number i
#define OP_JitResume     65  // continue in the machine code after this word
// Generic forms of sites that saw a value that is not a number.
#define OP_AddAny        66
#define OP_SubAny        67
#define OP_MulAny        68
#define OP_DivAny        69
#define OP_TestLtAny     70
#define OP_TestGtAny     71
#define OP_TestLeAny     72
#define OP_TestGeAny     73
#define OP_TestEqAny     74
#define OP_TestNeAny     75
#define OP_TestSeqAny    76
#define OP_TestSneAny    77
#define OP_RegExp        78  // k compiled pattern
#define OP_DefineOwn     79  // r object, k key, i Own operator
#define OP_CreateArguments 80 // i context slots, i mapped parameters
#define OP_SetNamedStrict 81 // r object, k key
#define OP_SetKeyedStrict 82 // r object, r key
#define OP_GetNamedChain 83  // like GetNamed: a data property of a prototype
#define OP_GetNamedPoly 84   // like GetNamed: up to four kinds of receiver
#define OP_GetNamedMega 85   // like GetNamed: too many kinds of receiver to cache
#define OP_GetArrayLength 86 // like GetNamed: the length of an array
#define OP_GetNamedOutline 87 // like GetNamedOwn: the field is in the value vector
#define OP_GetNamedSame 88   // like GetNamed: an own property of one dictionary or function
#define OP_NewObject 89      // k: an object of the constant shape kind
#define OP_InitField 90      // r off: store ACC in a field of a new object
#define OP_GetNamedArray 91   // like GetNamed: a property that an array without own properties inherits
#define OP_GetNamedOne 92     // like GetNamed: a property that one dictionary or function inherits
#define OP_GetNamedFn 93      // like GetNamed: a property that functions with only their first own properties inherit
#define OP_CallEval   94     // r frame, argc (-1 for spread in acc), k snapshot, call site word
#define OP_EvalVar    95     // i mode, k record, j: a name in eval objects, else the next op
#define OP_SetNamedOutline 96 // like SetNamed: a field in the value vector
#define OP_BitOrAny 97        // the bit operations after an operand that was no number
#define OP_BitAndAny 98
#define OP_BitXorAny 99
#define OP_ShlAny 100
#define OP_SarAny 101
#define OP_ShrAny 102
#define OP_GetTyped 103        // 9 forms of GetKeyed, one per element kind of a typed array
#define OP_SetTyped 112        // 9 forms of SetKeyed
#define OP_NewResult 121       // r frame of the New before it: an object in acc stays, else its this
#define OP_InstanceOf 122      // r value, constructor in acc; cache of 24 bytes at 8
#define IC_INSTANCE 32
// CopyFields: the last five fields are a cache entry. COPY_MORE entries start
// at the same offsets.
#define COPY_NAMES  0    // the names that a literal adds or that a pattern has read
#define COPY_FLAGS  2    // COPY_REST or twice the number of computed keys
#define COPY_SIZE   4    // bytes of the result
#define COPY_SOURCE 8    // layout of the source
#define COPY_MASK   16   // one bit per slot to copy
#define COPY_RESULT 24   // layout of the result, with the added names
#define COPY_MORE   32   // record of further source layouts or 0
#define IC_COPY     40
#define COPY_REST   1
#define COPY_ENTRY_SHIFT 5
#define COPY_HASH_BITS 3
#define COPY_MORE_BYTES (1 << (COPY_ENTRY_SHIFT + COPY_HASH_BITS))
#define OP_GetTypedField 123 // like GetNamed: typed array getter at 8, epoch at 4, prototype at 16
#define OP_GetNamedStr 124    // like GetNamedArray for a string: the guards start at String.prototype
#define OP_GetNamedKind 125   // like GetNamedFn for an object of one built-in kind with the own properties it was made with, or with none
#define OP_SetNamedPoly 126   // like SetNamed: up to four kinds of receiver with own fields
#define OP_Forward 127        // call acc on FRAME_ARGS with this and the incoming arguments
#define OP_Argument 128       // 0 for arguments.length, i+1 for arguments[i]
#define OP_CloneArray 129     // k payload of a constant array literal
#define OP_DefineKeyed 130    // r object, r key, i Own operator
#define OP_KeyPrimitive 131   // r receiver, convert a computed key once
#define OP_SpreadAppend 132   // r array, append the iterable in acc
#define OP_SpreadCall 133     // r callee, r receiver, argument array in acc
#define OP_SpreadNew 134      // r callee, argument array in acc
#define OP_NewTarget 135
#define OP_TailEval 136       // like CallEval, tail call if not the intrinsic
#define OP_SpreadTail 137     // like SpreadCall in strict tail position
#define OP_With 138           // require the with object in acc
#define OP_IterOpen 139       // r iterator record, iterable in acc
#define OP_IterNext 140       // r record, j: next value in acc, or jump with false at the end or with
                              // a next method that the code has to call itself
// Offsets from an IterNext to the operands of the jump to the body and of the
// jump at its end, and to the cache of the call, see Lgen_iterator_step.
#define STEP_JUMP        10
#define STEP_END         16
#define STEP_CODE        (STEP_END+JMPIF_SIZE)
#define STEP_CALL        (STEP_CODE+18)
#define OP_IterClose 141      // r record, finally token in acc
#define OP_RequireObject 142  // reject a nullish pattern source
#define OP_BindNext 143       // r iterator record, undefined once exhausted
#define OP_BindSkip 144       // r iterator record, advance without reading value
#define OP_BindRest 145       // r iterator record, collect remaining elements
#define OP_CopyRest 146       // r source and excluded keys
#define OP_TDZ 147            // reject an uninitialized lexical binding
#define OP_RestArgs 148       // r first extra argument, array in acc
#define OP_ClassStart 149     // constructor in acc, returns its fixed prototype
#define OP_ClassMember 150    // r constructor and prototype, r key, i kind, method in acc
#define OP_ClassFinish 151    // r constructor whose static fields run with this = acc
#define OP_JmpIfPresent 152   // neither null nor undefined
#define OP_JmpIfNullish 153
#define OP_SuperRead 154      // key in acc
#define OP_SuperPrepare 155   // constructor frame in acc, load superclass
#define OP_SuperCall 156      // r superclass, r-1 constructor frame, arguments array in acc
#define OP_GenStart 157       // suspend after binding the parameters, i registers in use
#define OP_GenYield 158       // next jumps past the return path
#define OP_GenDelegate 159    // r iterator, same completion paths
#define OP_SuperRef 160       // r base/key pair, i read before assignment
#define OP_SuperSet 161       // r base/key pair, i strict
#define OP_AsyncYield 162     // deliver the awaited value to an async generator request
#define OP_PrivateBrand 163   // fresh private symbol for the name in acc
#define OP_AsyncOpen 164      // r iterator
#define OP_AsyncNext 165      // r iterator, suspend until the step settles
#define OP_AsyncValue 166     // r iterator, jump on exhaustion
#define OP_AsyncClose 167     // r iterator, suspend if return exists
#define OP_AsyncClosed 168    // r iterator, validate the awaited result

#define OP_Import 169         // r specifier, k referrer and phase, options in acc
#define OP_Indirect 170       // read a live import or module meta slot
#define OP_ResetIteration 171 // slot (top bit copies old value), context size to clone
#define OP_LdaCell 172        // depth and iteration slot
#define OP_StaCell 173
#define OP_ResourceOpen 174   // r stack
#define OP_ResourceUse 175    // r stack, async flag, value in acc
#define OP_ResourceClose 176  // r stack, r pending exception, completion token in acc
#define OP_DerivedThis 177    // load this from a captured constructor frame
#define OP_WrapArray 178      // u32 nesting depth, innermost value in acc
#define OP_SaveArgs 179       // retain incoming arguments, i local count on ARM64
#define OP_ArgLength 180
#define OP_ArgAt 181          // index in acc

#define OP_LdaWide 182        // u32 constant index

#define OP_Wide 183           // u32 operand for the next instruction: a constant index, whose k is
                             // WIDE_OPERAND, a register or a slot. A second operand then has 32 bits.

#define OP_IsNumber 184       // typeof acc == "number"
#define OP_JmpArrays 185      // j: jump if no script changed how arrays iterate
#define OP_GetPrivate 186     // r object, u16 offset in its private record, name in acc
#define OP_SetPrivate 187     // r object, r name, u16 offset
#define OP_HasPrivate 188     // r name, object in acc
#define OP_Debug 189          // u32 site: start of a statement in debug code

// Super in functions whose this no arrow function or eval captures. Before
// super() binds it, FRAME_THIS holds no object: undefined, or new.target
// without its tag if FRAME_CALLER is no dispatch frame.
#define OP_SuperBase 190      // i SUPER_*: the prototype of the home object or of the callee
#define OP_SuperNew 191       // r callee frame as for Call, i argc, 8 bytes descriptor; BindThis follows
#define OP_SuperForward 192   // like SuperNew with the parent class in acc and all incoming arguments
#define OP_BindThis 193       // r frame of the call before it: select its result like NewResult, bind this
#define OP_CheckThis 194      // throw unless acc is an object
#define OP_ClassFields 195    // acc = the only field initializer, or run all of them for undefined
#define SUPER_METHOD 0        // home object of a method
#define SUPER_CLASS  1        // home object of a constructor
#define SUPER_PARENT 2        // parent class of a constructor
#define IC_SUPER    12
#define OP_IsType 196         // u16 TYPE_*: typeof acc == that name
#define OP_JmpFused 197       // j: jump if no class of this fused code got another parent
// A context of an inlined function is a raw pointer in a register.
#define OP_NewContext 198     // k raw parent, i slots: make a context, or load the parent itself for no slots
#define OP_LdaIn 199          // r context, i slot
#define OP_StaIn 200          // r context, i slot
#define OP_ClosureIn 201      // r context, function descriptor
#ifdef __aarch64__
#define OP_ApplyArgs 202      // r receiver, resolved method in acc
#define OP_LocalClosure 203   // function descriptor
#define OP_LdaOuter 204       // k closure, i depth, i slot: LdaContext from the context of another closure
#define OP_StaOuter 205
#define OP_UNOPTIMIZED 206    // the following ones never become nodes of the optimizer
#define IC_SETTER   12        // the cache is the address of a record
#define SETTER_BASE  0        // object
#define SETTER_EPOCH 8        // MEMBER_EPOCH
#define SETTER_SLOT  16       // property, or 0 if the last lookup found no setter to call
#define SETTER_SIZE  24
#else
#define OP_UNOPTIMIZED 202
#define SETTER_BASE  4        // the record is in the code
#define SETTER_EPOCH 12
#define SETTER_SLOT  20
#define IC_SETTER    28
#endif
#define OP_SuperSetter (OP_UNOPTIMIZED)     // r object where the lookup starts, k key, cache: acc = the setter
                              // to call with acc, or write acc to the property of this for undefined
#define OP_SuperSpread (OP_UNOPTIMIZED+1)   // like SuperNew with an argument array in acc
#define OP_DefinePrivate (OP_UNOPTIMIZED+2) // k name, i offset, i size of the record: give this a private field
                              // in fused code
#define OP_SpreadGuard (OP_UNOPTIMIZED+3)   // acc = array spread runs a script; then the callee is no longer fused
#define OP_Require (OP_UNOPTIMIZED+4)       // i REQUIRE_*: throw a TypeError unless acc is one
#define REQUIRE_OBJECT   0
#define REQUIRE_CALLABLE 1
#define REQUIRE_RESULT   2    // object from an iterator
#define OP_Suppress (OP_UNOPTIMIZED+5)      // r value, r completion token: error in acc, wrapped if the token is a throw
#define OP_Concat (OP_UNOPTIMIZED+6)        // r first, i count: acc = joined text of primitives
#define OP_Append (OP_UNOPTIMIZED+7)        // the same, but only this instruction can still read the first one
#ifdef __aarch64__
#define OP_CopyFields (OP_UNOPTIMIZED+8)    // k names, i flags, cache: object spread or rest of acc
#define OP_GetText (OP_UNOPTIMIZED+9)      // GetKeyed that saw a string
#define OP_ForInOpen (OP_UNOPTIMIZED+10)
#else
// A parameter of a sloppy function that starts with SaveArgs and reads
// arguments[i]. It is in its register and in the saved arguments, or in the
// environment of an arguments object.
#define OP_LdaArg (OP_UNOPTIMIZED+8)        // r parameter
#define OP_StaArg (OP_UNOPTIMIZED+9)
#define OP_ForInOpen (OP_UNOPTIMIZED+10)
#endif
#define OP_COUNT (OP_ForInOpen+1)           // OP_ForInOpen: r record, enumerate the keys of acc

// Results of typeof, in the order of Ltype_names.
#define TYPE_UNDEFINED 0
#define TYPE_OBJECT    1
#define TYPE_BOOLEAN   2
#define TYPE_NUMBER    3
#define TYPE_STRING    4
#define TYPE_FUNCTION  5
#define TYPE_SYMBOL    6
#define TYPE_BIGINT    7
#define TYPE_COUNT     8
#define TEXT_ROW_SHIFT 5

#ifdef __ASSEMBLER__
// Runtime tags and built-in IDs.
#define Name TOK_NAME
#define Let 131
#define Const 132
#define Var 133
#define Function 140
#define Return 141
#define Throw 142
#define Typeof 149
#define Void 150
#define Inc TOK_INC
#define Dec TOK_DEC
#define Equal TOK_EQ
#define Unequal TOK_NE
#define StrictEq TOK_SEQ
#define StrictNe TOK_SNE
#define LessEq TOK_LE
#define MoreEq TOK_GE
#define Power TOK_POW
#define LeftShift TOK_SHL
#define RightShift TOK_SAR
#define UnsignedShift TOK_SHR
#define Print 172
#define Assert 173
#define Same 174
#define NotSame 175
#define Is 176
#define Abs 177
#define Sqrt 178
#define Floor 179
#define Ceil 180
#define Trunc 181
#define Round 182
#define Sin 183
#define Cos 184
#define Log 185
#define Exp 186
#define ToNumber 187
#define ToString 188
#define ToBool 189
#define IsNaN 190
#define IsFinite 191
#define Pow 192
#define Min 193
#define Max 194
#define At 195
#define New 198
#define GlobalNaN 200
#define GlobalFinite 201
#define Box 208
#define Object 209
#define NewTarget 212

#define One 0x3ff0000000000000
#define MinusOne 0xbff0000000000000
#define Inf 0x7ff0000000000000
#define GlobalThis 215
#define StringBox 216  // string wrapper whose own properties are not created yet
#define InstanceOf 218
#define Throws 219
#define RefErr 221
#define SyntaxErr 223
#define EvalErr 224
#define UriErr 225
#define Construct 171
#define SymbolFn 226
#define Primitive 227
#define Define 228
#define Wrap 229
#define Eval 230
#define Big 231
#define NativeString 232
#define NativeValue 233
#define NativePush 234
#define NativeJoin 235
#define DateNow 620
#define DateParse 621
#define DateUTC 622
#define DateGet 623
#define DateWeekday 637
#define DateOffset 639
#define DateSet 640
#define DateSetTime 654
#define DateGetYear 655
#define DateSetYear 656
#define DateISO 657
#define DateRFC 658
#define DateDayString 659
#define DateTimeString 660
#define DateLocale 661
#define DateJSON 664
#define DatePrimitive 665
#define DateInstant 666
#define DateLocalString 667
#define DateLast 669
#define UriEncode 670
#define UriEncodePart 671
#define UriDecode 672
#define UriDecodePart 673
#define UriEscape 674
#define UriUnescape 675
#define ErrorIs 676
#define ErrorString 677
#define ErrorStackGet 678
#define ErrorStackSet 679
#define BytesFromHex 680
#define BytesFrom64 681
#define BytesSetHex 682
#define BytesSet64 683
#define BytesToHex 684
#define BytesTo64 685
#define Delete 237
#define ArrayCtor 238
#define ArrayIs 247
#define ArrayOf 249
#define ToNumeric 240
#define MathBase 512
#define Fround 534
#define Sign 535
#define Clz32 536
#define Atan2 537
#define Imul 538
#define Hypot 539
#define IsInteger 564
#define IsSafeInteger 565
#define ParseFloat 566
#define ParseInt 567
#define InOp 241
#define ObjectProto 242
#define NativeOwn 243
#define NativeEnumerable 244
#define NativeCall 245
#define NativeProto 246
#define Template 250
#define FromChar 251
#define FromPoint 252
#define GetProto 544
#define IsExtensible 545
#define Prevent 546
#define Seal 547
#define Freeze 548
#define IsSealed 549
#define IsFrozen 550
#define Keys 551
#define OwnNames 552
#define OwnSymbols 553
#define Create 554
#define SetProto 555
#define Descriptor 556
#define HasOwn 557
#define DefineMany 558
#define Enumerable 559
#define OwnData 561
#define OwnGet 562
#define OwnSet 563
#define OwnNamed 570
#define OwnProto 571
#define ArrayProto 568
#define StringProto 569
// Copies of array methods for callbacks, see array_hosted.
#define HOSTED_ROWS 32    // see HOSTED_ROW_KEY
#define HOSTED_ROW_KEY  0     // descriptor of the callback + method
#define HOSTED_ROW_COPY 8     // function or count
#define HOSTED_ROW_USED 16    // nonzero after a call since the last mark
#define HOSTED_ROW_SHIFT 5    // log2 of the bytes of a row
#define HOSTED_ROOM 16        // ARM64: most elements that an empty result has room for
#define ArrayMethods 640
#define StringMethods 704
#define STRING_METHOD_charAt 0
#define STRING_METHOD_charCodeAt 1
// Linvoke_builtin_one knows this number.
#define STRING_METHOD_codePointAt 2
#define STRING_METHOD_at 3
#define STRING_METHOD_slice 4
#define STRING_METHOD_substring 5
#define STRING_METHOD_substr 6
#define STRING_METHOD_repeat 7
#define STRING_METHOD_indexOf 8
#define STRING_METHOD_lastIndexOf 9
#define STRING_METHOD_startsWith 10
#define STRING_METHOD_endsWith 11
#define STRING_METHOD_includes 12
#define STRING_METHOD_trim 13
#define STRING_METHOD_trimStart 14
#define STRING_METHOD_trimEnd 15
#define STRING_METHOD_concat 16
#define STRING_METHOD_isWellFormed 17
#define STRING_METHOD_toWellFormed 18
#define STRING_METHOD_toString 19
#define STRING_METHOD_valueOf 20
#define STRING_METHOD_padStart 21
#define STRING_METHOD_padEnd 22
#define STRING_METHOD_split 23
#define STRING_METHOD_match 24
#define STRING_METHOD_search 25
#define STRING_METHOD_replace 26
#define STRING_METHOD_replaceAll 27
#define STRING_METHOD_toLower 28
#define STRING_METHOD_toUpper 29
#define STRING_METHOD_toLocaleLower 30
#define STRING_METHOD_toLocaleUpper 31
#define STRING_METHOD_localeCompare 32
#define STRING_METHOD_matchAll 33
#define STRING_METHOD_normalize 34
#define STRING_METHOD_html 35
#define NativeRef 1024
#define ARRAY_METHOD_push 640
#define ARRAY_METHOD_join 641
#define ARRAY_METHOD_pop 642
#define ARRAY_METHOD_shift 643
#define ARRAY_METHOD_unshift 644
#define ARRAY_METHOD_reverse 645
#define ARRAY_METHOD_slice 646
#define ARRAY_METHOD_fill 647
#define ARRAY_METHOD_copyWithin 648
#define ARRAY_METHOD_at 649
#define ARRAY_METHOD_includes 650
#define ARRAY_METHOD_indexOf 651
#define ARRAY_METHOD_lastIndexOf 652
#define ARRAY_METHOD_map 653
#define ARRAY_METHOD_filter 654
#define ARRAY_METHOD_some 655
#define ARRAY_METHOD_every 656
#define ARRAY_METHOD_forEach 657
#define ARRAY_METHOD_reduce 658
#define ARRAY_METHOD_reduceRight 659
#define ARRAY_METHOD_find 660
#define ARRAY_METHOD_findIndex 661
#define ARRAY_METHOD_findLast 662
#define ARRAY_METHOD_findLastIndex 663
#define ARRAY_METHOD_concat 664
#define ARRAY_METHOD_splice 665
#define ARRAY_METHOD_toReversed 666
#define ARRAY_METHOD_with 667
#define ARRAY_METHOD_flatMap 668
#define ARRAY_METHOD_flat 669
#define ARRAY_METHOD_toSpliced 670
#define ARRAY_METHOD_sort 671
#define ARRAY_METHOD_toSorted 672
#define ARRAY_METHOD_toString 673
#define ARRAY_METHOD_locale 677
#define TmDate 2048
#define TmTime 2176
#define TmDateTime 2304
#define TmYearMonth 2432
#define TmMonthDay 2560
#define TmDuration 2688
#define TmInstantCtor 2816
#define TmZoned 2944
#define TmNow 3072
#define TmEnd 3200
#define IntlLocale 3200
#define IntlCollator 3264
#define IntlDateTime 3328
#define IntlDisplay 3392
#define IntlDuration 3456
#define IntlList 3520
#define IntlNumber 3584
#define IntlPlural 3648
#define IntlRelative 3712
#define IntlSegmenter 3776
#define IntlNamespace 3968
#define IntlCanonical 3969
#define IntlValues 3970
#define IntlEnd 4032
#define HostRealm 4032
#define HostScript 4033
#define HostDDA 4034
#define HostGC 4035
#define SetTimeout 4036
#define SetInterval 4037
#define ClearTimeout 4038
#define ClearInterval 4039
#define QueueMicrotask 4040
#define AsyncOp 4041
#define PerformanceNow 4042
#define StructuredClone 4043
#define DomException 4044
#define DomName 4045
#define DomMessage 4046
#define DomCode 4047
#ifdef LJS_TEST262
#define AgentStart 4048
#define AgentBroadcast 4049
#define AgentReceive 4050
#define AgentReport 4051
#define AgentGet 4052
#define AgentLeaving 4053
#define AgentSleep 4054
#define AgentClock 4055
#endif
#define HostCall 4056
#define HostContext 4057
#define HostIsProxy 4058
#define HostStack 4059
#define StackGet 4060  // of the own stack of an error, see stack.inc
#define StackSet 4061
#define HostClone 4062
#define HostDecode 4063
#define HostEncode 4064
#define HostWatchRef 4065
#define HostLast StackSet
#define NATIVE_COUNT (HostWatchRef + 1)
// Flags of a built-in function in native_table.
#define KEEP_THIS 1  // reads the units of a rope receiver, or flattens it
#define KEEP_ARGS 2  // the same for the arguments
#define TAIL_CALL 4  // its target replaces its frame
#define NativeBind 768
#define NativeApply 769
#define NativeObjectText 770
#define NativeSymbolFor 771
#define NativeSymbolKey 772
#define NativeSymbolText 773
#define NativeSymbolValue 774
#define NativeSymbolPrimitive 775
#define NativeDescription 776
#define NativeNumberValue 777
#define NativeBoolValue 778
#define NativeBigValue 779
#define NativeNumberText 780
#define NativeBoolText 781
#define NativeBigText 782
#define NativeNext 783
#define NativeReturn 784
#define NativeThrow 785
#define NativeIterator 786
#define NativeTypeThrow 787
#define AggregateCtor 466
#define CollectionMethods 800
#define CollectionNext 864
#define CollectionSpecies 865
#define ObjectGroupBy 866
#define MapGroupBy 867
#define NativeDeref 868
#define NativeDateText 869
#define NativeDateValue 870
#define NativeDateTime 871
#define PromiseThen 872
#define PromiseCatch 873
#define PromiseResolve 874
#define PromiseReject 875
#define PromiseResolvers 876
#define AsyncNext 877
#define AsyncReturn 878
#define AsyncThrow 879
#define PromiseAll 880
#define PromiseAllSettled 881
#define PromiseAny 882
#define PromiseRace 883
#define PromiseTry 884
#define PromiseFinally 885
#define PromiseAllKeyed 886
#define PromiseAllSettledKeyed 887
#define MathObject 272
#define IteratorSymbol 0x10001
#define WELL_KNOWN 15 // number of symbols from there
#define ToStringTagSymbol 0x10002
#define FunctionProto 255
#define Do 259
#define RefApply 592
#define RefConstruct 593
#define RefDefine 594
#define RefDelete 595
#define RefGet 596
#define RefDescriptor 597
#define RefGetProto 598
#define RefHas 599
#define RefExtensible 600
#define RefKeys 601
#define RefPrevent 602
#define RefSet 603
#define RefSetProto 604
#define ReflectObj 611

#define ProxyRevocable 274
#define Uint8View 577
#define ModuleMarker 0x5b1
#define DeferredMarker 0x5b2
#define WasmGcMarker 0x5b3
#define BigIntView 574
#define BigUintView 575
#define TypedBase 586
#define TypedOf 587
#define TypedFrom 588
#define BufferView 589
#define TypedSet 590
#define TypedSubarray 591
#define TypedMethods 320
#define ArrayValues 674
#define ArrayKeys 675
#define ArrayEntries 676
#define ArrayNext 358
#define TypedTag 359
#define TypedLocale 360
#define ArrayFrom 365
#define IteratorCtor 470
#define IterFrom 471
#define IterMap 472
#define IterFilter 473
#define IterTake 474
#define IterDrop 475
#define IterFlatMap 476
#define IterReduce 477
#define IterToArray 478
#define IterForEach 479
#define IterSome 480
#define IterEvery 481
#define IterFind 482
#define IterNext 483
#define IterReturn 484
#define IterWrapNext 485
#define IterWrapReturn 486
#define IterStringNext 487
#define IterString 488
#define IterConcat 489
#define IterJoin 490
#define IterIncludes 491
#define IterChunks 492
#define IterWindows 493
#define IterCtorGetter 494
#define IterCtorSetter 495
#define IterTagGetter 496
#define IterTagSetter 497
#define IterZip 498
#define IterZipKeyed 499
#define IterDispose 500
#define ObjectAssign 501
#define ObjectValues 502
#define ObjectEntries 503
#define ObjectFromEntries 504
#define ObjectDescriptors 505
#define JsonParse 506
#define JsonStringify 507
#define JsonRaw 508
#define JsonIsRaw 509
#define DisposableCtor 1800
#define AsyncDisposableCtor 1801
#define SuppressedCtor 1802
#define DisposeUse 1803
#define DisposeAdopt 1804
#define DisposeDefer 1805
#define DisposeMove 1806
#define DisposeNow 1807
#define DisposeState 1808
#define AsyncDisposeUse 1809
#define AsyncDisposeAdopt 1810
#define AsyncDisposeDefer 1811
#define AsyncDisposeMove 1812
#define AsyncDisposeNow 1813
#define AsyncDisposeState 1814
#define ArrayFromAsync 1815
#define BufferImmutable 1816
#define BufferSliceImmutable 1817
#define BufferTransferImmutable 1818
#define NativeNumberLocale 1819
#define NativeBigLocale 1820
#define NativeObjectLocale 1821
#define LegacyGetProto 1822
#define LegacySetProto 1823
#define LegacyDefGetter 1824
#define LegacyDefSetter 1825
#define LegacyGetGetter 1826
#define LegacyGetSetter 1827
#define NumberFixed 1828
#define NumberExponential 1829
#define NumberPrecision 1830
#define MathRandom 1831
#define GenFnCtor 1832
#define AsyncFnCtor 1833
#define AsyncGenFnCtor 1834
#define NativeHasInstance 1835
#define FinalCtor 828
#define FinalRegister 1837
#define FinalUnregister 1838
#define FnPrototype 1840
#define ShadowCtor 815
#define ShadowEvaluate 1841
#define ShadowImport 1842
#define ShadowSyntax 1843
#define BigIntN 1844
#define BigUintN 1845
#define MathHalf 1846
#define MathSum 1847
#define AsyncIterSelf 1848
#define AsyncIterDispose 1849
#define AbstractModuleCtor 1850
#define AbstractModuleTag 1851
#define SyncIteratorStep 1836
#define WasmInstance 1854
#define WasmTable 1856
#define WasmGlobal 1857
#define WasmTag 1858
#define WasmException 1859
#define WasmCompileError 1860
#define WasmLinkError 1861
#define WasmRuntimeError 1862
#define WasmValidate 1863
#define WasmCompile 1864
#define WasmInstantiate 1865
#define WasmModuleImports 1866
#define WasmModuleExports 1867
#define WasmCustomSections 1868
#define WasmBuffer 1869
#define WasmGrow 1870
#define WasmFixedBuffer 1871
#define WasmResizableBuffer 1872
#define WasmTableLength 1873
#define WasmTableGrow 1874
#define WasmTableGet 1875
#define WasmTableSet 1876
#define WasmGlobalGet 1877
#define WasmGlobalSet 1878
#define WasmGlobalValue 1879
#define WasmExceptionIs 1880
#define WasmExceptionArg 1881
#define WasmExports 1882
#define WasmNamespace 1883
#define OwnSpread 621
#define ViewMethods 366
#define BufferMethods 392
#define AtomicAdd 406
#define AtomicSub 407
#define AtomicAnd 408
#define AtomicOr 409
#define AtomicXor 410
#define AtomicExchange 411
#define AtomicCompare 412
#define AtomicLoad 413
#define AtomicStore 414
#define AtomicLockFree 415
#define AtomicNotify 416
#define AtomicWait 417
#define AtomicWaitAsync 418
#define AtomicPause 419

#define PrivateBase 2
// The cell of the name of a private instance method. An instance holds the
// table of all methods of its class under the brand.
#define SYMBOL_BRAND 16
#define SYMBOL_METHOD 24  // offset of the entry in the table
#define SYMBOL_KEY 24     // key of another symbol in layouts, or 0
// A table has its used and its full size, then an entry per name with the
// value, flags and setter of a property.
#define METHODS_USED 0
#define METHODS_SIZE 8
#define METHODS_FIRST 16
#define METHOD_ENTRY 24
#define RegExpExec 420
#define RegExpTest 421
#define RegExpText 422
#define RegExpSource 423
#define RegExpFlags 424
#define RegExpFirstFlag 425
#define RegExpMatch 433
#define RegExpSearch 434
#define RegExpSplit 435
#define RegExpReplace 436
#define RegExpCompile 439
#define RegExpAll 440
#define RegExpNext 441
#define RegExpInput 443
#define StringRaw 457
#endif
