#include "v33_store.h"

/* Independent workload oracle. These functions are never called by storage
 * reads, updates, decode or inversion. */
static const char *names[] = {"unchanged", "random",        "sparse", "runs",
                              "periodic",  "near_periodic", "uniform"};
static uint64_t sample33(unsigned mode, uint64_t page, size_t word) {
    uint64_t k = page * W + word, x = mix(k);
    switch (mode) {
    case 0:
        return orig(k);
    case 1:
        return x;
    case 2:
        return x % 16 == 0 ? 1ULL << ((x >> 8) & 63) : 0;
    case 3:
        return (word / 128 + page) % 2 ? UINT64_MAX : 0;
    case 4:
        return mix(page * 64 + word % 64);
    case 5: {
        uint64_t p = mix(page * 64 + word % 64);
        return p ^ ((x % 100 < 50) ? 1ULL << ((x >> 8) & 63) : 0);
    }
    default:
        return page % 2 ? UINT64_MAX : 0;
    }
}
static void fill33(uint64_t *p, unsigned mode, uint64_t page) {
    for (size_t j = 0; j < W; ++j)
        p[j] = sample33(mode, page, j);
}
static int cmp33(const void *a, const void *b) {
    uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b;
    return (x > y) - (x < y);
}
static void verify33(S *s, unsigned mode, uint64_t base, const uint64_t *flips, size_t count,
                     int inv) {
    uint64_t p[W], want[W];
    size_t j = 0;
    for (uint64_t i = 0; i < s->count; ++i) {
        fill33(want, mode, base + i);
        while (j < count && flips[j] / (PS * 8) == i) {
            size_t b = flips[j++] % (PS * 8);
            want[b / 64] ^= 1ULL << (b % 64);
        }
        if (inv)
            for (size_t k = 0; k < W; ++k)
                want[k] = ~want[k];
        a33_read_page(s, i, p);
        if (memcmp(p, want, PS)) {
            fprintf(stderr, "verification failed mode=%u page=%lu inv=%d\n", mode, i, inv);
            exit(3);
        }
    }
    if (j != count)
        exit(3);
}
static void codec33(void) {
    uint64_t p[W], q[W];
    _Alignas(8) uint8_t out[PS + 128];
    uint64_t checks = 0, rejects = 0;
    for (unsigned mode = 0; mode < 7; ++mode)
        for (uint64_t i = 0; i < 64; ++i) {
            fill33(p, mode, i);
            for (unsigned stage = 0; stage < 3; ++stage) {
                size_t n = a33_encode(p, out, 1);
                if (!a33_decode(out, n, q) || memcmp(p, q, PS))
                    exit(3);
                ++checks;
                if (stage == 0)
                    p[mix(i) % W] ^= 1ULL << (i % 64);
                else
                    for (size_t j = 0; j < W; ++j)
                        p[j] = ~p[j];
            }
        }
    memset(out, 0, 16);
    out[0] = A33_PERIOD; // Invalid zero period.
    rejects += !a33_decode(out, 16, q);
    out[0] = 255;
    rejects += !a33_decode(out, 16, q);
    out[0] = A33_SPARSE;
    memset(out + 1, 255, 15); // Unterminated or out-of-range delta.
    rejects += !a33_decode(out, 16, q);
    rejects += !a33_decode(out, 15, q);
    if (rejects != 4)
        exit(3);
    printf("codec33 block=%lu checks=%lu malformed_rejections=%lu errors=0\n", PS, checks, rejects);
}
static uint64_t footprint33(S *s) {
    if (s->ram_arena)
        return s->ram_bytes + s->count * sizeof(E);
    struct stat st;
    if (fstat(s->fd, &st))
        die("footprint");
    return st.st_blocks * 512UL;
}
static void run33(const char *path, unsigned mode, int adaptive, uint64_t mib) {
    uint64_t bytes = mib << 20, p[W];
    S *d = a33_open(path, bytes, 0), *r = a33_open(NULL, bytes, 0);
    double t = now();
    for (uint64_t i = 0; i < d->count; ++i) {
        fill33(p, mode, i);
        a33_append(d, i, p, adaptive);
        fill33(p, mode, i + d->count);
        a33_append(r, i, p, adaptive);
    }
    a33_sync(d);
    a33_sync(r);
    double init = now() - t;
    uint64_t disk0 = footprint33(d), ram0 = footprint33(r);
    v19_close(d);
    d = a33_open(path, bytes, 1);
    verify33(d, mode, 0, NULL, 0, 0);
    verify33(r, mode, d->count, NULL, 0, 0);
    enum { N = 512 };
    uint64_t f[N], g[N];
    t = now();
    for (size_t i = 0; i < N; ++i) {
        f[i] = mix(i + 77) % (bytes * 8);
        g[i] = mix(i + 2222) % (bytes * 8);
        a33_flip(d, f[i], adaptive);
        a33_flip(r, g[i], adaptive);
    }
    a33_sync(d);
    a33_sync(r);
    double update = now() - t;
    qsort(f, N, sizeof(*f), cmp33);
    qsort(g, N, sizeof(*g), cmp33);
    v19_close(d);
    d = a33_open(path, bytes, 1);
    verify33(d, mode, 0, f, N, 0);
    verify33(r, mode, d->count, g, N, 0);
    uint64_t disk1 = footprint33(d), ram1 = footprint33(r);
    t = now();
    a33_invert(d, adaptive);
    a33_invert(r, adaptive);
    double bulk = now() - t;
    v19_close(d);
    d = a33_open(path, bytes, 1);
    verify33(d, mode, 0, f, N, 1);
    verify33(r, mode, d->count, g, N, 1);
    printf(
        "workload=%s adaptive=%d block=%lu logical_bits=%lu disk_initial=%lu ram_initial=%lu disk_updated=%lu ram_updated=%lu disk_final=%lu ram_final=%lu init_s=%.6f updates_s=%.6f inversion_s=%.6f flips=%d full_scans=3 errors=0\n",
        names[mode], adaptive, PS, bytes * 16, disk0, ram0, disk1, ram1, footprint33(d),
        footprint33(r), init, update, bulk, N * 2);
    fflush(stdout);
    v19_close(d);
    v19_close(r);
    if (unlink(path))
        die("remove backing file");
}
/* Force storage-mode transitions and independently compare the exact caller
 * buffer, rather than deriving expected data from a workload seed. */
