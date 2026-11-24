/* Variable-size extent allocator and decoded write-back cache for the V7 codec.
 * Single-threaded random-update mode; bulk mode retains packed groups.
 * This is an ephemeral benchmark, not a crash-recoverable database. */
typedef struct {
    uint64_t off;
    size_t len, cap;
} Ext;
typedef struct {
    int key;
    uint64_t tick;
    uint64_t *p;
} CachePage;
#define RN ((64UL << 20) / BLK)
#define RC ((8UL << 20) / BLK)
#define RO 4000
static Ext ex[RN], holes[RN * 4 + 4];
static size_t nh;
static uint64_t tail, wrbytes, relocs;
static uint8_t *rbuf, *rsign;
static uint64_t *rlit;
static int rfd;
static void release_extent(uint64_t off, size_t cap) {
    if (!cap)
        return;
    size_t i = 0;
    while (i < nh && holes[i].off < off)
        i++;
    if (nh >= sizeof(holes) / sizeof(*holes))
        exit(8);
    memmove(holes + i + 1, holes + i, (nh - i) * sizeof(*holes));
    holes[i] = (Ext){off, 0, cap};
    nh++;
    if (i && holes[i - 1].off + holes[i - 1].cap == holes[i].off) {
        holes[i - 1].cap += holes[i].cap;
        memmove(holes + i, holes + i + 1, (--nh - i) * sizeof(*holes));
        i--;
    }
    if (i + 1 < nh && holes[i].off + holes[i].cap == holes[i + 1].off) {
        holes[i].cap += holes[i + 1].cap;
        memmove(holes + i + 1, holes + i + 2, (--nh - i - 1) * sizeof(*holes));
    }
    if (nh && holes[nh - 1].off + holes[nh - 1].cap == tail) {
        tail = holes[--nh].off;
        if (ftruncate(rfd, tail))
            die("truncate");
    }
}
static uint64_t alloc_extent(size_t cap) {
    size_t i = nh;
    for (size_t j = 0; j < nh; j++)
        if (holes[j].cap >= cap && (i == nh || holes[j].cap < holes[i].cap))
            i = j;
    if (i == nh) {
        uint64_t o = tail;
        tail += cap;
        return o;
    }
    uint64_t o = holes[i].off;
    holes[i].off += cap;
    holes[i].cap -= cap;
    if (!holes[i].cap) {
        memmove(holes + i, holes + i + 1, (--nh - i) * sizeof(*holes));
    }
    return o;
}
static void rio(void *p, size_t n, uint64_t off, int write) {
    size_t d = 0;
    while (d < n) {
        ssize_t x = write ? pwrite(rfd, (char *)p + d, n - d, off + d)
                          : pread(rfd, (char *)p + d, n - d, off + d);
        if (x < 0 && errno == EINTR)
            continue;
        if (x <= 0)
            die("random io");
        d += x;
    }
    if (write)
        wrbytes += n;
}
static void rput(int k, const uint64_t *p) {
    size_t n = encode(p, rbuf, rlit, rsign),
           cap = getenv("V9_PACKED") ? (n + 7) & ~7UL : (n + 4095) & ~4095UL;
    Ext old = ex[k];
    uint64_t off;
    if (old.cap >= cap) {
        off = old.off;
        memset(rbuf + n, 0, cap - n);
        rio(rbuf, cap, off, 1);
        ex[k] = (Ext){off, n, cap};
        release_extent(off + cap, old.cap - cap);
    } else {
        off = alloc_extent(cap);
        memset(rbuf + n, 0, cap - n);
        rio(rbuf, cap, off, 1);
        ex[k] = (Ext){off, n, cap};
        if (old.cap) {
            relocs++;
            release_extent(old.off, old.cap);
        }
    }
}
static void rget(int k, uint64_t *p) {
    Ext e = ex[k];
    rio(rbuf, e.cap, e.off, 0);
    decode(rbuf, p);
}
static uint64_t rlive(void) {
    uint64_t z = 0;
    for (int i = 0; i < RN; i++)
        z += ex[i].cap;
    return z;
}
static void rcheck(void) {
    for (int i = 0; i < RN; i++)
        for (int j = i + 1; j < RN; j++)
            if (ex[i].off < ex[j].off + ex[j].cap && ex[j].off < ex[i].off + ex[i].cap)
                exit(9);
    uint64_t freeb = 0;
    for (size_t i = 0; i < nh; i++)
        freeb += holes[i].cap;
    if (rlive() + freeb != tail)
        exit(10);
}
/* In-place leftward compaction: each complete extent is buffered before moving.
 * Source order guarantees that a write cannot clobber an unread later extent. */
