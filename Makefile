CC ?= gcc
CFLAGS ?= -O3 -march=native -pthread -fopenmp
.PHONY: build test smoke format clean
build: build/v30hybrid build/v25codec build/v27arena build/v28budget build/v29write build/v30init
build/v30hybrid: $(wildcard src/*.[ch])
	mkdir -p build
	$(CC) $(CFLAGS) src/v30_hybrid.c -o $@
build/v25codec: $(wildcard src/*.[ch])
	mkdir -p build
	$(CC) $(CFLAGS) src/v25_codec_test.c -o $@
build/v27arena: $(wildcard src/*.[ch])
	mkdir -p build
	$(CC) $(CFLAGS) src/v27_arena_test.c -o $@
build/v28budget: $(wildcard src/*.[ch])
	mkdir -p build
	$(CC) $(CFLAGS) src/v28_budget_test.c -o $@
build/v29write: $(wildcard src/*.[ch])
	mkdir -p build
	$(CC) $(CFLAGS) src/v29_write_test.c -o $@
build/v30init: $(wildcard src/*.[ch])
	mkdir -p build
	$(CC) $(CFLAGS) src/v30_init_test.c -o $@
test: build/v25codec build/v27arena build/v28budget build/v29write build/v30init
	./build/v25codec
	./build/v27arena
	./build/v28budget
	@set -eu; d=$$(mktemp -d); trap 'rm -rf "$$d"' EXIT; ./build/v30init "$$d/old.bin" "$$d/new.bin"
	@set -eu; d=$$(mktemp -d); trap 'rm -rf "$$d"' EXIT; ./build/v29write "$$d/repeated.bin"
smoke: build/v30hybrid
	@set -eu; d=$$(mktemp -d); trap 'rm -rf "$$d"' EXIT; V29_SPARSE_SYNC=1 V29_VERIFY_KIB=1024 V26_COMPARE=1 ./build/v30hybrid 16 4 "$$d/buffered.bin"; V29_SPARSE_SYNC=1 V29_AIO_WRITE=1 V26_COMPARE=1 V26_DIRECT=1 V26_REVERSE=1 ./build/v30hybrid 16 4 "$$d/direct.bin"
format:
	clang-format -i src/*.c src/*.h
clean:
	rm -rf build
