CC ?= gcc
CFLAGS ?= -O3 -march=native -pthread -fopenmp
.PHONY: build test smoke format clean
build: build/v25hybrid build/v25codec
build/v25hybrid: $(wildcard src/*.[ch])
	mkdir -p build
	$(CC) $(CFLAGS) src/v25_hybrid.c -o $@
build/v25codec: $(wildcard src/*.[ch])
	mkdir -p build
	$(CC) $(CFLAGS) src/v25_codec_test.c -o $@
test: build/v25codec
	./build/v25codec
smoke: build/v25hybrid
	@set -eu; d=$$(mktemp -d); trap 'rm -rf "$$d"' EXIT; V25_COMPARE=1 ./build/v25hybrid 16 4 "$$d/backing.bin"
format:
	clang-format -i src/*.c src/*.h
clean:
	rm -rf build