static void rcompact(void) {
    int order[RN];
    for (int i = 0; i < RN; i++) {
        int j = i;
        while (j > 0 && ex[order[j - 1]].off > ex[i].off) {
            order[j] = order[j - 1];
            j--;
        }
        order[j] = i;
    }
    uint64_t dest = 0;
    for (int i = 0; i < RN; i++) {
        Ext *e = ex + order[i];
        if (dest != e->off) {
            rio(rbuf, e->cap, e->off, 0);
            rio(rbuf, e->cap, dest, 1);
            e->off = dest;
        }
        dest += e->cap;
    }
    if (ftruncate(rfd, dest) || fdatasync(rfd))
        die("compact");
    tail = dest;
    nh = 0;
    rcheck();
}
typedef struct {
    uint64_t off;
    size_t len;
    int first, end;
} Run;
static Run runs[RN];
static int nruns, parorder[RN];
static atomic_uint rnext;
static void raw_rio(void *p, size_t n, uint64_t off, int write) {
    size_t d = 0;
    while (d < n) {
        ssize_t x = write ? pwrite(rfd, (char *)p + d, n - d, off + d)
                          : pread(rfd, (char *)p + d, n - d, off + d);
        if (x < 0 && errno == EINTR)
            continue;
        if (x <= 0)
            die("parallel io");
        d += x;
    }
}
static void *parallel_run(void *arg) {
    uint8_t *buf;
    if (posix_memalign((void **)&buf, 4096, 8UL << 20))
        die("parallel alloc");
    for (;;) {
        unsigned i = atomic_fetch_add(&rnext, 1);
        if (i >= (unsigned)nruns)
            break;
        Run r = runs[i];
        raw_rio(buf, r.len, r.off, 0);
        for (int j = r.first; j < r.end; j++) {
            Ext e = ex[parorder[j]];
            if (invert_encoded(buf + e.off - r.off) != e.len)
                exit(11);
        }
        raw_rio(buf, r.len, r.off, 1);
    }
    free(buf);
    return NULL;
}
static int random_mode(const char *path) {
    uint64_t *ref = malloc(RN * BLK), *tmp = malloc(BLK);
    if (!ref || !tmp)
        die("ref");
    if (posix_memalign((void **)&rbuf, 4096, BLK + 4096) ||
        posix_memalign((void **)&rlit, 64, BLK) || posix_memalign((void **)&rsign, 64, MASK + 64))
        die("scratch");
    for (int policy = 0; policy < 3; policy++) {
        rfd = open(path, O_CREAT | O_EXCL | O_RDWR | (getenv("V9_PACKED") ? 0 : O_DIRECT), 0600);
        if (rfd < 0)
            die("cache open");
        if (unlink(path))
            die("unlink");
        memset(ex, 0, sizeof(ex));
        nh = tail = wrbytes = relocs = 0;
        for (int k = 0; k < RN; k++) {
            for (size_t j = 0; j < W; j++)
                ref[k * W + j] = orig(k * W + j);
            rput(k, ref + k * W);
        }
        if (fdatasync(rfd))
            die("sync");
        wrbytes = relocs = 0;
        CachePage c[RC];
        uint64_t ghost[RN] = {0}, hits = 0, bypass = 0, evict = 0;
        for (int i = 0; i < RC; i++) {
            c[i] = (CachePage){-1, 0, malloc(BLK)};
            if (!c[i].p)
                die("cache");
        }
        double t = now();
        for (uint64_t i = 1; i <= RO; i++) {
            uint64_t x = mix(i + 123), y = mix(x);
            uint64_t region = ((i / 500) % 2 == 0 && x % 10 < 9) ? (y % 4) : (y % 64);
            uint64_t word = region * (1UL << 17) + mix(y) % (1UL << 17);
            int k = word / W;
            size_t j = word % W;
            uint64_t b = 1ULL << (mix(y + 1) % 64);
            ref[k * W + j] ^= b;
            int hit = -1, victim = 0;
            for (int a = 0; a < RC; a++) {
                if (c[a].key == k)
                    hit = a;
                if (c[a].tick < c[victim].tick)
                    victim = a;
            }
            if (hit >= 0) {
                hits++;
                c[hit].tick = i;
                c[hit].p[j] ^= b;
                ghost[k] = i;
                continue;
            }
            int admit = policy == 1 || (policy == 2 && ghost[k] && i - ghost[k] <= RC * 4);
            ghost[k] = i;
            if (admit) {
                if (c[victim].key >= 0) {
                    rput(c[victim].key, c[victim].p);
                    evict++;
                }
                rget(k, c[victim].p);
                c[victim].key = k;
                c[victim].tick = i;
                c[victim].p[j] ^= b;
            } else {
                rget(k, tmp);
                tmp[j] ^= b;
                rput(k, tmp);
                bypass++;
            }
        }
        for (int a = 0; a < RC; a++) {
            if (c[a].key >= 0)
                rput(c[a].key, c[a].p);
            free(c[a].p);
        }
        if (fdatasync(rfd))
            die("sync");
        double dt = now() - t;
        unsigned errs = 0;
        for (int k = 0; k < RN; k++) {
            rget(k, tmp);
            errs += memcmp(tmp, ref + k * W, BLK) != 0;
        }
        rcheck();
        printf(
            "policy=%d seconds=%.6f updates_per_s=%.3f hits=%lu bypass=%lu evictions=%lu written=%lu relocations=%lu file_bytes=%lu live_bytes=%lu errors=%u\n",
            policy, dt, RO / dt, hits, bypass, evict, wrbytes, relocs, tail, rlive(), errs);
        fflush(stdout);
        if (errs)
            return 3;
        if (policy == 2) {
            // Bulk modification on the exact same variable-size extents used for random updates.
            uint64_t beforewrite = wrbytes;
            double bt = now();
            for (int k = 0; k < RN; k++) {
                Ext e = ex[k];
                rio(rbuf, e.cap, e.off, 0);
                if (invert_encoded(rbuf) != e.len)
                    exit(11);
                rio(rbuf, e.cap, e.off, 1);
                for (size_t j = 0; j < W; j++)
                    ref[k * W + j] = ~ref[k * W + j];
            }
            if (fdatasync(rfd))
                die("bulk sync");
            double bd = now() - bt;
            errs = 0;
            for (int k = 0; k < RN; k++) {
                rget(k, tmp);
                errs += memcmp(tmp, ref + k * W, BLK) != 0;
            }
            printf("unified_bulk block=%lu seconds=%.6f logical_Gbps=%.3f written=%lu errors=%u\n",
                   BLK, bd, RN * BLK * 8 / bd / 1e9, wrbytes - beforewrite, errs);
            fflush(stdout);
            if (errs)
                return 3;
            // Coalesce physically adjacent extents, without changing the random-access index.
            int order[RN];
            for (int i = 0; i < RN; i++) {
                int j = i;
                while (j > 0 && ex[order[j - 1]].off > ex[i].off) {
                    order[j] = order[j - 1];
                    j--;
                }
                order[j] = i;
            }
            uint8_t *groupbuf;
            size_t gcap = 8UL << 20;
            if (posix_memalign((void **)&groupbuf, 4096, gcap))
                die("groupbuf");
            beforewrite = wrbytes;
            bt = now();
            unsigned calls = 0;
            for (int i = 0; i < RN;) {
                int j = i + 1;
                uint64_t off = ex[order[i]].off;
                size_t len = ex[order[i]].cap;
                while (j < RN && ex[order[j]].off == off + len && len + ex[order[j]].cap <= gcap) {
                    len += ex[order[j]].cap;
                    j++;
                }
                rio(groupbuf, len, off, 0);
                for (int z = i; z < j; z++) {
                    int k = order[z];
                    Ext e = ex[k];
                    if (invert_encoded(groupbuf + e.off - off) != e.len)
                        exit(11);
                    for (size_t w = 0; w < W; w++)
                        ref[k * W + w] = ~ref[k * W + w];
                }
                rio(groupbuf, len, off, 1);
                calls++;
                i = j;
            }
            if (fdatasync(rfd))
                die("bulk sync");
            bd = now() - bt;
            free(groupbuf);
            errs = 0;
            for (int k = 0; k < RN; k++) {
                rget(k, tmp);
                errs += memcmp(tmp, ref + k * W, BLK) != 0;
            }
            printf(
                "coalesced_bulk block=%lu seconds=%.6f logical_Gbps=%.3f written=%lu groups=%u errors=%u\n",
                BLK, bd, RN * BLK * 8 / bd / 1e9, wrbytes - beforewrite, calls, errs);
            fflush(stdout);
            if (errs)
                return 3;
            // Parallel group processing: disjoint file ranges, each group written once.
            memcpy(parorder, order, sizeof(order));
            nruns = 0;
            uint64_t totalio = 0;
            for (int i = 0; i < RN;) {
                int j = i + 1;
                uint64_t off = ex[order[i]].off;
                size_t len = ex[order[i]].cap;
                while (j < RN && ex[order[j]].off == off + len && len + ex[order[j]].cap <= gcap) {
                    len += ex[order[j]].cap;
                    j++;
                }
                runs[nruns++] = (Run){off, len, i, j};
                totalio += len;
                i = j;
            }
            for (int w = 1; w <= 4; w *= 2) {
                atomic_store(&rnext, 0);
                pthread_t th[4];
                bt = now();
                for (int j = 0; j < w; j++)
                    if (pthread_create(&th[j], 0, parallel_run, 0))
                        die("parallel pthread");
                for (int j = 0; j < w; j++)
                    pthread_join(th[j], 0);
                if (fdatasync(rfd))
                    die("parallel sync");
                bd = now() - bt;
                for (int k = 0; k < RN; k++)
                    for (size_t j = 0; j < W; j++)
                        ref[k * W + j] = ~ref[k * W + j];
                errs = 0;
                for (int k = 0; k < RN; k++) {
                    rget(k, tmp);
                    errs += memcmp(tmp, ref + k * W, BLK) != 0;
                }
                printf(
                    "parallel_bulk block=%lu workers=%d seconds=%.6f logical_Gbps=%.3f written=%lu groups=%d errors=%u\n",
                    BLK, w, bd, RN * BLK * 8 / bd / 1e9, totalio, nruns, errs);
                fflush(stdout);
                if (errs)
                    return 3;
            }
            for (int stage = 0; stage < 4; stage++) {
                for (int k = 0; k < RN; k++) {
                    for (size_t j = 0; j < W; j++)
                        ref[k * W + j] = stage == 0 || stage == 3 ? 0
                                         : stage == 1             ? mix(k * W + j)
                                         : j < W / 2              ? mix(k * W + j)
                                                                  : 0;
                    rput(k, ref + k * W);
                }
                if (fdatasync(rfd))
                    die("sync");
                errs = 0;
                for (int k = 0; k < RN; k++) {
                    rget(k, tmp);
                    errs += memcmp(tmp, ref + k * W, BLK) != 0;
                }
                rcheck();
                printf("distribution=%d file_bytes=%lu live_bytes=%lu errors=%u\n", stage, tail,
                       rlive(), errs);
                fflush(stdout);
                if (errs)
                    return 3;
            }
            uint64_t before = tail;
            rcompact();
            errs = 0;
            for (int k = 0; k < RN; k++) {
                rget(k, tmp);
                errs += memcmp(tmp, ref + k * W, BLK) != 0;
            }
            printf("compaction_before=%lu after=%lu errors=%u\n", before, tail, errs);
            if (errs)
                return 3;
        }
        close(rfd);
    }
    free(ref);
    free(tmp);
    free(rbuf);
    free(rlit);
    free(rsign);
    return 0;
}
