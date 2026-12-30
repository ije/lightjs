# LightJS

LightJS is a JavaScript(es2025) and WebAssembly runtime with JIT for ARM64 and x64. Aim for V8/JSC speed,
low memory usage, a library under 2 MB and no third-party runtime dependencies.

## Code

- Redesign freely. Improve algorithms and architecture first. Avoid tricks.
- Use assembly for the compiler, runtime and JIT, C for the public API,
  mappings, I/O and threads, and Node.js for scripts and tests.
- Keep sources directly in `src/` without symlinks. Only CPU-specific
  files use `_arm64` or `_x64`. Use two spaces and inline one-off logic.
- Keep functions small. Use meaningful labels, named constants and consistent
  calling conventions. Give core routines an `In` / `Out` / `Clobbers` /
  `Preserves` contract and check it on both CPUs. Limit other comments.
- Check C and assembly for `engine.h` changes. Use `host.c` for JIT protection.
  Sync the API with `include/lightjs.h`. Edit `README.md` only on request.

## Reading the assembly

Start in `src/`. Clang assembles two roots, `engine.S` for JS and
`wasm_engine.S` for Wasm. Follow `#include` for assembly order.
Below, short names omit `.inc` (shared) or `_arm64.inc` / `_x64.inc`.
Find a definition directly with `rg -n '^Lcompile_script:' src`.

- `asm_arm64.inc` and `asm_x64.inc` map registers and instructions. `js_macros`
  defines shared helpers. `S` holds script state. `entry` / `leave` save and
  restore `R`. Check flags on both CPUs, especially after `plus` and `jz`.
- Parser registers are `P` source, `K` token and `J` arena cursor. Bytecode
  generation writes through `J`. In the interpreter `K` is the frame, `J` the
  PC and `R` the accumulator. ARM64 calls the last two `PC` and `ACC`.
- Label prefixes follow the files: `Llex_`, `Lparse_`, `Lcompile_`, `Lgen_`,
  `Linterp_`, `Ljit_`, `Lopt_`, `Lregexp_`, `Lintl_`, `Ltemporal_`. Macros use
  the same prefix without `L`. The two CPUs can share a name.
- On Windows `win32.c` replaces POSIX. Pages are committed by an exception handler, which
  overwrites memory below sp. The stack is committed first. On x64 mark each C function that
  assembly calls, or that calls it, with `ENGINE_ABI`, and add calls of libc to `asm_x64.inc`.
  Write `Tag>>48&65535`, as `>>` keeps the sign there.
- `Lthrow_*` and `Lraise` never return. Branch to `Lreturn_*` only with an
  `entry` frame open.
- Core routines list `In`, `Out`, `Clobbers` and `Preserves`. The conventions
  are at the top of `js_macros`.

## Follow a script

