// V22: bounded write pipeline; parallel cold reads, parallel codec, serialized allocation,
// parallel buffered exact-byte writes. No concurrent external access; clean sync only.
// V21: parallel streaming compression, sector coalescing and bounded Linux AIO reads.
// Reuses V20 format and V19 single-owner writes. Benchmark-only; quiescent read phases.
#define V20_NO_MAIN
#include "v24_large.h"
#include <omp.h>
#define BATCH21 512
#define STRIDE21 (PS + 128)
#define RANGE21 ((PS >= (64UL << 10)) ? (PS + 8192) : (64UL << 10))
static void stream21(const char *path, uint64_t bytes, int workers) {
    int f = open(path, O_RDWR | O_CREAT | O_EXCL, 0600);
    if (f < 0)
        die("stream21 open");
    uint64_t count = bytes / PS, base = PAD(sizeof(Head) + count * sizeof(E)), off = base,
             at = base;
    E *e = calloc(count, sizeof *e);
    uint8_t *encoded = malloc(BATCH21 * STRIDE21), *buf = malloc(CHUNK + STRIDE21);
    size_t sz[BATCH21];
    if (!e || !encoded || !buf)
        die("stream21 alloc");
    size_t used = 0;
    double t = now();
    for (uint64_t i = 0; i < count; i += BATCH21) {
        size_t n = count - i < BATCH21 ? count - i : BATCH21;
#pragma omp parallel for num_threads(workers) schedule(static)
        for (size_t k = 0; k < n; k++) {
            uint64_t p[W], l[W];
            uint8_t sign[MASK + 64];
            uint8_t *d = encoded + k * STRIDE21;
            for (size_t j = 0; j < W; j++)
                p[j] = orig((i + k) * W + j);
            size_t z = encode(p, d, l, sign);
            sz[k] = z;
            memset(d + z, 0, PAD(z) - z);
        }
        for (size_t k = 0; k < n; k++) {
            size_t cap = PAD(sz[k]);
            e[i + k] = (E){off, sz[k]};
            off += cap;
            memcpy(buf + used, encoded + k * STRIDE21, cap);
            used += cap;
            if (used >= CHUNK) {
                xwrite(f, buf, used, at);
                at += used;
                used = 0;
            }
        }
    }
    if (used)
        xwrite(f, buf, used, at);
    Head h = {MAGIC19, bytes, count};
    xwrite(f, &h, sizeof h, 0);
    xwrite(f, e, count * sizeof *e, sizeof h);
    if (fdatasync(f))
        die("stream21 sync");
    posix_fadvise(f, 0, 0, POSIX_FADV_DONTNEED);
    struct stat st;
    if (fstat(f, &st))
        die("stat");
    printf("init workers=%d bytes=%lu bits=%lu alloc=%lu index=%lu seconds=%.6f\n", workers, bytes,
           bytes * 8, st.st_blocks * 512UL, count * sizeof *e, now() - t);
    fflush(stdout);
    close(f);
    free(e);
    free(encoded);
    free(buf);
}
typedef struct {
    uint64_t start, end, bit;
    size_t pos;
    E e;
} P21;
typedef struct {
    uint64_t start, end;
    size_t a, b;
} G21;
static int cmp21(const void *a, const void *b) {
    uint64_t x = ((const P21 *)a)->start, y = ((const P21 *)b)->start;
    return (x > y) - (x < y);
}
static void queued21(S *s, int f, const uint64_t *ix, size_t n, int q, int merge, uint8_t *out) {
    double t = now();
    P21 *p = malloc(n * sizeof *p);
    G21 *g = malloc(n * sizeof *g);
    if (!p || !g)
        die("plan alloc");
    for (size_t i = 0; i < n; i++) {
        E e = s->e[ix[i] / (PS * 8)];
        p[i] = (P21){e.off & ~4095ULL, (e.off + e.n + 4095) & ~4095ULL, ix[i], i, e};
    }
    if (merge)
        qsort(p, n, sizeof *p, cmp21);
    size_t ng = 0;
    for (size_t i = 0; i < n; i++) {
        if (merge && ng && p[i].start <= g[ng - 1].end && p[i].end - g[ng - 1].start <= RANGE21) {
            if (p[i].end > g[ng - 1].end)
                g[ng - 1].end = p[i].end;
            g[ng - 1].b = i + 1;
        } else
            g[ng++] = (G21){p[i].start, p[i].end, i, i + 1};
    }
    aio_context_t ctx = 0;
    if (syscall(SYS_io_setup, q, &ctx))
        die("io_setup");
    struct iocb *cb = calloc(q, sizeof *cb), **ptr = calloc(q, sizeof *ptr);
    struct io_event *ev = calloc(q, sizeof *ev);
    uint8_t **buf = calloc(q, sizeof *buf);
    if (!cb || !ptr || !ev || !buf)
        die("aio alloc");
    for (int j = 0; j < q; j++)
        if (posix_memalign((void **)&buf[j], 4096, RANGE21 + 4096))
            die("aio buffer");
    uint64_t traffic = 0;
    for (size_t base = 0; base < ng; base += q) {
        int m = ng - base < q ? ng - base : q;
        for (int j = 0; j < m; j++) {
            G21 *a = g + base + j;
            cb[j] = (struct iocb){.aio_data = j,
                                  .aio_lio_opcode = IOCB_CMD_PREAD,
                                  .aio_fildes = f,
                                  .aio_buf = (uintptr_t)buf[j],
                                  .aio_nbytes = a->end - a->start,
                                  .aio_offset = a->start};
            ptr[j] = cb + j;
        }
        int sent = 0, got = 0;
        while (got < m) {
            if (sent < m) {
                long r = syscall(SYS_io_submit, ctx, m - sent, ptr + sent);
                if (r > 0)
                    sent += r;
                else if (r < 0 && errno != EAGAIN && errno != EINTR)
                    die("io_submit");
            }
            if (sent == got)
                continue;
            long r = syscall(SYS_io_getevents, ctx, 1, sent - got, ev, NULL);
            if (r < 0 && errno == EINTR)
                continue;
            if (r <= 0)
                die("io_getevents");
            for (int a = 0; a < r; a++) {
                int j = ev[a].data;
                G21 *h = g + base + j;
                if (ev[a].res < 0) {
                    errno = -ev[a].res;
                    die("aio read");
                }
                size_t z = ev[a].res;
                traffic += z;
                for (size_t k = h->a; k < h->b; k++) {
                    size_t shift = p[k].e.off - h->start;
                    if (shift + p[k].e.n > z) {
                        fprintf(stderr, "short aio\n");
                        exit(3);
                    }
                    out[p[k].pos] = encodedbit(buf[j] + shift, p[k].bit % (PS * 8));
                }
            }
            got += r;
        }
    }
    if (syscall(SYS_io_destroy, ctx))
        die("destroy");
    for (int j = 0; j < q; j++)
        free(buf[j]);
    free(buf);
    free(cb);
    free(ptr);
    free(ev);
    free(p);
    free(g);
    double dt = now() - t;
    for (size_t i = 0; i < n; i++)
        if (out[i] != ((orig(ix[i] / 64) >> (ix[i] % 64)) & 1))
            exit(3);
    printf(
        "queued depth=%d merge=%d reads=%zu requests=%zu seconds=%.6f reads_per_s=%.2f submitted_read_bytes=%lu errors=0\n",
        q, merge, n, ng, dt, n / dt, traffic);
    fflush(stdout);
}
int v21_main(int argc, char **argv) {
    if (argc < 4)
        return 2;
    const char *op = argv[1], *path = argv[3];
    uint64_t bytes = strtoull(argv[2], 0, 10) << 20;
    if (!bytes || bytes % PS)
        return 2;
    setenv("V9_ENTROPY", "1", 1);
    if (!strcmp(op, "init")) {
        stream21(path, bytes, argc > 4 ? atoi(argv[4]) : 4);
        return 0;
    }
    S *s = v19_open(path, bytes, 0, 4UL << 20);
    size_t n = 12000;
    uint64_t *ix = malloc(n * 8);
    uint8_t *out = malloc(n);
    if (!ix || !out)
        die("request alloc");
    if (!strcmp(op, "read")) {
        int f = open(path, O_RDONLY | O_DIRECT);
        if (f < 0)
            die("direct open");
        int hot = argc > 4 ? atoi(argv[4]) : 0;
        for (size_t i = 0; i < n; i++)
            ix[i] = hot && i % 5 ? ((mix(i + 371) % 64) * (PS * 8) + mix(i + 342) % (PS * 8))
                                 : mix(i + 89712) % (bytes * 8);
        for (int r = 0; r < 2; r++) {
            printf("trial=%d hotspot=%d\n", r, hot);
            cold(s, f, ix, n, 64, out);
            queued21(s, f, ix, n, 32, 0, out);
            queued21(s, f, ix, n, 64, 1, out);
            queued21(s, f, ix, n, 128, 1, out);
        }
        close(f);
    } else if (!strcmp(op, "write")) {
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
    } else
        return 2;
    v19_close(s);
    free(ix);
    free(out);
    return 0;
}
#define Q22 128
typedef struct {
    size_t a, b, n, lo, hi, len;
    uint64_t i, off, direct, fallback;
    uint8_t *data;
} W22;
static void write22(S *s, const char *path, const uint64_t *ix, size_t m, int q, int workers) {
    if (q < 1 || q > Q22 || workers < 1 || workers > 64)
        exit(2);
    int direct = getenv("V22_DIRECT") != NULL;
    int f = open(path, O_RDONLY | (direct ? O_DIRECT : 0));
    if (f < 0)
        die("read open");
    Req *r = malloc(m * sizeof *r);
    if (!r)
        die("requests");
    for (size_t j = 0; j < m; j++) {
        if (ix[j] >= s->bytes * 8)
            exit(2);
        r[j] = (Req){ix[j], j};
    }
    qsort(r, m, sizeof *r, reqcmp);
    W22 w[Q22] = {0};
    uint8_t *buf[Q22];
    for (int j = 0; j < q; j++) {
        buf[j] = NULL;
        if (direct && posix_memalign((void **)&buf[j], 4096, PS + 8192))
            die("buf");
        w[j].data = malloc(PS + 128);
        if (!w[j].data)
            die("data");
    }
    double t = now();
    uint64_t groups = 0, reads = 0, writes = 0, traffic = 0;
    for (size_t a = 0; a < m;) {
        int n = 0;
        for (; n < q && a < m; n++) {
            W22 *x = w + n;
            x->a = a;
            x->i = r[a].bit / (PS * 8);
            size_t b = a + 1;
            while (b < m && r[b].bit / (PS * 8) == x->i)
                b++;
            x->b = b;
            a = b;
            E e = s->e[x->i];
            x->n = e.n;
            x->off = e.off;
            x->lo = SIZE_MAX;
            x->hi = 0;
            x->direct = x->fallback = 0;
        }
#pragma omp parallel for num_threads(workers) schedule(static) reduction(+ : reads)
        for (int j = 0; j < n; j++) {
            W22 *x = w + j;
            uint64_t start = x->off & ~4095ULL;
            size_t shift = x->off - start, len = (shift + x->n + 4095) & ~4095UL;
            if (direct) {
                ssize_t got;
                do {
                    got = pread(f, buf[j], len, start);
                } while (got < 0 && errno == EINTR);
                if (got < 0 || (size_t)got < shift + x->n)
                    die("read");
                reads += got;
                memcpy(x->data, buf[j] + shift, x->n);
            } else {
                nread(s, x->data, x->n, x->off);
                reads += x->n;
            }
            memset(x->data + x->n, 0, 64);
            size_t k = x->a;
            for (; k < x->b; k++) {
                size_t off;
                if (!mutate_encoded(x->data, r[k].bit % (PS * 8), &off))
                    break;
                x->direct++;
                if (off < x->lo)
                    x->lo = off;
                if (off + 1 > x->hi)
                    x->hi = off + 1;
            }
            if (k < x->b) {
                uint64_t page[W], lit[W];
                uint8_t sign[MASK + 64];
                x->fallback = x->b - k;
                decode(x->data, page);
                for (; k < x->b; k++) {
                    size_t b = r[k].bit % (PS * 8);
                    page[b / 64] ^= 1ULL << (b % 64);
                }
                x->n = encode(page, x->data, lit, sign);
                x->lo = 0;
                x->hi = x->n;
            }
        }
        // All old data loaded; serial allocation guarantees disjoint destinations.
        for (int j = 0; j < n; j++) {
            W22 *x = w + j;
            E *e = s->e + x->i;
            size_t cap = PAD(x->n);
            if (cap != CAP(e) || x->n != e->n) {
                if (cap > CAP(e)) {
                    uint64_t o = take(s, cap);
                    addhole(s, e->off, CAP(e));
                    e->off = o;
                } else if (cap < CAP(e))
                    addhole(s, e->off + cap, CAP(e) - cap);
                e->n = x->n;
                memset(x->data + x->n, 0, cap - x->n);
                x->lo = 0;
                x->hi = cap;
            }
            s->direct += x->direct;
            s->fallback += x->fallback;
            x->len = x->hi - x->lo;
            x->off = e->off + x->lo;
            traffic += x->len;
            writes++;
        }
#if BLOCK_SHIFT >= 16
        if (getenv("V34_PUNCH")) {
            struct statvfs fs;
            uint64_t worst = 1UL << 20;
            for (int j = 0; j < n; ++j)
                worst += w[j].len + 8192;
            if (fstatvfs(s->fd, &fs) || (uint64_t)fs.f_bavail * fs.f_frsize < worst) {
                fprintf(stderr, "disk relocation headroom guard\n");
                exit(2);
            }
        }
#endif
#pragma omp parallel for num_threads(workers) schedule(static)
        for (int j = 0; j < n; j++) {
            W22 *x = w + j;
            xwrite(s->fd, x->data + x->lo, x->len, x->off);
        }
        groups += n;
        if (direct && fdatasync(s->fd))
            die("batch sync");
#if BLOCK_SHIFT >= 16
        if (fdatasync(s->fd))
            die("large geometry batch sync");
        for (int j = 0; j < n; ++j)
            posix_fadvise(s->fd, w[j].off & ~4095ULL,
                          ((w[j].off % 4096) + w[j].len + 4095) & ~4095UL, POSIX_FADV_DONTNEED);
#endif
    }
    close(f);
    v19_sync(s);
    double dt = now() - t;
    printf(
        "parallel_write q=%d workers=%d flips=%zu groups=%lu seconds=%.6f flips_per_s=%.2f direct=%lu fallback=%lu submitted_read_bytes=%lu payload_write_bytes=%lu writes=%lu\n",
        q, workers, m, groups, dt, m / dt, s->direct, s->fallback, reads, traffic, writes);
    fflush(stdout);
    for (int j = 0; j < q; j++) {
        free(w[j].data);
        free(buf[j]);
    }
    free(r);
}
int v22_main(int argc, char **argv) {
    if (argc < 4 || strcmp(argv[1], "qwrite"))
        return v21_main(argc, argv);
    uint64_t bytes = strtoull(argv[2], 0, 10) << 20;
    setenv("V9_ENTROPY", "1", 1);
    S *s = v19_open(argv[3], bytes, 0, 4UL << 20);
    size_t m = 4000;
    uint64_t ix[4000];
    for (size_t i = 0; i < m; i++)
        ix[i] = mix(i + 12354789) % (bytes * 8);
    ix[0] = 0;
    ix[1] = bytes * 8 - 1;
    ix[2] = ix[3];
    write22(s, argv[3], ix, m, argc > 4 ? atoi(argv[4]) : 128, argc > 5 ? atoi(argv[5]) : 16);
    v19_close(s);
    return 0;
}
