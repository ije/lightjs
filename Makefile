CC = clang
OBJCOPY ?= objcopy
NODE ?= node
ARCH ?= $(shell uname -m)
OS := $(shell uname -s)
CPU := $(if $(filter x64 x86_64,$(ARCH)),x64,arm64)
OUT := build/$(CPU)
BENCH_OLD ?= build/reference-$(CPU)/bench-old
TEST262 ?= tests/TEST262

CPPFLAGS += -Iinclude
CFLAGS ?= -O3 -Wall -Wextra
LDLIBS += -lm -pthread

# VM builds use their own directory, as their flags differ.
ifeq ($(LJS_PERF),1)
  OUT := $(OUT)/profile
  DEFS := -DLJS_PERF -DLJS_VM_OPT_DEBUG
  LINES := -g
else ifeq ($(LJS_VM_AUDIT),1)
  OUT := $(OUT)/vm-audit
  DEFS := -DLJS_VM_AUDIT -DLJS_VM_PRELUDE
else ifeq ($(TEST262_VM),1)
  OUT := $(OUT)/vm-test262
  DEFS := -DLJS_VM_PRELUDE
endif

LIB := $(OUT)/liblightjs.a
HOST := $(addprefix $(OUT)/,host.o threads.o wasm_engine.o)

ifeq ($(OS),Darwin)
  TARGET := -arch $(CPU:x64=x86_64)
else ifeq ($(CPU),arm64)
  $(OUT)/wasm_engine.o: TARGET := -march=armv8.2-a+dotprod
endif

BUILD = $(CC) $(TARGET) $(CPPFLAGS) $(DEFS)
COMPILE = $(BUILD) -MMD -MP -c $< -o $@

.PHONY: all testfuzz test262 audit-test262 bench profile run-profile
all: $(LIB)

$(OUT):
	mkdir -p $@

$(OUT)/%.o: src/%.S | $(OUT)
	$(COMPILE) $(LINES)

# The C host is not hot. Keep it small.
$(OUT)/%.o: src/%.c | $(OUT)
	$(COMPILE) $(CFLAGS) -Os -pthread

# Test262 needs agents, which the library leaves out.
$(OUT)/engine_test262.o: src/engine.S | $(OUT)
	$(COMPILE) -DLJS_TEST262

$(OUT)/engine.o $(OUT)/engine_test262.o: src/intl_words_data.bin

# Resolve private Wasm symbols before indexing the static archive.
$(LIB): $(OUT)/engine.o $(HOST)
	$(CC) $(TARGET) -nostdlib -r $^ -o $(OUT)/lightjs.o
ifneq ($(OS),Darwin)
	$(OBJCOPY) --localize-hidden $(OUT)/lightjs.o
endif
	strip -x $(OUT)/lightjs.o
	$(AR) rcs $@.tmp $(OUT)/lightjs.o
	mv $@.tmp $@

# The profiler reads private symbols, which the library hides.
$(OUT)/runner: tests/runner.c $(if $(LINES),$(OUT)/engine.o $(HOST),$(LIB))
	$(BUILD) $(CFLAGS) $^ $(LDLIBS) -o $@

$(OUT)/test262: tests/runner.c $(OUT)/engine_test262.o $(HOST)
	$(BUILD) -DLJS_TEST262 $(CFLAGS) $^ $(LDLIBS) -o $@

# The Wasm checks also need agents.
testfuzz: $(OUT)/runner $(OUT)/test262
	@! nm -g $(LIB) | grep -i wasm
	$(NODE) tests/fuzz.mjs $< $(GROUPS)

test262: $(OUT)/test262 | $(TEST262)
	$(NODE) tests/test262.mjs $< $(TEST262) $(GROUPS)

audit-test262:
	$(MAKE) LJS_VM_AUDIT=1 TEST262_VM=1 test262

tests/TEST262:
	git clone --depth 1 https://github.com/tc39/test262.git $@

bench: $(OUT)/runner
	BENCH_OLD="$(BENCH_OLD)" $(NODE) tests/bench.mjs $< $(GROUPS)

# The profiler has its own build. Release code has no hooks.
profile:
	@$(MAKE) --no-print-directory LJS_PERF=1 run-profile

run-profile: $(OUT)/runner
	@$(NODE) tests/profile.mjs $(OUT) $(GROUPS)

-include $(wildcard $(OUT)/*.d)
