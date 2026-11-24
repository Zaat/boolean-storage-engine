#ifndef V34_TIGHT_H
#define V34_TIGHT_H
/* Serial aligned read-modify-write preserves boundary sectors, holes, and
 * the header. No two operations own the same sector concurrently. */
static void bulk34(S *d, S *r, const char *path, size_t chunk) {
    const size_t sector = 4096;
    if (chunk < PS + 16 || chunk > (4UL << 20))
        exit(2);
    invalidate(d);
    invalidate(r);
    if (fdatasync(d->fd))
        die("bulk34 pre-sync");
    posix_fadvise(d->fd, 0, 0, POSIX_FADV_DONTNEED);
    uint64_t limit = memcg("memory.max"), cur = memcg("memory.current");
    if (limit && (cur >= limit || limit - cur < (12UL << 20))) {
        fprintf(stderr, "bulk34 headroom guard: current=%lu limit=%lu\n", cur, limit);
        exit(2);
    }
    int fd = open(path, O_RDWR | O_DIRECT);
    if (fd < 0)
        die("bulk34 direct open");
    Order30 *order = malloc(d->count * sizeof(*order));
    uint8_t *buf = NULL;
    if (!order || posix_memalign((void **)&buf, sector, chunk + 2 * sector + 128))
        die("bulk34 workspace");
    for (uint64_t i = 0; i < d->count; ++i)
        order[i] = ORDER_KEY(d, i);
    ORDER_SORT(order, d->count, d);
    double t = now();
    uint64_t traffic = 0, groups = 0, pages = 0;
    for (uint64_t a = 0; a < d->count;) {
        E first = d->e[ORDER_ID(order[a])];
        uint64_t start = first.off & ~(sector - 1UL), stop = first.off + CAP(&first);
        uint64_t b = a + 1;
        while (b < d->count) {
            E e = d->e[ORDER_ID(order[b])];
            if (e.off < stop)
                exit(3);
            if ((getenv("V34_PUNCH") && e.off != stop) || e.off + CAP(&e) - start > chunk)
                break;
            stop = e.off + CAP(&e);
            ++b;
        }
        size_t len = (stop - start + sector - 1) & ~(sector - 1UL);
        if (stop > d->end || len > chunk + 2 * sector)
            exit(3);
        ssize_t got;
        do {
            got = pread(fd, buf, len, start);
        } while (got < 0 && errno == EINTR);
        if (got < 0 || (uint64_t)got < stop - start)
            die("bulk34 short read");
        memset(buf + got, 0, len - got + 64);
        for (uint64_t k = a; k < b; ++k) {
            E e = d->e[ORDER_ID(order[k])];
            if (invert_encoded(buf + e.off - start) != e.n)
                exit(3);
            ++pages;
        }
        ssize_t wrote;
        do {
            wrote = pwrite(fd, buf, len, start);
        } while (wrote < 0 && errno == EINTR);
        if (wrote != (ssize_t)len)
            die("bulk34 short write");
        traffic += len;
        ++groups;
        a = b;
    }
    if (pages != d->count || ftruncate(fd, d->end) || fdatasync(fd) || close(fd))
        die("bulk34 finish");
    free(buf);
    free(order);
#pragma omp parallel for num_threads(4)
    for (uint64_t i = 0; i < r->count; ++i)
        if (invert_encoded(ram_ptr(r, i)) != r->e[i].n)
            exit(3);
    double dt = now() - t;
    printf(
        "bulk34 direct serial groups=%lu pages=%lu seconds=%.6f logical_Gbps=%.3f write_bytes=%lu\n",
        groups, pages, dt, (d->bytes + r->bytes) * 8 / dt / 1e9, traffic);
    fflush(stdout);
}
#endif
