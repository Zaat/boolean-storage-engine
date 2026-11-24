// V35 experimental SIMD verification; V34 storage format and mutation paths unchanged.
// Reuses V22 packed disk format. RAM pages are authoritative, not duplicate cache.
#define V30_COMPACT_ORDER
#include "v24_core_full.h"
#undef main
#include "v25_bulk.h"
#include "v26_bulk.h"
#include "v26_buffered.h"
#include <sys/statvfs.h>
#include "v28_budget.h"
#include "v29_write.h"
#include "v30_init.h"
#include "v31_mapped.h"
#include "v32_bulk.h"
#include "v32_write.h"
#include "v34_tight.h"
#include "v35_verify_kernel.h"
static void ram_init_legacy(S *r, uint64_t bytes, uint64_t baseword) {
    r->bytes = bytes;
    r->count = bytes / PS;
    r->e = calloc(r->count, sizeof(E));
    r->ram = calloc(r->count, sizeof(void *));
    r->cn = 16;
    r->c = calloc(r->cn, sizeof(CSlot));
    if (!r->e || !r->ram || !r->c)
        die("ram index");
    for (size_t j = 0; j < r->cn; j++)
        r->c[j].key = NONE;
    double t = now();
    uint64_t total = 0;
#pragma omp parallel for num_threads(4) reduction(+ : total) schedule(static)
    for (uint64_t i = 0; i < r->count; i++) {
        uint64_t p[W], l[W];
        uint8_t b[PS + 128], sign[MASK + 64];
        for (size_t j = 0; j < W; j++)
            p[j] = orig(baseword + i * W + j);
        size_t n = encode(p, b, l, sign), cap = PAD(n);
        uint8_t *d = malloc(cap);
        if (!d)
            die("ram page");
        memcpy(d, b, n);
        memset(d + n, 0, cap - n);
        r->ram[i] = d;
        r->e[i] = (E){E_RAM, n};
        total += cap;
    }
    r->ram_bytes = total;
    r->ram_count = r->count;
    printf("ram_init logical=%lu payload=%lu padding_guard=%lu seconds=%.6f cgroup=%lu\n", bytes,
           total, 0UL, now() - t, memcg("memory.current"));
    fflush(stdout);
}
#include "v27_ram.h"
// Verification oracle only: regenerate expected words, apply the known point
// flips and inversion state, then compare every decoded stored word. The
// generator is not consulted by normal encoded reads or writes.
static void verify23(S *d, S *r, uint64_t *ix, size_t m, int inv) {
    qsort(ix, m, 8, cmp64);
    uint64_t err = 0, used = 0;
    double t = now();
    int scalar_verify = getenv("V35_SCALAR_VERIFY") != NULL;
    size_t window = env28("V29_VERIFY_KIB", 4096) * 1024;
    if (window < PS || window > CHUNK || (window & (window - 1)))
        exit(2);
    int f = open("/dev/null", O_RDONLY);
    if (f >= 0)
        close(f);
#pragma omp parallel num_threads(PS >= 524288 ? 1 : 4) reduction(+ : err, used)
    {
        int id = omp_get_thread_num(), nt = omp_get_num_threads();
        uint64_t all = d->count + r->count, a = all * id / nt, b = all * (id + 1) / nt,
                 start = UINT64_MAX;
        size_t k = 0, valid = 0;
        while (k < m && ix[k] / (PS * 8) < a)
            k++;
        uint8_t *win = malloc(window + PS + 128), tmp[PS + 128];
        uint64_t p[W];
        if (!win)
            die("window");
        for (uint64_t i = a; i < b; i++) {
            if (i >= d->count) {
                uint64_t j = i - d->count;
                memcpy(tmp, ram_ptr(r, j), r->e[j].n);
                memset(tmp + r->e[j].n, 0, 64);
                decode(tmp, p);
            } else {
                E e = d->e[i];
                uint64_t want = e.off & ~(window - 1);
                if (start != UINT64_MAX && e.off >= start && e.off - start <= valid &&
                    e.n <= valid - (e.off - start)) {
                    decode(win + e.off - start, p);
                } else if (start == UINT64_MAX || (want >= start && want - start <= window * 2)) {
                    start = want;
                    valid = d->end - start < window + PS ? d->end - start : window + PS;
                    nread(d, win, valid, start);
                    memset(win + valid, 0, 64);
                    decode(win + e.off - start, p);
                    posix_fadvise(d->fd, start, valid, POSIX_FADV_DONTNEED);
                } else {
                    nread(d, tmp, e.n, e.off);
                    memset(tmp + e.n, 0, 64);
                    decode(tmp, p);
                }
            }
            if (!scalar_verify) {
                size_t before = k;
                err += v35_verify_words(p, W, i * W, ix, m, &k, inv);
                used += k - before;
            } else {
                for (size_t j = 0; j < W; j++) {
                    uint64_t word = i * W + j, w = orig(word);
                    if (inv)
                        w = ~w;
                    while (k < m && ix[k] / 64 == word) {
                        w ^= 1ULL << (ix[k] % 64);
                        k++;
                        used++;
                    }
                    err += p[j] != w;
                }
            }
        }
        free(win);
    }
    // Drop only this backing file's clean cache and free allocator staging.
    int advise = posix_fadvise(d->fd, 0, 0, POSIX_FADV_DONTNEED);
    malloc_trim(0);
    if (advise)
        fprintf(stderr, "verification cache advice: %d\n", advise);
    struct rusage ru;
    getrusage(RUSAGE_SELF, &ru);
    printf(
        "verify window_KiB=%zu bits=%lu seconds=%.6f errors=%lu flips_consumed=%lu peak_RSS_KiB=%ld cgroup=%lu\n",
        window / 1024, (d->bytes + r->bytes) * 8, now() - t, err, used, ru.ru_maxrss,
        memcg("memory.current"));
    fflush(stdout);
    if (err || used != m)
        exit(3);
}
#if !defined(V28_NO_MAIN) && !defined(V29_NO_MAIN) && !defined(V30_NO_MAIN) &&                     \
    !defined(V31_NO_MAIN) && !defined(V32_NO_MAIN)
