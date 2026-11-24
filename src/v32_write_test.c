#define V32_NO_MAIN
#include "v32_hybrid.c"
/* Compare prefix-only location with the full encoded mutation, then decode
 * every successful mutation. Also test multi-transaction persistent reopen. */
int main(int argc, char **argv) {
    if (argc != 2)
        return 2;
    setenv("V9_ENTROPY", "1", 1);
    uint64_t p[W], d[W], lit[W];
    _Alignas(8) uint8_t b[PS + 128], a[PS + 128], prefix[16 + 2 * MASK];
    uint8_t sign[MASK + 64];
    uint64_t tested = 0, fast = 0, mode[4] = {0};
    for (uint64_t i = 0; i < 40; i++) {
        for (size_t j = 0; j < W; j++) {
            uint64_t x = mix(i * W + j);
            switch (i % 5) {
            case 0:
                p[j] = x;
                break;
            case 1:
                p[j] = x % 10 ? 0 : x;
                break;
            case 2:
                p[j] = i & 1 ? UINT64_MAX : 0;
                break;
            case 3:
                p[j] = orig(i * W + j);
                break;
            default:
                p[j] = (j & 1) ? UINT64_MAX : 0;
                break;
            }
        }
        size_t n = encode(p, b, lit, sign);
        mode[*(uint32_t *)b]++;
        for (size_t j = 0; j < 96; j++) {
            size_t bit = j == 0 ? 0 : j == 1 ? PS * 8 - 1 : mix(i * 96 + j) % (PS * 8);
            size_t k1 = SIZE_MAX, k2 = SIZE_MAX;
            unsigned mask = 0;
            memcpy(a, b, n);
            memset(a + n, 0, 64);
            memset(prefix, 0, sizeof prefix);
            memcpy(prefix, b, n < sizeof prefix ? n : sizeof prefix);
            int full = mutate_encoded(a, bit, &k1), partial = locate32(prefix, bit, &k2, &mask);
            if (full != partial)
                return 3;
            if (full) {
                if (k1 != k2 || k2 >= n || (a[k2] ^ b[k2]) != mask)
                    return 4;
                decode(a, d);
                for (size_t z = 0; z < W; z++)
                    if (d[z] != (p[z] ^ (z == bit / 64 ? 1ULL << (bit % 64) : 0)))
                        return 5;
                fast++;
            }
            tested++;
        }
    }
    printf("prefix32 cases=%lu direct=%lu modes=%lu/%lu/%lu/%lu errors=0\n", tested, fast, mode[0],
           mode[1], mode[2], mode[3]);
    const uint64_t bytes = 32UL << 20;
    enum { N = 1024, PASSES = 4 };
    uint64_t ix[N * PASSES], tmp[N * PASSES];
    stream30(argv[1], bytes, 4);
    S *r = calloc(1, sizeof(*r));
    if (!r)
        die("test state");
    r->fd = -1;
    for (size_t t = 0; t < PASSES; t++) {
        for (size_t j = 0; j < N; j++)
            ix[t * N + j] = mix(12031 + t * N + j) % (bytes * 8);
        ix[t * N] = 0;
        ix[t * N + 1] = bytes * 8 - 1;
        ix[t * N + 2] = ix[t * N + 3];
        if (t & 1)
            setenv("V29_SPARSE_SYNC", "1", 1);
        else
            unsetenv("V29_SPARSE_SYNC");
        S *s = v19_open(argv[1], bytes, 0, 65536);
        write32(s, argv[1], ix + t * N, N, 64, 4);
        v19_close(s);
        s = v19_open(argv[1], bytes, 0, 65536);
        memcpy(tmp, ix, (t + 1) * N * sizeof(uint64_t));
        verify23(s, r, tmp, (t + 1) * N, 0);
        v19_close(s);
    }
    free(r);
    printf("prefix32 transactions=%d flips=%d errors=0\n", PASSES, N * PASSES);
    return 0;
}
