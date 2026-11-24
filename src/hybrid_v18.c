#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <pthread.h>
#include <sys/stat.h>
#include <sys/resource.h>
#include <sys/mman.h>
#include <immintrin.h>
#include <time.h>
#include <stdatomic.h>
#include <errno.h>
#ifndef BLOCK_SHIFT
#define BLOCK_SHIFT 20
#endif
#define BLK (1UL << BLOCK_SHIFT)
#define W (BLK / 8)
#define MASK (W / 8)
#define SLOT (800UL << 10)
#define BATCH 8
#include <sys/statvfs.h>
#include <sys/syscall.h>
#include <linux/aio_abi.h>
static uint64_t blocks, ramblocks;
static int fd, phase, nt;
static atomic_ulong errors, encoded, written, readbytes;
static atomic_uint modes[4];
static double now() {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec * 1e-9;
}
static uint64_t mix(uint64_t x) {
    x += 0x9e3779b97f4a7c15ULL;
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
    return x ^ (x >> 31);
}
static uint64_t orig(uint64_t i) {
    uint64_t x = mix(i);
    return ((x & 3) == 0) ? ((x & 4) ? UINT64_MAX : 0) : x;
}
// Pack four 62-bit high parts into exactly 31 bytes. memcpy avoids unaligned UB.
static inline void st64(void *p, uint64_t x) {
    memcpy(p, &x, 8);
}
static inline uint64_t ld64(const void *p) {
    uint64_t x;
    memcpy(&x, p, 8);
    return x;
}
#define H62 ((1ULL << 62) - 1)
static inline void pack4(uint8_t *d, const uint64_t *p) {
    uint64_t a = p[0] >> 2, b = p[1] >> 2, c = p[2] >> 2, e = p[3] >> 2;
    st64(d, a | (b << 62));
    st64(d + 8, (b >> 2) | (c << 60));
    st64(d + 16, (c >> 4) | (e << 58));
    uint64_t t = e >> 6;
    memcpy(d + 24, &t, 7);
}
static inline void unpack4(const uint8_t *d, uint64_t *p) {
    uint64_t a = ld64(d), b = ld64(d + 8), c = ld64(d + 16), e = 0;
    memcpy(&e, d + 24, 7);
    p[0] = a << 2;
    p[1] = ((a >> 62) | (b << 2)) << 2;
    p[2] = ((b >> 60) | (c << 4)) << 2;
    p[3] = ((c >> 58) | (e << 6)) << 2;
}
static uint64_t memcg(const char *name) {
    char path[256];
    snprintf(path, sizeof(path), "/sys/fs/cgroup/%s", name);
    FILE *f = fopen(path, "r");
    unsigned long long v = 0;
    if (f) {
        fscanf(f, "%llu", &v);
        fclose(f);
    }
    return v;
}
static void die(const char *s) {
    perror(s);
    exit(1);
}
// Header: mode, literal count, sign-byte count, reserved. Then masks, signs, literals.
// All values supported; return RAW if compression is not worthwhile.
size_t encode(const uint64_t *p, uint8_t *out, uint64_t *lit, uint8_t *sign) {
    uint32_t *h = (uint32_t *)out;
    uint8_t *mask = out + 16;
    size_t k = 0, b = 0;
    const __m512i zero = _mm512_setzero_si512(), ones = _mm512_set1_epi64(-1);
    memset(sign, 0, MASK + 1);
    for (size_t j = 0; j < W; j += 8) {
        __m512i v = _mm512_loadu_si512(p + j);
        unsigned z = _mm512_cmpeq_epi64_mask(v, zero), o = _mm512_cmpeq_epi64_mask(v, ones),
                 u = z | o, l = 255 ^ u;
        mask[j / 8] = l;
        unsigned s = _pext_u32(o, u);
        unsigned shift = b & 7;
        uint16_t bits = s << shift;
        sign[b / 8] |= bits;
        sign[b / 8 + 1] |= bits >> 8;
        b += __builtin_popcount(u);
        _mm512_mask_compressstoreu_epi64(lit + k, l, v);
        k += __builtin_popcount(l);
    }
    size_t sb = (b + 7) / 8, off = (16 + MASK + sb + 7) & ~7UL, n = off + k * 8;
    if (k == 0 && (b == W)) {
        int uniform = 1;
        uint64_t x = p[0];
        for (size_t j = 1; j < W; j++)
            if (p[j] != x) {
                uniform = 0;
                break;
            }
        if (uniform) {
            h[0] = 2;
            h[1] = x != 0;
            h[2] = 0;
            h[3] = 0;
            return 16;
        }
    }
    if (n >= BLK + 16) {
        h[0] = 0;
        h[1] = h[2] = h[3] = 0;
        memcpy(out + 16, p, BLK);
        return BLK + 16;
    }
    if (getenv("V9_ENTROPY") && k) {
        unsigned present = 0;
        const __m512i three = _mm512_set1_epi64(3);
        size_t t = 0;
        for (; t + 8 <= k && present != 15; t += 8) {
            __m512i v = _mm512_and_si512(_mm512_loadu_si512(lit + t), three);
            for (unsigned z = 0; z < 4; z++)
                if (_mm512_cmpeq_epi64_mask(v, _mm512_set1_epi64(z)))
                    present |= 1U << z;
        }
        for (; t < k && present != 15; t++)
            present |= 1U << (lit[t] & 3);
        size_t off3 = (16 + 2 * MASK + sb + 7) & ~7UL, n3 = off3 + (k / 4) * 31 + (k % 4) * 8;
        if (present != 15 && n3 < n) {
            unsigned missing = __builtin_ctz((~present) & 15);
            uint8_t *tags = out + 16;
            for (size_t j = 0; j < W; j += 8) {
                __m512i v = _mm512_loadu_si512(p + j), low = _mm512_and_si512(v, three);
                unsigned uniform =
                    _mm512_cmpeq_epi64_mask(v, zero) | _mm512_cmpeq_epi64_mask(v, ones);
                unsigned a = 0, c = 0;
                for (unsigned z = 0; z < 4; z++)
                    if (z != missing) {
                        unsigned code = z < missing ? z + 1 : z;
                        unsigned m = _mm512_cmpeq_epi64_mask(low, _mm512_set1_epi64(z)) & ~uniform;
                        if (code & 1)
                            a |= m;
                        if (code & 2)
                            c |= m;
                    }
                uint16_t tag = _pdep_u32(a, 0x5555) | _pdep_u32(c, 0xaaaa);
                memcpy(tags + j / 4, &tag, 2);
            }
            h[0] = 3;
            h[1] = k;
            h[2] = sb;
            h[3] = missing;
            memcpy(out + 16 + 2 * MASK, sign, sb);
            memset(out + 16 + 2 * MASK + sb, 0, off3 - 16 - 2 * MASK - sb);
            uint8_t *d = out + off3;
            size_t j = 0;
            for (; j + 4 <= k; j += 4, d += 31)
                pack4(d, lit + j);
            for (; j < k; j++, d += 8)
                st64(d, lit[j] >> 2);
            return n3;
        }
    }
    h[0] = 1;
    h[1] = k;
    h[2] = sb;
    h[3] = 0;
    memcpy(out + 16 + MASK, sign, sb);
    memset(out + 16 + MASK + sb, 0, off - 16 - MASK - sb);
    memcpy(out + off, lit, k * 8);
    return n;
}
void decode(const uint8_t *in, uint64_t *p) {
    const uint32_t *h = (const uint32_t *)in;
    if (h[0] == 0) {
        memcpy(p, in + 16, BLK);
        return;
    }
    if (h[0] == 2) {
        memset(p, h[1] ? 255 : 0, BLK);
        return;
    }
    if (h[0] == 3) {
        size_t count = h[1], sb = h[2], off = (16 + 2 * MASK + sb + 7) & ~7UL;
        unsigned missing = h[3];
        const uint8_t *tag = in + 16, *sign = tag + 2 * MASK, *d = in + off;
        uint64_t hi[W];
        size_t t = 0;
        for (; t + 4 <= count; t += 4, d += 31)
            unpack4(d, hi + t);
        for (; t < count; t++, d += 8)
            hi[t] = ld64(d) << 2;
        size_t k = 0, b = 0;
        const __m512i ones = _mm512_set1_epi64(-1);
        for (size_t j = 0; j < W; j += 8) {
            uint16_t v;
            memcpy(&v, tag + j / 4, 2);
            unsigned a = _pext_u32(v, 0x5555), c = _pext_u32(v, 0xaaaa), l = a | c, u = 255 ^ l;
            unsigned bits = sign[b / 8] | ((unsigned)sign[b / 8 + 1] << 8),
                     o = _pdep_u32(bits >> (b & 7), u);
            __m512i x = _mm512_maskz_mov_epi64(o, ones);
            x = _mm512_mask_expandloadu_epi64(x, l, hi + k);
            for (unsigned code = 1; code <= 3; code++) {
                unsigned z = code <= missing ? code - 1 : code;
                unsigned m = (code & 1 ? a : ~a) & (code & 2 ? c : ~c) & 255;
                x = _mm512_mask_or_epi64(x, m, x, _mm512_set1_epi64(z));
            }
            _mm512_storeu_si512(p + j, x);
            k += __builtin_popcount(l);
            b += __builtin_popcount(u);
        }
        return;
    }
    const uint8_t *mask = in + 16, *sign = mask + MASK;
    const uint64_t *lit = (const uint64_t *)(in + ((16 + MASK + h[2] + 7) & ~7UL));
    size_t k = 0, b = 0;
    const __m512i ones = _mm512_set1_epi64(-1);
    for (size_t j = 0; j < W; j += 8) {
        unsigned l = mask[j / 8], u = 255 ^ l;
        unsigned bits = sign[b / 8] | ((unsigned)sign[b / 8 + 1] << 8);
        unsigned o = _pdep_u32(bits >> (b & 7), u);
        __m512i v = _mm512_maskz_mov_epi64(o, ones);
        v = _mm512_mask_expandloadu_epi64(v, l, lit + k);
        _mm512_storeu_si512(p + j, v);
        k += __builtin_popcount(l);
        b += __builtin_popcount(u);
    }
}
// Physically invert every stored value: signs and literal payloads, not a lazy flag.
static size_t invert_encoded(uint8_t *slot) {
    uint32_t *h = (uint32_t *)slot;
    if (h[0] == 2) {
        h[1] ^= 1;
        return 16;
    }
    if (h[0] == 0) {
        uint64_t *p = (uint64_t *)(slot + 16);
        for (size_t j = 0; j < W; j++)
            p[j] = ~p[j];
        return BLK + 16;
    }
    if (h[0] == 3) {
        size_t count = h[1], sb = h[2], off = (16 + 2 * MASK + sb + 7) & ~7UL;
        h[3] = 3 - h[3];
        uint8_t *tag = slot + 16, *sign = tag + 2 * MASK;
        const __m512i aa = _mm512_set1_epi8(0x55);
        size_t j = 0;
        for (; j + 64 <= 2 * MASK; j += 64) {
            __m512i v = _mm512_loadu_si512(tag + j), m = _mm512_and_si512(v, aa);
            _mm512_storeu_si512(tag + j, _mm512_xor_si512(v, _mm512_slli_epi16(m, 1)));
        }
        for (; j < 2 * MASK; j++)
            tag[j] ^= (tag[j] & 0x55) << 1;
        for (j = 0; j < sb; j++)
            sign[j] = ~sign[j];
        if ((W - count) & 7)
            sign[sb - 1] &= (1U << ((W - count) & 7)) - 1;
        uint8_t *d = slot + off;
        size_t n = (count / 4) * 31;
        const __m512i all = _mm512_set1_epi64(-1);
        for (j = 0; j + 64 <= n; j += 64)
            _mm512_storeu_si512(d + j, _mm512_xor_si512(_mm512_loadu_si512(d + j), all));
        for (; j < n; j++)
            d[j] = ~d[j];
        for (size_t a = 0; a < count % 4; a++)
            st64(d + n + 8 * a, ld64(d + n + 8 * a) ^ H62);
        return off + n + (count % 4) * 8;
    }
    size_t count = h[1], sb = h[2], off = (16 + MASK + sb + 7) & ~7UL;
    uint8_t *sign = slot + 16 + MASK;
    for (size_t j = 0; j < sb; j++)
        sign[j] = ~sign[j];
    if ((W - count) & 7)
        sign[sb - 1] &= (1U << ((W - count) & 7)) - 1;
    uint64_t *p = (uint64_t *)(slot + off);
    size_t j = 0;
    const __m512i all = _mm512_set1_epi64(-1);
    for (; j + 8 <= count; j += 8) {
        __m512i v = _mm512_loadu_si512(p + j);
        _mm512_storeu_si512(p + j, _mm512_xor_si512(v, all));
    }
    for (; j < count; j++)
        p[j] = ~p[j];
    return off + count * 8;
}
static void io(void *p, size_t n, uint64_t off, int wr) {
    size_t d = 0;
    while (d < n) {
        ssize_t r = wr ? pwrite(fd, (char *)p + d, n - d, off + d)
                       : pread(fd, (char *)p + d, n - d, off + d);
        if (r < 0 && errno == EINTR)
            continue;
        if (r <= 0) {
            if (!r)
                errno = EIO;
            die(wr ? "pwrite" : "pread");
        }
        d += r;
    }
    atomic_fetch_add(wr ? &written : &readbytes, n);
}
// Packed groups: only the complete group is rounded to a disk sector boundary.
typedef struct {
    uint64_t off;
    uint32_t len;
    uint8_t *mem;
} Group;
static Group *groups;
static uint32_t *sizes, *positions;
static uint64_t dg, ng, limit;
static int batchn;
static atomic_ulong fileend, ramused, nextgroup;
// Optional native AIO modification path: keep two independent extents in flight per worker.
static int selected_q;
static int choose_queue(void) {
    int requested = getenv("V9_Q") ? atoi(getenv("V9_Q")) : 2;
    if (requested < 1 || requested > 8)
        exit(2);
    if (!getenv("V16_AUTO_Q"))
        return requested;
    uint64_t cap = 4096;
    for (uint64_t g = 0; g < dg; g++)
        if (groups[g].len > cap)
            cap = groups[g].len;
    uint64_t current = memcg("memory.current"), ceiling = memcg("memory.max");
    uint64_t reserve = 64UL << 20;
    if (getenv("V16_RESERVE_MIB"))
        reserve = strtoull(getenv("V16_RESERVE_MIB"), 0, 10) << 20;
    uint64_t available =
        ceiling > current && ceiling - current > reserve ? ceiling - current - reserve : 0;
    if (getenv("V16_BUFFER_CAP_MIB")) {
        uint64_t test = strtoull(getenv("V16_BUFFER_CAP_MIB"), 0, 10) << 20;
        if (test < available)
            available = test;
    }
    uint64_t per_depth = cap * (uint64_t)nt;
    int chosen = available / per_depth < requested ? available / per_depth : requested;
    printf(
        "v16_queue_requested=%d selected=%d extent_bytes=%lu current=%lu limit=%lu reserve=%lu buffer_budget=%lu\n",
        requested, chosen, cap, current, ceiling, reserve, available);
    fflush(stdout);
    if (chosen < 1) {
        fprintf(
            stderr,
            "insufficient measured headroom for one AIO buffer per worker; reduce RAM allocation or batch size\n");
        exit(9);
    }
    return chosen;
}
static void *aio_worker(void *arg) {
    int Q = selected_q;
    if (Q < 1 || Q > 8)
        exit(2);
    aio_context_t ctx = 0;
    if (syscall(SYS_io_setup, Q, &ctx) < 0)
        die("io_setup");
    struct iocb cb[Q];
    struct io_event ev[Q];
    uint8_t *buf[Q];
    uint64_t gs[Q];
    int state[Q];
    memset(state, 0, sizeof(state));
    unsigned long enc = 0;
    unsigned mc[4] = {0};
    int inflight = 0;
    size_t cap = 4096;
    for (uint64_t g = 0; g < dg; g++)
        if (groups[g].len > cap)
            cap = groups[g].len;
    for (int i = 0; i < Q; i++)
        if (posix_memalign((void **)&buf[i], 4096, cap))
            die("alloc");
    for (;;) {
        for (int i = 0; i < Q; i++)
            if (!state[i]) {
                for (;;) {
                    uint64_t g = atomic_fetch_add(&nextgroup, 1);
                    if (g >= ng)
                        break;
                    Group *q = groups + g;
                    gs[i] = g;
                    if (g >= dg) {
                        uint64_t ix = (g - dg) * batchn;
                        unsigned count = ramblocks - ix < batchn ? ramblocks - ix : batchn;
                        size_t pos = 0;
                        for (unsigned a = 0; a < count; a++) {
                            uint8_t *p = q->mem + pos;
                            size_t n = invert_encoded(p);
                            if (n != sizes[ix + a])
                                exit(4);
                            mc[((uint32_t *)p)[0]]++;
                            enc += n;
                            pos += n;
                        }
                        continue;
                    }
                    memset(&cb[i], 0, sizeof(cb[i]));
                    cb[i].aio_data = i;
                    cb[i].aio_lio_opcode = IOCB_CMD_PREAD;
                    cb[i].aio_fildes = fd;
                    cb[i].aio_buf = (uintptr_t)buf[i];
                    cb[i].aio_nbytes = q->len;
                    cb[i].aio_offset = q->off;
                    struct iocb *c = &cb[i];
                    if (syscall(SYS_io_submit, ctx, 1, &c) != 1)
                        die("aio submit read");
                    state[i] = 1;
                    inflight++;
                    break;
                }
            }
        if (!inflight)
            break;
        long n = syscall(SYS_io_getevents, ctx, 1, Q, ev, NULL);
        if (n < 0) {
            if (errno == EINTR)
                continue;
            die("aio getevents");
        }
        for (int e = 0; e < n; e++) {
            int i = ev[e].data;
            uint64_t g = gs[i];
            Group *q = groups + g;
            if (ev[e].res != q->len) {
                fprintf(stderr, "AIO short/error %lld\n", (long long)ev[e].res);
                exit(6);
            }
            if (state[i] == 1) {
                atomic_fetch_add(&readbytes, q->len);
                uint64_t ix = ramblocks + g * batchn;
                unsigned count = blocks - ix < batchn ? blocks - ix : batchn;
                size_t pos = 0;
                for (unsigned a = 0; a < count; a++) {
                    uint8_t *p = buf[i] + pos;
                    size_t m = invert_encoded(p);
                    if (m != sizes[ix + a])
                        exit(4);
                    mc[((uint32_t *)p)[0]]++;
                    enc += m;
                    pos += m;
                }
                cb[i].aio_lio_opcode = IOCB_CMD_PWRITE;
                struct iocb *c = &cb[i];
                if (syscall(SYS_io_submit, ctx, 1, &c) != 1)
                    die("aio submit write");
                state[i] = 2;
            } else {
                atomic_fetch_add(&written, q->len);
                state[i] = 0;
                inflight--;
            }
        }
    }
    if (syscall(SYS_io_destroy, ctx) < 0)
        die("io_destroy");
    for (int i = 0; i < Q; i++)
        free(buf[i]);
    atomic_fetch_add(&encoded, enc);
    for (int i = 0; i < 4; i++)
        atomic_fetch_add(&modes[i], mc[i]);
    return NULL;
}
static void *worker(void *arg) {
    size_t cap = batchn * (BLK + 4096);
    if (phase) {
        cap = 4096;
        for (uint64_t g = 0; g < dg; g++)
            if (groups[g].len > cap)
                cap = groups[g].len;
    }
    uint64_t *p, *lit;
    uint8_t *buf, *tmp, *sign;
    if (posix_memalign((void **)&buf, 4096, cap) || posix_memalign((void **)&p, 64, BLK) ||
        posix_memalign((void **)&lit, 64, BLK) || posix_memalign((void **)&tmp, 64, BLK + 64) ||
        posix_memalign((void **)&sign, 64, MASK + 64))
        die("alloc");
    unsigned long errs = 0, enc = 0;
    unsigned mc[4] = {0};
    for (;;) {
        uint64_t g = atomic_fetch_add(&nextgroup, 1);
        if (g >= ng)
            break;
        int inram = g >= dg;
        uint64_t ix = inram ? (g - dg) * batchn : ramblocks + g * batchn;
        uint64_t lim = inram ? ramblocks : blocks;
        Group *q = groups + g;
        unsigned count = lim - ix < batchn ? lim - ix : batchn;
        size_t pos = 0;
        uint8_t *data = buf;
        if (phase) {
            if (inram)
                data = q->mem;
            else
                io(buf, q->len, q->off, 0);
        }
        for (unsigned a = 0; a < count; a++) {
            uint64_t index = (ix + a) * W;
            uint8_t *slot = data + pos;
            size_t n;
            if (!phase) {
                for (size_t j = 0; j < W; j++)
                    p[j] = orig(index + j);
                n = encode(p, tmp, lit, sign);
                memcpy(slot, tmp, n);
                sizes[ix + a] = n;
                positions[ix + a] = pos;
            } else {
                n = sizes[ix + a];
                if (phase == 1) {
                    if (invert_encoded(slot) != n) {
                        fprintf(stderr, "invalid size\n");
                        exit(4);
                    }
                } else {
                    decode(slot, p);
                    for (size_t j = 0; j < W; j++)
                        errs += p[j] != ~orig(index + j);
                }
            }
            if (phase < 2) {
                enc += n;
                mc[((uint32_t *)slot)[0]]++;
            }
            pos += n;
        }
        if (!phase) {
            if (inram) {
                q->len = pos;
                q->mem = malloc(pos + 8);
                if (!q->mem)
                    die("ram group");
                memcpy(q->mem, buf, pos);
                memset(q->mem + pos, 0, 8);
                atomic_fetch_add(&ramused, pos + 8);
            } else {
                q->len = (pos + 4095) & ~4095UL;
                memset(buf + pos, 0, q->len - pos);
                q->off = atomic_fetch_add(&fileend, q->len);
                if (q->off + q->len > limit) {
                    fprintf(stderr, "disk safety limit exceeded\n");
                    exit(5);
                }
                io(buf, q->len, q->off, 1);
            }
        } else if (phase == 1 && !inram)
            io(buf, q->len, q->off, 1);
    }
    atomic_fetch_add(&errors, errs);
    atomic_fetch_add(&encoded, enc);
    for (int i = 0; i < 4; i++)
        atomic_fetch_add(&modes[i], mc[i]);
    free(buf);
    free(p);
    free(lit);
    free(tmp);
    free(sign);
    return NULL;
}
#include "v9_cache.h"
#include "v18_point.h"
int main(int argc, char **argv) {
    if (argc == 3 && !strcmp(argv[1], "--random"))
        return random_mode(argv[2]);
    if (argc != 6) {
        fprintf(stderr, "usage: %s bits RAM_logical_MiB workers batch path\n", argv[0]);
        return 1;
    }
    uint64_t bits = strtoull(argv[1], 0, 10);
    blocks = (bits + BLK * 8 - 1) / (BLK * 8);
    ramblocks = strtoull(argv[2], 0, 10) * (1UL << 20) / BLK;
    nt = atoi(argv[3]);
    batchn = atoi(argv[4]);
    if (!blocks || ramblocks > blocks || nt < 1 || nt > 64 || batchn < 1 || batchn > 1024)
        return 1;
    dg = (blocks - ramblocks + batchn - 1) / batchn;
    ng = dg + (ramblocks + batchn - 1) / batchn;
    groups = calloc(ng, sizeof(*groups));
    sizes = calloc(blocks, sizeof(*sizes));
    positions = calloc(blocks, sizeof(*positions));
    if (!groups || !sizes || !positions)
        die("index");
    fd = open(argv[5], O_CREAT | O_EXCL | O_RDWR | (getenv("V9_BUFFERED") ? 0 : O_DIRECT), 0600);
    if (fd < 0)
        die("open");
    if (unlink(argv[5]))
        die("unlink");
    struct statvfs v;
    if (fstatvfs(fd, &v))
        die("statvfs");
    limit = (uint64_t)v.f_bavail * v.f_frsize;
    limit = limit > 128 * 1024 * 1024 ? limit - 128 * 1024 * 1024 : 0;
    printf("cgroup_current=%lu cgroup_limit=%lu\n", memcg("memory.current"), memcg("memory.max"));
    printf(
        "requested_bits=%lu stored_bits=%lu logical_ram=%lu workers=%d batch=%d disk_limit=%lu\n",
        bits, blocks * BLK * 8, ramblocks * BLK, nt, batchn, limit);
    fflush(stdout);
    double all = now();
    for (phase = 0; phase < 3; phase++) {
        atomic_store(&nextgroup, 0);
        atomic_store(&encoded, 0);
        atomic_store(&written, 0);
        atomic_store(&readbytes, 0);
        for (int j = 0; j < 4; j++)
            atomic_store(&modes[j], 0);
        pthread_t th[64];
        if (phase == 1 && getenv("V9_AIO"))
            selected_q = choose_queue();
        double t = now();
        for (int j = 0; j < nt; j++)
            if (pthread_create(&th[j], 0, (phase == 1 && getenv("V9_AIO")) ? aio_worker : worker,
                               (void *)(uintptr_t)j))
                die("pthread");
        for (int j = 0; j < nt; j++)
            pthread_join(th[j], 0);
        double ops = now() - t;
        if (phase < 2 && fdatasync(fd))
            die("fdatasync");
        double dt = now() - t;
        if (getenv("V9_BUFFERED"))
            posix_fadvise(fd, 0, 0, POSIX_FADV_DONTNEED);
        printf("phase_memory_current=%lu\n", memcg("memory.current"));
        printf(
            "phase=%d seconds=%.6f ops=%.6f encoded=%lu write=%lu read=%lu logical_Gbps=%.3f backing_write_Gbps=%.3f modes=%u/%u/%u/%u errors=%lu\n",
            phase, dt, ops, (unsigned long)encoded, (unsigned long)written,
            (unsigned long)readbytes, blocks * BLK * 8 / dt / 1e9, written * 8 / dt / 1e9, modes[0],
            modes[1], modes[2], modes[3], (unsigned long)errors);
        fflush(stdout);
    }
    if (getenv("V11_POINT"))
        pointtest();
    struct stat s;
    fstat(fd, &s);
    struct rusage r;
    getrusage(RUSAGE_SELF, &r);
    printf(
        "total_seconds=%.6f allocated=%lu compressed_ram=%lu index_bytes=%lu peak_RSS_KiB=%ld errors=%lu\n",
        now() - all, s.st_blocks * 512UL, (unsigned long)ramused,
        ng * sizeof(Group) + blocks * 2 * sizeof(uint32_t), r.ru_maxrss, (unsigned long)errors);
    close(fd);
    return errors ? 3 : 0;
}
