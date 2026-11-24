#ifndef V32_BULK_H
#define V32_BULK_H
/* Bounded streaming group scheduler. A single producer builds a wave of
 * disjoint physically ordered live extents, persistent workers invert them,
 * then the owner synchronizes and drops the entire clean span. No full-store
 * group array, no lazy inversion, no writes into holes. Clean-sync only. */
#define V32_MAX_GROUPS 256
static void bulk32(S *d, S *r, int workers, size_t requested, size_t wave_bytes) {
    if (workers < 1 || workers > 16 || requested < PS || wave_bytes < PS)
        exit(2);
    invalidate(d);
    invalidate(r);
    uint64_t count = d->count, next = 0, traffic = 0, groups = 0, waves = 0;
    // Fast path: logical page order already matches physical extent order.
    // Otherwise sort compact page IDs, never move the stored bytes.
    int sorted = 1;
    for (uint64_t i = 1; i < count; i++)
        if (d->e[i].off < d->e[i - 1].off) {
            sorted = 0;
            break;
        }
    Order30 *order = NULL;
    if (!sorted) {
        if (count >= (1ULL << 24))
            exit(2);
        order = malloc(count * sizeof(*order));
        if (!order)
            die("bulk32 order");
        for (uint64_t i = 0; i < count; i++)
            order[i] = ORDER_KEY(d, i);
        ORDER_SORT(order, count, d);
    }
#define ID32(k) (order ? ORDER_ID(order[(k)]) : (k))
    size_t chunk = budget25(workers, requested);
    Bulk25 g[V32_MAX_GROUPS];
    size_t ng = 0;
    uint64_t min_wave = UINT64_MAX, max_wave = 0, advise_errors = 0;
    double t = now();
#pragma omp parallel num_threads(workers) reduction(+ : traffic)
    {
        uint8_t *buf = malloc(chunk + 128);
        if (!buf)
            die("bulk32 buffer");
        while (1) {
#pragma omp single
            {
                ng = 0;
                uint64_t bytes = 0, cap = wave_bytes;
                uint64_t limit = memcg("memory.max"), cur = memcg("memory.current");
                if (limit) {
                    uint64_t reserve = 32UL << 20;
                    uint64_t avail =
                        limit > cur && limit - cur > reserve ? limit - cur - reserve : 0;
                    /* One group must fit even if clean cache remains charged.
                     * Leave conservative extra headroom for filesystem metadata. */
                    if (avail / 2 < cap)
                        cap = avail / 2;
                    if (cap < PS + 128 && next < count) {
                        posix_fadvise(d->fd, 0, 0, POSIX_FADV_DONTNEED);
                        cur = memcg("memory.current");
                        avail = limit > cur && limit - cur > reserve ? limit - cur - reserve : 0;
                        cap = avail / 2;
                        if (cap < PS + 128) {
                            fprintf(stderr, "bulk32 wave headroom insufficient\n");
                            exit(2);
                        }
                    }
                }
                size_t group_limit = chunk;
                if (cap < group_limit)
                    group_limit = cap;
                // A wave covers only live, non-overlapping extents. Adjacent
                // extents can share one I/O request; gaps must remain untouched.
                while (next < count && ng < V32_MAX_GROUPS) {
                    uint64_t a = next, b = a + 1;
                    E *first = d->e + ID32(a);
                    uint64_t off = first->off, len = CAP(first);
                    if (len > group_limit || off > d->end || len > d->end - off)
                        exit(3);
                    while (b < count) {
                        E *e = d->e + ID32(b);
                        size_t z = CAP(e);
                        if (e->off < off + len)
                            exit(3);
                        if (e->off != off + len || z > group_limit - len)
                            break;
                        len += z;
                        b++;
                    }
                    if (ng && len > cap - bytes)
                        break;
                    g[ng++] = (Bulk25){a, b, off, len};
                    next = b;
                    bytes += len;
                    if (bytes >= cap)
                        break;
                }
                if (ng) {
                    if (bytes < min_wave)
                        min_wave = bytes;
                    if (bytes > max_wave)
                        max_wave = bytes;
                }
            }
            if (!ng)
                break;
            // OpenMP barriers publish the completed wave and keep buffers
            // live until every disjoint group has been physically rewritten.
#pragma omp for schedule(static)
            for (size_t j = 0; j < ng; j++) {
                Bulk25 *x = g + j;
                nread(d, buf, x->len, x->off);
                for (uint64_t k = x->a; k < x->b; k++) {
                    E *e = d->e + ID32(k);
                    if (invert_encoded(buf + e->off - x->off) != e->n)
                        exit(3);
                }
                xwrite(d->fd, buf, x->len, x->off);
                traffic += x->len;
            }
#pragma omp single
            {
                // Synchronize before dropping the clean file-backed cache.
                // A failure can leave a partially inverted file; no rollback.
                if (fdatasync(d->fd))
                    die("bulk32 sync");
                uint64_t start = g[0].off & ~4095ULL;
                uint64_t stop = (g[ng - 1].off + g[ng - 1].len + 4095) & ~4095ULL;
                if (posix_fadvise(d->fd, start, stop - start, POSIX_FADV_DONTNEED))
                    advise_errors++;
                groups += ng;
                waves++;
            }
        }
        free(buf);
    }
#pragma omp parallel for num_threads(workers) schedule(static)
    for (uint64_t i = 0; i < r->count; i++)
        if (invert_encoded(ram_ptr(r, i)) != r->e[i].n)
            exit(3);
    double dt = now() - t;
    printf(
        "bulk32 workers=%d chunk=%zu groups=%lu waves=%lu min_wave=%lu max_wave=%lu sorted=%d seconds=%.6f logical_Gbps=%.3f write_bytes=%lu advice_errors=%lu\n",
        workers, chunk, groups, waves, min_wave == UINT64_MAX ? 0 : min_wave, max_wave, sorted, dt,
        (d->bytes + r->bytes) * 8 / dt / 1e9, traffic, advise_errors);
    fflush(stdout);
    free(order);
#undef ID32
}
#endif