| Stage | Files and entry points |
|---|---|
| Compile | `host.c` → `js_compile` → `compile` at `Lcompile_functions`. A nested function waits for its first call: `Lgen_lazy` writes a descriptor with the entry `Lcompile_lazy_entry`, and calls branch to `Lcompile_lazy`, which parses the function again between the scopes that `NAMES_*` and `ENCLOSING_*` describe. What only compiled functions need is in the header before their constants (`CODE_HDR_*`), so that the descriptor of a waiting function stays small. `skeleton` lists these functions, so that the parser skips those inside. `ljs_skeleton` gives this list to the host, and `ljs_eval_code` runs a text in place with it. Raise `SKELETON_VERSION` when a skeleton changes, also through the parser: `make api` fails then. See `compile_eval` for code of evals and hosts. |
| Parse | `Lparse_program` in `parser_statements` calls `Llex_next` in `parser_lexer`. See `parser_scope` for names, `parser_control` and `parser_pattern` for statements, and `parser_module` for imports and exports. |
| Emit | `Lgen_functions` in `gen_function` → `gen_statements` / `gen_expr`. `gen_control` handles finally and exception ranges. A literal operand of an equality test moves to the right, where the tiers look for it, and the parser folds the signs of literals (`void 0`, `!0`, `-1`). |
| Run | `host.c` → `js_run` → `Linterp_main` in `interp`. `Linterp_caught` selects a handler. Both CPUs include `interp_{context,class,eval}.inc`. |
| Host API | `embed.c` runs the entries of a started script on the engine stack. `embed.inc` has the stack switch (`js_switch`), the protected entry (`js_enter`) and the engine calls (`js_op_*`). `Lhost_call` runs the callback of the host on its stack with a paired call (`js_outside`), where a nested entry starts below the frame that calls. Without a callback, or if that wants to answer later, it suspends. `ljs_interrupt` sets `INTERRUPT` in all realms. Loops and calls test it (`interrupted`, `Ljit_poll`, `jit_poll`) and unwind from `Linterrupted`. On ARM64, calls in machine code test only `CALL_LIMIT`, the end of the stack, which an interrupt moves out of reach (`js_limit_calls`). |
| Debugger | `Lparse_site` adds a record before each statement of debug code and codegen emits `OP_Debug` for it. `interp_debug.inc` calls `debug.c`, which has the sources, frames, breakpoints and steps. `embed.c` suspends the script (`js_host_pause`). Debug code has no lazy functions. Its variables stay in registers, and all in scope are live at `OP_Debug`. The JIT compiles `OP_Debug` to a check of `DEBUG_ARMED`, which leaves to the interpreter while the debugger can stop (`js_host_arm`). |
| Stacks of errors | `Lgen_place` writes a table of source places behind the bytecode. A new error saves pairs of a function and a pc (`Lerror_frame` in `stack`, `js_stack_capture` in `stack.c`). `js_stack_place` resolves them when something reads the stack. Machine code logs its places at compile time (`Ljit_place`, `Lfuse_position`). `js_vm_places` in `host.c` packs them, and `js_vm_locate` finds the functions of a return address. |
| Messages of errors | `exception_text` has the texts. A site branches to `Lthrow_NAME`, or `Lreject_NAME` in the parser, and the return address of that stub selects the text. `exception_message` prints it without calling user code. `js_stack_subject` in `stack.c` finds the source expression. |
| Profiles and heap snapshots | `inspect.c`. A thread stops the script thread and walks its frames with `js_walk`. A snapshot walks the cells of the pool after a collection. |
| JIT | `jit` generates baseline code. `opt` builds SSA, optimizes and emits code. `host.c` publishes it in `js_vm_publish` and reclaims it in `vm_sweep`. |

`engine.h` defines AST nodes (`AST_*`), opcodes (`OP_*`), caches (`IC_*`) and frames
(`FRAME_*`). `ops` defines operands and `Lop_length`. Search `interp_op GetNamed`
on ARM64 (128-byte slots) and `Linterp_op_GetNamed` on x64 (offset table).

## Follow the JIT

Both baseline JITs (`Ljit_*`) enter the optimizer at `Lopt_build`.
Follow `opt.inc` in include order. Some stages fall through to the next file.
`ssa` defines operations (`SSAOP_*`), nodes (`NODE_*`) and intervals
(`INTERVAL_*`). Node ids start at 1. Zero means no input.

| Shared stage | Where to start |
|---|---|
| Bytecode | `engine.h` and `ops` define the opcodes and operands. |
| SSA builder | `ssa_builder` at `Lopt_bytecode` → `Lssa_dispatch`. Handlers update the accumulator and slot map. `ssa_append` assigns node ids. |
| Optimizer | `ssa_optimize` at `Lopt_passes`. See `ssa_uses` for numeric requirements and `ssa_ascending` for unit-step loops. |
| Liveness | `ssa_liveness` at `Lopt_liveness`. Walk backward, drop unused results, fold operands and record last uses. |

The compiler arena holds `JIT_*` and `OPT_*` fields. Target files handle
region checks, exits and representation choices.

- ARM64 uses `CTX`. See `opt_region` for branches, `opt_ssa` for snapshots
  and `opt_forms` for representations. After liveness, `opt_schedule`
  rebuilds intervals in scheduled order. Follow `Lopt_regalloc` →
  `Lopt_emit` and `Lopt_exit`. For baseline branches, see `Ljit_arrive`
  in `jit_edges` and `Ljit_merge`.
