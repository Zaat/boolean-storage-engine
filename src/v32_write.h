#ifndef V32_WRITE_H
#define V32_WRITE_H
/* Compute a stable encoded mutation from header/tag bytes only. No generated data.
 * Single flips use the prefix plus the target byte; multi-flip or representation
 * changes use the complete page. Counts are submitted read bytes, not device I/O. */
// Return 1 only when a bit flip preserves the current encoded length/layout.
// Return 0 to require full-page decode/re-encode. The caller validates offsets.
static int locate32(const uint8_t *p, size_t local, size_t *changed, unsigned *mask) {
    uint32_t h[4];
    memcpy(h, p, 16);
    size_t word = local / 64, b = local % 64, off;
    unsigned m;
    const uint8_t *tag = p + 16;
    if (h[0] == 0) {
        off = 16 + local / 8;
        m = 1U << (local % 8);
    } else if (h[0] == 1) {
        if (!(tag[word / 8] & (1U << (word % 8))))
            return 0;
        size_t r = maskrank(tag, word);
        off = ((16 + MASK + h[2] + 7) & ~7UL) + r * 8 + b / 8;
        m = 1U << (b % 8);
    } else if (h[0] == 3) {
        unsigned code = (tag[word / 4] >> (2 * (word % 4))) & 3;
        if (!code)
            return 0;
        if (b < 2) {
            unsigned z = code <= h[3] ? code - 1 : code;
            z ^= 1U << b;
            if (z == h[3])
                return 0;
            unsigned nc = z < h[3] ? z + 1 : z;
            off = 16 + word / 4;
            m = (code ^ nc) << (2 * (word % 4));
        } else {
            size_t r = tagrank(tag, word);
            size_t q = r / 4 * 248 + (r / 4 < h[1] / 4 ? (r % 4) * 62 : (r % 4) * 64) + b - 2;
            off = ((16 + 2 * MASK + h[2] + 7) & ~7UL) + q / 8;
            m = 1U << (q % 8);
        }
    } else
        return 0;
    *mask = m;
    *changed = off;
    return 1;
}

// Single-owner grouped writes: parallel reads first, serial extent allocation,
// then disjoint writes and metadata sync. Clean-close persistence, not a WAL.
static void write32(S *s, const char *path, const uint64_t *ix, size_t m, int q, int workers) {
    if (q < 1 || q > Q22 || workers < 1 || workers > 64)
        exit(2);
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
    int f = open(path, O_RDONLY);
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
    for (int j = 0; j < q; j++) {
        w[j].data = malloc(PS + 128);
        if (!w[j].data)
            die("data");
    }
    double t = now();
    uint64_t groups = 0, reads = 0, writes = 0, traffic = 0, prefix_hits = 0;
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
#pragma omp parallel for num_threads(workers) schedule(static) reduction(+ : reads, prefix_hits)
        for (int j = 0; j < n; j++) {
            W22 *x = w + j;
            if (x->b == x->a + 1) {
                size_t head = x->n < 16 + 2 * MASK ? x->n : 16 + 2 * MASK;
                nread(s, x->data, head, x->off);
                reads += head;
                size_t off;
                unsigned mask;
                if (locate32(x->data, r[x->a].bit % (PS * 8), &off, &mask)) {
                    if (off >= x->n)
                        exit(3);
                    if (off >= head) {
                        nread(s, x->data + off, 1, x->off + off);
                        reads++;
                    }
                    x->data[off] ^= mask;
                    x->lo = off;
                    x->hi = off + 1;
                    x->direct = 1;
                    prefix_hits++;
                    continue;
                }
                if (head < x->n) {
                    nread(s, x->data + head, x->n - head, x->off + head);
                    reads += x->n - head;
                }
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
    close(f);
    if (sparse)
        sparse_sync29(s, dirty, n_dirty);
    else
        v19_sync(s);
    double dt = now() - t;
    printf(
        "write32 prefix_hits=%lu sparse=%d q=%d workers=%d flips=%zu groups=%lu seconds=%.6f flips_per_s=%.2f direct=%lu fallback=%lu submitted_read_bytes=%lu payload_write_bytes=%lu writes=%lu\n",
        prefix_hits, sparse, q, workers, m, groups, dt, m / dt, s->direct, s->fallback, reads,
        traffic, writes);
    fflush(stdout);
    for (int j = 0; j < q; j++) {
        free(w[j].data);
    }
    free(dirty);
    free(r);
}
#endif
