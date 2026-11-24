CC ?= gcc
CFLAGS ?= -O3 -march=native -pthread -fopenmp
.PHONY: build test smoke format format-check clean
HEADERS := $(wildcard src/*.[ch])
build: build/v33test16 build/v33test32 build/v32hybrid build/v32hybrid32 build/v32write16 build/v32write32 build/v25codec build/v31codec32 build/v27arena build/v28budget build/v29write build/v30init build/v31init32 build/v31format16 build/v31format32 build/v31entropy16 build/v31entropy32
build/v32hybrid: $(HEADERS)
	mkdir -p build
	$(CC) $(CFLAGS) src/v32_hybrid.c -o $@
build/v32hybrid32: $(HEADERS)
	mkdir -p build
	$(CC) $(CFLAGS) -DBLOCK_SHIFT=15 src/v32_hybrid.c -o $@
build/v32write16: $(HEADERS)
	mkdir -p build
	$(CC) $(CFLAGS) src/v32_write_test.c -o $@
build/v32write32: $(HEADERS)
	mkdir -p build
	$(CC) $(CFLAGS) -DBLOCK_SHIFT=15 src/v32_write_test.c -o $@
build/v31hybrid: $(HEADERS)
	mkdir -p build
	$(CC) $(CFLAGS) src/v31_hybrid.c -o $@
build/v31hybrid32: $(HEADERS)
	mkdir -p build
	$(CC) $(CFLAGS) -DBLOCK_SHIFT=15 src/v31_hybrid.c -o $@
build/v25codec: $(HEADERS)
	mkdir -p build
	$(CC) $(CFLAGS) src/v25_codec_test.c -o $@
build/v31codec32: $(HEADERS)
	mkdir -p build
	$(CC) $(CFLAGS) -DBLOCK_SHIFT=15 src/v25_codec_test.c -o $@
build/v27arena: $(HEADERS)
	mkdir -p build
	$(CC) $(CFLAGS) src/v27_arena_test.c -o $@
build/v28budget: $(HEADERS)
	mkdir -p build
	$(CC) $(CFLAGS) src/v28_budget_test.c -o $@
build/v29write: $(HEADERS)
	mkdir -p build
	$(CC) $(CFLAGS) src/v29_write_test.c -o $@
build/v30init: $(HEADERS)
	mkdir -p build
	$(CC) $(CFLAGS) src/v30_init_test.c -o $@
build/v31init32: $(HEADERS)
	mkdir -p build
	$(CC) $(CFLAGS) -DBLOCK_SHIFT=15 src/v30_init_test.c -o $@
build/v31format16: $(HEADERS)
	mkdir -p build
	$(CC) $(CFLAGS) src/v31_format_test.c -o $@
build/v31format32: $(HEADERS)
	mkdir -p build
	$(CC) $(CFLAGS) -DBLOCK_SHIFT=15 src/v31_format_test.c -o $@
build/v31entropy16: $(HEADERS)
	mkdir -p build
	$(CC) $(CFLAGS) src/v31_entropy_test.c -o $@ -lm
build/v31entropy32: $(HEADERS)
	mkdir -p build
	$(CC) $(CFLAGS) -DBLOCK_SHIFT=15 src/v31_entropy_test.c -o $@ -lm
build/v33test16: $(HEADERS)
	mkdir -p build
	$(CC) $(CFLAGS) src/v33_test.c -o $@
build/v33test32: $(HEADERS)
	mkdir -p build
	$(CC) $(CFLAGS) -DBLOCK_SHIFT=15 src/v33_test.c -o $@
test: build
	./build/v33test16
	./build/v33test32
	@set -eu; d=$$(mktemp -d); trap 'rm -rf "$$d"' EXIT; for b in 16 32; do ./build/v33test$$b "$$d/store.bin" transition; ./build/v33test$$b "$$d/f$$b.bin" create; ./build/v33test$$b "$$d/f$$b.bin" open; rc=0; ./build/v33test$$b "$$d/f$$b.bin" legacy-open || rc=$$?; test "$$rc" = 2; done; rc=0; ./build/v33test16 "$$d/f32.bin" open || rc=$$?; test "$$rc" = 2; rc=0; ./build/v33test32 "$$d/f16.bin" open || rc=$$?; test "$$rc" = 2; echo 'adaptive format rejections: 4 passed'
	./build/v25codec
	./build/v31codec32
	./build/v27arena
	./build/v28budget
	./build/v31entropy16
	./build/v31entropy32
	@set -eu; d=$$(mktemp -d); trap 'rm -rf "$$d"' EXIT; ./build/v30init "$$d/old16.bin" "$$d/new16.bin"; ./build/v31init32 "$$d/old32.bin" "$$d/new32.bin"
	@set -eu; d=$$(mktemp -d); trap 'rm -rf "$$d"' EXIT; ./build/v29write "$$d/repeated.bin"
	@set -eu; d=$$(mktemp -d); trap 'rm -rf "$$d"' EXIT; ./build/v31format16 create "$$d/f16.bin"; ./build/v31format32 create "$$d/f32.bin"; ./build/v31format16 open "$$d/f16.bin"; ./build/v31format32 open "$$d/f32.bin"; rc=0; ./build/v31format16 open "$$d/f32.bin" || rc=$$?; test "$$rc" = 2; rc=0; ./build/v31format32 open "$$d/f16.bin" || rc=$$?; test "$$rc" = 2; echo 'cross-format rejection: 2 passed'
	@set -eu; d=$$(mktemp -d); trap 'rm -rf "$$d"' EXIT; ./build/v32write16 "$$d/prefix16.bin"; ./build/v32write32 "$$d/prefix32.bin"
smoke: build/v33test16 build/v33test32 build/v32hybrid build/v32hybrid32
	@set -eu; d=$$(mktemp -d); trap 'rm -rf "$$d"' EXIT; ./build/v33test16 "$$d/adaptive16.bin" 1; ./build/v33test32 "$$d/adaptive32.bin" 1
	@set -eu; d=$$(mktemp -d); trap 'rm -rf "$$d"' EXIT; V29_SPARSE_SYNC=1 V29_VERIFY_KIB=1024 V26_COMPARE=1 ./build/v32hybrid 16 4 "$$d/buffered.bin"; V29_SPARSE_SYNC=1 V29_AIO_WRITE=1 V26_COMPARE=1 V26_DIRECT=1 V26_REVERSE=1 ./build/v32hybrid 16 4 "$$d/direct.bin"; V31_MAPPED=1 V26_COMPARE=1 ./build/v32hybrid32 16 4 "$$d/mapped32.bin"; V32_STREAM=1 V32_PREFIX_WRITE=1 V26_COMPARE=1 ./build/v32hybrid32 16 4 "$$d/stream32.bin"; V32_STREAM=1 V32_PREFIX_WRITE=1 V26_COMPARE=1 V26_REVERSE=1 ./build/v32hybrid 16 4 "$$d/stream16.bin"
CLANG_FORMAT ?= clang-format
format:
	$(CLANG_FORMAT) -i src/*.c src/*.h
format-check:
	$(CLANG_FORMAT) --dry-run --Werror src/*.c src/*.h
clean:
	rm -rf build