- On ARM64 the caller puts the bottom of the new frame in x21, where the code of a function reads its registers.
  The runtime enters such code with `enter_code`.
- On ARM64 a miss of a named access reads the record of its site (`interp_site`) and the code stays. `Linterp_exit_any`
  counts misses and failed guards. A baseline has at most `BASE_VERSIONS` versions, and each needs eight times the misses
  of the one before. The last one (`FN_CHECKED`) leaves at no guess of types: `jit_checked` has its arithmetic.
  `OPT_TRIES` limits failed optimized code, and `FN_NO_OPT` stops a repeated attempt without new feedback.
- On ARM64 a getter runs in place (`opt_getters`), also for a receiver whose own properties all have symbols.
  `Lopt_value_now` guesses a captured callee or key from its current value, and a guard checks the guess.
  An `OP_LdaContext` with `CONTEXT_CELL_BIT` reads the binding of an iteration through its cell.
- x64 uses `R`. `opt_loop_build` records live slots. Liveness also runs
  `ssa_uses` after folding immediates. Allocation follows node order.
  Follow `Lopt_assign` → `Lopt_emit_guards` → `Lopt_ready` and `Lopt_bails`.
  In baseline code, `K` reads bytecode and `J` writes machine code.
  Inside `jit_template_begin` / `jit_template_end`, registers have their runtime meanings.
- x64 compiles code with objects and calls in `flow_*_x64.inc` (`Lflow_*`) when
  the numeric optimizer gives up. `Lflow_build` makes one forward pass. `V_*`
  records what is known about a value, `FR_*` an inlined function and `RC_*` a
  cached property. See `flow_join` for liveness and joins, `flow_fields` and
  `flow_calls` for guards and inlining, `flow_native` and `flow_each` for
  built-ins and their callbacks, `flow_super` for classes, and `Lflow_exit`
  for the way back to the interpreter. `Lflow_count` retires code whose
  guesses fail too often.
- On x64, `Lfield_other` and `Ladd_other` read the shared caches of `object_cache` when a site misses.
- `fuse.inc` copies the constructors of a class and its parents into one function
  after `FUSE_COUNT` constructions. `gen_super` compiles `super()` and
  the fields of classes that can't be fused. See `Lunfuse` for a new parent.

## Runtime

- Reads follow `runtime_index` → `object_lookup`. `Lfind_own` normalizes keys,
  `Lscan_own` searches one object and `Lfind_property` walks prototypes.
- Sites share two caches. The rows of `Lshape_find` tell where a layout keeps a field (`FIELD_*`), and
  `ADD_CACHE_OFFSET` has the next layout for an added one. The row for
  `Llent_keys` has the range of the keys of a layout, so that for-in on ARM64 starts without a walk while `FORIN_CLEAN`
  has the list head of `Object.prototype`. Layouts and compiled names never move or die, so these
  rows stay. `Lproperty_place` in `object_place` tells where a receiver gets a name from, also when no
  object has it (`PLACE_*`). Such a row holds the first two words of each object up to the holder. What these
  don't notice, like a deleted property, moves `PROPERTY_EPOCH`, but only if a row can depend on the object
  (`Lplace_changed`). After a mark, `Lplace_forget` drops the rows with dead cells and keeps the others.
  A row for a method gives its holder a descriptor list, as the optimizer inlines only methods with a descriptor.
  `Lkeyed_get` reads the field rows for `o[k]`, and `Lset_index_value` starts with the rows of fields and additions.
  Rows hold only compiled names. On ARM64, `Lrow_name` turns a key made at run time into its name through a weak row
  (`NAME_ROW_OFFSET`), which a collection ends. On x64, `Lmethod_place` finds a method in one row.
  `Lplace_read` serves other built-in lookups, like the methods of iterators.
  On ARM64 the code of a `GetNamedMega` reads the rows itself (`Ljit_mega_slot`, `Ljit_mega_begin`). It calls the
  runtime for a missing row, a getter and a receiver without a layout.
- A layout also tells how far its objects are fixed. `Object.preventExtensions`, `seal` and `freeze` move an
  object to a child layout with the same keys and a level behind them (`Llayout_integrity` and `Llayout_fix`
  in `layout_integrity`, `LEVEL_*`, `layout_level`). The rows of a frozen layout have `FIELD_FIXED`. Only an
  object that cannot take such a layout gets a descriptor list: one without fields or with
  `MAX_SHAPE_FIELDS` of them, one of another realm, or a watched prototype.
