CC ?= gcc
CFLAGS ?= -O3 -march=native -pthread -fopenmp
.PHONY: build test smoke format clean
build: build/v29hybrid build/v25codec build/v27arena build/v28budget build/v29write
build/v29hybrid: $(wildcard src/*.[ch])
	mkdir -p build
	$(CC) $(CFLAGS) src/v29_hybrid.c -o $@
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
test: build/v25codec build/v27arena build/v28budget build/v29write
	./build/v25codec
	./build/v27arena
	./build/v28budget
	@set -eu; d=$$(mktemp -d); trap 'rm -rf "$$d"' EXIT; ./build/v29write "$$d/repeated.bin"
smoke: build/v29hybrid
	@set -eu; d=$$(mktemp -d); trap 'rm -rf "$$d"' EXIT; V29_SPARSE_SYNC=1 V29_VERIFY_KIB=1024 V26_COMPARE=1 ./build/v29hybrid 16 4 "$$d/buffered.bin"; V29_SPARSE_SYNC=1 V29_AIO_WRITE=1 V26_COMPARE=1 V26_DIRECT=1 V26_REVERSE=1 ./build/v29hybrid 16 4 "$$d/direct.bin"
format:
	clang-format -i src/*.c src/*.h
clean:
	rm -rf build
