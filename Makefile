CC ?= gcc
CORE := $(wildcard src/core/*.c)
HDRS := $(wildcard src/core/*.h) $(wildcard src/win/*.h)
# A seed must give the same everywhere, so nothing is to be worked out in one go that is rounded in two.
WARN := -std=gnu11 -Wall -Wextra -Werror -Isrc -ffp-contract=off
# Not -O1: that calls the library's fmin and fmax each time, which takes ten times as long on GitHub's newer Intel machines.
TESTFLAGS := $(WARN) -O2 -g -fsanitize=address,undefined,float-cast-overflow,float-divide-by-zero -fno-sanitize-recover=all
FIXTURES := $(patsubst tests/fixtures/%.txt,%,$(wildcard tests/fixtures/*.txt))
UNITS := $(patsubst tests/test_%.c,%,$(wildcard tests/test_*.c))

MINGW := x86_64-w64-mingw32
WIN := $(wildcard src/win/*.c)
# As small as can be: all of it is compiled as one, and text is put together by Windows, not by code of mingw's own.
SMALL := -Oz -flto=auto -flto-partition=one -fno-math-errno -fno-tree-sra -fipa-pta -fno-asynchronous-unwind-tables \
	-D__USE_MINGW_ANSI_STDIO=0
WINFLAGS := $(WARN) $(SMALL) -municode -mwindows -DUNICODE -D_UNICODE -D_WIN32_WINNT=0x0A00

.PHONY: win test fixtures clean $(FIXTURES:%=check-%) $(UNITS:%=unit-%)
# The slowest first, or the last of them would run alone. `make test PART=1 PARTS=3` runs every third, for one of three machines.
SLOW := unit-sizes unit-heaviest unit-guilloche unit-worth unit-botanical unit-ridgelines unit-crop unit-scanlines check-link-read unit-opart \
	unit-oneline unit-settings unit-weave unit-8k check-shapes unit-engraving
TESTS := $(SLOW) $(filter-out $(SLOW),$(FIXTURES:%=check-%) $(UNITS:%=unit-%))
PARTS ?= 1
PART ?= 1
test: $(shell echo $(TESTS) | tr ' ' '\n' | awk 'NR % $(PARTS) == $(PART) % $(PARTS)')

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

# For tests/review, by which a new pattern is looked over (docs/following-linjal.md).
build/review: tests/review/engine.c $(CORE) $(HDRS)
	@mkdir -p build
	$(CC) $(WARN) -O2 $< $(CORE) -o $@ -lm

$(FIXTURES:%=check-%): check-%: build/dump
	@build/dump $* > build/$*.out
	@python3 tests/compare.py tests/fixtures/$*.txt build/$*.out
$(UNITS:%=unit-%): unit-%: build/test_%
	@$< && echo "ok   $*"

win: build/Skifte.exe
build/win/%.o: src/%.c $(HDRS)
	@mkdir -p $(@D)
	$(MINGW)-gcc $(WINFLAGS) -c $< -o $@
build/win/app.res: src/win/app.rc src/win/app.ico src/win/app.manifest $(HDRS)
	@mkdir -p $(@D)
	$(MINGW)-windres -Isrc/win -O coff $< -o $@
build/Skifte.exe: $(CORE:src/%.c=build/win/%.o) $(WIN:src/%.c=build/win/%.o) build/win/app.res
	$(MINGW)-gcc $(WINFLAGS) -static-libgcc -Wframe-larger-than=500000 -Wl,--stack,8388608 -Wl,--gc-sections,--no-insert-timestamp -s $^ -o $@

fixtures:
	tests/ref/make.sh
clean:
	rm -rf build