- A cache may rely on the descriptor list of an object only if it marks the object in `PLACE_HOLDERS`
  (`depend_on`). `Ldescriptors_changed` ends the epochs for a marked object that gets or changes its list,
  and does nothing for the others. `make CHECK=1` verifies the marks (`Lcheck_unmarked`, `js_check_sites`).
  A chain site on ARM64 records `IC_CHAIN_GUARDS` objects. The epoch guards the rest of a longer chain of
  plain dictionaries (`IC_CHAIN_TRACKED` 3), and machine code checks the epoch then.
- The weak tables below `MEMBER_TABLE` start with few rows. A lookup that replaces a row of the same
  epoch counts it (`cache_conflict`, `cache_replace`), and enough of them double the mask in the realm.
  `ljs_gc` empties the tables (`collect` in `embed.c`).
- Writes follow `runtime_store` → `object_store` / `object_define`.
  `PROP_*` stores properties. `DESC_*` in `object_descriptor` tracks changes.
  See `Lgrow_elements` for growth, `array_storage` for sparse storage and
  `array_properties` for holes, inherited setters and length changes.
- Calls enter `Ldispatch` in `function_dispatch`. `native_table` has the entry and flags of each
  built-in by its immediate ID, and `Lnative_method` in `native_call` goes there. A direct entry
  (`native_direct`) reads the arguments in the frame of the caller and runs no code of the
  script. Only `Ldirect_host`, for host calls on ARM64, can run some, and marks its frame for `js_frame_pairs`. Add a row in the order of the IDs for a new one. `builtin_table` has the names.
- `Literation_open` makes a record that steps arrays, strings, typed arrays, maps and sets in place, without an iterator
  object. `ITERATION_CHANGED` tells if a script gave a built-in iterator a `return` method, which only then is looked up.
- A layout lends its keys to a `for-in` loop. On ARM64 the record then has the kind word of the object as its mode, and
  while the object keeps this word, the baseline steps through the keys and answers `o[k]` and `o.hasOwnProperty(k)`
  from the position of the loop (`Ljit_forin_site`, `Ljit_forin_key`). Such a layout has no key `hasOwnProperty`.
- A switch over `SWITCH_NAMES_MIN` or more string literals and no other cases (`Lgen_switch_numbers`) has a table of the names
  among the constants of its function (`CASE_*`). `OP_CaseIndex` hashes the text of the value and gives a slot, or -1, and
  a binary search over the slots follows. The hash is in `case_hash` and, for x64, in `Lcase_find`: change both.
- Text is WTF-8. A flat string points to its text, with the bytes, UTF-16 units and edge flags in the word
  before it (`STR_COUNTS` in `engine.h`). Equal counts mean ASCII. A string with bit 47 is a node: a rope, or
  a part of another string (`STR_SPAN`) from `SPAN_MIN` bytes, whose text has no NUL at its end. A tagged string
  always has counts. Tag names of tables and keys with `text_value` or `key_value`.
- `text` has the shared routines: `Ltext_span` gives the text and counts of any string, `Ltext_seek` finds a unit
  and `Ltext_unit` reads one. Weak rows (`text_row`) keep the last place in a text and marks of each 64th unit.
  Lookups and reads earn credit in the row. They pay for the marks, and reads by index for the decoded units of
  the whole text (`TEXT_UNITS`, one byte per unit if that is enough). All of this is weak. Machine code reads a unit
  with `interp_char_code` on ARM64 and `Ltext_code` on x64. On ARM64 a `GetKeyed` that saw a string becomes
  `GetText`. `LJS_TEXT_CHECK` checks the counts.
- Collections find a string by its hash (`Lcollection_hash`), which a weak row keeps by address (`TEXT_HASH_MASK`).
  `Lcollection_quick` needs no frame. It serves machine code and direct entries.
