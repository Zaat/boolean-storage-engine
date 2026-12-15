CC ?= gcc
CFLAGS ?= -O3 -march=native
COMMON = -DBLOCK_SHIFT=12 -fopenmp
LDLIBS = -lzstd
V54_FLAGS ?= -DG11_LUT
HEADERS := $(wildcard src/*.h)
.PHONY: all smoke FORCE
FORCE:

.build-config: FORCE
	@{ printf "%s\n" "$(CC)" "$(CFLAGS)" "$(COMMON)" "$(V54_FLAGS)" "$(LDLIBS)"; $(CC) --version; } > $@.tmp
	@cmp -s $@.tmp $@ && rm $@.tmp || mv $@.tmp $@

.DEFAULT_GOAL := all
all: staged53 staged54 reloc54 invert54 verify54 plan54 planq4 replay54.so
src/g11_lut.h: generate_g11_lut.py
	python3 $<
staged53: v53/src/staged53.c $(wildcard v53/src/*.h) .build-config
	$(CC) $(CFLAGS) $(COMMON) $< $(LDLIBS) -o $@.tmp && mv $@.tmp $@
staged54 reloc54 invert54 plan54 planq4: %: src/%.c $(HEADERS) src/g11_lut.h .build-config
	$(CC) $(CFLAGS) $(COMMON) $(V54_FLAGS) $< $(LDLIBS) -o $@.tmp && mv $@.tmp $@
reloc54 invert54 plan54 planq4: src/staged54.c
verify54: src/staged54.c $(HEADERS) src/g11_lut.h .build-config
	$(CC) $(CFLAGS) $(COMMON) $(V54_FLAGS) -DQUALIFY_POOL_OVERRIDE $< $(LDLIBS) -o $@.tmp && mv $@.tmp $@
replay54.so: src/replay54.c .build-config
	$(CC) $(CFLAGS) -shared -fPIC -Wall -Wextra $< -o $@.tmp && mv $@.tmp $@
smoke: all
	python3 run_qualification54.py smoke
