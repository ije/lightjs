CC = clang
OBJCOPY ?= objcopy
NODE ?= node
ARCH ?= $(shell uname -m)
OS := $(shell uname -s)
CPU := $(if $(filter x64 x86_64,$(ARCH)),x64,arm64)
OUT := build/$(CPU)

CPPFLAGS += -Iinclude
CFLAGS ?= -O3 -Wall -Wextra
LDLIBS += -lm -pthread

LIB := $(OUT)/liblightjs.a
HOST := $(addprefix $(OUT)/,host.o embed.o debug.o inspect.o json_error.o stack.o threads.o wasm_engine.o)

ifeq ($(OS),Darwin)
  TARGET := -arch $(CPU:x64=x86_64)
else ifeq ($(CPU),arm64)
  $(OUT)/wasm_engine.o: TARGET := -march=armv8.2-a+dotprod
  # Values hold 47-bit addresses. Linux loads position-independent code above them.
  LDFLAGS += -no-pie
endif

BUILD = $(CC) $(TARGET) $(CPPFLAGS)
COMPILE = $(BUILD) -MMD -MP -c $< -o $@

.PHONY: all test262 bench api fuzz
all: $(LIB)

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

$(OUT)/engine.o $(OUT)/engine_test262.o: src/intl_words_data.bin src/intl_currency_data.bin

# Resolve private Wasm symbols before indexing the static archive.
$(LIB): $(OUT)/engine.o $(HOST)
	$(CC) $(TARGET) -nostdlib -r $^ -o $(OUT)/lightjs.o
ifneq ($(OS),Darwin)
	$(OBJCOPY) --localize-hidden $(OUT)/lightjs.o
endif
	strip -x $(OUT)/lightjs.o
	$(AR) rcs $@.tmp $(OUT)/lightjs.o
	mv $@.tmp $@

$(OUT)/bench: tests/bench.c $(LIB)
	$(BUILD) $(CFLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(OUT)/api: tests/api.c $(LIB)
	$(BUILD) $(CFLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(OUT)/fuzz: tests/fuzz.c $(LIB)
	$(BUILD) $(CFLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(OUT)/test262: tests/test262.c $(OUT)/engine_test262.o $(HOST)
	$(BUILD) -DLJS_TEST262 $(CFLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

bench fuzz test262: %: $(OUT)/%
	@$(NODE) tests/$@.mjs

api: $(OUT)/api
	@$<

-include $(wildcard $(OUT)/*.d)
