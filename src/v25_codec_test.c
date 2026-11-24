#include "v24_core_full.h"
#undef main
int main(void) {
    uint64_t p[W], d[W], l[W];
    uint8_t b[PS + 128], sign[MASK + 64];
    unsigned modes[4] = {0};
    size_t tests = 0;
    setenv("V9_ENTROPY", "1", 1);
    for (int k = 0; k < 160; k++) {
        for (size_t j = 0; j < W; j++) {
            uint64_t x = mix(j + (uint64_t)k * W);
            switch (k % 5) {
            case 0:
                p[j] = k & 1 ? UINT64_MAX : 0;
                break;
            case 1:
                p[j] = x;
                break;
            case 2:
                p[j] = (x % 10) ? 0 : x;
                break;
            case 3:
                p[j] = orig(j + (uint64_t)k * W);
                break;
            default:
                p[j] = (j & 1) ? UINT64_MAX : 0;
                break;
            }
        }
        size_t n = encode(p, b, l, sign);
        modes[((uint32_t *)b)[0]]++;
        memset(b + n, 0, 64);
        for (int t = 1; t <= 2; t++) {
            if (invert_encoded(b) != n)
                return 3;
            decode(b, d);
            for (size_t j = 0; j < W; j++)
                if (d[j] != (t == 1 ? ~p[j] : p[j]))
                    return 4;
            tests++;
        }
    }
    printf("patterns=160 inversion_roundtrips=%zu modes=%u/%u/%u/%u errors=0\n", tests, modes[0],
           modes[1], modes[2], modes[3]);
    return 0;
}
