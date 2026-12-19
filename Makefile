CC ?= gcc
CORE := $(wildcard src/core/*.c)
HDRS := $(wildcard src/core/*.h) $(wildcard src/win/*.h)
WARN := -std=gnu11 -Wall -Wextra -Werror -Isrc
TESTFLAGS := $(WARN) -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all
FIXTURES := $(patsubst tests/fixtures/%.txt,%,$(wildcard tests/fixtures/*.txt))
UNITS := $(patsubst tests/test_%.c,%,$(wildcard tests/test_*.c))

.PHONY: test fixtures clean $(FIXTURES:%=check-%) $(UNITS:%=unit-%)
test: $(FIXTURES:%=check-%) $(UNITS:%=unit-%)

build/core/%.o: src/core/%.c $(HDRS)
	@mkdir -p $(@D)
	$(CC) $(TESTFLAGS) -c $< -o $@
build/test_%: tests/test_%.c $(CORE:src/%.c=build/%.o)
	$(CC) $(TESTFLAGS) $^ -o $@ -lm
build/dump: tools/dump.c $(CORE:src/%.c=build/%.o)
	@mkdir -p build
	$(CC) $(TESTFLAGS) $^ -o $@ -lm

build/bench build/sheet: build/%: tools/%.c $(CORE) $(HDRS)
	@mkdir -p build
	$(CC) $(WARN) -O2 $< $(CORE) -o $@ -lm

$(FIXTURES:%=check-%): check-%: build/dump
	@build/dump $* > build/$*.out
	@python3 tests/compare.py tests/fixtures/$*.txt build/$*.out
$(UNITS:%=unit-%): unit-%: build/test_%
	@$< && echo "ok   $*"

fixtures:
	tests/ref/make.sh
clean:
	rm -rf build
