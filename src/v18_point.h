/* Indexed access to the packed bulk layout. Single writer, ephemeral benchmark. */
#ifndef TESTREADS
#define TESTREADS 20000
#endif
#ifndef TESTWRITES
#define TESTWRITES 2000
#endif
static uint64_t *relocated;
static uint32_t *newsize, *relcap;
static uint8_t *retired;
static atomic_ulong original_reclaimed;
typedef struct Hole {
    uint64_t off;
    struct Hole *next;
} Hole;
// Coalescing allocator, ordered by physical offset. Protected by extentlock.
typedef struct FreeExtent {
    uint64_t off;
    size_t len;
    struct FreeExtent *next;
} FreeExtent;
static FreeExtent *freeext;
static pthread_mutex_t extentlock = PTHREAD_MUTEX_INITIALIZER;
static atomic_ulong reused, reclaimed, coalesced;
static void v13release(uint64_t o, size_t n) {
    if (!o || !n)
        return;
    pthread_mutex_lock(&extentlock);
    FreeExtent **link = &freeext, *prev = NULL;
    while (*link && (*link)->off < o) {
        prev = *link;
        link = &(*link)->next;
    }
    FreeExtent *next = *link;
    if ((prev && prev->off + prev->len > o) || (next && o + n > next->off)) {
        fprintf(stderr, "overlapping free extent\n");
        exit(8);
    }
    if (prev && prev->off + prev->len == o) {
        prev->len += n;
        atomic_fetch_add(&coalesced, 1);
        if (next && prev->off + prev->len == next->off) {
            prev->len += next->len;
            prev->next = next->next;
            free(next);
            atomic_fetch_add(&coalesced, 1);
        }
    } else if (next && o + n == next->off) {
        next->off = o;
        next->len += n;
        atomic_fetch_add(&coalesced, 1);
    } else {
        FreeExtent *f = malloc(sizeof(*f));
        if (!f)
            die("hole");
        *f = (FreeExtent){o, n, next};
        *link = f;
    }
    pthread_mutex_unlock(&extentlock);
    atomic_fetch_add(&reclaimed, n);
}
static uint64_t v13alloc(size_t n) {
    pthread_mutex_lock(&extentlock);
    FreeExtent **best = NULL;
    for (FreeExtent **p = &freeext; *p; p = &(*p)->next)
        if ((*p)->len >= n && (!best || (*p)->len < (*best)->len)) {
            best = p;
            if ((*p)->len == n)
                break;
        }
    if (best) {
        FreeExtent *f = *best;
        uint64_t o = f->off;
        f->off += n;
        f->len -= n;
        if (!f->len) {
            *best = f->next;
            free(f);
        }
        pthread_mutex_unlock(&extentlock);
        atomic_fetch_add(&reused, n);
        return o;
    }
    uint64_t o = fileend;
    if (o > limit || n > limit - o) {
        fprintf(stderr, "relocation capacity exceeded\n");
        exit(5);
    }
    atomic_store(&fileend, o + n);
    pthread_mutex_unlock(&extentlock);
    return o;
}
static _Thread_local uint8_t *pointbuf;
static _Thread_local uint8_t *pointtmp, *pointsign;
static _Thread_local uint64_t *pointpage, *pointlit;
static Group *blockgroup(uint64_t k) {
    return groups + (k < ramblocks ? dg + k / batchn : (k - ramblocks) / batchn);
}
static void pointget(uint64_t k, uint64_t *page) {
    Group *g = blockgroup(k);
    size_t n = newsize[k] ? newsize[k] : sizes[k];
    if (relocated[k]) {
        size_t a = (n + 4095) & ~4095UL;
        io(pointbuf, a, relocated[k], 0);
        decode(pointbuf, page);
    } else if (k < ramblocks) {
        decode(g->mem + positions[k], page);
    } else {
        uint64_t o = g->off + positions[k], start = o & ~4095ULL;
        size_t shift = o - start, len = (shift + n + 4095) & ~4095UL;
        io(pointbuf, len, start, 0);
        decode(pointbuf + shift, page);
    }
}
// Read encoded block with its surrounding sectors; return the actual encoded payload.
static uint8_t *pointencoded(uint64_t k, uint64_t *start, size_t *shift) {
    Group *g = blockgroup(k);
    size_t n = newsize[k] ? newsize[k] : sizes[k];
    if (!relocated[k] && k < ramblocks) {
        *start = UINT64_MAX;
        *shift = 0;
        return g->mem + positions[k];
    }
    uint64_t o = relocated[k] ? relocated[k] : g->off + positions[k];
    *start = o & ~4095ULL;
    *shift = o - *start;
    size_t len = (*shift + n + 4095) & ~4095UL;
    io(pointbuf, len, *start, 0);
    return pointbuf + *shift;
}
static int scalar_rank;
static size_t tagrank(const uint8_t *tag, size_t word) {
    size_t rank = 0, n = word / 4, i = 0;
#ifdef __AVX512VPOPCNTDQ__
    if (!scalar_rank) {
        __m512i acc = _mm512_setzero_si512(), mask = _mm512_set1_epi64(0x5555555555555555ULL);
        for (; i + 64 <= n; i += 64) {
            __m512i v = _mm512_loadu_si512(tag + i);
            acc = _mm512_add_epi64(acc, _mm512_popcnt_epi64(_mm512_and_si512(
                                            _mm512_or_si512(v, _mm512_srli_epi64(v, 1)), mask)));
        }
        rank = _mm512_reduce_add_epi64(acc);
    }
#endif
    for (; i + 8 <= n; i += 8) {
        uint64_t v = ld64(tag + i);
        rank += __builtin_popcountll((v | (v >> 1)) & 0x5555555555555555ULL);
    }
    for (; i < n; i++) {
        unsigned v = tag[i];
        rank += __builtin_popcount((v | (v >> 1)) & 0x55);
    }
    unsigned v = tag[n] & ((1U << (2 * (word % 4))) - 1);
    return rank + __builtin_popcount((v | (v >> 1)) & 0x55);
}
static size_t maskrank(const uint8_t *mask, size_t word) {
    size_t rank = 0, n = word / 8, i = 0;
#ifdef __AVX512VPOPCNTDQ__
    if (!scalar_rank) {
        __m512i acc = _mm512_setzero_si512();
        for (; i + 64 <= n; i += 64)
            acc = _mm512_add_epi64(acc, _mm512_popcnt_epi64(_mm512_loadu_si512(mask + i)));
        rank = _mm512_reduce_add_epi64(acc);
    }
#endif
    for (; i + 8 <= n; i += 8)
        rank += __builtin_popcountll(ld64(mask + i));
    for (; i < n; i++)
        rank += __builtin_popcount(mask[i]);
    return rank + __builtin_popcount(mask[n] & ((1U << (word % 8)) - 1));
}
static unsigned encodedbit(uint8_t *p, size_t local) {
    uint32_t h[4];
    memcpy(h, p, 16);
    size_t word = local / 64, b = local % 64;
    uint8_t *tag = p + 16;
    if (h[0] == 0)
        return (tag[local / 8] >> (local % 8)) & 1;
    if (h[0] == 2)
        return h[1];
    if (h[0] == 3) {
        unsigned code = (tag[word / 4] >> (2 * (word % 4))) & 3;
        size_t r = tagrank(tag, word);
        if (!code) {
            size_t u = word - r;
            return (tag[2 * MASK + u / 8] >> (u % 8)) & 1;
        }
        if (b < 2) {
            unsigned z = code <= h[3] ? code - 1 : code;
            return (z >> b) & 1;
        }
        size_t off = (16 + 2 * MASK + h[2] + 7) & ~7UL;
        size_t q = r / 4 * 248 + (r / 4 < h[1] / 4 ? (r % 4) * 62 : (r % 4) * 64) + b - 2;
        return (p[off + q / 8] >> (q % 8)) & 1;
    }
    size_t r = maskrank(tag, word);
    if (!(tag[word / 8] & (1U << (word % 8)))) {
        size_t u = word - r;
        return (tag[MASK + u / 8] >> (u % 8)) & 1;
    }
    size_t off = (16 + MASK + h[2] + 7) & ~7UL;
    return (p[off + r * 8 + b / 8] >> (b % 8)) & 1;
}
#define RC_SLOTS 16
static _Thread_local uint8_t *rcdata;
static _Thread_local uint64_t rctags[RC_SLOTS], rcrecent[1024];
static _Thread_local unsigned long rchits, rcmiss;
static atomic_ulong hits, misses;
static int cachemode, hotmode;
static void rcinit(void) {
    rchits = rcmiss = 0;
    if (cachemode && cachemode != 3) {
        rcdata = calloc(RC_SLOTS, BLK + 64);
        if (!rcdata)
            die("read cache");
        memset(rctags, 255, sizeof(rctags));
        memset(rcrecent, 255, sizeof(rcrecent));
    }
}
static void rcfini(void) {
    free(rcdata);
    rcdata = NULL;
    atomic_fetch_add(&hits, rchits);
    atomic_fetch_add(&misses, rcmiss);
}
static unsigned pointreadbit(uint64_t k, size_t local) {
    uint64_t start;
    size_t shift;
    return encodedbit(pointencoded(k, &start, &shift), local);
}
#define SHARED_SLOTS 64
static struct {
    pthread_mutex_t lock;
    uint64_t key, recent;
    uint8_t data[BLK + 64];
} sharedrc[SHARED_SLOTS];
static void sharedinit(void) {
    for (int i = 0; i < SHARED_SLOTS; i++) {
        pthread_mutex_init(&sharedrc[i].lock, NULL);
        sharedrc[i].key = sharedrc[i].recent = UINT64_MAX;
    }
}
static unsigned sharedbit(uint64_t k, size_t local) {
    if (!relocated[k] && k < ramblocks)
        return pointreadbit(k, local);
    size_t slot = mix(k) % SHARED_SLOTS;
    pthread_mutex_lock(&sharedrc[slot].lock);
    if (sharedrc[slot].key == k) {
        unsigned v = encodedbit(sharedrc[slot].data, local);
        rchits++;
        pthread_mutex_unlock(&sharedrc[slot].lock);
        return v;
    }
    int admit = sharedrc[slot].recent == k;
    sharedrc[slot].recent = k;
    pthread_mutex_unlock(&sharedrc[slot].lock);
    rcmiss++;
    uint64_t start;
    size_t shift;
    uint8_t *src = pointencoded(k, &start, &shift);
    unsigned v = encodedbit(src, local);
    if (admit) {
        pthread_mutex_lock(&sharedrc[slot].lock);
        size_t n = newsize[k] ? newsize[k] : sizes[k];
        memcpy(sharedrc[slot].data, src, n);
        sharedrc[slot].key = k;
        pthread_mutex_unlock(&sharedrc[slot].lock);
    }
    return v;
}
static unsigned cachedbit(uint64_t k, size_t local) {
    if (cachemode == 3)
        return sharedbit(k, local);
    if (!rcdata || (!relocated[k] && k < ramblocks))
        return pointreadbit(k, local);
    size_t slot = mix(k) % RC_SLOTS, hist = mix(k) % 1024;
    uint8_t *p = rcdata + slot * (BLK + 64);
    if (rctags[slot] == k) {
        rchits++;
        return encodedbit(p, local);
    }
    rcmiss++;
    uint64_t start;
    size_t shift;
    uint8_t *src = pointencoded(k, &start, &shift);
    if (cachemode == 1 || rcrecent[hist] == k) {
        size_t n = newsize[k] ? newsize[k] : sizes[k];
        memcpy(p, src, n);
        rctags[slot] = k;
    }
    rcrecent[hist] = k;
    return encodedbit(src, local);
}
static uint64_t read_address(uint64_t j, uint64_t salt) {
    uint64_t x = mix(j + salt);
    if (hotmode && blocks - ramblocks >= 16 && x % 5) {
        uint64_t k = ramblocks + (mix(x) % 16);
        return k * BLK * 8 + mix(x + 1) % (BLK * 8);
    }
    return x % (blocks * BLK * 8);
}
// Fetch metadata and only the sector containing the requested bit.
static unsigned sectorreadbit(uint64_t k, size_t local) {
    Group *g = blockgroup(k);
    if (!relocated[k] && k < ramblocks)
        return pointreadbit(k, local);
    uint64_t o = relocated[k] ? relocated[k] : g->off + positions[k], start = o & ~4095ULL;
    size_t shift = o - start, n = newsize[k] ? newsize[k] : sizes[k];
    size_t head = 16 + 3 * MASK;
    if (head > n)
        head = n;
    size_t len = (shift + head + 4095) & ~4095UL;
    io(pointbuf, len, start, 0);
    uint8_t *p = pointbuf + shift, *tag = p + 16;
    uint32_t h[4];
    memcpy(h, p, 16);
    size_t word = local / 64, b = local % 64, off, bit;
    if (h[0] == 2)
        return h[1];
    if (h[0] == 0) {
        off = 16 + local / 8;
        bit = local % 8;
    } else if (h[0] == 3) {
        unsigned code = (tag[word / 4] >> (2 * (word % 4))) & 3;
        size_t r = tagrank(tag, word);
        if (!code) {
            size_t u = word - r;
            off = 16 + 2 * MASK + u / 8;
            bit = u % 8;
        } else if (b < 2) {
            unsigned z = code <= h[3] ? code - 1 : code;
            return (z >> b) & 1;
        } else {
            size_t q = r / 4 * 248 + (r / 4 < h[1] / 4 ? (r % 4) * 62 : (r % 4) * 64) + b - 2;
            off = ((16 + 2 * MASK + h[2] + 7) & ~7UL) + q / 8;
            bit = q % 8;
        }
    } else {
        size_t r = maskrank(tag, word);
        if (!(tag[word / 8] & (1U << (word % 8)))) {
            size_t u = word - r;
            off = 16 + MASK + u / 8;
            bit = u % 8;
        } else {
            off = ((16 + MASK + h[2] + 7) & ~7UL) + r * 8 + b / 8;
            bit = b % 8;
        }
    }
    if (shift + off < len)
        return (p[off] >> bit) & 1;
    uint64_t target = o + off;
    io(pointbuf, 4096, target & ~4095ULL, 0);
    return (pointbuf[target % 4096] >> bit) & 1;
}
static unsigned read_selected(uint64_t k, size_t local) {
    return cachemode              ? cachedbit(k, local)
           : getenv("V12_SECTOR") ? sectorreadbit(k, local)
                                  : pointreadbit(k, local);
}
// Directly change a stored literal bit when the representation is stable. No overlay or inversion flag.
static int mutate_encoded(uint8_t *p, size_t local, size_t *changed) {
    uint32_t h[4];
    memcpy(h, p, 16);
    size_t word = local / 64, b = local % 64, off;
    unsigned m;
    uint8_t *tag = p + 16;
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
    p[off] ^= m;
    *changed = off;
    return 1;
}
static int pointflipfast(uint64_t k, size_t local) {
    uint64_t start;
    size_t shift, off;
    uint8_t *p = pointencoded(k, &start, &shift);
    if (!mutate_encoded(p, local, &off))
        return 0;
    if (start != UINT64_MAX) {
        size_t sector = (shift + off) & ~4095UL;
        io(pointbuf + sector, 4096, start + sector, 1);
    }
    return 1;
}
static void pointput(uint64_t k, uint64_t *page) {
    size_t n = encode(page, pointtmp, pointlit, pointsign);
    Group *g = blockgroup(k);
    if (n <= sizes[k] && !retired[k]) {
        uint64_t old = relocated[k];
        size_t oldcap = relcap[k];
        if (k < ramblocks)
            memcpy(g->mem + positions[k], pointtmp, n);
        else {
            uint64_t o = g->off + positions[k], start = o & ~4095ULL;
            size_t shift = o - start, len = (shift + sizes[k] + 4095) & ~4095UL;
            io(pointbuf, len, start, 0);
            memcpy(pointbuf + shift, pointtmp, n);
            io(pointbuf, len, start, 1);
        }
        relocated[k] = 0;
        relcap[k] = 0;
        v13release(old, oldcap);
    } else {
        size_t len = (n + 4095) & ~4095UL;
        uint64_t old = relocated[k], o = old;
        size_t oldcap = relcap[k];
        if (!o || len > oldcap)
            o = v13alloc(len);
        memset(pointbuf, 0, len);
        memcpy(pointbuf, pointtmp, n);
        io(pointbuf, len, o, 1);
        relocated[k] = o;
        relcap[k] = len;
        if (old && old != o)
            v13release(old, oldcap);
        else if (oldcap > len)
            v13release(o + len, oldcap - len);
        if (getenv("V15_RECLAIM") && !retired[k] && k >= ramblocks) {
            uint64_t a = g->off + positions[k], start = (a + 4095) & ~4095ULL,
                     end = (a + sizes[k]) & ~4095ULL;
            retired[k] = 1;
            if (end > start && start) {
                v13release(start, end - start);
                atomic_fetch_add(&original_reclaimed, end - start);
            }
        }
    }
    newsize[k] = n;
}
static atomic_ulong prnext, prerr, prsum;
static void *pointreader(void *arg) {
    uint64_t *page = NULL;
    if (posix_memalign((void **)&pointbuf, 4096, BLK + 12288) ||
        (!getenv("V11_FAST") && posix_memalign((void **)&page, 64, BLK)))
        die("reader alloc");
    rcinit();
    unsigned long e = 0, ck = 0;
    for (;;) {
        uint64_t j = atomic_fetch_add(&prnext, 1);
        if (j >= TESTREADS)
            break;
        uint64_t bit = read_address(j, 9234567), k = bit / (BLK * 8), local = bit % (BLK * 8);
        unsigned v = getenv("V11_FAST")
                         ? read_selected(k, local)
                         : (pointget(k, page), (page[local / 64] >> (local % 64)) & 1);
        e += v != ((~orig(bit / 64) >> (bit % 64)) & 1);
        ck += v;
    }
    atomic_fetch_add(&prerr, e);
    atomic_fetch_add(&prsum, ck);
    rcfini();
    free(pointbuf);
    free(page);
    return NULL;
}
static pthread_mutex_t *glocks;
static uint64_t keys[TESTWRITES], bits[TESTWRITES];
static atomic_uint wf;
static void allocpoint(void) {
    if (posix_memalign((void **)&pointbuf, 4096, BLK + 12288) ||
        posix_memalign((void **)&pointtmp, 64, BLK + 64) ||
        posix_memalign((void **)&pointpage, 64, BLK) ||
        posix_memalign((void **)&pointlit, 64, BLK) ||
        posix_memalign((void **)&pointsign, 64, MASK + 64))
        die("point alloc");
}
static void *pointwriter(void *arg) {
    allocpoint();
    unsigned f = 0;
    for (;;) {
        uint64_t j = atomic_fetch_add(&prnext, 1);
        if (j >= TESTWRITES)
            break;
        uint64_t k = keys[j], local = bits[j];
        pthread_mutex_t *lock = glocks + (blockgroup(k) - groups);
        pthread_mutex_lock(lock);
        if (getenv("V11_FAST") && !getenv("V13_REUSE_TEST") && pointflipfast(k, local))
            f++;
        else {
            pointget(k, pointpage);
            pointpage[local / 64] ^= 1ULL << (local % 64);
            pointput(k, pointpage);
        }
        pthread_mutex_unlock(lock);
    }
    atomic_fetch_add(&wf, f);
    free(pointbuf);
    free(pointtmp);
    free(pointpage);
    free(pointlit);
    free(pointsign);
    return NULL;
}
typedef struct {
    uint64_t key, bit;
} Update;
static Update sorted[TESTWRITES];
static size_t batchstart[TESTWRITES + 1], nbatches;
static int upcmp(const void *a, const void *b) {
    uint64_t x = ((const Update *)a)->key, y = ((const Update *)b)->key;
    return (x > y) - (x < y);
}
static void makebatches(void) {
    for (size_t j = 0; j < TESTWRITES; j++)
        sorted[j] = (Update){keys[j], bits[j]};
    qsort(sorted, TESTWRITES, sizeof(Update), upcmp);
    nbatches = 0;
    for (size_t j = 0; j < TESTWRITES; j++)
        if (!j || sorted[j].key != sorted[j - 1].key)
            batchstart[nbatches++] = j;
    batchstart[nbatches] = TESTWRITES;
}
static void *batchwriter(void *arg) {
    allocpoint();
    unsigned f = 0;
    for (;;) {
        size_t j = atomic_fetch_add(&prnext, 1);
        if (j >= nbatches)
            break;
        size_t a = batchstart[j], end = batchstart[j + 1];
        uint64_t k = sorted[a].key;
        pthread_mutex_t *lock = glocks + (blockgroup(k) - groups);
        pthread_mutex_lock(lock);
        uint64_t start;
        size_t shift;
        uint8_t *p = pointencoded(k, &start, &shift);
        unsigned char dirty[BLK / 4096 + 4] = {0};
        size_t u = a;
        for (; u < end; u++) {
            size_t off;
            if (!mutate_encoded(p, sorted[u].bit, &off))
                break;
            dirty[(shift + off) / 4096] = 1;
        }
        if (u == end) {
            f += end - a;
            if (start != UINT64_MAX) {
                for (size_t i = 0; i < sizeof(dirty);) {
                    if (!dirty[i]) {
                        i++;
                        continue;
                    }
                    size_t first = i++;
                    while (i < sizeof(dirty) && dirty[i])
                        i++;
                    io(pointbuf + first * 4096, (i - first) * 4096, start + first * 4096, 1);
                }
            }
        } else {
            decode(p, pointpage);
            for (; u < end; u++) {
                size_t local = sorted[u].bit;
                pointpage[local / 64] ^= 1ULL << (local % 64);
            }
            pointput(k, pointpage);
        }
        pthread_mutex_unlock(lock);
    }
    atomic_fetch_add(&wf, f);
    free(pointbuf);
    free(pointtmp);
    free(pointpage);
    free(pointlit);
    free(pointsign);
    return NULL;
}
static int32_t *verifyhead, *verifynext;
static atomic_ulong posterrors;
static void *postworker(void *arg) {
    allocpoint();
    uint8_t *buf;
    size_t cap = 4096;
    for (uint64_t g = 0; g < dg; g++)
        if (groups[g].len > cap)
            cap = groups[g].len;
    if (posix_memalign((void **)&buf, 4096, cap))
        die("verify buf");
    uint64_t e = 0;
    for (;;) {
        uint64_t gi = atomic_fetch_add(&nextgroup, 1);
        if (gi >= ng)
            break;
        Group *g = groups + gi;
        int inram = gi >= dg;
        uint64_t ix = inram ? (gi - dg) * batchn : ramblocks + gi * batchn,
                 lim = inram ? ramblocks : blocks;
        uint64_t count = lim - ix < batchn ? lim - ix : batchn;
        if (!inram)
            io(buf, g->len, g->off, 0);
        for (uint64_t a = 0; a < count; a++) {
            uint64_t k = ix + a;
            if (relocated[k])
                pointget(k, pointpage);
            else
                decode((inram ? g->mem : buf) + positions[k], pointpage);
            for (size_t w = 0; w < W; w++)
                pointlit[w] = ~orig(k * W + w);
            for (int64_t j = verifyhead[k]; j >= 0; j = verifynext[j])
                pointlit[bits[j] / 64] ^= 1ULL << (bits[j] % 64);
            for (size_t w = 0; w < W; w++)
                e += pointlit[w] != pointpage[w];
        }
    }
    atomic_fetch_add(&posterrors, e);
    free(buf);
    free(pointbuf);
    free(pointtmp);
    free(pointpage);
    free(pointlit);
    free(pointsign);
    return NULL;
}
static void pointtest() {
    scalar_rank = getenv("V18_SCALAR_RANK") != NULL;
    relocated = calloc(blocks, sizeof(*relocated));
    newsize = calloc(blocks, sizeof(*newsize));
    relcap = calloc(blocks, sizeof(*relcap));
    retired = calloc(blocks, 1);
    if (!relocated || !newsize || !relcap || !retired)
        die("point index");
    if (posix_memalign((void **)&pointbuf, 4096, BLK + 12288) ||
        posix_memalign((void **)&pointtmp, 64, BLK + 64) ||
        posix_memalign((void **)&pointpage, 64, BLK) ||
        posix_memalign((void **)&pointlit, 64, BLK) ||
        posix_memalign((void **)&pointsign, 64, MASK + 64))
        die("point alloc");
    cachemode = getenv("V13_CACHE") ? atoi(getenv("V13_CACHE")) : 0;
    hotmode = getenv("V13_HOT") != NULL;
    if (cachemode == 3)
        sharedinit();
    rcinit();
    uint64_t e = 0, ck = 0;
    atomic_store(&readbytes, 0);
    atomic_store(&written, 0);
    double t = now();
    for (unsigned j = 0; j < TESTREADS; j++) {
        uint64_t bit = read_address(j, 123456), k = bit / (BLK * 8), local = bit % (BLK * 8);
        unsigned v = getenv("V11_FAST")
                         ? read_selected(k, local)
                         : (pointget(k, pointpage), (pointpage[local / 64] >> (local % 64)) & 1);
        unsigned expected = (~orig(bit / 64) >> (bit % 64)) & 1;
        e += v != expected;
        ck += v;
    }
    double dt = now() - t;
    rcfini();
    printf("point_reads=%d seconds=%.6f reads_per_s=%.2f read_bytes=%lu errors=%lu checksum=%lu\n",
           TESTREADS, dt, TESTREADS / dt, (unsigned long)readbytes, e, ck);
    fflush(stdout);
    printf("cache_single_hits=%lu misses=%lu\n", (unsigned long)hits, (unsigned long)misses);
    int maxread = getenv("V12_MAX_READERS") ? atoi(getenv("V12_MAX_READERS")) : 8;
    if (maxread < 4 || maxread > 64)
        exit(2);
    for (int w = 4; w <= maxread; w *= 2) {
        pthread_t th[64];
        atomic_store(&prnext, 0);
        atomic_store(&prerr, 0);
        atomic_store(&prsum, 0);
        atomic_store(&readbytes, 0);
        atomic_store(&hits, 0);
        atomic_store(&misses, 0);
        if (cachemode == 3)
            for (int i = 0; i < SHARED_SLOTS; i++)
                sharedrc[i].key = sharedrc[i].recent = UINT64_MAX;
        t = now();
        for (int a = 0; a < w; a++)
            if (pthread_create(&th[a], 0, pointreader, 0))
                die("reader pthread");
        for (int a = 0; a < w; a++)
            pthread_join(th[a], 0);
        dt = now() - t;
        printf(
            "parallel_point_reads=%d workers=%d seconds=%.6f reads_per_s=%.2f read_bytes=%lu errors=%lu checksum=%lu\n",
            TESTREADS, w, dt, TESTREADS / dt, (unsigned long)readbytes, (unsigned long)prerr,
            (unsigned long)prsum);
        fflush(stdout);
        e += prerr;
        printf("cache_parallel_workers=%d hits=%lu misses=%lu\n", w, (unsigned long)hits,
               (unsigned long)misses);
    }
    glocks = calloc(ng, sizeof(*glocks));
    if (!glocks)
        die("locks");
    for (size_t g = 0; g < ng; g++)
        pthread_mutex_init(glocks + g, NULL);
    for (unsigned j = 0; j < TESTWRITES; j++) {
        uint64_t bit = mix(j + 789012) % (blocks * BLK * 8);
        if (getenv("V14_HOTWRITE") && blocks - ramblocks >= 64 && mix(j + 789012) % 5) {
            uint64_t k = ramblocks + mix(j + 3) % 64;
            bit = k * BLK * 8 + mix(j + 5) % (BLK * 8);
        }
        if (getenv("V13_REUSE_TEST")) {
            uint64_t k = ramblocks + (j / 2) % 16;
            size_t w = (mix(j / 2 + 123) % W);
            while (orig(k * W + w) != 0 && orig(k * W + w) != UINT64_MAX)
                w = (w + 1) % W;
            bit = k * BLK * 8 + w * 64 + 5;
        }
        keys[j] = bit / (BLK * 8);
        bits[j] = bit % (BLK * 8);
    }
    int nw = getenv("V12_WRITERS") ? atoi(getenv("V12_WRITERS")) : 1;
    if (nw < 1 || nw > 64)
        exit(2);
    pthread_t wt[64];
    atomic_store(&prnext, 0);
    atomic_store(&wf, 0);
    atomic_store(&readbytes, 0);
    atomic_store(&written, 0);
    t = now();
    int batching = getenv("V14_BATCH") != NULL;
    if (batching) {
        makebatches();
        printf("batch_groups=%zu\n", nbatches);
    }
    for (int j = 0; j < nw; j++)
        if (pthread_create(wt + j, NULL, batching ? batchwriter : pointwriter, NULL))
            die("writer");
    for (int j = 0; j < nw; j++)
        pthread_join(wt[j], NULL);
    unsigned fast = wf;
    if (fdatasync(fd))
        die("point sync");
    dt = now() - t;
    printf(
        "point_writes=%d workers=%d seconds=%.6f updates_per_s=%.2f read_bytes=%lu write_bytes=%lu\n",
        TESTWRITES, nw, dt, TESTWRITES / dt, (unsigned long)readbytes, (unsigned long)written);
    fflush(stdout);
    unsigned unique = 0, rel = 0;
    for (unsigned j = 0; j < TESTWRITES; j++) {
        int seen = 0;
        for (unsigned a = 0; a < j; a++)
            if (keys[a] == keys[j]) {
                seen = 1;
                break;
            }
        if (seen)
            continue;
        unique++;
        uint64_t k = keys[j];
        rel += relocated[k] != 0;
        pointget(k, pointpage);
        for (size_t w = 0; w < W; w++)
            pointlit[w] = ~orig(k * W + w);
        for (unsigned a = j; a < TESTWRITES; a++)
            if (keys[a] == k)
                pointlit[bits[a] / 64] ^= 1ULL << (bits[a] % 64);
        for (size_t w = 0; w < W; w++)
            e += pointlit[w] != pointpage[w];
    }
    if (getenv("V12_FULL_POST")) {
        double vt = now();
        verifyhead = malloc(blocks * sizeof(*verifyhead));
        verifynext = malloc(TESTWRITES * sizeof(*verifynext));
        if (!verifyhead || !verifynext)
            die("verify index");
        for (uint64_t k = 0; k < blocks; k++)
            verifyhead[k] = -1;
        for (int j = 0; j < TESTWRITES; j++) {
            verifynext[j] = verifyhead[keys[j]];
            verifyhead[keys[j]] = j;
        }
        atomic_store(&nextgroup, 0);
        atomic_store(&posterrors, 0);
        pthread_t th[64];
        int nv = getenv("V13_VERIFY_WORKERS") ? atoi(getenv("V13_VERIFY_WORKERS")) : nt;
        if (nv < 1 || nv > 64)
            exit(2);
        for (int j = 0; j < nv; j++)
            if (pthread_create(th + j, NULL, postworker, NULL))
                die("post verify");
        for (int j = 0; j < nv; j++)
            pthread_join(th[j], NULL);
        e += posterrors;
        printf("post_full_bits=%lu workers=%d seconds=%.6f errors=%lu\n", blocks * BLK * 8, nv,
               now() - vt, (unsigned long)posterrors);
        free(verifyhead);
        free(verifynext);
    }
    printf("original_reclaimed_bytes=%lu\n", (unsigned long)original_reclaimed);
    printf("extent_reused_bytes=%lu extent_reclaimed_bytes=%lu coalesced=%lu\n",
           (unsigned long)reused, (unsigned long)reclaimed, (unsigned long)coalesced);
    printf(
        "point_verified_pages=%u relocated=%u point_errors=%lu point_index_bytes=%lu direct_flips=%u\n",
        unique, rel, e, blocks * (sizeof(uint64_t) + sizeof(uint32_t)), fast);
    fflush(stdout);
    atomic_fetch_add(&errors, e);
}
