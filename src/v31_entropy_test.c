#define V31_NO_MAIN
#include "v31_hybrid.c"
#include <math.h>
int main(void) {
    setenv("V9_ENTROPY", "1", 1);
    enum { pages = 4096 };
    uint64_t total = 0, padded = 0, modes[4] = {0}, cats[5] = {0}, errors = 0;
    for (uint64_t i = 0; i < pages; ++i) {
        uint64_t p[W], l[W], out[W];
        _Alignas(8) uint8_t b[PS + 128], sign[MASK + 64];
        uint64_t base = (mix(i + 841297) % (1ULL << 23)) * W;
        for (size_t j = 0; j < W; ++j) {
            p[j] = orig(base + j);
            if (p[j] == 0)
                ++cats[0];
            else if (p[j] == UINT64_MAX)
                ++cats[1];
            else {
                unsigned low = p[j] & 3;
                if (!low)
                    return 3;
                ++cats[low + 1];
            }
        }
        size_t n = encode(p, b, l, sign);
        total += n;
        padded += PAD(n);
        ++modes[*(uint32_t *)b];
        decode(b, out);
        for (size_t j = 0; j < W; ++j)
            errors += out[j] != p[j];
    }
    double words = pages * (double)W, h = 0;
    for (size_t i = 0; i < 5; ++i) {
        double p = cats[i] / words;
        h -= p * log2(p);
        if (i >= 2)
            h += 62 * p;
    }
    printf(
        "entropy31 pages=%d words=%.0f categories=%lu/%lu/%lu/%lu/%lu modes=%lu/%lu/%lu/%lu encoded_bytes=%lu padded_bytes=%lu index_bytes=%zu entropy_bits_per_word=%.9f actual_bits_per_word=%.9f packed_index_bits_per_word=%.9f errors=%lu\n",
        pages, words, cats[0], cats[1], cats[2], cats[3], cats[4], modes[0], modes[1], modes[2],
        modes[3], total, padded, pages * sizeof(E), h, padded * 8 / words,
        (padded + pages * sizeof(E)) * 8 / words, errors);
    return errors ? 3 : 0;
}
