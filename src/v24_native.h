// Single-owner native packed store; clean-sync persistence, NOT crash atomic.
#ifndef BLOCK_SHIFT
#define BLOCK_SHIFT 14
#endif
#if BLOCK_SHIFT != 14 && BLOCK_SHIFT != 15 && BLOCK_SHIFT != 16 && BLOCK_SHIFT != 17 &&            \
    BLOCK_SHIFT != 19
#error "native packed store supports 16, 32, 64, 128 or 512 KiB blocks"
#endif
#define main v18_benchmark_main
#include "hybrid_v18.c"
#undef main
#define PS BLK
#define NONE UINT64_MAX
#define PAD(n) (((n) + 7) & ~7UL)
// Eight-byte extent entry. Disk offsets identify physical encoded bytes;
// RAM arena offsets use the same field but belong to a separate address space.
#if BLOCK_SHIFT >= 16
#define EXTENT_LENGTH_BITS (BLOCK_SHIFT + 1)
#else
#define EXTENT_LENGTH_BITS 16
#endif
#define EXTENT_OFFSET_BITS (64 - EXTENT_LENGTH_BITS)
typedef struct {
    uint64_t off : EXTENT_OFFSET_BITS, n : EXTENT_LENGTH_BITS;
} E;
_Static_assert(sizeof(E) == 8, "compact extent");
#define CAP(e) PAD((e)->n)
#define E_RAM ((1ULL << EXTENT_OFFSET_BITS) - 1)
typedef struct {
    uint64_t key;
    uint32_t n, lo, hi;
    _Alignas(8) uint8_t data[PS + 128];
} CSlot;
typedef struct {
    uint64_t off, len;
} V19Hole;
typedef struct {
    uint64_t magic, bytes, count;
} Head;
#if defined(V40_POOL_BENCH)
// A V40 base requires its corresponding replacement-word sidecar.
#define MAGIC19 (0x0030344b43415000ULL | BLOCK_SHIFT)
#elif BLOCK_SHIFT >= 16
#define MAGIC19 (0x0033344b43415000ULL | BLOCK_SHIFT)
#elif BLOCK_SHIFT == 15
#define MAGIC19 0x0035324b43415056ULL
#else
#define MAGIC19 0x0034324b43415056ULL
#endif
// This implementation is single threaded per shard. Errors fail closed via process exit.
typedef struct {
    int fd;
    uint64_t bytes, count, base, end;
    E *e;
    uint8_t **ram;
    // Optional RAM-only packed arena; E.off is a byte offset into this mapping.
    uint8_t *ram_arena;
    uint64_t arena_end, arena_capacity;
    uint64_t ram_bytes, ram_count;
    V19Hole *holes;
    size_t hn, hcap;
    CSlot *c;
    size_t cn;
    uint64_t hits, misses, flushes, traffic, reused, compacts, direct, fallback;
    uint64_t page[W], lit[W];
    uint8_t tmp[PS + 64], sign[MASK + 64];
} S;
static uint8_t *ram_ptr(S *s, uint64_t i) {
    if (s->ram_arena)
        return s->ram_arena + s->e[i].off;
    return s->ram ? s->ram[i] : NULL;
}
static void nread(S *s, void *p, size_t n, uint64_t o) {
    while (n) {
        ssize_t r = pread(s->fd, p, n, o);
        if (r < 0 && errno == EINTR)
            continue;
        if (r <= 0)
            die("v19 pread");
        p = (char *)p + r;
        o += r;
        n -= r;
    }
}
static void nwrite(S *s, const void *p, size_t n, uint64_t o) {
    s->traffic += n;
    while (n) {
        ssize_t r = pwrite(s->fd, p, n, o);
        if (r < 0 && errno == EINTR)
            continue;
        if (r <= 0)
            die("v19 pwrite");
        p = (const char *)p + r;
        o += r;
        n -= r;
    }
}
static void addhole(S *s, uint64_t o, uint64_t n) {
    if (!n)
        return;
    if (s->hn == s->hcap) {
        s->hcap = s->hcap ? 2 * s->hcap : 256;
        s->holes = realloc(s->holes, s->hcap * sizeof(V19Hole));
        if (!s->holes)
            die("holes");
    }
    s->holes[s->hn++] = (V19Hole){o, n};
#if BLOCK_SHIFT >= 16
    /* Return only whole filesystem sectors completely inside a retired
     * extent. Boundary sectors still belong to neighboring live extents. */
    if (!s->ram_arena && s->fd >= 0 && getenv("V34_PUNCH")) {
        uint64_t start = (o + 4095) & ~4095ULL, end = (o + n) & ~4095ULL;
        if (end > start &&
            fallocate(s->fd, FALLOC_FL_PUNCH_HOLE | FALLOC_FL_KEEP_SIZE, start, end - start))
            die("punch retired extent");
    }
#endif
}
static uint64_t take(S *s, size_t n) {
    size_t best = s->hn;
    for (size_t i = 0; i < s->hn; i++)
        if (s->holes[i].len >= n && (best == s->hn || s->holes[i].len < s->holes[best].len)) {
            best = i;
            if (s->holes[i].len == n)
                break;
        }
    if (best == s->hn) {
        uint64_t o = s->end;
        s->end += n;
        return o;
    }
    V19Hole *h = s->holes + best;
    uint64_t o = h->off;
    h->off += n;
    h->len -= n;
    if (!h->len)
        *h = s->holes[--s->hn];
    s->reused += n;
    return o;
}
// For a 48-bit offset, 8-byte alignment leaves 45 bits; this implementation
// uses a 40-bit offset unit + 24-bit page ID for an 8 TiB / 256 GiB logical bound.
static int cmpoff(const void *a, const void *b) {
    uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b;
    return (x > y) - (x < y);
}
#ifdef V30_COMPACT_ORDER
// Sort 32-bit page identifiers directly by their full 48-bit offsets.
// qsort_r uses the store as context; no global comparator state.
static int cmpindex30(const void *a, const void *b, void *ctx) {
    const S *s = ctx;
    uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b;
    uint64_t u = s->e[x].off, v = s->e[y].off;
    return u != v ? (u > v) - (u < v) : (x > y) - (x < y);
}
typedef uint32_t Order30;
#define ORDER_KEY(s, i) ((uint32_t)(i))
#define ORDER_ID(x) (x)
#define ORDER_SORT(p, n, s) qsort_r(p, n, sizeof(*(p)), cmpindex30, s)
#else
typedef uint64_t Order30;
#define ORDER_KEY(s, i) ((((uint64_t)(s)->e[i].off / 8) << 24) | (i))
#define ORDER_ID(x) ((x) & 0xffffffUL)
#define ORDER_SORT(p, n, s) qsort(p, n, sizeof(*(p)), cmpoff)
#endif
// Reconstruct holes from the live index and reject invalid/overlapping extents.
// Optional compaction is performed under exclusive ownership.
static void layout(S *s, int compact) {
    if (s->count >= (1ULL << 24) || s->end >= (1ULL << 43)) {
        fprintf(stderr, "layout bounds\n");
        exit(2);
    }
    uint64_t prev = 0;
    int sorted = 1;
    size_t count = 0;
    for (uint64_t i = 0; i < s->count; i++) {
        if (s->ram && s->ram[i])
            continue;
        uint64_t off = s->e[i].off;
        if (count && off < prev)
            sorted = 0;
        prev = off;
        count++;
    }
    Order30 *order = NULL;
    if (!sorted) {
        order = malloc(count * sizeof(*order));
        if (!order)
            die("layout");
        size_t j = 0;
        for (uint64_t i = 0; i < s->count; i++)
            if (!s->ram || !s->ram[i])
                order[j++] = ORDER_KEY(s, i);
        ORDER_SORT(order, count, s);
    }
    s->hn = 0;
    uint64_t cur = s->base, k = 0;
    for (size_t j = 0; j < count; j++) {
        uint64_t i;
        if (order)
            i = ORDER_ID(order[j]);
        else {
            while (s->ram && s->ram[k])
                k++;
            i = k++;
        }
        E *e = s->e + i;
        size_t cap = CAP(e);
        if (e->off % 8 || e->off < cur || e->n < 16 || e->n > PS + 16 || e->off > s->end ||
            cap > s->end - e->off) {
            fprintf(stderr, "invalid extent i=%lu off=%lu cur=%lu cap=%zu end=%lu\n", i,
                    (uint64_t)e->off, cur, cap, s->end);
            exit(2);
        }
        if (compact && e->off != cur) {
            nread(s, s->tmp, cap, e->off);
            nwrite(s, s->tmp, cap, cur);
            e->off = cur;
        } else if (e->off > cur)
            addhole(s, cur, e->off - cur);
        cur = e->off + cap;
    }
    free(order);
    if (cur < s->end) {
        if (ftruncate(s->fd, cur))
            die("truncate");
        s->end = cur;
    }
    if (compact)
        s->compacts++;
}
// Packed RAM is a RAM-only store. Relocation does not invalidate cache keys.
// Move live RAM extents in physical order, update offsets, then release
// unused committed pages. The virtual arena reservation is not stored data.
static void ram_compact(S *s) {
    Order30 *order = malloc(s->count * sizeof(*order));
    if (!order)
        die("RAM compact order");
    for (uint64_t i = 0; i < s->count; i++)
        order[i] = ORDER_KEY(s, i);
    ORDER_SORT(order, s->count, s);
    uint64_t cur = 0;
    for (uint64_t j = 0; j < s->count; j++) {
        E *e = s->e + ORDER_ID(order[j]);
        size_t cap = CAP(e);
        if (e->off < cur || e->off > s->arena_end || cap > s->arena_end - e->off)
            die("RAM compact extent");
        memmove(s->ram_arena + cur, s->ram_arena + e->off, cap);
        e->off = cur;
        cur += cap;
    }
    free(order);
    if (cur != s->ram_bytes)
        die("RAM compact accounting");
    // Release only entire unused OS pages. Keep the last live page intact.
    uint64_t ps = sysconf(_SC_PAGESIZE);
    uint64_t a = (cur + 64 + ps - 1) / ps * ps;
    uint64_t b = s->arena_end / ps * ps;
    if (b > a && madvise(s->ram_arena + a, b - a, MADV_DONTNEED))
        die("RAM compact madvise");
    s->arena_end = cur;
    s->hn = 0;
    s->compacts++;
}
static uint64_t ram_take(S *s, size_t cap) {
    for (int attempt = 0; attempt < 2; attempt++) {
        size_t best = s->hn;
        for (size_t j = 0; j < s->hn; j++)
            if (s->holes[j].len >= cap && (best == s->hn || s->holes[j].len < s->holes[best].len)) {
                best = j;
                if (s->holes[j].len == cap)
                    break;
            }
        if (best < s->hn) {
            V19Hole *h = s->holes + best;
            uint64_t off = h->off;
            h->off += cap;
            h->len -= cap;
            if (!h->len)
                *h = s->holes[--s->hn];
            s->reused += cap;
            return off;
        }
        if (cap <= s->arena_capacity - s->arena_end - 64) {
            uint64_t off = s->arena_end;
            s->arena_end += cap;
            return off;
        }
        if (attempt == 0)
            ram_compact(s);
    }
    fprintf(stderr, "RAM arena exhausted\n");
    exit(2);
}
static void store(S *s, CSlot *c) {
    if (c->key == NONE || c->lo == UINT32_MAX)
        return;
    uint64_t i = c->key;
    E *e = s->e + i;
    size_t cap = PAD(c->n);
    if (s->ram_arena) {
        size_t old = CAP(e);
        if (cap > old) {
            uint64_t off = ram_take(s, cap);
            // Compaction may have moved this page; consult its current offset.
            addhole(s, e->off, old);
            e->off = off;
        } else if (cap < old) {
            addhole(s, e->off + cap, old - cap);
        }
        memcpy(ram_ptr(s, i), c->data, c->n);
        memset(ram_ptr(s, i) + c->n, 0, cap - c->n);
        s->ram_bytes = s->ram_bytes - old + cap;
        e->n = c->n;
    } else if (s->ram && s->ram[i]) {
        uint8_t *p = realloc(s->ram[i], cap);
        if (!p)
            die("ram resize");
        s->ram[i] = p;
        s->ram_bytes += cap;
        s->ram_bytes -= CAP(e);
        memcpy(p, c->data, cap);
        e->n = c->n;
    } else if (c->n == e->n && cap == CAP(e) && c->hi <= c->n) {
        nwrite(s, c->data + c->lo, c->hi - c->lo, e->off + c->lo);
    } else {
        if (cap > CAP(e)) {
            uint64_t o = take(s, cap);
            addhole(s, e->off, CAP(e));
            e->off = o;
        } else if (cap < CAP(e))
            addhole(s, e->off + cap, CAP(e) - cap);
        memset(c->data + c->n, 0, cap - c->n);
        nwrite(s, c->data, cap, e->off);
        e->n = c->n;
    }
    c->lo = UINT32_MAX;
    c->hi = 0;
    s->flushes++;
}
static CSlot *slot(S *s, uint64_t i) {
    CSlot *c = s->c + i % s->cn;
    if (c->key == i) {
        s->hits++;
        return c;
    }
    s->misses++;
    store(s, c);
    E *e = s->e + i;
    c->key = i;
    c->n = e->n;
    c->lo = UINT32_MAX;
    c->hi = 0;
    memset(c->data + e->n, 0, 64);
    if (ram_ptr(s, i))
        memcpy(c->data, ram_ptr(s, i), e->n);
    else
        nread(s, c->data, e->n, e->off);
    return c;
}
static void flush_all(S *s) {
    for (size_t j = 0; j < s->cn; j++)
        store(s, s->c + j);
}
static void recode(S *s, CSlot *c) {
    c->n = encode(s->page, c->data, s->lit, s->sign);
    memset(c->data + c->n, 0, 64);
    c->lo = 0;
    c->hi = c->n;
}
static void invalidate(S *s) {
    flush_all(s);
    for (size_t j = 0; j < s->cn; j++)
        s->c[j].key = NONE;
}
void *v19_open(const char *path, uint64_t n, int create, size_t budget) {
    if (!n || n % PS || n > UINT64_MAX / 8)
        return NULL;
    S *s = calloc(1, sizeof(*s));
    if (!s)
        die("store");
    s->bytes = n;
    s->count = n / PS;
    s->base = PAD(sizeof(Head) + s->count * sizeof(E));
    s->e = calloc(s->count, sizeof(E));
    s->ram = NULL;
    s->cn = budget / sizeof(CSlot);
    if (!s->cn)
        s->cn = 1;
    s->c = calloc(s->cn, sizeof(CSlot));
    if (!s->e || !s->c)
        die("store arrays");
    for (size_t j = 0; j < s->cn; j++)
        s->c[j].key = NONE;
    s->fd = open(path, O_RDWR | (create ? O_CREAT | O_EXCL : 0), 0600);
    if (s->fd < 0)
        die("open store");
    if (create) {
        size_t len = encode(s->page, s->tmp, s->lit, s->sign);
        s->end = s->base;
        for (uint64_t i = 0; i < s->count; i++) {
            s->e[i] = (E){s->end, len};
            nwrite(s, s->tmp, PAD(len), s->end);
            s->end += PAD(len);
        }
    } else {
        Head h;
        nread(s, &h, sizeof h, 0);
        if (h.magic != MAGIC19 || h.bytes != n || h.count != s->count)
            exit(2);
        nread(s, s->e, s->count * sizeof(E), sizeof h);
        struct stat st;
        if (fstat(s->fd, &st))
            die("stat");
        s->end = st.st_size;
        layout(s, 0);
    }
    return s;
}
void v19_put(S *s, uint64_t o, const uint8_t *p, size_t n) {
    if (o > s->bytes || n > s->bytes - o)
        exit(2);
    while (n) {
        size_t j = o % PS, k = PS - j;
        if (k > n)
            k = n;
        CSlot *c = slot(s, o / PS);
        if (j || k != PS)
            decode(c->data, s->page);
        memcpy((uint8_t *)s->page + j, p, k);
        recode(s, c);
        o += k;
        p += k;
        n -= k;
    }
}
void v19_read(S *s, uint64_t o, uint8_t *p, size_t n) {
    if (o > s->bytes || n > s->bytes - o)
        exit(2);
    while (n) {
        size_t j = o % PS, k = PS - j;
        if (k > n)
            k = n;
        CSlot *c = slot(s, o / PS);
        decode(c->data, s->page);
        memcpy(p, (uint8_t *)s->page + j, k);
        o += k;
        p += k;
        n -= k;
    }
}
// Sort by page, keep original positions for reads and duplicate-flip parity.
typedef struct {
    uint64_t bit;
    uint32_t pos;
} Req;
static int reqcmp(const void *a, const void *b) {
    uint64_t x = ((const Req *)a)->bit / (PS * 8), y = ((const Req *)b)->bit / (PS * 8);
    return (x > y) - (x < y);
}
void v19_bits(S *s, int flip, const uint64_t *ix, size_t n, uint8_t *out) {
    if (n > UINT32_MAX)
        exit(2);
    Req *r = malloc((n ? n : 1) * sizeof(*r));
    if (!r)
        die("requests");
    for (size_t j = 0; j < n; j++) {
        if (ix[j] >= s->bytes * 8)
            exit(2);
        r[j] = (Req){ix[j], j};
    }
    qsort(r, n, sizeof(*r), reqcmp);
    int force = getenv("V19_FORCE_RECODE") != NULL;
    for (size_t a = 0; a < n;) {
        uint64_t i = r[a].bit / (PS * 8);
        size_t b = a + 1;
        while (b < n && r[b].bit / (PS * 8) == i)
            b++;
        CSlot *c = slot(s, i);
        if (!flip) {
            if (b - a > 32) {
                decode(c->data, s->page);
                for (size_t j = a; j < b; j++) {
                    size_t k = r[j].bit % (PS * 8);
                    out[r[j].pos] = (s->page[k / 64] >> (k % 64)) & 1;
                }
            } else
                for (size_t j = a; j < b; j++)
                    out[r[j].pos] = encodedbit(c->data, r[j].bit % (PS * 8));
        } else {
            size_t j = a;
            for (; j < b && !force; j++) {
                size_t off;
                if (!mutate_encoded(c->data, r[j].bit % (PS * 8), &off))
                    break;
                s->direct++;
                if (off < c->lo)
                    c->lo = off;
                if (off + 1 > c->hi)
                    c->hi = off + 1;
            }
            if (j < b) {
                s->fallback += b - j;
                decode(c->data, s->page);
                for (; j < b; j++) {
                    size_t k = r[j].bit % (PS * 8);
                    s->page[k / 64] ^= 1ULL << (k % 64);
                }
                recode(s, c);
            }
        }
        a = b;
    }
    free(r);
}
// Exclusive authoritative compressed pages in RAM; disk extents reclaimed by compaction.
// No persistent checkpoint while RAM tier populated; sync returns all pages to disk.
void v19_tier(S *s, uint64_t pages) {
    if (s->ram_arena) {
        fprintf(stderr, "RAM-only arena cannot migrate to disk\n");
        exit(2);
    }
    if (pages > s->count)
        pages = s->count;
    invalidate(s);
    if (!s->ram) {
        s->ram = calloc(s->count, sizeof(void *));
        if (!s->ram)
            die("tier index");
    }
    for (uint64_t i = 0; i < s->count; i++) {
        E *e = s->e + i;
        if (i < pages && !s->ram[i]) {
            uint8_t *p = malloc(CAP(e));
            if (!p)
                die("tier");
            nread(s, p, CAP(e), e->off);
            s->ram[i] = p;
            s->ram_bytes += CAP(e);
            s->ram_count++;
            addhole(s, e->off, CAP(e));
            e->off = E_RAM;
        } else if (i >= pages && s->ram[i]) {
            e->off = take(s, CAP(e));
            nwrite(s, s->ram[i], CAP(e), e->off);
            free(s->ram[i]);
            s->ram[i] = NULL;
            s->ram_bytes -= CAP(e);
            s->ram_count--;
        }
    }
    layout(s, 1);
}
void v19_sync(S *s) {
    flush_all(s);
    if (s->ram_count)
        v19_tier(s, 0);
    layout(s, 0);
    uint64_t freeb = 0;
    for (size_t j = 0; j < s->hn; j++)
        freeb += s->holes[j].len;
    if (freeb > s->end / 10 && freeb > 65536)
        layout(s, 1);
    Head h = {MAGIC19, s->bytes, s->count};
    nwrite(s, &h, sizeof h, 0);
    nwrite(s, s->e, s->count * sizeof(E), sizeof h);
    if (fsync(s->fd))
        die("sync");
}
void v19_resize(S *s, size_t budget) {
    invalidate(s);
    size_t cn = budget / sizeof(CSlot);
    if (!cn)
        cn = 1;
    free(s->c);
    s->cn = cn;
    s->c = calloc(cn, sizeof(CSlot));
    if (!s->c)
        die("resize");
    for (size_t j = 0; j < cn; j++)
        s->c[j].key = NONE;
}
void v19_info(S *s, uint64_t *out) {
    struct stat st;
    if (fstat(s->fd, &st))
        die("stat");
    uint64_t resident = 0;
    for (size_t j = 0; j < s->cn; j++)
        if (s->c[j].key != NONE)
            resident += s->c[j].n;
    uint64_t v[] = {st.st_blocks * 512UL,
                    s->ram_bytes,
                    s->ram_count,
                    s->cn * sizeof(CSlot),
                    s->hits,
                    s->misses,
                    s->flushes,
                    s->traffic,
                    s->reused,
                    s->compacts,
                    s->direct,
                    s->fallback,
                    s->base,
                    resident};
    memcpy(out, v, sizeof v);
}
void v19_close(S *s) {
    close(s->fd);
    if (s->ram_arena)
        munmap(s->ram_arena, s->arena_capacity);
    if (s->ram)
        for (uint64_t i = 0; i < s->count; i++)
            free(s->ram[i]);
    free(s->ram);
    free(s->e);
    free(s->holes);
    free(s->c);
    free(s);
}
