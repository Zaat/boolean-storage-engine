#ifndef V35_VERIFY_KERNEL_H
#define V35_VERIFY_KERNEL_H
#include <immintrin.h>
#include <stdint.h>
#include <stddef.h>
/* Benchmark oracle only: never used to serve ordinary stored reads. */
static inline uint64_t v35_expected(uint64_t x) {
    x += UINT64_C(0x9e3779b97f4a7c15);
    x = (x ^ (x >> 30)) * UINT64_C(0xbf58476d1ce4e5b9);
    x = (x ^ (x >> 27)) * UINT64_C(0x94d049bb133111eb);
    x ^= x >> 31;
    return (x & 3) ? x : ((x & 4) ? UINT64_MAX : 0);
}
/* Sorted bit flips, including duplicates. *cursor points at the first
   unconsumed flip. Caller partitions ranges and handles final count check. */
static inline uint64_t v35_verify_words(const uint64_t *p, size_t n,
    uint64_t base, const uint64_t *flips, size_t m, size_t *cursor, int inverted) {
    const __m512i lanes = _mm512_setr_epi64(0,1,2,3,4,5,6,7);
    const __m512i c1 = _mm512_set1_epi64(UINT64_C(0x9e3779b97f4a7c15));
    const __m512i c2 = _mm512_set1_epi64(UINT64_C(0xbf58476d1ce4e5b9));
    const __m512i c3 = _mm512_set1_epi64(UINT64_C(0x94d049bb133111eb));
    const __m512i zero = _mm512_setzero_si512(), ones = _mm512_set1_epi64(-1);
    const __m512i inv = inverted ? ones : zero;
    size_t j = 0, k = *cursor;
    uint64_t errors = 0;
    while (j < n) {
        uint64_t word = base + j;
        if (n - j >= 8 && (k == m || flips[k] / 64 >= word + 8)) {
            __m512i x = _mm512_add_epi64(_mm512_add_epi64(_mm512_set1_epi64(word), lanes), c1);
            x = _mm512_mullo_epi64(_mm512_xor_si512(x, _mm512_srli_epi64(x,30)), c2);
            x = _mm512_mullo_epi64(_mm512_xor_si512(x, _mm512_srli_epi64(x,27)), c3);
            x = _mm512_xor_si512(x, _mm512_srli_epi64(x,31));
            __mmask8 uniform = _mm512_cmpeq_epi64_mask(_mm512_and_si512(x,_mm512_set1_epi64(3)),zero);
            __mmask8 sign = _mm512_test_epi64_mask(x,_mm512_set1_epi64(4));
            x = _mm512_mask_mov_epi64(x, uniform, _mm512_maskz_mov_epi64(sign,ones));
            x = _mm512_xor_si512(x,inv);
            errors += __builtin_popcount((unsigned)_mm512_cmpneq_epi64_mask(x,_mm512_loadu_si512(p+j)));
            j += 8;
        } else {
            uint64_t x = v35_expected(word);
            if (inverted) x = ~x;
            while (k < m && flips[k] / 64 == word) { x ^= UINT64_C(1) << (flips[k] % 64); ++k; }
            errors += p[j++] != x;
        }
    }
    *cursor = k;
    return errors;
}
#endif