int main(int argc, char **argv) {
    if (argc != 4)
        return 2;
    uint64_t db = strtoull(argv[1], 0, 10) << 20, rb = strtoull(argv[2], 0, 10) << 20;
    const char *path = argv[3];
    setenv("V9_ENTROPY", "1", 1);
    int automatic = !strcmp(argv[1], "auto") && !strcmp(argv[2], "auto");
    if (automatic) {
        Plan28 p = auto28(path);
        db = p.disk_mib * MIB28;
        rb = p.ram_mib * MIB28;
        if (getenv("V28_PLAN_ONLY"))
            return 0;
    }
    if (!db || !rb)
        return 2;
    if (getenv("V30_LEGACY_INIT"))
        stream21(path, db, 4);
    else
        stream30(path, db, 4);
    S *d = v19_open(path, db, 0, 65536), *r = calloc(1, sizeof(S));
    if (!r)
        die("ram state");
    if (automatic && !getenv("V30_FIXED_PLAN"))
        rb = replan30(d) * MIB28;
    r->fd = -1;
    posix_fadvise(d->fd, 0, 0, POSIX_FADV_DONTNEED);
    malloc_trim(0);
    if (getenv("V27_LEGACY_RAM"))
        ram_init_legacy(r, rb, db / 8);
    else
        ram_init_packed(r, rb, db / 8);
    malloc_trim(0);
    // Global bit addresses split into disk-backed and authoritative volatile
    // RAM regions. Sampling and verification use the same split.
    uint64_t total = (db + rb) * 8, split = db * 8;
    size_t n = 24000;
    uint64_t *disk = malloc(n * 8), *ram = malloc(n * 8), *all = malloc(n * 8);
    uint8_t *out = malloc(n);
    int f = open(path, O_RDONLY | O_DIRECT);
    if (f < 0)
        die("direct");
    for (int trial = 0; trial < 2; trial++) {
        size_t nd = 0, nr = 0;
        for (size_t i = 0; i < n; i++) {
            uint64_t k = mix(i + 89712 + trial * n) % total;
            if (k < split)
                disk[nd++] = k;
            else
                ram[nr++] = k - split;
        }
        double t = now();
        queued21(d, f, disk, nd,
                 queue28() > (PS >= 524288 ? 2 : 8) ? (PS >= 524288 ? 2 : 8) : queue28(), 1, out);
        for (size_t i = 0; i < nr; i++) {
            uint64_t k = ram[i], j = k / (PS * 8);
            uint8_t v = encodedbit(ram_ptr(r, j), k % (PS * 8));
            if (v != ((orig(db / 8 + k / 64) >> (k % 64)) & 1))
                exit(3);
        }
        double dt = now() - t;
        printf("mixed_read trial=%d reads=%zu disk=%zu ram=%zu seconds=%.6f per_s=%.2f errors=0\n",
               trial, n, nd, nr, dt, n / dt);
        fflush(stdout);
    }
    close(f);
    // Include endpoints, the tier boundary and a repeated flip in the batch.
    size_t m = 4000, nd = 0, nr = 0;
    for (size_t i = 0; i < m; i++)
        all[i] = mix(i + 12354789) % total;
    all[0] = 0;
    all[1] = total - 1;
    all[2] = split - 1;
    all[3] = split;
    all[4] = all[5];
    for (size_t i = 0; i < m; i++)
        if (all[i] < split)
            disk[nd++] = all[i];
        else
            ram[nr++] = all[i] - split;
    double t = now();
    int qwrite = queue28() > (PS >= 524288 ? 2 : 8) ? (PS >= 524288 ? 2 : 8) : queue28();
    if (getenv("V32_PREFIX_WRITE"))
        write32(d, path, disk, nd, qwrite, PS >= 524288 ? 1 : qwrite < 64 ? 4 : 16);
    else if (getenv("V29_AIO_WRITE") || getenv("V29_SPARSE_SYNC"))
        write29(d, path, disk, nd, qwrite, PS >= 524288 ? 1 : qwrite < 64 ? 4 : 16);
    else
        write22(d, path, disk, nd, qwrite, PS >= 524288 ? 1 : qwrite < 64 ? 4 : 16);
    posix_fadvise(d->fd, 0, 0, POSIX_FADV_DONTNEED);
    malloc_trim(0);
    if (PS >= 524288 && r->ram_arena) {
        // Keep retired RAM extents below a small bounded amount rather than
        // accumulating one full relocation per changed block until the end.
        for (size_t j = 0; j < nr; ++j) {
            size_t local = ram[j] % (PS * 8), page = ram[j] / (PS * 8), off;
            // Stable-length mutations directly change the authoritative arena.
            // Invalidate the sole cache entry before touching the backing bytes.
            invalidate(r);
            if (mutate_encoded(ram_ptr(r, page), local, &off)) {
                ++r->direct;
                continue;
            }
            uint64_t cur = memcg("memory.current"), max = memcg("memory.max");
            if (max && (cur >= max || max - cur < (8UL << 20))) {
                fprintf(
                    stderr,
                    "RAM point-update headroom guard: update=%zu current=%lu limit=%lu holes=%lu\n",
                    j, cur, max, r->arena_end - r->ram_bytes);
                exit(2);
            }
            v19_bits(r, 1, ram + j, 1, out);
            flush_all(r);
            if (r->arena_end - r->ram_bytes >= (512UL << 10))
                ram_compact(r);
        }
    } else {
        v19_bits(r, 1, ram, nr, out);
        flush_all(r);
    }
    if (r->ram_arena) {
        uint64_t before = r->arena_end;
        ram_compact(r);
        printf("ram_compact before=%lu after=%lu reclaimed=%lu reused=%lu\n", before, r->arena_end,
               before - r->arena_end, r->reused);
    }
    printf(
        "mixed_write flips=%zu disk=%zu ram=%zu seconds=%.6f per_s=%.2f ram_direct=%lu ram_fallback=%lu\n",
        m, nd, nr, now() - t, m / (now() - t), r->direct, r->fallback);
    fflush(stdout);
    posix_fadvise(d->fd, 0, 0, POSIX_FADV_DONTNEED);
    v19_close(d);
    d = v19_open(path, db, 0, 65536);
    verify23(d, r, all, m, 0);
    // Optional experiment dispatch. The original buffered SIMD scheduler is
    // the default; comparison mode physically inverts twice and checks each.
    if (!getenv("V27_SKIP_BULK")) {
        int workers = 4;
        size_t chunk = 1UL << 20;
        const char *c = getenv("V25_CHUNK_MIB");
        if (c)
            chunk = strtoull(c, 0, 10) << 20;
        int q = 4;
        if (getenv("V26_Q"))
            q = atoi(getenv("V26_Q"));
        int compare = getenv("V26_COMPARE") != NULL;
        int mapped = getenv("V31_MAPPED") != NULL;
        int streaming = getenv("V32_STREAM") != NULL;
        size_t wave = env28("V32_WAVE_MIB", 64) * MIB28;
        if (wave < PS || wave > 256 * MIB28)
            exit(2);
        size_t mapped_window = env28("V31_WINDOW_MIB", 32) * MIB28;
        int direct = getenv("V26_DIRECT") != NULL;
        int buffered = getenv("V26_BUFFERED") != NULL || compare;
        int reverse = getenv("V26_REVERSE") != NULL;
        int inv = 0;
        for (int i = 0; i < (compare ? 2 : 1); i++) {
            int baseline =
                compare ? ((i == 0) ^ reverse) : (!direct && !buffered && !mapped && !streaming);
            if (getenv("V34_TIGHT"))
                bulk34(d, r, path, chunk);
            else if (baseline)
                bulk25(d, r, workers, chunk, 0);
            else if (streaming)
                bulk32(d, r, workers, chunk, wave);
            else if (mapped)
                bulk31(d, r, workers, mapped_window);
            else if (direct)
                bulk26(d, r, path, workers, chunk, q);
            else
                bulk26_buffered(d, r, workers, chunk, 0);
            inv ^= 1;
            v19_close(d);
            d = v19_open(path, db, 0, 65536);
            verify23(d, r, all, m, inv);
        }
    }
    struct stat st;
    fstat(d->fd, &st);
    printf(
        "final disk_alloc=%lu ram_payload=%lu index=%lu arena_used=%lu arena_holes=%lu arena_virtual=%lu\n",
        st.st_blocks * 512UL, r->ram_bytes,
        d->count * sizeof(E) + r->count * (sizeof(E) + (r->ram ? sizeof(void *) : 0)), r->arena_end,
        r->arena_end ? r->arena_end - r->ram_bytes : 0, r->arena_capacity);
    v19_close(d);
    v19_close(r);
    free(disk);
    free(ram);
    free(all);
    free(out);
    return 0;
}

#endif
