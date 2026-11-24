// Verify sparse-index sync on repeated independent transactions.
#define V29_NO_MAIN
#include "v29_hybrid.c"
int main(int argc, char **argv) {
    if (argc != 2)
        return 2;
    setenv("V9_ENTROPY", "1", 1);
    setenv("V29_SPARSE_SYNC", "1", 1);
    const uint64_t bytes = 16ULL << 20;
    const size_t n = 1024, passes = 4;
    uint64_t *ix = malloc(n * passes * sizeof(*ix));
    uint64_t *tmp = malloc(n * passes * sizeof(*tmp));
    if (!ix || !tmp)
        die("test alloc");
    stream21(argv[1], bytes, 4);
    S *r = calloc(1, sizeof(*r));
    if (!r)
        die("test RAM state");
    r->fd = -1;
    for (size_t p = 0; p < passes; p++) {
        for (size_t j = 0; j < n; j++)
            ix[p * n + j] = mix(3871 + p * n + j) % (bytes * 8);
        ix[p * n] = 0;
        ix[p * n + 1] = bytes * 8 - 1;
        ix[p * n + 2] = ix[p * n + 3];
        if (p == 1 || p == 3)
            setenv("V29_AIO_WRITE", "1", 1);
        else
            unsetenv("V29_AIO_WRITE");
        S *d = v19_open(argv[1], bytes, 0, 65536);
        write29(d, argv[1], ix + p * n, n, 64, 4);
        v19_close(d);
        d = v19_open(argv[1], bytes, 0, 65536);
        memcpy(tmp, ix, (p + 1) * n * sizeof(*tmp));
        verify23(d, r, tmp, (p + 1) * n, 0);
        v19_close(d);
    }
    free(r);
    free(ix);
    free(tmp);
    printf("sparse_sync passes=%zu flips=%zu errors=0\n", passes, passes * n);
    return 0;
}
