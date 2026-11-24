#define V31_NO_MAIN
#include "v31_hybrid.c"
/* Run in separate binaries for each block size. An incompatible open must
 * return 2, not reinterpret data using the wrong block geometry. */
int main(int argc, char **argv) {
    if (argc != 3)
        return 1;
    const uint64_t bytes = 1UL << 20;
    setenv("V9_ENTROPY", "1", 1);
    if (!strcmp(argv[1], "create"))
        stream30(argv[2], bytes, 2);
    else if (strcmp(argv[1], "open"))
        return 1;
    S *s = v19_open(argv[2], bytes, 0, 65536);
    if (s->count != bytes / PS)
        return 3;
    v19_close(s);
    printf("format31 block_bytes=%lu magic=%llx mode=%s errors=0\n", PS,
           (unsigned long long)MAGIC19, argv[1]);
    return 0;
}