- `gen_text` turns a sum with text into one `OP_Concat`, or `OP_Append` for a
  discarded `s += text`. `string_join` writes the operands to one cell or behind
  the open string (`APPEND_OPEN`). Any other read of the variable closes it
  (`TOK_SEAL`). `runtime_concat` makes ropes.
- `scanner` reads the literals that `parser_lexer` hands over: separators, radix
  prefixes, doubles and BigInts. `number` parses runtime strings.
- The pool has 16 KB pages. A page has cells of one size, up to `SMALL_MAX` also of one kind (`KIND_*`
  in `engine.h`). Longer cells up to `WIDE_MAX` keep a kind each, and larger ones get pages of their own.
  `struct page` and `struct row` in `pages.h` have what is known about a page: two bitmaps say which
  cells are in use and which ones the mark reached. The cells have no header.
- Each site names the size and the kind of its cell (`allocate`, `reserve`, `reserve_cell`). The kind
  selects the bin that has the free run in use. `Lreserve` goes on with the next run of the page and calls
  `js_page_open` for another page. Cells of a leaf kind are not scanned, and new ones hold old data. A cell
  that can change its use is `KIND_UNKNOWN`.
- A small bin with few cells takes parts of the page that all kinds of its size share, and a wide one takes single
  cells of a page with wider cells, so a small realm needs few pages. The runs of a bin are whole cells of one page:
  `check_runs` tests this in the check build.
- The next mark depends on the bytes of the cells opened since the last one (`POOL_USED`), also in pages with
  memory. `js_gc_budget` allows more to a script that allocates fast or fills many RegExp rows again. Host memory
  (`ljs_charge`) counts as cells. The free space that survivors leave in their pages is about as large.
- That budget is the limit inside a task. A host calls `ljs_slack` where a stop delays nothing: after it showed a
  frame, or before its loop waits. A realm marks there once it opened a third of its live bytes and at least
  `GC_SLACK_LEAST`, in cells and in mapped buffers (`js_opened`). `ljs_next_event` also reports the idle time
  (`idle_time` in `threads.c`), so that the `ljs_poll` of a host runs `Lcollect_idle` once the script
  rested for `GC_IDLE_MS`. It marks the realms that opened memory (`js_idle_marks`) and gives all free pages back.
- `pages.c` handles whole pages: open, close, sweep and return them. What happens for each cell is in
  assembly. Marking follows `gc_mark` (roots) → `gc_drain` (references) → `js_page_sweep`. `mark_cell` in
  `gc_cells` finds the cell of an address, also from the inside. Weak containers get a record (`POOL_WAIT`) only for
  what can still die, and `Lpool_marked` visits just those. `gc_trim` gives pages back while the
  event loop is idle.
- `make CHECK=1` builds an engine that collects often and breaks dead cells, in `build/<arm64|x64>-check`.
  Run `test262` and `fuzz` with `CHECK=1` after a change of the collector or of a cell.
- On macOS arm64, `gc_copy_arm64` marks a copy-on-write copy of the pool in
  other threads while the script runs, if that costs little (`copy_pays` in
  `host.c`). Otherwise the script stops for the mark.

- Intl reads its locale tables through `intl_table` with an id from `TABLE_*`. `intl_directory`
  lists their offsets, both for the English set in the engine (`intl_english`) and for the
  file of all languages (`intl_file.S`) that hosts pass to `ljs_set_intl_data`. Raise
  `INTL_VERSION` when a table changes its layout. Without the dictionary `TABLE_WORDS_CJ` is NULL.
- `LJS_NO_INTL` replaces `intl` and `temporal_calendar` with `intl_none`. Locale methods
  then give the text of `toString`.

## Follow a Wasm function

1. `Lwasm_load` in `wasm_js_compile` calls `js_wasm_compile` in `host.c`.
   Start at `js_wasm_parse` in `wasm_engine.S`. `Lsections` maps section
   ids to readers. `Lfunctions` records signatures and `Lcode` reads bodies.
2. `Lbody` enters `Lcompile` in `wasm_jit`. Follow `Lop` to an instruction
   handler. `wasm_stack` checks operand types. `Lend` in `wasm_control`
   returns to `Lbody_end` when it closes the function frame.
