/* Research probe: independent block round trips, no engine-format changes. */
#define BLOCK_SHIFT 15
#define main old_main
#include "hybrid_v18.c"
#undef main
#include <zstd.h>

/* Compact mode 3: one-byte header encodes the missing symbol; derive counts
 * from tags. Leave the final literal group unchanged; remove internal padding. */
static size_t compact(const uint8_t *src, size_t n, uint8_t *dst) {
    uint32_t h[4];
    memcpy(h, src, 16);
    if (h[0] != 3) {
        memcpy(dst, src, n);
        return n;
    }
    size_t prefix = 2 * MASK + h[2], off = (16 + prefix + 7) & ~7UL;
    dst[0] = 0x81 + h[3];
    memcpy(dst + 1, src + 16, prefix);
    memcpy(dst + 1 + prefix, src + off, n - off);
    return 1 + prefix + n - off;
}
static size_t expand(const uint8_t *src, size_t n, uint8_t *dst) {
    if (!n)
        return 0;
    if (src[0] <= 3) {
        if (n < 16 || n > BLK + 16)
            return 0;
        memcpy(dst, src, n);
        return n;
    }
    if (src[0] < 0x81 || src[0] > 0x84)
        return 0;
    if (n < 1 + 2 * MASK)
        return 0;
    size_t k = 0;
    for (size_t i = 0; i < 2 * MASK; ++i) {
        unsigned t = src[1 + i];
        k += !!(t & 3) + !!(t & 12) + !!(t & 48) + !!(t & 192);
    }
    size_t sb = (W - k + 7) / 8, prefix = 2 * MASK + sb, body = k / 4 * 31 + k % 4 * 8;
    size_t off = (16 + prefix + 7) & ~7UL;
    if (n != 1 + prefix + body || off + body > BLK + 16)
        return 0;
    uint32_t h[4] = {3, k, sb, src[0] - 0x81};
    memcpy(dst, h, 16);
    memcpy(dst + 16, src + 1, prefix);
    memset(dst + 16 + prefix, 0, off - 16 - prefix);
    memcpy(dst + off, src + 1 + prefix, body);
    return off + body;
}
/* Minority bit positions are stored as positive delta varints. No generated
 * data: every exception is present in the encoded bytes. */
static size_t sparse(const uint64_t *p, uint8_t *dst, size_t cap) {
    size_t ones = 0, n = 1, prev = 0;
    for (size_t i = 0; i < W; ++i)
        ones += __builtin_popcountll(p[i]);
    uint64_t bg = ones > BLK * 4 ? UINT64_MAX : 0;
    dst[0] = bg ? 0x86 : 0x85;
    for (size_t i = 0; i < W; ++i) {
        uint64_t x = p[i] ^ bg;
        while (x) {
            size_t pos = i * 64 + __builtin_ctzll(x) + 1, d = pos - prev;
            prev = pos;
            do {
                if (n == cap)
                    return cap + 1;
                dst[n++] = (d & 127) | (d >= 128 ? 128 : 0);
                d >>= 7;
            } while (d);
            x &= x - 1;
        }
    }
    return n;
}
static int unsparse(const uint8_t *src, size_t n, uint64_t *p) {
    if (!n || (src[0] != 0x85 && src[0] != 0x86))
        return 0;
    memset(p, src[0] == 0x86 ? 255 : 0, BLK);
    size_t pos = 0, d = 0;
    unsigned shift = 0;
    for (size_t i = 1; i < n; ++i) {
        if (shift > 18)
            return 0;
        d |= (size_t)(src[i] & 127) << shift;
        if (src[i] & 128) {
            shift += 7;
            continue;
        }
        if (!d || d > BLK * 8 - pos)
            return 0;
        pos += d;
        p[(pos - 1) / 64] ^= 1ULL << ((pos - 1) % 64);
        d = shift = 0;
    }
    return shift == 0;
}
/* Decode the chosen physical encoding, independently of the workload generator.
 * This is a trusted-input research probe, not a malformed-file parser. */
