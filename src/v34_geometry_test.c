#define V32_NO_MAIN
#include "v34_hybrid.c"
/* Exercise the widest raw encoded length, including reopening after storage. */
int main(int argc, char **argv) {
    if (argc != 2)
        return 2;
    setenv("V9_ENTROPY", "1", 1);
    uint64_t *raw = malloc(PS), *readback = malloc(PS);
    if (!raw || !readback)
        die("geometry test buffers");
    for (size_t i = 0; i < W; ++i)
        raw[i] = mix(i + 17001);
    S *d = v19_open(argv[1], PS, 1, PS + 256);
    v19_put(d, 0, (uint8_t *)raw, PS);
    v19_sync(d);
    if (d->e[0].n != PS + 16)
        return 3;
    v19_close(d);
    d = v19_open(argv[1], PS, 0, PS + 256);
    v19_read(d, 0, (uint8_t *)readback, PS);
    if (memcmp(raw, readback, PS))
        return 3;
    v19_close(d);
    free(raw);
    free(readback);
    printf("geometry34 bytes=%lu raw_extent=%lu index_bytes=%zu errors=0\n", PS, PS + 16,
           sizeof(E));
    return 0;
}
