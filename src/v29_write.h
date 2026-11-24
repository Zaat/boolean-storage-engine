#ifndef V29_WRITE_H
#define V29_WRITE_H
// Clean-close only. The caller owns a quiescent, disk-only store with an empty
// decoded cache. Extent allocation maintains its hole list during this batch.
// A fresh reopen reconstructs and validates the complete extent layout.
static void sparse_sync29(S *s, const uint64_t *dirty, size_t count) {
    uint64_t holes = 0;
    for (size_t j = 0; j < s->hn; j++)
        holes += s->holes[j].len;
    if (holes > s->end / 10 && holes > 65536) {
        v19_sync(s);
        printf("sparse_sync29 fallback=1 dirty_entries=%zu\n", count);
        return;
    }
    uint64_t bytes = 0, spans = 0;
    // Dirty entry IDs are unique and ascending (requests sorted by page).
    // Merge nearby index updates within a 4 KiB metadata region.
    for (size_t j = 0; j < count;) {
        uint64_t a = dirty[j], b = a + 1;
        size_t k = j + 1;
        while (k < count && dirty[k] - b <= 8 && dirty[k] / 512 == a / 512) {
            b = dirty[k++] + 1;
        }
        size_t n = (b - a) * sizeof(E);
        nwrite(s, s->e + a, n, sizeof(Head) + a * sizeof(E));
        bytes += n;
        spans++;
        j = k;
    }
    if (fsync(s->fd))
        die("sparse sync29");
    printf(
        "sparse_sync29 fallback=0 dirty_entries=%zu index_bytes=%lu index_full_bytes=%lu spans=%lu\n",
        count, bytes, s->count * sizeof(E), spans);
}
static void write29(S *s, const char *path, const uint64_t *ix, size_t m, int q, int workers) {
    if (q < 1 || q > Q22 || workers < 1 || workers > 64)
        exit(2);
    int direct = getenv("V29_AIO_WRITE") != NULL;
    int sparse = getenv("V29_SPARSE_SYNC") != NULL;
    if (s->ram_count || s->ram_arena || s->ram)
        exit(2);
    for (size_t j = 0; j < s->cn; j++)
        if (s->c[j].key != NONE)
            exit(2);
    uint64_t *dirty = malloc((m ? m : 1) * sizeof(*dirty));
    size_t n_dirty = 0;
    if (!dirty)
        die("dirty index");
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
    aio_context_t ctx = 0;
    if (direct && syscall(SYS_io_setup, q, &ctx))
        die("write29 io_setup");
    struct iocb cb[Q22], *ptr[Q22];
    struct io_event ev[Q22];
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
        // Read all pages before modifying or reallocating any extent in this batch.
        if (direct) {
            for (int j = 0; j < n; j++) {
                W22 *x = w + j;
                uint64_t start = x->off & ~4095ULL;
                size_t shift = x->off - start, len = (shift + x->n + 4095) & ~4095UL;
                cb[j] = (struct iocb){.aio_data = j,
                                      .aio_lio_opcode = IOCB_CMD_PREAD,
                                      .aio_fildes = f,
                                      .aio_buf = (uintptr_t)buf[j],
                                      .aio_nbytes = len,
                                      .aio_offset = start};
                ptr[j] = cb + j;
            }
            int sent = 0, got = 0;
            while (got < n) {
                if (sent < n) {
                    long z = syscall(SYS_io_submit, ctx, n - sent, ptr + sent);
                    if (z > 0)
                        sent += z;
                    else if (z < 0 && errno != EAGAIN && errno != EINTR)
                        die("write29 submit");
                }
                if (sent == got)
                    continue;
                long z = syscall(SYS_io_getevents, ctx, 1, sent - got, ev, NULL);
                if (z < 0 && errno == EINTR)
                    continue;
                if (z <= 0)
                    die("write29 events");
                for (long k = 0; k < z; k++) {
                    int j = ev[k].data;
                    W22 *x = w + j;
                    size_t shift = x->off & 4095ULL;
                    if (ev[k].res < 0) {
                        errno = -ev[k].res;
                        die("write29 read");
                    }
                    if ((uint64_t)ev[k].res < shift + x->n)
                        die("write29 short read");
                    reads += ev[k].res;
                    memcpy(x->data, buf[j] + shift, x->n);
                }
                got += z;
            }
        }
#pragma omp parallel for num_threads(workers) schedule(static) reduction(+ : reads)
        for (int j = 0; j < n; j++) {
            W22 *x = w + j;
            if (!direct) {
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
                dirty[n_dirty++] = x->i;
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
#pragma omp parallel for num_threads(workers) schedule(static)
        for (int j = 0; j < n; j++) {
            W22 *x = w + j;
            xwrite(s->fd, x->data + x->lo, x->len, x->off);
        }
        groups += n;
        // Final sync only, as in buffered V22. No concurrent external access.
    }
    if (direct && syscall(SYS_io_destroy, ctx))
        die("write29 destroy");
    close(f);
    if (sparse)
        sparse_sync29(s, dirty, n_dirty);
    else
        v19_sync(s);
    double dt = now() - t;
    printf(
        "write29 aio=%d sparse=%d q=%d workers=%d flips=%zu groups=%lu seconds=%.6f flips_per_s=%.2f direct=%lu fallback=%lu submitted_read_bytes=%lu payload_write_bytes=%lu writes=%lu\n",
        direct, sparse, q, workers, m, groups, dt, m / dt, s->direct, s->fallback, reads, traffic,
        writes);
    fflush(stdout);
    for (int j = 0; j < q; j++) {
        free(w[j].data);
        free(buf[j]);
    }
    free(dirty);
    free(r);
}
#endif