static int decode_choice(const uint8_t *src, size_t n, uint64_t *p, uint8_t *scratch) {
    if (!n)
        return 0;
    if (src[0] == 0x85 || src[0] == 0x86)
        return unsparse(src, n, p);
    if (src[0] == 0x87)
        return ZSTD_decompress(p, BLK, src + 1, n - 1) == BLK;
    if (src[0] == 0x88) {
        size_t d = ZSTD_decompress(scratch, BLK + 128, src + 1, n - 1);
        if (ZSTD_isError(d) || d < 16 || d > BLK + 16)
            return 0;
        decode(scratch, p);
        return 1;
    }
    if (!expand(src, n, scratch))
        return 0;
    decode(scratch, p);
    return 1;
}
static size_t cost(size_t n) {
    return ((n + 7) & ~7UL) + 8;
}
static size_t min(size_t a, size_t b) {
    return a < b ? a : b;
}
static void sample(uint64_t *p, unsigned kind, size_t i) {
    for (size_t j = 0; j < W; ++j) {
        uint64_t x = mix(i * W + j + 841297);
        switch (kind) {
        case 0:
            p[j] = orig(i * W + j);
            break;
        case 1:
            p[j] = x;
            break;
        case 2:
            p[j] = (x % 16 == 0) ? 1ULL << ((x >> 8) & 63) : 0;
            break;
        case 3:
            p[j] = (j / 128) % 2 ? UINT64_MAX : 0;
            break;
        case 4:
            p[j] = mix((j % 64) + i * 64);
            break;
        default:
            p[j] = i % 2 ? UINT64_MAX : 0;
            break;
        }
    }
}
int main(void) {
    const char *names[] = {"unchanged", "random64", "sparse_0.1pct", "runs", "repeat64", "uniform"};
    static uint64_t p[W], lit[W], dec[W];
    static _Alignas(8) uint8_t old[BLK + 128], cbuf[BLK + 128], expanded[BLK + 128], sg[MASK + 64],
        sp[BLK + 128], zbuf[BLK + 512], qbuf[BLK + 512];
    setenv("V9_ENTROPY", "1", 1);
    for (unsigned kind = 0; kind < 6; ++kind) {
        size_t pages = kind == 0 ? 4096 : 512;
        uint64_t base = 0, tight = 0, adaptive = 0, zraw = 0, zencoded = 0, best = 0, errors = 0;
        for (size_t i = 0; i < pages; ++i) {
            sample(p, kind, i);
            size_t n = encode(p, old, lit, sg), c = compact(old, n, cbuf);
            if (expand(cbuf, c, expanded) != n)
                return 2;
            decode(expanded, dec);
            errors += memcmp(p, dec, BLK) != 0;
            size_t s = sparse(p, sp, sizeof(sp));
            if (s <= sizeof(sp)) {
                if (!unsparse(sp, s, dec))
                    return 3;
                errors += memcmp(p, dec, BLK) != 0;
            }
            zbuf[0] = 0x87;
            size_t z = ZSTD_compress(zbuf + 1, sizeof(zbuf) - 1, p, BLK, 1);
            if (ZSTD_isError(z) || ZSTD_decompress(dec, BLK, zbuf + 1, z) != BLK)
                return 4;
            errors += memcmp(p, dec, BLK) != 0;
            qbuf[0] = 0x88;
            size_t q = ZSTD_compress(qbuf + 1, sizeof(qbuf) - 1, old, n, 1);
            if (ZSTD_isError(q) || ZSTD_decompress(expanded, sizeof(expanded), qbuf + 1, q) != n)
                return 5;
            decode(expanded, dec);
            errors += memcmp(p, dec, BLK) != 0;
            /* One byte for alternative-mode discrimination; legacy fallback's
             * existing 16-byte header can identify the original mode. */
            base += cost(n);
            tight += cost(min(n, c));
            adaptive += cost(min(min(n, c), s));
            zraw += cost(z + 1);
            zencoded += cost(q + 1);
            const uint8_t *choice = old;
            size_t chosen = n;
            if (c < chosen) {
                choice = cbuf;
                chosen = c;
            }
            if (s < chosen) {
                choice = sp;
                chosen = s;
            }
            if (z + 1 < chosen) {
                choice = zbuf;
                chosen = z + 1;
            }
            if (q + 1 < chosen) {
                choice = qbuf;
                chosen = q + 1;
            }
            if (!decode_choice(choice, chosen, dec, expanded))
                return 7;
            errors += memcmp(p, dec, BLK) != 0;
            best += cost(chosen);
        }
        printf(
            "workload=%s pages=%zu logical_bytes=%zu baseline=%lu compact=%lu compact_sparse=%lu zstd_raw=%lu zstd_encoded=%lu best=%lu errors=%lu\n",
            names[kind], pages, pages * BLK, base, tight, adaptive, zraw, zencoded, best, errors);
        fflush(stdout);
        if (errors)
            return 6;
    }
    for (size_t i = 0; i < 128; ++i) {
        sample(p, 2, i);
        for (size_t j = 0; j < W; ++j)
            p[j] = ~p[j];
        size_t n = sparse(p, sp, sizeof(sp));
        if (n > sizeof(sp) || !unsparse(sp, n, dec) || memcmp(p, dec, BLK))
            return 8;
    }
    puts("sparse inverted-background round trips=128 errors=0");
    return 0;
}
