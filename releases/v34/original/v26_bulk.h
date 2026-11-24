#ifndef V26_BULK_H
#define V26_BULK_H
/* Bounded aligned Linux AIO inversion. Single-owner/quiescent store only.
 * Each aligned window owns disjoint sectors. Pages straddling windows and
 * header/EOF edge pages are handled after all direct I/O has drained.
 * The disk format and encoded lengths do not change. No crash atomicity. */
#define ALIGN26 4096UL
#define MAXQ26 32

typedef struct {
    uint64_t start, first, last;
} Window26;

static uint64_t id26(const uint64_t *order, uint64_t k) {
    return order ? order[k] & 0xffffffULL : k;
}

static int eligible26(E e, uint64_t base, uint64_t end, size_t chunk) {
    uint64_t start = e.off / chunk * chunk;
    return start >= base && start <= end && chunk <= end - start &&
           CAP(&e) <= start + chunk - e.off;
}

/* Submit and drain a bounded batch. Short I/O is a hard error. */
static void aio26(aio_context_t ctx, int fd, Window26 *w, uint8_t **buf, size_t n, size_t chunk,
                  int write) {
    struct iocb cb[MAXQ26], *ptr[MAXQ26];
    struct io_event ev[MAXQ26];
    unsigned char seen[MAXQ26] = {0};
    for (size_t j = 0; j < n; j++) {
        cb[j] = (struct iocb){.aio_data = j,
                              .aio_lio_opcode = write ? IOCB_CMD_PWRITE : IOCB_CMD_PREAD,
                              .aio_fildes = fd,
                              .aio_buf = (uintptr_t)buf[j],
                              .aio_nbytes = chunk,
                              .aio_offset = w[j].start};
        ptr[j] = &cb[j];
    }
    size_t sent = 0, got = 0;
    while (got < n) {
        if (sent < n) {
            long x = syscall(SYS_io_submit, ctx, n - sent, ptr + sent);
            if (x > 0)
                sent += x;
            else if (x < 0 && errno != EAGAIN && errno != EINTR)
                die("bulk26 submit");
        }
        if (sent == got) {
            sched_yield();
            continue;
        }
        long x = syscall(SYS_io_getevents, ctx, 1, sent - got, ev, NULL);
        if (x < 0 && errno == EINTR)
            continue;
        if (x <= 0)
            die("bulk26 events");
        for (long j = 0; j < x; j++) {
            uint64_t k = ev[j].data;
            if (k >= sent || seen[k] || ev[j].res != (int64_t)chunk || ev[j].res2) {
                fprintf(stderr, "bulk26 incomplete/invalid direct I/O: %lld\n",
                        (long long)ev[j].res);
                exit(3);
            }
            seen[k] = 1;
        }
        got += x;
    }
}

static void bulk26(S *d, S *r, const char *path, int workers, size_t requested, int q) {
    if (workers < 1 || workers > 16 || q < 1 || q > MAXQ26)
        exit(2);
    invalidate(d);
    invalidate(r);
    if (fdatasync(d->fd))
        die("bulk26 pre-sync");
    posix_fadvise(d->fd, 0, 0, POSIX_FADV_DONTNEED);
    uint64_t *order = NULL;
    int sorted = 1;
    for (uint64_t i = 1; i < d->count; i++) {
        if (d->e[i].off < d->e[i - 1].off) {
            sorted = 0;
            break;
        }
    }
    if (!sorted) {
        if (d->count >= (1ULL << 24) || d->end >= (1ULL << 43))
            exit(2);
        order = malloc(d->count * sizeof(*order));
        if (!order)
            die("bulk26 order");
        for (uint64_t i = 0; i < d->count; i++)
            order[i] = ((d->e[i].off / 8ULL) << 24) | i;
        qsort(order, d->count, sizeof(*order), cmpoff);
    }
    size_t chunk = budget25(q, requested) & ~(ALIGN26 - 1);
    if (chunk < 2 * PS) {
        fprintf(stderr, "bulk26 chunk too small\n");
        exit(2);
    }
    int fd = open(path, O_RDWR | O_DIRECT);
    if (fd < 0)
        die("bulk26 direct open");
    aio_context_t ctx = 0;
    if (syscall(SYS_io_setup, q, &ctx))
        die("bulk26 setup");
    uint8_t *buf[MAXQ26];
    Window26 win[MAXQ26];
    for (int j = 0; j < q; j++)
        if (posix_memalign((void **)&buf[j], ALIGN26, chunk))
            die("bulk26 buffer");
    uint64_t k = 0, direct_pages = 0, edge_pages = 0, windows = 0, edge_bytes = 0;
    double t = now();
    while (k < d->count) {
        size_t n = 0;
        while (n < (size_t)q && k < d->count) {
            E e = d->e[id26(order, k)];
            if (!eligible26(e, d->base, d->end, chunk)) {
                k++;
                continue;
            }
            uint64_t start = e.off / chunk * chunk, first = k++;
            while (k < d->count && d->e[id26(order, k)].off < start + chunk)
                k++;
            win[n++] = (Window26){start, first, k};
        }
        if (!n)
            break;
        aio26(ctx, fd, win, buf, n, chunk, 0);
#pragma omp parallel for num_threads(workers) reduction(+ : direct_pages)
        for (size_t j = 0; j < n; j++) {
            for (uint64_t x = win[j].first; x < win[j].last; x++) {
                E e = d->e[id26(order, x)];
                if (!eligible26(e, d->base, d->end, chunk))
                    continue;
                if (invert_encoded(buf[j] + e.off - win[j].start) != e.n)
                    exit(3);
                direct_pages++;
            }
        }
        aio26(ctx, fd, win, buf, n, chunk, 1);
        windows += n;
    }
    if (fdatasync(fd))
        die("bulk26 direct sync");
    if (syscall(SYS_io_destroy, ctx))
        die("bulk26 destroy");
    close(fd);
    for (int j = 0; j < q; j++)
        free(buf[j]);
/* No buffered and direct writes overlap in time. Boundary extents are
     * disjoint, but may share a sector; buffered pwrite preserves other bytes. */
#pragma omp parallel for num_threads(workers) reduction(+ : edge_pages, edge_bytes) schedule(static)
    for (uint64_t j = 0; j < d->count; j++) {
        E e = d->e[id26(order, j)];
        if (eligible26(e, d->base, d->end, chunk))
            continue;
        _Alignas(8) uint8_t tmp[PS + 128];
        nread(d, tmp, e.n, e.off);
        if (invert_encoded(tmp) != e.n)
            exit(3);
        xwrite(d->fd, tmp, e.n, e.off);
        edge_pages++;
        edge_bytes += e.n;
    }
    if (direct_pages + edge_pages != d->count)
        exit(3);
    if (fdatasync(d->fd))
        die("bulk26 edge sync");
    posix_fadvise(d->fd, 0, 0, POSIX_FADV_DONTNEED);
#pragma omp parallel for num_threads(workers)
    for (uint64_t i = 0; i < r->count; i++)
        if (invert_encoded(ram_ptr(r, i)) != r->e[i].n)
            exit(3);
    double dt = now() - t;
    uint64_t traffic = windows * chunk + edge_bytes;
    printf(
        "bulk26 workers=%d q=%d chunk=%zu windows=%lu direct_pages=%lu edge_pages=%lu seconds=%.6f logical_Gbps=%.3f write_bytes=%lu\n",
        workers, q, chunk, windows, direct_pages, edge_pages, dt,
        (d->bytes + r->bytes) * 8 / dt / 1e9, traffic);
    fflush(stdout);
    free(order);
}
#endif
