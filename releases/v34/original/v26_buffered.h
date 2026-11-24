#ifndef V26_BUFFERED_H
#define V26_BUFFERED_H
/* Persistent worker team and byte-budgeted sync waves. */
static void bulk26_buffered(S *d, S *r, int workers, size_t requested, int recode) {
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
    uint64_t *order = NULL;
    if (!sorted) {
        if (count >= (1ULL << 24) || d->end >= (1ULL << 43))
            exit(2);
        order = malloc(count * 8);
        if (!order)
            die("bulk order");
        for (uint64_t i = 0; i < count; i++)
            order[i] = (((uint64_t)d->e[i].off / 8) << 24) | i;
        qsort(order, count, 8, cmpoff);
    }
#define ID25(k) (order ? (order[(k)] & 0xffffffUL) : (k))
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
    // Limit the estimated dirty span by available cgroup headroom, retaining
    // fixed worker buffers across waves. Coalesce cache-drop hints per wave.
    uint64_t max = memcg("memory.max"), cur = memcg("memory.current");
    uint64_t dirty_limit = 128UL << 20;
    if (max) {
        uint64_t avail = max > cur ? max - cur : 0;
        if (avail / 4 < dirty_limit)
            dirty_limit = avail / 4;
    }
    if (dirty_limit < chunk)
        dirty_limit = chunk;
    size_t base = 0, end = 0, waves = 0;
#pragma omp parallel num_threads(workers) reduction(+ : traffic)
    {
        uint8_t *buf = malloc(chunk + 128);
        if (!buf)
            die("bulk buffered buffer");
        uint64_t page[W], lit[W];
        uint8_t sign[MASK + 64], tmp[PS + 128];
        while (base < ng) {
#pragma omp single
            {
                uint64_t bytes = 0;
                end = base;
                do {
                    bytes += g[end++].len;
                } while (end < ng && bytes < dirty_limit && g[end].len <= dirty_limit - bytes);
            }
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
#pragma omp single
            {
                if (fdatasync(d->fd))
                    die("bulk buffered sync");
                uint64_t start = g[base].off, stop = g[end - 1].off + g[end - 1].len;
                posix_fadvise(d->fd, start, stop - start, POSIX_FADV_DONTNEED);
                base = end;
                waves++;
            }
        }
        free(buf);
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
        "bulk26_buffered mode=%s workers=%d chunk=%zu groups=%zu sorted=%d waves=%zu dirty_limit=%lu seconds=%.6f logical_Gbps=%.3f disk_write_Gbps=%.3f write_bytes=%lu\n",
        recode ? "recode" : "SIMD", workers, chunk, ng, sorted, waves, dirty_limit, dt,
        (d->bytes + r->bytes) * 8 / dt / 1e9, traffic * 8 / dt / 1e9, traffic);
    fflush(stdout);
    free(g);
    free(order);
#undef ID25
}

#endif
