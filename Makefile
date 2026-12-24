# Simple non-CMake build. `make` builds the tools; `make test` runs the
# unit tests and compares the golden cases with saved results of the real tools.
CC      ?= cc
CFLAGS  ?= -std=c11 -Wall -Wextra -Wshadow -Wconversion -g
CPPFLAGS += -Iinclude -D_DEFAULT_SOURCE
BUILD   := build-make

TOOLS   := m80 l80 lib80 cref80
MAINS   := $(TOOLS:%=src/%_main.c)
CORE_SRCS := $(filter-out $(MAINS),$(wildcard src/*.c))
CORE_OBJS := $(CORE_SRCS:src/%.c=$(BUILD)/%.o)

.PHONY: all clean test
all: $(TOOLS:%=$(BUILD)/%)

$(TOOLS:%=$(BUILD)/%): $(BUILD)/%: $(BUILD)/%_main.o $(CORE_OBJS)
	$(CC) $(CFLAGS) -o $@ $^

$(BUILD)/%.o: src/%.c $(wildcard include/macro80/*.h) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

$(BUILD):
	mkdir -p $(BUILD)

UNIT_BINS := $(patsubst tests/unit/%.c,$(BUILD)/%,$(wildcard tests/unit/*.c))

test: all $(UNIT_BINS)
	@rc=0; for t in $(UNIT_BINS); do echo "== $$t =="; $$t || rc=1; done; \
	M80=$(BUILD)/m80 python3 tests/golden/run_golden.py || rc=1; \
	M80=$(BUILD)/m80 L80=$(BUILD)/l80 LIB80=$(BUILD)/lib80 \
		CREF80=$(BUILD)/cref80 python3 tests/golden/link.py || rc=1; exit $$rc

$(UNIT_BINS): $(BUILD)/%: tests/unit/%.c $(wildcard tests/unit/*.h) $(CORE_OBJS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -o $@ $< $(CORE_OBJS)

clean:
	rm -rf $(BUILD)