3. `wasm_js_imports` binds imports. `wasm_js_instance` calls `js_wasm_init`
   in `wasm_instance`. Exported calls go from `Lwasm_call` in `wasm_js_call`
   to `js_wasm_invoke` in `wasm_runtime`.

| Compiler state | ARM64 | x64 |
|---|---|---|
| Cursor, body end, module | x19, x20, x21 | r12, r13, r14 |
| Output, stack height, control frame | x22, w23, x25 | r15, r10d, r11 |

`wasm_layout` describes function records and control frames. `wasm_opcodes`
names binary opcodes (`Op*`) and runtime helpers (`Rt*`). For references,
follow `Lref_compile` in `wasm_ref` → `Lref_emit` in `wasm_jit` →
`Lref_runtime` in `wasm_ref_runtime`. See `wasm_gc` for the heap and roots.

## Build and test

Use trusted inputs. There is no execution timeout. `make` builds
`build/<arm64|x64>/liblightjs.a` and `lightjs-intl.bin`, the data of all languages for
`ljs_set_intl_data`. `make NO_INTL=1` builds without `Intl` and the calendars of `Temporal`
in `build/<arm64|x64>-no-intl`. Test shared changes on both CPUs.
On Apple silicon use e.g. `arch -x86_64 make ARCH=x64 test262` for x64.
On Windows use `mingw32-make` and `clang` of llvm-mingw in Git Bash. ARM64 systems also run `ARCH=x64`.

- `make test262` clones Test262 into `tests/TEST262` if needed. Set
  `TEST262_JOBS` for workers or `TEST262_REJECTIONS=1` for unhandled rejections.
  After building, run a subset with `node tests/test262.mjs built-ins/Set language/expressions/yield`.
  With `TEST262_DEBUG=1` it runs debug code. Do this after a change of the parser, codegen or `debug.c`.
- After a change of object layouts, property records or frames, check `inspect.c` with `make api`.
- `make api` tests the host API for long-lived scripts.
- After a change of Intl or its tables, also run `make NO_INTL=1 api test262`. With `TEST262_ENGLISH=1`
  the tests run without the data file, and tests of other languages fail.
- `make fuzz` compares random programs with V8 in Node.js for `FUZZ_SECONDS` (30) in `FUZZ_JOBS` (4).
  It writes reduced failures to `build/fuzz`. Repeat one with `node tests/fuzz.mjs numbers:1234`.
  Each file in `tests/fuzz` generates one kind of program. With `FUZZ_DEBUG=1` it runs debug code, with
  `FUZZ_REALM=1` it runs the programs in a new realm with their skeletons.
- Run `make bench` before and after performance changes on the same CPU.
  After building, run the V8 subset with `node tests/bench.mjs v8-v7`.
- Verify generated tables manually. Make does not rebuild them.

```sh
node scripts/calendar.mjs | cmp - src/calendar_data.inc
node scripts/collation.mjs | cmp - src/intl_collation_data.inc
node scripts/currencies.mjs --check
node scripts/dates.mjs | cmp - src/intl_date_data.inc
node scripts/decimal.mjs | cmp - src/decimal_data.inc
node scripts/english.mjs | cmp - src/intl_english.inc
node scripts/numbers.mjs | cmp - src/intl_number_data.inc
node scripts/segmenter.mjs | cmp - src/intl_segmenter_data.inc
node scripts/units.mjs | cmp - src/intl_units.inc
node scripts/words.mjs --check
node scripts/zones.mjs | cmp - src/zones.inc
```

`node scripts/currencies.mjs` writes `src/intl_currency_data.bin`,
`src/intl_currency_blocks.inc` and `src/intl_currency_data.inc` from the ICU data of Node.js.

Both `Intl.Segmenter` scripts download their inputs by default. To run offline,
pass a local data directory as the first argument.

- `segmenter.mjs` builds and tests grapheme, word and sentence boundaries
  using the Unicode 17.0 UCD with `license.txt` at its root.
- `node scripts/words.mjs` writes `src/intl_words_data.bin` and its assembly
  wrapper `src/intl_words_data.inc`. Offline inputs are ICU 78.1 `cjdict.txt`
  and `thaidict.txt` plus the extracted `flores200_dataset/` directory.
