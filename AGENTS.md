# LightJS

LightJS is a JavaScript(es2025) and WebAssembly runtime with JIT for ARM64 and x64. Aim for V8/JSC speed,
low memory usage, a library under 1.6 MB and no third-party runtime dependencies.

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
- `Lthrow_*` and `Lraise` never return. Branch to `Lreturn_*` only with an
  `entry` frame open.
- Core routines list `In`, `Out`, `Clobbers` and `Preserves`. The conventions
  are at the top of `js_macros`.

## Follow a script

| Stage | Files and entry points |
|---|---|
| Compile | `host.c` → `js_compile` → `compile` at `Lcompile_functions`. See `compile_lazy` and `compile_eval` for later compilations. |
| Parse | `Lparse_program` in `parser_statements` calls `Llex_next` in `parser_lexer`. See `parser_scope` for names, `parser_control` and `parser_pattern` for statements, and `parser_module` for imports and exports. |
| Emit | `Lgen_functions` in `gen_function` → `gen_statements` / `gen_expr`. `gen_control` handles finally and exception ranges. |
| Run | `host.c` → `js_run` → `Linterp_main` in `interp`. `Linterp_caught` selects a handler. Both CPUs include `interp_{context,class,eval}.inc`. |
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
- x64 uses `R`. `opt_loop_build` records live slots. Liveness also runs
  `ssa_uses` after folding immediates. Allocation follows node order.
  Follow `Lopt_assign` → `Lopt_emit_guards` → `Lopt_ready` and `Lopt_bails`.
  In baseline code, `K` reads bytecode and `J` writes machine code.
  Inside `jit_template_begin` / `jit_template_end`, registers have their runtime meanings.
- x64 compiles code with objects and calls in `flow_*_x64.inc` (`Lflow_*`) when
  the numeric optimizer gives up. `Lflow_build` makes one forward pass. `V_*`
  records what is known about a value, `FR_*` an inlined function and `RC_*` a
  cached property. See `flow_join` for liveness and joins, `flow_fields` and
  `flow_calls` for guards and inlining, and `Lflow_exit` for the way back to the
  interpreter. `Lflow_count` retires code whose guesses fail too often.
- On x64, `Lfield_other` and `Ladd_other` share learned layouts between sites.

## Runtime

- Reads follow `runtime_index` → `object_lookup`. `Lfind_own` normalizes keys,
  `Lscan_own` searches one object and `Lfind_property` walks prototypes.
- Writes follow `runtime_store` → `object_store` / `object_define`.
  `PROP_*` stores properties. `DESC_*` in `object_descriptor` tracks changes.
  See `Lgrow_elements` for growth, `array_storage` for sparse storage and
  `array_properties` for holes, inherited setters and length changes.
- Calls enter `Ldispatch` in `function_dispatch`. `native_call` and
  `global_call` select a built-in by its immediate ID. See `builtin_table`.
- `scanner` reads the literals that `parser_lexer` hands over: separators, radix
  prefixes, doubles and BigInts. `number` parses runtime strings.
- GC allocates in `gc_allocate`. Marking follows `gc_mark` (roots) →
  `gc_drain` (references) → `gc_sweep` (reuse). `gc_trim` gives pages back
  after a spike and while the event loop is idle.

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
`build/<arm64|x64>/liblightjs.a`. Test shared changes on both CPUs.
On Apple silicon use e.g. `arch -x86_64 make ARCH=x64 testfuzz` for x64.

- `make test262` clones Test262 if needed. Set `TEST262` for a local checkout,
  `TEST262_JOBS` for workers or `TEST262_REJECTIONS=1` for unhandled rejections.
  Filter with `GROUPS='built-ins/Set language/expressions/yield'`.
- `make testfuzz` compares with Node.js 26 or later and runs the runtime, event
  and Wasm checks. Set `NODE=path` if `node` is older. Filter with `GROUPS='regexp dates loops'` or `GROUPS='runtime c_api wasm'`.
  Set `SEED=n` for other random inputs. A failure prints its seed.
- Run `make bench` before and after performance changes on the same CPU.
  Use `BENCH_DIR` for local Octane scripts or `GROUPS=v8-v7` for the V8 subset.
- Run `make profile GROUPS='richards path/to/file.js'` on macOS to find hot code.
  See below.
- Verify generated tables manually. Make does not rebuild them.

```sh
node scripts/calendar.mjs | cmp - src/calendar_data.inc
node scripts/collation.mjs | cmp - src/intl_collation_data.inc
node scripts/dates.mjs | cmp - src/intl_date_data.inc
node scripts/decimal.mjs | cmp - src/decimal_data.inc
node scripts/numbers.mjs | cmp - src/intl_number_data.inc
node scripts/segmenter.mjs | cmp - src/intl_segmenter_data.inc
node scripts/words.mjs --check
node scripts/zones.mjs | cmp - src/zones.inc
```

Both `Intl.Segmenter` scripts download their inputs by default. To run offline,
pass a local data directory as the first argument.

- `segmenter.mjs` builds and tests grapheme, word and sentence boundaries
  using the Unicode 17.0 UCD with `license.txt` at its root.
- `node scripts/words.mjs` writes `src/intl_words_data.bin` and its assembly
  wrapper `src/intl_words_data.inc`. Offline inputs are ICU 78.1 `cjdict.txt`
  and `thaidict.txt` plus the extracted `flores200_dataset/` directory.

## Profile

`make profile` samples the main thread every 0.2 ms in its own build, `build/<cpu>/profile`.
Release code has no hooks. Set `TOP=n` for longer lists. Octane names need the
scripts from `make bench`. The report shows:

- Time per tier. `runtime`, `gc` and `jit compiler` are grouped by source file name.
- JS functions as `line:column`, with the engine work done in their frames. `skip` names
  the opcode and bytecode offset that stopped the optimizer, `exit` the one where
  optimized code left (ARM64 only). For an inlined callee, the offset is in the callee.
- Engine labels and lines in `src/`. A macro counts at the line that uses it.
- Machine code blocks. Each `.s` file lists the share of samples per instruction.
  A sample can land just after the slow instruction or at a branch target.

`js_perf_code` and `js_perf_native` report published code under `LJS_PERF`.
Call one of them from any new code publisher. `tests/runner.c` receives the
events and `tests/profile.mjs` prints the report. Use `make bench` for scores.
