CC = clang
OBJCOPY ?= objcopy
NODE ?= node
ARCH ?= $(shell uname -m)
OS := $(if $(filter Windows_NT,$(OS)),Windows,$(shell uname -s))
CPU := $(if $(filter x64 x86_64,$(ARCH)),x64,arm64)
# NO_INTL=1 leaves out Intl and the calendars of Temporal.
OUT := build/$(CPU)$(if $(NO_INTL),-no-intl)$(if $(CHECK),-check)

export NO_INTL
CPPFLAGS += -Iinclude $(if $(CHECK),-DLJS_CHECK_HEAP) $(if $(NO_INTL),-DLJS_NO_INTL)
CFLAGS ?= -O3 -Wall -Wextra
LDLIBS += -lm -pthread

LIB := $(OUT)/liblightjs.a
INTL := $(if $(NO_INTL),,$(OUT)/lightjs-intl.bin)
HOST := $(addprefix $(OUT)/,host.o embed.o debug.o inspect.o json_error.o pages.o stack.o threads.o wasm_engine.o)

ifeq ($(OS),Darwin)
  TARGET := -arch $(CPU:x64=x86_64)
else ifeq ($(OS),Windows)
  # Use the clang of llvm-mingw in a POSIX shell, such as the one of Git.
  TRIPLE := $(if $(filter x64,$(CPU)),x86_64,aarch64)-w64-mingw32
  TARGET := --target=$(TRIPLE)
  $(OUT)/wasm_engine.o: TARGET += $(if $(filter arm64,$(CPU)),-march=armv8.2-a+dotprod)
  HOST += $(OUT)/win32.o
  LDFLAGS += -static
  EXE := .exe
else ifeq ($(CPU),arm64)
  $(OUT)/wasm_engine.o: TARGET := -march=armv8.2-a+dotprod
  # Values hold 47-bit addresses. Linux loads position-independent code above them.
  LDFLAGS += -no-pie
endif

BUILD = $(CC) $(TARGET) $(CPPFLAGS)
COMPILE = $(BUILD) -MMD -MP -c $< -o $@

.PHONY: all test262 bench api fuzz
all: $(LIB) $(INTL)

$(OUT):
	mkdir -p $@

$(OUT)/%.o: src/%.S | $(OUT)
	$(COMPILE)

# The C host is not hot. Keep it small.
$(OUT)/%.o: src/%.c | $(OUT)
	$(COMPILE) $(CFLAGS) -Os -pthread

# Test262 needs agents, which the library leaves out.
$(OUT)/engine_test262.o: src/engine.S | $(OUT)
	$(COMPILE) -DLJS_TEST262

ifndef NO_INTL
$(OUT)/intl_file.o: src/intl_words_data.bin src/intl_currency_data.bin

$(OUT)/intl_file$(EXE): src/intl_file.c $(OUT)/intl_file.o
	$(BUILD) $(CFLAGS) $(LDFLAGS) $^ -o $@

# Hosts pass this file to ljs_set_intl_data.
$(INTL): $(OUT)/intl_file$(EXE)
	$< $@
endif

# Resolve private Wasm symbols before indexing the static archive.
ifeq ($(OS),Windows)
# Its linker has no relocatable output.
$(LIB): $(OUT)/engine.o $(HOST)
	llvm-strip -x $^
	llvm-ar rcs $@.tmp $^
	mv $@.tmp $@
else
$(LIB): $(OUT)/engine.o $(HOST)
	$(CC) $(TARGET) -nostdlib -r $^ -o $(OUT)/lightjs.o
ifneq ($(OS),Darwin)
	$(OBJCOPY) --localize-hidden $(OUT)/lightjs.o
endif
	strip -x $(OUT)/lightjs.o
	$(AR) rcs $@.tmp $(OUT)/lightjs.o
	mv $@.tmp $@
endif

$(OUT)/bench$(EXE): tests/bench.c $(LIB)
	$(BUILD) $(CFLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(OUT)/api$(EXE): tests/api.c $(LIB)
	$(BUILD) $(CFLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(OUT)/fuzz$(EXE): tests/fuzz.c $(LIB)
	$(BUILD) $(CFLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(OUT)/test262$(EXE): tests/test262.c $(OUT)/engine_test262.o $(HOST)
	$(BUILD) -DLJS_TEST262 $(CFLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

bench fuzz test262: %: $(OUT)/%$(EXE) $(INTL)
	@$(NODE) tests/$@.mjs

api: $(OUT)/api$(EXE) $(INTL)
	@$<

-include $(wildcard $(OUT)/*.d)