static void transitions33(const char *path) {
    enum { PAGES = 64, ROUNDS = 8 };
    uint64_t bytes = PAGES * PS;
    S *d = a33_open(path, bytes, 0), *r = a33_open(NULL, bytes, 0);
    uint64_t *expected = calloc(PAGES * W, sizeof(uint64_t)), got[W];
    if (!expected)
        die("transition reference");
    for (size_t i = 0; i < PAGES; ++i) {
        a33_append(d, i, expected + i * W, 1);
        a33_append(r, i, expected + i * W, 1);
    }
    uint64_t checks = 0, bits = 0;
    for (unsigned round = 0; round < ROUNDS; ++round) {
        for (size_t i = 0; i < PAGES; ++i) {
            uint64_t *p = expected + i * W;
            fill33(p, (i + round) % 7, i + round * PAGES);
            a33_replace(d, i, p, 1);
            a33_replace(r, i, p, 1);
            uint64_t b = mix(i + round * PAGES) % (PS * 8);
            uint64_t global = i * PS * 8 + b;
            unsigned want = (p[b / 64] >> (b % 64)) & 1;
            if (a33_get(d, global) != want || a33_get(r, global) != want)
                exit(3);
            a33_flip(d, global, 1);
            a33_flip(r, global, 1);
            p[b / 64] ^= 1ULL << (b % 64);
            if (a33_get(d, global) != (want ^ 1) || a33_get(r, global) != (want ^ 1))
                exit(3);
            bits += 4;
        }
        a33_sync(d);
        a33_sync(r);
        v19_close(d);
        d = a33_open(path, bytes, 1);
        for (size_t i = 0; i < PAGES; ++i) {
            a33_read_page(d, i, got);
            if (memcmp(got, expected + i * W, PS))
                exit(3);
            a33_read_page(r, i, got);
            if (memcmp(got, expected + i * W, PS))
                exit(3);
            checks += 2;
        }
    }
    v19_close(d);
    v19_close(r);
    free(expected);
    if (unlink(path))
        die("transition cleanup");
    printf("transitions33 block=%lu rounds=%d full_page_checks=%lu point_checks=%lu errors=0\n", PS,
           ROUNDS, checks, bits);
}
int main(int argc, char **argv) {
    setenv("V9_ENTROPY", "1", 1);
    codec33();
    if (argc == 1)
        return 0;
    if (argc != 3)
        return 2;
    if (!strcmp(argv[2], "transition")) {
        transitions33(argv[1]);
        return 0;
    }
    if (!strcmp(argv[2], "create")) {
        uint64_t p[W] = {0};
        S *s = a33_open(argv[1], 1UL << 20, 0);
        for (uint64_t i = 0; i < s->count; ++i)
            a33_append(s, i, p, 1);
        a33_sync(s);
        v19_close(s);
        return 0;
    }
    if (!strcmp(argv[2], "open")) {
        S *s = a33_open(argv[1], 1UL << 20, 1);
        uint64_t p[W];
        a33_read_page(s, 0, p);
        for (size_t i = 0; i < W; ++i)
            if (p[i])
                return 3;
        v19_close(s);
        return 0;
    }
    if (!strcmp(argv[2], "legacy-open")) {
        S *s = v19_open(argv[1], 1UL << 20, 0, sizeof(CSlot));
        v19_close(s);
        return 0;
    }
    uint64_t mib = strtoull(argv[2], NULL, 10);
    if (!mib || mib > 512)
        return 2;
    for (unsigned mode = 0; mode < 7; ++mode)
        for (int adaptive = 0; adaptive <= 1; ++adaptive)
            run33(argv[1], mode, adaptive, mib);
    return 0;
}
