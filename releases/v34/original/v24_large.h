// V20: streaming initialization and bounded parallel cold reads of native packed files.
// Single-owner writes inherited from V19. Read workers run only on a clean, quiescent store.
#include "v24_native.h"
#define CHUNK (4UL << 20)
static void xwrite(int f, const void *p, size_t n, uint64_t o) {
    while (n) {
        ssize_t r = pwrite(f, p, n, o);
        if (r < 0 && errno == EINTR)
            continue;
        if (r <= 0)
            die("stream write");
        p = (const char *)p + r;
        o += r;
        n -= r;
    }
}
static void create_stream(const char *path, uint64_t bytes) {
    int f = open(path, O_RDWR | O_CREAT | O_EXCL, 0600);
    if (f < 0)
        die("stream open");
    uint64_t count = bytes / PS, base = PAD(sizeof(Head) + count * sizeof(E)), off = base,
             at = base;
    E *e = calloc(count, sizeof *e);
    uint8_t *buf = malloc(CHUNK + PS + 128), tmp[PS + 128], sign[MASK + 64];
    uint64_t p[W], l[W];
    if (!e || !buf)
        die("stream alloc");
    size_t used = 0;
    double t = now();
    for (uint64_t i = 0; i < count; i++) {
        for (size_t j = 0; j < W; j++)
            p[j] = orig(i * W + j);
        size_t n = encode(p, tmp, l, sign), cap = PAD(n);
        memset(tmp + n, 0, cap - n);
        e[i] = (E){off, n};
        off += cap;
        memcpy(buf + used, tmp, cap);
        used += cap;
        if (used >= CHUNK) {
            xwrite(f, buf, used, at);
            at += used;
            used = 0;
        }
    }
    if (used)
        xwrite(f, buf, used, at);
    Head h = {MAGIC19, bytes, count};
    xwrite(f, &h, sizeof h, 0);
    xwrite(f, e, count * sizeof *e, sizeof h);
    if (fdatasync(f))
        die("stream sync");
    posix_fadvise(f, 0, 0, POSIX_FADV_DONTNEED);
    struct stat st;
    if (fstat(f, &st))
        die("stat");
    printf("stream bytes=%lu bits=%lu alloc=%lu index=%lu seconds=%.6f\n", bytes, bytes * 8,
           st.st_blocks * 512UL, count * sizeof *e, now() - t);
    fflush(stdout);
    close(f);
    free(buf);
    free(e);
}
typedef struct {
    S *s;
    int fd;
    Req *r;
    uint8_t *out;
    size_t n;
    atomic_size_t next;
    atomic_ulong ios, traffic;
} Job;
static void *cold_worker(void *v) {
    Job *j = v;
    uint8_t *buf;
    if (posix_memalign((void **)&buf, 4096, PS + 8192))
        die("cold buffer");
    size_t pos;
    while ((pos = atomic_fetch_add(&j->next, 1)) < j->n) {
        Req *r = j->r + pos;
        uint64_t i = r->bit / (PS * 8);
        E e = j->s->e[i];
        uint64_t start = e.off & ~4095ULL;
        size_t shift = e.off - start, len = (shift + e.n + 4095) & ~4095UL;
        ssize_t got;
        do {
            got = pread(j->fd, buf, len, start);
        } while (got < 0 && errno == EINTR);
        if (got < 0 || (size_t)got < shift + e.n)
            die("cold read");
        j->out[r->pos] = encodedbit(buf + shift, r->bit % (PS * 8));
        atomic_fetch_add(&j->ios, 1);
        atomic_fetch_add(&j->traffic, got);
    }
    free(buf);
    return NULL;
}
// Order preserved in output. No writer or migration may be active. Cold path bypasses the OS cache.
static void cold(S *s, int f, const uint64_t *ix, size_t n, int workers, uint8_t *out) {
    Req *r = malloc(n * sizeof *r);
    if (!r)
        die("req");
    for (size_t i = 0; i < n; i++)
        r[i] = (Req){ix[i], i};
    Job j = {.s = s, .fd = f, .r = r, .out = out, .n = n};
    pthread_t th[64];
    double t = now();
    for (int i = 0; i < workers; i++)
        if (pthread_create(th + i, 0, cold_worker, &j))
            die("pthread");
    for (int i = 0; i < workers; i++)
        pthread_join(th[i], 0);
    double dt = now() - t;
    for (size_t i = 0; i < n; i++)
        if (out[i] != ((orig(ix[i] / 64) >> (ix[i] % 64)) & 1))
            exit(3);
    printf(
        "cold workers=%d reads=%zu seconds=%.6f reads_per_s=%.2f submitted_read_bytes=%lu errors=0\n",
        workers, n, dt, n / dt, (unsigned long)j.traffic);
    fflush(stdout);
    free(r);
}
static int cmp64(const void *a, const void *b) {
    uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b;
    return (x > y) - (x < y);
}
#ifndef V20_NO_MAIN
int main(int argc, char **argv) {
    if (argc != 3)
        return 2;
    uint64_t bytes = strtoull(argv[1], 0, 10) << 20;
    if (!bytes || bytes % PS)
        return 2;
    const char *path = argv[2];
    setenv("V9_ENTROPY", "1", 1);
    create_stream(path, bytes);
    S *s = v19_open(path, bytes, 0, 4UL << 20);
    int f = open(path, O_RDONLY | O_DIRECT);
    if (f < 0)
        die("direct open");
    size_t n = 6000;
    uint64_t *ix = malloc(n * 8);
    uint8_t *out = malloc(n);
    for (size_t i = 0; i < n; i++)
        ix[i] = mix(i + 89712) % (bytes * 8);
    for (int trial = 0; trial < 2; trial++) {
        int ws[] = {1, 8, 32, 64};
        for (int j = 0; j < 4; j++)
            cold(s, f, ix, n, ws[j], out);
    }
    close(f);
    // Native write path on same out-of-core store, then close/reopen and verify all data.
    size_t m = 4000;
    for (size_t i = 0; i < m; i++)
        ix[i] = mix(i + 12354789) % (bytes * 8);
    ix[0] = 0;
    ix[1] = bytes * 8 - 1;
    ix[2] = ix[3];
    double t = now();
    v19_bits(s, 1, ix, m, out);
    v19_sync(s);
    double dt = now() - t;
    printf(
        "write flips=%zu seconds=%.6f flips_per_s=%.2f direct=%lu fallback=%lu submitted_write_bytes=%lu\n",
        m, dt, m / dt, s->direct, s->fallback, s->traffic);
    fflush(stdout);
    v19_close(s);
    if (getenv("V20_SPLIT")) {
        free(ix);
        free(out);
        return 0;
    }
    qsort(ix, m, 8, cmp64);
    s = v19_open(path, bytes, 0, 4UL << 20);
    uint64_t *p = malloc(CHUNK), k = 0, err = 0;
    t = now();
    for (uint64_t i = 0; i < bytes; i += CHUNK) {
        size_t len = bytes - i < CHUNK ? bytes - i : CHUNK;
        v19_read(s, i, (uint8_t *)p, len);
        for (size_t j = 0; j < len / 8; j++) {
            uint64_t word = i / 8 + j, w = orig(word);
            while (k < m && ix[k] / 64 == word) {
                w ^= 1ULL << (ix[k] % 64);
                k++;
            }
            err += p[j] != w;
        }
    }
    dt = now() - t;
    struct rusage r;
    getrusage(RUSAGE_SELF, &r);
    printf("verify bits=%lu seconds=%.6f errors=%lu flips_consumed=%lu peak_RSS_KiB=%ld\n",
           bytes * 8, dt, err, k, r.ru_maxrss);
    fflush(stdout);
    v19_close(s);
    free(p);
    free(ix);
    free(out);
    if (unlink(path))
        die("unlink");
    return err || k != m ? 3 : 0;
}
#endif
