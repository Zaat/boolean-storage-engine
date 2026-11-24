#ifndef V31_MAPPED_H
#define V31_MAPPED_H
/* Physical in-place inversion through bounded shared mappings. Each worker owns
 * disjoint encoded extents. Sync before unmap/drop; no crash-atomic guarantee. */
static void bulk31(S *d, S *r, int workers, size_t requested) {
    if (workers < 1 || workers > 16 || requested < PS)
        exit(2);
    invalidate(d);
    invalidate(r);
    uint64_t count = d->count, traffic = 0, waves = 0;
    size_t page = (size_t)sysconf(_SC_PAGESIZE);
    if (!page || (page & (page - 1)))
        exit(2);
    int sorted = 1;
    for (uint64_t i = 1; i < count; ++i)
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
            die("mapped order");
        for (uint64_t i = 0; i < count; ++i)
            order[i] = ORDER_KEY(d, i);
        ORDER_SORT(order, count, d);
    }
#define ID31(i) (order ? ORDER_ID(order[(i)]) : (i))
    uint64_t limit = memcg("memory.max"), cur = memcg("memory.current");
    size_t window = requested;
    const size_t reserve = 32UL << 20;
    if (limit) {
        if (cur >= limit || limit - cur <= reserve)
            exit(2);
        uint64_t available = (limit - cur - reserve) / 2;
        if (available < window)
            window = available;
    }
    if (window < PS + page)
        exit(2);
    double t = now();
    for (uint64_t a = 0; a < count;) {
        E *first = d->e + ID31(a);
        uint64_t start = first->off & ~(uint64_t)(page - 1);
        uint64_t stop = first->off + CAP(first), b = a + 1;
        while (b < count) {
            E *e = d->e + ID31(b);
            uint64_t end = e->off + CAP(e);
            if (e->off < stop)
                exit(3);
            if (end - start > window)
                break;
            stop = end;
            ++b;
        }
        size_t len = stop - start;
        if (stop > d->end || len > window)
            exit(3);
        uint8_t *p = mmap(NULL, len, PROT_READ | PROT_WRITE, MAP_SHARED, d->fd, start);
        if (p == MAP_FAILED)
            die("mapped bulk mmap");
#pragma omp parallel for num_threads(workers) schedule(static) reduction(+ : traffic)
        for (uint64_t k = a; k < b; ++k) {
            E *e = d->e + ID31(k);
            if (invert_encoded(p + e->off - start) != e->n)
                exit(3);
            traffic += CAP(e);
        }
        if (msync(p, len, MS_SYNC))
            die("mapped bulk sync");
        if (munmap(p, len))
            die("mapped bulk unmap");
        posix_fadvise(d->fd, start, len, POSIX_FADV_DONTNEED);
        ++waves;
        a = b;
    }
    if (fdatasync(d->fd))
        die("mapped bulk fdatasync");
#pragma omp parallel for num_threads(workers) schedule(static)
    for (uint64_t i = 0; i < r->count; ++i)
        if (invert_encoded(ram_ptr(r, i)) != r->e[i].n)
            exit(3);
    double dt = now() - t;
    printf(
        "bulk31 mapped workers=%d window=%zu waves=%lu sorted=%d seconds=%.6f logical_Gbps=%.3f extent_bytes=%lu\n",
        workers, window, waves, sorted, dt, (d->bytes + r->bytes) * 8 / dt / 1e9, traffic);
    fflush(stdout);
    free(order);
#undef ID31
}
#endif
