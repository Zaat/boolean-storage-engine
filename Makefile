CC ?= gcc
CFLAGS ?= -O3 -march=native -pthread -fopenmp
.PHONY: build test smoke format clean
build: build/v26hybrid build/v25codec
build/v26hybrid: $(wildcard src/*.[ch])
	mkdir -p build
	$(CC) $(CFLAGS) src/v26_hybrid.c -o $@
build/v25codec: $(wildcard src/*.[ch])
	mkdir -p build
	$(CC) $(CFLAGS) src/v25_codec_test.c -o $@
test: build/v25codec
	./build/v25codec
smoke: build/v26hybrid
	@set -eu; d=$$(mktemp -d); trap 'rm -rf "$$d"' EXIT; V26_COMPARE=1 ./build/v26hybrid 16 4 "$$d/buffered.bin"; V26_COMPARE=1 V26_DIRECT=1 V26_REVERSE=1 ./build/v26hybrid 16 4 "$$d/direct.bin"
format:
	clang-format -i src/*.c src/*.h
clean:
	rm -rf build
