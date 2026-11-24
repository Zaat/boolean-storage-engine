// V25: bounded, parallel physical inversion of packed native extents.
// Quiescent single-owner store, clean-sync persistence only. No lazy inversion.
// Writes only live adjacent extents, never overwrites holes or indexes.
#include <limits.h>
typedef struct {
    uint64_t a, b, off, len;
} Bulk25;
static size_t budget25(int workers, size_t requested) {
    uint64_t max = memcg("memory.max"), cur = memcg("memory.current"), reserve = 32UL << 20;
    size_t target = requested;
    if (max && max > cur && max - cur > reserve) {
        uint64_t avail = (max - cur - reserve) / workers / 2;
        if (avail < target)
            target = avail;
    } else if (max)
        target = 0;
    if (target < PS + 128) {
        fprintf(stderr, "bulk memory headroom insufficient: current=%lu limit=%lu\n", cur, max);
        exit(2);
    }
    return target;
}
static void bulk25(S *d, S *r, int workers, size_t requested, int recode) {
    if (workers < 1 || workers > 16)
        exit(2);
    invalidate(d);
    invalidate(r);
    size_t chunk = budget25(workers, requested);
    uint64_t count = d->count;
    // Sort physical offsets only when required (e.g. after relocating pages).
    int sorted = 1;
    for (uint64_t i = 1; i < count; i++)
        if (d->e[i].off < d->e[i - 1].off) {
            sorted = 0;
            break;
        }
    Order30 *order = NULL;
    if (!sorted) {
        if (count >= (1ULL << 24) || d->end >= (1ULL << 43))
            exit(2);
        order = malloc(count * sizeof(*order));
        if (!order)
            die("bulk order");
        for (uint64_t i = 0; i < count; i++)
            order[i] = ORDER_KEY(d, i);
        ORDER_SORT(order, count, d);
    }
#define ID25(k) (order ? ORDER_ID(order[(k)]) : (k))
    size_t ng = 0, gcap = 1024;
    Bulk25 *g = malloc(gcap * sizeof *g);
    if (!g)
        die("bulk groups");
    for (uint64_t a = 0; a < count;) {
        uint64_t i = ID25(a), off = d->e[i].off, len = CAP(d->e + i), b = a + 1;
        while (b < count) {
            E *e = d->e + ID25(b);
            size_t z = CAP(e);
            if (e->off != off + len || len + z > chunk)
                break;
            len += z;
            b++;
        }
        if (ng == gcap) {
            gcap *= 2;
            Bulk25 *p = realloc(g, gcap * sizeof *g);
            if (!p)
                die("bulk group grow");
            g = p;
        }
        g[ng++] = (Bulk25){a, b, off, len};
        a = b;
    }
    double t = now();
    uint64_t traffic = 0;
    // bounded dirty windows; sync before dropping cache each wave
    size_t wave = workers * 8;
    for (size_t base = 0; base < ng; base += wave) {
        size_t end = base + wave < ng ? base + wave : ng;
#pragma omp parallel num_threads(workers) reduction(+ : traffic)
        {
            uint8_t *buf = malloc(chunk + 128);
            if (!buf)
                die("bulk buffer");
            uint64_t page[W], lit[W];
            uint8_t sign[MASK + 64], tmp[PS + 128];
#pragma omp for schedule(dynamic, 1)
            for (size_t j = base; j < end; j++) {
                Bulk25 *x = g + j;
                nread(d, buf, x->len, x->off);
                for (uint64_t k = x->a; k < x->b; k++) {
                    E *e = d->e + ID25(k);
                    uint8_t *p = buf + ((uint64_t)e->off - x->off);
                    size_t n;
                    if (recode) {
                        memcpy(tmp, p, e->n);
                        memset(tmp + e->n, 0, 64);
                        decode(tmp, page);
                        for (size_t z = 0; z < W; z++)
                            page[z] = ~page[z];
                        n = encode(page, tmp, lit, sign);
                        if (n != e->n)
                            exit(3);
                        memcpy(p, tmp, n);
                    } else
                        n = invert_encoded(p);
                    if (n != e->n)
                        exit(3);
                }
                xwrite(d->fd, buf, x->len, x->off);
                traffic += x->len;
            }
            free(buf);
        }
        if (fdatasync(d->fd))
            die("bulk sync");
        for (size_t j = base; j < end; j++)
            posix_fadvise(d->fd, g[j].off, g[j].len, POSIX_FADV_DONTNEED);
    }
#pragma omp parallel for num_threads(workers) schedule(static)
    for (uint64_t i = 0; i < r->count; i++) {
        uint8_t *p = ram_ptr(r, i);
        size_t n;
        if (recode) {
            uint64_t page[W], lit[W];
            uint8_t sign[MASK + 64], tmp[PS + 128];
            memcpy(tmp, p, r->e[i].n);
            memset(tmp + r->e[i].n, 0, 64);
            decode(tmp, page);
            for (size_t z = 0; z < W; z++)
                page[z] = ~page[z];
            n = encode(page, tmp, lit, sign);
            if (n != r->e[i].n)
                exit(3);
            memcpy(p, tmp, n);
        } else
            n = invert_encoded(p);
        if (n != r->e[i].n)
            exit(3);
    }
    double dt = now() - t;
    printf(
        "bulk25 mode=%s workers=%d chunk=%zu groups=%zu sorted=%d seconds=%.6f logical_Gbps=%.3f disk_write_Gbps=%.3f write_bytes=%lu\n",
        recode ? "recode" : "SIMD", workers, chunk, ng, sorted, dt,
        (d->bytes + r->bytes) * 8 / dt / 1e9, traffic * 8 / dt / 1e9, traffic);
    fflush(stdout);
    free(g);
    free(order);
#undef ID25
}
