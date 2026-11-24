/* V34 point routines, extracted from src/v18_point.h. */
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
